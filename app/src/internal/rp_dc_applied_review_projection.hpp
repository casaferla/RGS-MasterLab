#pragma once
#include "rp_ordinary_project_commit.hpp"
#include "ah_math_insight_qml.hpp"
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <array>
#include <cmath>
#include <cstddef>

namespace rgsml::app::internal {

// The sole native mapping reconciled here is the exact scalar subtraction
// represented by the authenticated DC-02 plate. This is presentation of
// an already committed receipt, not a new DSP or regional admission.
struct RpDcAppliedReviewProjection final {
    using Receipt=RpOrdinaryProjectCommit::AppliedDcReceipt;
    [[nodiscard]] static ah_insight::Mapping stored_dc_mapping(){
        return {"DC-02","stored-dc"};
    }
    // Runtime type is not the reference-only visible code "DSP".
    [[nodiscard]] static QString visual_key(){return QStringLiteral("dc-stored-offset-v2");}
    [[nodiscard]] static QString display_code(){return QStringLiteral("DSP");}
    ah_insight::RunKey run;
    ah_insight::Id instance;
    ah_insight::AuditionScope scope;
    ah_insight::Id sourceFrames;
    ah_insight::Projection projection;
    std::array<double,2> storedOffsetFs{};
    std::size_t channelCount{};
    ah_insight::Id sourceFirst{};
    ah_insight::Id sourceEnd{};
    ah_insight::Id channelMask{};

