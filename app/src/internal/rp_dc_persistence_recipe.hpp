#pragma once
#include "rp_dc_correction_candidate.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <rgsml/project/opaque_json_value.hpp>

namespace rgsml::app::internal {
// Versioned nonpublishing recipe. Persist exact binary64 offset bits,
// full native geometry, and both content hashes. No runtime owner IDs,
// no automatic detector thresholds, no implicit authorization.
class RpDcPersistenceRecipe final {
public:
    using R=core::Result<RpDcPersistenceRecipe>;
    using Candidate=RpDcCorrectionCandidate;
    [[nodiscard]] static R create(audio::AudioFormat format,core::FrameRange full,
        core::FrameRange scope,dsp::DcCorrectionParameters parameters,QString raw,QString prepared)
    {
        if(full.begin().value()!=0||full.end().value()<=0||
           scope.begin()<full.begin()||scope.end()>full.end()||scope.end()<=scope.begin()||
           parameters.layout()!=format.channel_layout()||!valid_digest(raw)||!valid_digest(prepared)||
           raw==prepared||(parameters.stored_offset(0)==0.0&&parameters.stored_offset(1)==0.0))
            return fail("RP_DC_RECIPE_INVALID");
        return R::success(RpDcPersistenceRecipe{format,full,scope,parameters,std::move(raw),std::move(prepared)});
    }
    [[nodiscard]] static R from_current(const Candidate::AppliedReceipt& receipt,
        const Candidate::Selector& selector,const SourceSelectionViewModel& source,
        const Candidate::Fanout& fanout)
    {
        if(!receipt.current(selector,source,fanout))return fail("RP_DC_RECIPE_STALE_RECEIPT");
        const auto raw=selector.raw_source_snapshot();
        if(!raw||!raw->pcm)return fail("RP_DC_RECIPE_NO_RAW");
        const auto view=raw->pcm->view();
        return create(view.format(),view.absolute_range(),receipt.region(),receipt.parameters(),
            receipt.raw_digest(),receipt.prepared_digest());
    }
    [[nodiscard]] const audio::AudioFormat& format()const noexcept{return format_;}
    [[nodiscard]] core::FrameRange full()const noexcept{return full_;}
    [[nodiscard]] core::FrameRange scope()const noexcept{return scope_;}
    [[nodiscard]] const dsp::DcCorrectionParameters& parameters()const noexcept{return parameters_;}
    [[nodiscard]] const QString& raw_digest()const noexcept{return raw_;}
    [[nodiscard]] const QString& prepared_digest()const noexcept{return prepared_;}
    // Called on offline worker, after reservation and independent
    // authentication of source resource/consent by the Project owner.
    // Hash mismatch is never repaired by estimating a new offset.
    [[nodiscard]] core::Result<audio::AudioBuffer> reconstruct(
        audio::AudioBufferView raw,core::FrameCount block,
        const std::atomic<bool>* cancellation=nullptr)const {
        using Out=core::Result<audio::AudioBuffer>;
        const auto refuse=[](const char* reason){return Out::failure(core::Error{
            core::ErrorCode::InvalidState,reason});};
        if(raw.format()!=format_||raw.absolute_range()!=full_||
           rp_native_pcm_sha256_v1(raw,cancellation)!=raw_)
            return refuse("RP_DC_REPLAY_RAW_MISMATCH_OR_CANCELLED");
        auto pcm=dsp::materialize_stored_dc_window_cancellable(parameters_,scope_,raw,
            full_,full_,block,cancellation);
        if(!pcm)return Out::failure(*pcm.error());
        if(rp_native_pcm_sha256_v1(pcm.value()->view(),cancellation)!=prepared_)
            return refuse("RP_DC_REPLAY_PREPARED_MISMATCH_OR_CANCELLED");
        return pcm;
    }
    // Production candidate handoff must keep the actual reservation
    // alive after the worker finishes, not just while reconstruction runs.
    [[nodiscard]] core::Result<std::shared_ptr<const render::RenderResult>> reconstruct_leased(
        audio::AudioBufferView raw,core::FrameCount block,std::uint64_t predecessorRevision,
        const RpPcmLease& lease,const std::atomic<bool>* cancellation=nullptr)const {
        using Out=core::Result<std::shared_ptr<const render::RenderResult>>;
        if(!lease)return Out::failure(core::Error{core::ErrorCode::InvalidState,"RP_DC_REPLAY_LEASE_REQUIRED"});
        auto pcm=reconstruct(raw,block,cancellation);
        if(!pcm)return Out::failure(*pcm.error());
        auto carrier=render::RenderResult::wrap_native_prepared_candidate(
            std::move(*pcm.value()),format_,full_,predecessorRevision);
        if(!carrier)return Out::failure(*carrier.error());
        if(cancellation&&cancellation->load(std::memory_order_acquire))
            return Out::failure(core::Error{core::ErrorCode::InvalidState,"RP_DC_REPLAY_CANCELLED"});
        return Out::success(attach_rp_pcm_lease(std::move(*carrier.value()),lease));
    }
    [[nodiscard]] core::Result<project::OpaqueJsonValue> encode()const {
        QJsonArray offsets;
        for(std::size_t c=0;c<format_.channel_count();++c)
            offsets.append(QString::number(static_cast<qulonglong>(
                std::bit_cast<std::uint64_t>(parameters_.stored_offset(c))),16).rightJustified(16,QLatin1Char('0')));
        QJsonObject obj{
            {QStringLiteral("schema"),QStringLiteral("rgsml.restore.dc-recipe/1")},
            {QStringLiteral("algorithm"),QStringLiteral("stored-dc-subtraction/1")},
            {QStringLiteral("digest"),QStringLiteral("sha256-source-binary64le-channel-major/1")},
            {QStringLiteral("rate"),decimal(format_.sample_rate().value())},
            {QStringLiteral("layout"),format_.channel_layout()==audio::ChannelLayout::MONO_C?QStringLiteral("MONO_C"):QStringLiteral("STEREO_LR")},
            {QStringLiteral("frames"),decimal(full_.end().value())},
            {QStringLiteral("begin"),decimal(scope_.begin().value())},
            {QStringLiteral("end"),decimal(scope_.end().value())},
            {QStringLiteral("offsetBits"),offsets},
            {QStringLiteral("raw"),raw_},
            {QStringLiteral("prepared"),prepared_}};
        return project::OpaqueJsonValue::parse(QJsonDocument(obj).toJson(QJsonDocument::Compact).toStdString());
    }
    [[nodiscard]] static R decode(const project::OpaqueJsonValue& opaque){
        const auto parsed=QJsonDocument::fromJson(QByteArray::fromStdString(opaque.canonical_utf8()));
        if(!parsed.isObject())return fail("RP_DC_RECIPE_OBJECT");
        const auto o=parsed.object();
        if(o.size()!=11||o.value(QStringLiteral("schema")).toString()!=QStringLiteral("rgsml.restore.dc-recipe/1")||
           o.value(QStringLiteral("algorithm")).toString()!=QStringLiteral("stored-dc-subtraction/1")||
           o.value(QStringLiteral("digest")).toString()!=QStringLiteral("sha256-source-binary64le-channel-major/1"))
            return fail("RP_DC_RECIPE_VERSION");
        const auto rate=read_decimal(o.value(QStringLiteral("rate")));
        const auto frames=read_decimal(o.value(QStringLiteral("frames")));
        const auto begin=read_decimal(o.value(QStringLiteral("begin")));
        const auto end=read_decimal(o.value(QStringLiteral("end")));
        const auto layout=o.value(QStringLiteral("layout")).toString();
        if(!rate||!frames||!begin||!end||
           (layout!=QStringLiteral("MONO_C")&&layout!=QStringLiteral("STEREO_LR")))
            return fail("RP_DC_RECIPE_GEOMETRY");
        const auto sr=core::SampleRate::create(*rate);
        if(!sr)return fail("RP_DC_RECIPE_RATE");
        const auto format=audio::AudioFormat::create(*sr.value(),
            layout==QStringLiteral("MONO_C")?audio::ChannelLayout::MONO_C:audio::ChannelLayout::STEREO_LR);
        const auto full=core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{*frames});
        const auto scope=core::FrameRange::create(core::FrameIndex{*begin},core::FrameIndex{*end});
        if(!format||!full||!scope)return fail("RP_DC_RECIPE_GEOMETRY");
        const auto bits=o.value(QStringLiteral("offsetBits"));
        if(!bits.isArray()||bits.toArray().size()!=static_cast<qsizetype>(format.value()->channel_count()))
            return fail("RP_DC_RECIPE_OFFSETS");
        std::array<double,2> offsets{};
        for(qsizetype c=0;c<bits.toArray().size();++c){
            const auto v=bits.toArray().at(c).toString();
            if(!hex(v,16))return fail("RP_DC_RECIPE_OFFSET_BITS");
            bool ok=false;
            const auto word=v.toULongLong(&ok,16);
            if(!ok||word==0x8000000000000000ULL)return fail("RP_DC_RECIPE_OFFSET_BITS");
            offsets[static_cast<std::size_t>(c)]=std::bit_cast<double>(static_cast<std::uint64_t>(word));
        }
        const auto params=dsp::DcCorrectionParameters::create(format.value()->channel_layout(),
            std::span<const double>(offsets.data(),format.value()->channel_count()));
        if(!params)return fail("RP_DC_RECIPE_PARAMETERS");
        return create(*format.value(),*full.value(),*scope.value(),*params.value(),
            o.value(QStringLiteral("raw")).toString(),o.value(QStringLiteral("prepared")).toString());
    }
private:
    RpDcPersistenceRecipe(audio::AudioFormat format,core::FrameRange full,core::FrameRange scope,
        dsp::DcCorrectionParameters parameters,QString raw,QString prepared)
        :format_(format),full_(full),scope_(scope),parameters_(parameters),
         raw_(std::move(raw)),prepared_(std::move(prepared)){}
    static R fail(const char* reason){return R::failure(core::Error{core::ErrorCode::InvalidArgument,reason});}
    static QString decimal(std::int64_t n){return QString::number(static_cast<qlonglong>(n));}
    static std::optional<std::int64_t> read_decimal(const QJsonValue& v){
        if(!v.isString())return {};
        const auto s=v.toString();
        bool ok=false;const auto n=s.toLongLong(&ok,10);
        if(!ok||n<0||decimal(n)!=s)return {};
        return static_cast<std::int64_t>(n);
    }
    static bool hex(const QString& s,qsizetype size){
        if(s.size()!=size)return false;
        for(const auto c:s)if(!((c>=QLatin1Char('0')&&c<=QLatin1Char('9'))||
            (c>=QLatin1Char('a')&&c<=QLatin1Char('f'))))return false;
        return true;
    }
    static bool valid_digest(const QString& s){return hex(s,64);}
    audio::AudioFormat format_;
    core::FrameRange full_,scope_;
    dsp::DcCorrectionParameters parameters_;
    QString raw_,prepared_;
};
} // namespace rgsml::app::internal
