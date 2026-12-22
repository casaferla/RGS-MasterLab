#pragma once
#include "rp_dehum_gq_native_study.hpp"
#include "rp_dehum_ap2_leased_pair.hpp"
#include "rp_native_pcm_digest.hpp"
#include "rp_private_stage_pcm.hpp"
#include "../../../dsp/src/internal/dehum_reference_review.hpp"

namespace rgsml::app::internal {
// Private AP2 result, currentness checked only on the owner thread.
// Explicit review authorization at capture is not consent or permission
// to operate the transport. Invalidate the study on any external change.
class RpDehumAP2NativePair final {
public:
    struct ClassifiedOrigin final {
        dsp::internal::DehumReferenceReviewRoute route;
        std::size_t ordinal;
        std::uint64_t revision;
    };
    struct MonitoringIdentity final {
        std::size_t begin,end,channels;
        std::uint64_t native_rate;
        double common_gain;
        RpNativePcmDigest a_digest,b_digest;
    };
    // Unscaled whole-tap identities authenticated by the existing GQ
    // rematerialization. Never infer these from the monitoring crop/gain.
    struct FullIdentity final {
        RpNativePcmDigest source_digest,candidate_digest;
        core::FrameRange affected;
        bool operator==(const FullIdentity&)const=default;
    };
    RpDehumAP2NativePair(const RpDehumAP2NativePair&)=delete;
    RpDehumAP2NativePair& operator=(const RpDehumAP2NativePair&)=delete;
    RpDehumAP2NativePair(RpDehumAP2NativePair&&)=default;
    RpDehumAP2NativePair& operator=(RpDehumAP2NativePair&&)=delete;
    [[nodiscard]] const dsp::internal::DehumReferenceMonitoringPair* current(
        const RpDehumGQNativeTap::Selector& selector,const SourceSelectionViewModel& source,
        const RpDehumGQNativeTap::Fanout& fanout,std::uint64_t revision)const
    {
        if(!live_||!live_->load(std::memory_order_acquire)||
           !tap_.current(selector,source,fanout,revision))return nullptr;
        return &pair_.monitoring();
    }
    // Provenance only: a classified origin is not authenticated policy,
    // a live transport grant, consent, or permission to publish PCM.
    [[nodiscard]] std::optional<ClassifiedOrigin> current_classified_origin(
        const RpDehumGQNativeTap::Selector& selector,const SourceSelectionViewModel& source,
        const RpDehumGQNativeTap::Fanout& fanout,std::uint64_t revision)const
    {
        if(!route_||!current(selector,source,fanout,revision))return {};
        return ClassifiedOrigin{*route_,pair_.ordinal(),revision};
    }
    // Digests are of the actual common-gain monitoring crops, not the
    // unscaled full-tap candidate. Geometry is an inseparable receipt.
    [[nodiscard]] std::optional<MonitoringIdentity> current_monitoring_identity(
        const RpDehumGQNativeTap::Selector& selector,const SourceSelectionViewModel& source,
        const RpDehumGQNativeTap::Fanout& fanout,std::uint64_t revision)const
    {
        if(!current_classified_origin(selector,source,fanout,revision))return {};
        return identity_;
    }
private:
    friend class RpDehumAP2Request;
    friend class RpDehumAP2Coordinator;
    // The existing paired sink requires zero-based SOURCE-clock views.
    // Keep the true native crop as a separate, inseparable mapping.
    // A=predecessor, B=intervention; both already carry the common gain.
    // No PCM copy, SRC, second gain, device install or transport authority.
    struct TransportViews final {
        audio::AudioBufferView without_intervention,with_intervention;
        core::FrameRange native_crop;
    };
    [[nodiscard]] std::optional<TransportViews> transport_views()const {
        if(!identity_||!route_)return {};
        const auto source=tap_.native_view();
        const auto& m=pair_.monitoring();
        const auto& id=*identity_;
        const auto frames=source.frame_count().value();
        if(frames<=0||source.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
           m.begin>=m.end||m.end>static_cast<std::uint64_t>(frames)||
           m.begin!=id.begin||m.end!=id.end||m.native_rate!=id.native_rate||
           m.common_gain!=id.common_gain||id.channels!=source.format().channel_count()||
           m.native_rate!=static_cast<std::uint64_t>(source.format().sample_rate().value())||
           (id.channels!=1&&id.channels!=2)||m.a.size()!=id.channels||m.b.size()!=id.channels)return {};
        const auto len=static_cast<std::int64_t>(m.end-m.begin);
        const auto start=source.absolute_start_frame().value();
        const auto count=core::FrameCount::create(len);
        const auto local=core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{len});
        const auto crop=core::FrameRange::create(
            core::FrameIndex{start+static_cast<std::int64_t>(m.begin)},
            core::FrameIndex{start+static_cast<std::int64_t>(m.end)});
        if(!count||!local||!crop||crop.value()->end()>source.absolute_end_frame())return {};
        std::array<std::span<const double>,2> a{},b{};
        for(std::size_t ch=0;ch<id.channels;++ch){
            if(m.a[ch].size()!=static_cast<std::size_t>(len)||
               m.b[ch].size()!=static_cast<std::size_t>(len))return {};
            a[ch]=m.a[ch];b[ch]=m.b[ch];
        }
        return TransportViews{
            audio::AudioBufferView{source.format(),source.timebase(),*local.value(),*count.value(),a},
            audio::AudioBufferView{source.format(),source.timebase(),*local.value(),*count.value(),b},
            *crop.value()};
    }
    RpDehumAP2NativePair(RpDehumGQNativeTap tap,std::shared_ptr<const std::atomic<bool>> live,
        DehumAP2LeasedPair pair,std::optional<dsp::internal::DehumReferenceReviewRoute> route,
        std::optional<MonitoringIdentity> identity,std::optional<FullIdentity> full)
        :tap_(std::move(tap)),live_(std::move(live)),pair_(std::move(pair)),route_(route),identity_(identity),
         full_(std::move(full)){}
    RpDehumGQNativeTap tap_;
    std::shared_ptr<const std::atomic<bool>> live_;
    DehumAP2LeasedPair pair_;
    std::optional<dsp::internal::DehumReferenceReviewRoute> route_;
    std::optional<MonitoringIdentity> identity_;
    std::optional<FullIdentity> full_;
};
// Captured on the owner thread; owns the exact already-admitted study
// and plan bank. Build can run on a worker; no owner calls during build.
// Revocation is checked before and after rendering; caller supplies the
// worker cancellation mechanism and exclusive offline admission.
class RpDehumStageRequest;
class RpDehumAP2Request final {
public:
    RpDehumAP2Request(const RpDehumAP2Request&)=delete;
    RpDehumAP2Request& operator=(const RpDehumAP2Request&)=delete;
    RpDehumAP2Request(RpDehumAP2Request&&)=default;
    RpDehumAP2Request& operator=(RpDehumAP2Request&&)=delete;
    struct ScratchGeometry final {std::size_t frames,channels,listening_frames;};
    [[nodiscard]] bool current_classified_binding(
        const RpDehumGQNativeTap::Selector& selector,const SourceSelectionViewModel& source,
        const RpDehumGQNativeTap::Fanout& fanout,std::uint64_t revision)const
    {
        return route_&&live_&&live_->load(std::memory_order_acquire)&&study_&&search_&&
            tap_.current(selector,source,fanout,revision);
    }
    // Derive the scratch request from the captured plan, not GUI estimates.
    [[nodiscard]] std::optional<ScratchGeometry> scratch_geometry(
        std::size_t leftContext,std::size_t rightContext)const
    {
        if(!live_||!live_->load(std::memory_order_acquire)||!study_||!search_||
           ordinal_>=search_->plans.size())return {};
        const auto view=tap_.native_view();
        const auto channels=view.format().channel_count();
        const auto first=view.channel(0);
        if(!first||channels<1||channels>2||view.absolute_range()!=tap_.stamp().source_range)return {};
        const auto frames=first.value()->size();
        const auto& region=search_->plans[ordinal_].plan.region;
        if(!dsp::dehum_t1_geometry_valid(region)||
           static_cast<std::uint64_t>(region.source_frames)!=frames)return {};
        const auto begin=static_cast<std::size_t>(region.begin);
        const auto end=static_cast<std::size_t>(region.end);
        const auto lo=leftContext>begin?std::size_t{0}:begin-leftContext;
        const auto hi=rightContext>frames-end?frames:end+rightContext;
        return ScratchGeometry{frames,channels,hi-lo};
    }
    [[nodiscard]] std::optional<RpDehumAP2NativePair> build(
        RpProductRawSession::DehumAP2Scratch scratch,
        std::size_t leftContext,std::size_t rightContext,double commonGain,
        std::size_t renderCap,std::size_t validationCap,std::size_t projectionCap,
        const std::atomic<bool>* cancellation=nullptr)const
    {
        const auto stopped=[&]{
            return !live_||!live_->load(std::memory_order_acquire)||
                (cancellation&&cancellation->load(std::memory_order_acquire));
        };
        if(stopped()||!study_||!search_||
           (route_==dsp::internal::DehumReferenceReviewRoute::explicit_intent&&!impact_policy_))return {};
        const auto view=tap_.native_view();
        const auto channels=view.format().channel_count();
        if(channels<1||channels>2||view.absolute_range()!=tap_.stamp().source_range)return {};
        std::array<std::span<const double>,2> planes{};
        for(std::size_t ch=0;ch<channels;++ch){
            const auto channel=view.channel(ch);
            if(!channel)return {};
            planes[ch]=*channel.value();
        }
        auto pair=DehumAP2LeasedPair::build(std::move(scratch),*search_,study_->study_.result(),
            ordinal_,std::span<const std::span<const double>>(planes).first(channels),
            static_cast<std::uint64_t>(view.format().sample_rate().value()),
            leftContext,rightContext,commonGain,true,true,true,
            renderCap,validationCap,projectionCap,cancellation,
            impact_policy_?&*impact_policy_:nullptr);
        if(!pair||stopped())return {};
        std::optional<RpDehumAP2NativePair::MonitoringIdentity> identity;
        if(route_){
            const auto& monitor=pair->monitoring();
            if(monitor.a.size()!=channels||monitor.b.size()!=channels||monitor.end<=monitor.begin)return {};
            std::array<std::span<const double>,2> aa{},bb{};
            for(std::size_t ch=0;ch<channels;++ch){
                if(monitor.a[ch].size()!=monitor.end-monitor.begin||
                   monitor.b[ch].size()!=monitor.end-monitor.begin)return {};
                aa[ch]=monitor.a[ch];bb[ch]=monitor.b[ch];
            }
            const auto a=rp_native_planar_pcm_sha256_v1(
                std::span<const std::span<const double>>(aa).first(channels),cancellation);
            if(!a||stopped())return {};
            const auto b=rp_native_planar_pcm_sha256_v1(
                std::span<const std::span<const double>>(bb).first(channels),cancellation);
            if(!b||stopped())return {};
            identity=RpDehumAP2NativePair::MonitoringIdentity{monitor.begin,monitor.end,
                channels,monitor.native_rate,monitor.common_gain,*a,*b};
        }
        std::optional<RpDehumAP2NativePair::FullIdentity> full;
        if(route_){
            const auto& study=study_->study_.result();
            if(ordinal_>=study.candidate_digests.size()||ordinal_>=search_->plans.size())return {};
            const auto& scope=search_->plans[ordinal_].plan.region;
            const auto affected=core::FrameRange::create(core::FrameIndex{scope.begin},core::FrameIndex{scope.end});
            if(!affected||!identity||scope.begin<0||scope.end<=scope.begin||
               static_cast<std::uint64_t>(scope.begin)<identity->begin||
               static_cast<std::uint64_t>(scope.end)>identity->end)return {};
            full=RpDehumAP2NativePair::FullIdentity{study.input_digest,study.candidate_digests[ordinal_],
                *affected.value()};
        }
        if(stopped())return {};
        return RpDehumAP2NativePair{tap_,live_,std::move(*pair),route_,identity,std::move(full)};
    }
private:
    friend class RpDehumStageRequest;
    // Worker-only rematerialization of the exact reviewed whole candidate.
    // No monitoring gain, crop substitution or independent regeneration.
    [[nodiscard]] std::shared_ptr<const render::RenderResult> rematerialize_stage(
        const RpProductRawSession::StageScratch& scratch,
        const RpDehumAP2NativePair::FullIdentity& expected,
        std::size_t sampleCap,const std::atomic<bool>* cancellation)const
    {
        const auto stopped=[&]{return !live_||!live_->load(std::memory_order_acquire)||
            (cancellation&&cancellation->load(std::memory_order_acquire));};
        if(stopped()||!route_||!study_||!search_||ordinal_>=search_->plans.size())return {};
        const auto& study=study_->study_.result();
        if(ordinal_>=study.candidate_digests.size()||study.input_digest!=expected.source_digest||
           study.candidate_digests[ordinal_]!=expected.candidate_digest||
           expected.source_digest==expected.candidate_digest)return {};
        const auto& region=search_->plans[ordinal_].plan.region;
        if(region.begin!=expected.affected.begin().value()||
           region.end!=expected.affected.end().value())return {};
        const auto source=tap_.native_view();
        const auto channels=source.format().channel_count();
        if(source.absolute_range()!=tap_.stamp().source_range||channels<1||channels>2||
           source.frame_count().value()<=0||
           !scratch.covers(static_cast<std::size_t>(source.frame_count().value()),channels))return {};
        std::array<std::span<const double>,2> input{};
        for(std::size_t ch=0;ch<channels;++ch){
            const auto plane=source.channel(ch);
            if(!plane)return {};
            input[ch]=*plane.value();
        }
        auto rendered=dehum_gq_reference_rematerialize(*search_,study,ordinal_,
            std::span<const std::span<const double>>(input).first(channels),
            static_cast<std::uint64_t>(source.format().sample_rate().value()),
            true,true,sampleCap,cancellation);
        if(stopped()||!rendered||rendered->size()!=channels)return {};
        std::array<std::span<const double>,2> output{};
        for(std::size_t ch=0;ch<channels;++ch)output[ch]=(*rendered)[ch];
        const auto predecessor=tap_.predecessor();
        if(!predecessor)return {};
        auto carrier=rp_private_stage_carrier(scratch,*predecessor,
            std::span<const std::span<const double>>(output).first(channels),
            expected.candidate_digest,cancellation);
        return stopped()?nullptr:std::move(carrier);
    }
    friend class RpDehumGQCoordinator;
    RpDehumAP2Request(RpDehumGQNativeTap tap,std::shared_ptr<const RpDehumGQNativeStudy> study,
        std::shared_ptr<const dsp::internal::DehumReferenceIntegratedSearch> search,
        std::shared_ptr<const std::atomic<bool>> live,std::size_t ordinal)
        :tap_(std::move(tap)),study_(std::move(study)),search_(std::move(search)),
         live_(std::move(live)),ordinal_(ordinal){}
    RpDehumGQNativeTap tap_;
    std::shared_ptr<const RpDehumGQNativeStudy> study_;
    std::shared_ptr<const dsp::internal::DehumReferenceIntegratedSearch> search_;
    std::shared_ptr<const std::atomic<bool>> live_;
    std::size_t ordinal_;
    // Set only by the coordinator after exact prospective classification.
    // Diagnostic scratch requests deliberately retain no classified route.
    std::optional<dsp::internal::DehumReferenceReviewRoute> route_;
    std::optional<DehumAP2ImpactPolicy> impact_policy_;
};
}