    [[nodiscard]] static std::optional<RpDcAppliedReviewProjection> capture(
        const Receipt& receipt,const ProjectSessionViewModel& project,
        const RpDcCorrectionCandidate::Selector& selector,const SourceSelectionViewModel& source,
        const RpDcCorrectionCandidate::Fanout& fanout,const ah_insight::Mapping& admitted)
    {
        if(admitted!=stored_dc_mapping()||
           !receipt.current(project,selector,source,fanout))return {};
        const auto& applied=receipt.applied();
        const auto raw=selector.raw_source_snapshot();
        if(!raw||!raw->pcm)return {};
        const auto native=raw->pcm->view();
        const auto range=applied.region();
        const auto extent=native.absolute_range();
        if(extent.begin().value()!=0||extent.end().value()<=0||
           range.begin()<extent.begin()||range.end()>extent.end()||range.begin()>=range.end())return {};
        ah_insight::Id mask=0,changed=0;
        std::array<double,2> offsets{};
        const auto channels=native.format().channel_count();
        for(std::size_t channel=0;channel<channels;++channel){
            offsets[channel]=applied.parameters().stored_offset(channel);
            if(offsets[channel]!=0.0)mask|=ah_insight::Id{1}<<channel;
            if(applied.changed_samples()[channel]>0)changed|=ah_insight::Id{1}<<channel;
        }
        if(!mask||mask!=changed)return {};
        // The reconciled Product epoch is monotonic even if a repair
        // coordinator is recreated and its request revision restarts.
        const ah_insight::RunKey run{applied.source_generation(),receipt.committed_epoch()};
        const auto instance=applied.revision();
        const ah_insight::Region region{static_cast<ah_insight::Id>(range.begin().value()),
            static_cast<ah_insight::Id>(range.end().value()),mask};
        // These two stages are authenticated by the completed native
        // materialization and physical commit receipt, not by a UI scan.
        ah_insight::Projection projection;
        if(!projection.begin(run,{admitted})||
           !projection.ingest({run,1,instance,admitted,ah_insight::Stage::candidate_started,region})||
           !projection.ingest({run,2,instance,admitted,ah_insight::Stage::intervention_applied,region}))return {};
        return RpDcAppliedReviewProjection{run,instance,
            range==extent?ah_insight::AuditionScope::whole_source:ah_insight::AuditionScope::local,
            static_cast<ah_insight::Id>(extent.end().value()),std::move(projection),
            offsets,channels,region.first,region.end,region.channel_mask};
    }
    [[nodiscard]] QString owner_key()const {
        return QString::number(static_cast<qulonglong>(run.generation))+QStringLiteral(":")+
            QString::number(static_cast<qulonglong>(run.run));
    }
    [[nodiscard]] QString instance_key()const{return QString::number(static_cast<qulonglong>(instance));}
    [[nodiscard]] QString revision_key()const{
        const auto revision=projection.revision(run);
        return revision?QString::number(static_cast<qulonglong>(*revision)):QString{};
    }
    [[nodiscard]] bool matches(const QString& owner,const QString& revision,const QString& selected)const{
        return !revision_key().isEmpty()&&owner==owner_key()&&revision==revision_key()&&selected==instance_key();
    }
    [[nodiscard]] std::optional<ah_insight::AuditionPlan> plan(ah_insight::Id before,ah_insight::Id after)const{
        return ah_insight::plan_audition(projection,run,instance,scope,sourceFrames,before,after);
    }
    // Structured read-only DC-02 snapshot from the already authenticated
    // committed receipt values. It is never derived from an O1 observation.
    [[nodiscard]] std::optional<ah_insight::InsightSnapshot> insight_snapshot()const{
        const auto entry=projection.review_entry(run,instance);
        if(!entry||entry->event.stage!=ah_insight::Stage::intervention_applied||
           entry->event.mapping!=stored_dc_mapping()||
           (entry->event.region&&
               (entry->event.region->first!=sourceFirst||
                entry->event.region->end!=sourceEnd||
                entry->event.region->channel_mask!=channelMask)))return {};
        ah_insight::DcAppliedInput input;
        input.owner=run;
        input.instance=instance;
        const auto revision=projection.revision(run);
        if(!revision)return {};
        input.revision=*revision;
        input.channel_count=channelCount;
        for(std::size_t channel=0;channel<channelCount&&channel<storedOffsetFs.size();++channel){
            input.stored_offset_fs[channel]=storedOffsetFs[channel];
            input.changed_samples[channel]=storedOffsetFs[channel]!=0.0;
        }
        input.first=sourceFirst;
        input.end=sourceEnd;
        input.actual_committed_receipt=true;
        return ah_insight::make_dc_applied(input);
    }
    [[nodiscard]] QVariantMap snapshot(bool allowAudition)const{
        const auto entry=projection.review_entry(run,instance);
        if(!entry||entry->event.stage!=ah_insight::Stage::intervention_applied||
           entry->event.mapping!=stored_dc_mapping())return {};
        const auto insight=insight_snapshot();
        if(!insight)return {};
        const auto highlight=ah_insight::overview_highlight(projection,run,instance,scope,sourceFrames);
        if(!highlight)return {};
        auto result=ah_insight::insight_snapshot_to_qml(*insight);
        // Preserve every existing presentation key while keeping DC-02
        // schema/asset identity (never substituting DC-01) and actual
        // committed stored offsets only.
        result.insert(QStringLiteral("ownerKey"),owner_key());
        result.insert(QStringLiteral("owner"),owner_key());
        result.insert(QStringLiteral("revisionKey"),revision_key());
        result.insert(QStringLiteral("instanceKey"),instance_key());
        result.insert(QStringLiteral("instanceId"),instance_key());
        result.insert(QStringLiteral("diagramId"),QString::fromStdString(entry->event.mapping.diagram));
        result.insert(QStringLiteral("interventionCode"),QString::fromStdString(entry->event.mapping.intervention));
        result.insert(QStringLiteral("visualKey"),visual_key());
        result.insert(QStringLiteral("displayCode"),display_code());
        result.insert(QStringLiteral("title"),QStringLiteral("Constant subtraction"));
        result.insert(QStringLiteral("stage"),QStringLiteral("applied"));
        result.insert(QStringLiteral("state"),QStringLiteral("applied"));
        result.insert(QStringLiteral("repairApplied"),true);
        result.insert(QStringLiteral("committedRepair"),true);
        result.insert(QStringLiteral("observationOnly"),false);
        result.insert(QStringLiteral("sourceSymbol"),
            QStringLiteral("RpDcAppliedReviewProjection / AppliedDcReceipt"));
        result.insert(QStringLiteral("first"),highlight->first);
        result.insert(QStringLiteral("end"),highlight->end);
        result.insert(QStringLiteral("sourceFirst"),static_cast<qulonglong>(sourceFirst));
        result.insert(QStringLiteral("sourceEnd"),static_cast<qulonglong>(sourceEnd));
        result.insert(QStringLiteral("channelMask"),static_cast<qulonglong>(channelMask));
        result.insert(QStringLiteral("scope"),scope==ah_insight::AuditionScope::local?
            QStringLiteral("local"):QStringLiteral("whole"));
        result.insert(QStringLiteral("canAudition"),
            allowAudition&&scope==ah_insight::AuditionScope::local);
        return result;
    }
};

} // namespace rgsml::app::internal
