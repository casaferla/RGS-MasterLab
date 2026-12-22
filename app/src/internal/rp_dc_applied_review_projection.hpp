#pragma once
#include "rp_ordinary_project_commit.hpp"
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
            offsets,channels};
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
    [[nodiscard]] QVariantMap snapshot(bool allowAudition)const{
        const auto entry=projection.review_entry(run,instance);
        if(!entry||entry->event.stage!=ah_insight::Stage::intervention_applied||
           entry->event.mapping!=stored_dc_mapping())return {};
        const auto highlight=ah_insight::overview_highlight(projection,run,instance,scope,sourceFrames);
        if(!highlight)return {};
        QVariantList parameters;
        for(std::size_t channel=0;channel<channelCount&&channel<storedOffsetFs.size();++channel){
            if(storedOffsetFs[channel]==0.0||!std::isfinite(storedOffsetFs[channel]))continue;
            QVariantMap row;
            row.insert(QStringLiteral("name"),QStringLiteral("stored_offset"));
            row.insert(QStringLiteral("channel"),channelCount==1?QStringLiteral("C"):
                channel==0?QStringLiteral("L"):QStringLiteral("R"));
            row.insert(QStringLiteral("value"),storedOffsetFs[channel]);
            row.insert(QStringLiteral("unit"),QStringLiteral("FS"));
            row.insert(QStringLiteral("finite"),true);
            parameters.push_back(row);
        }
        return {
            {QStringLiteral("ownerKey"),owner_key()},
            {QStringLiteral("revisionKey"),revision_key()},
            {QStringLiteral("instanceKey"),instance_key()},
            {QStringLiteral("diagramId"),QString::fromStdString(entry->event.mapping.diagram)},
            {QStringLiteral("interventionCode"),QString::fromStdString(entry->event.mapping.intervention)},
            {QStringLiteral("visualKey"),visual_key()},
            {QStringLiteral("displayCode"),display_code()},
            {QStringLiteral("title"),QStringLiteral("Constant subtraction")},
            {QStringLiteral("stage"),QStringLiteral("applied")},
            {QStringLiteral("state"),QStringLiteral("applied")},
            {QStringLiteral("repairApplied"),true},
            {QStringLiteral("sourceSymbol"),
                QStringLiteral("RpDcAppliedReviewProjection / AppliedDcReceipt")},
            {QStringLiteral("parameters"),parameters},
            {QStringLiteral("first"),highlight->first},{QStringLiteral("end"),highlight->end},
            {QStringLiteral("sourceFirst"),
                static_cast<qulonglong>(entry->event.region?entry->event.region->first:0)},
            {QStringLiteral("sourceEnd"),
                static_cast<qulonglong>(entry->event.region?entry->event.region->end:0)},
            {QStringLiteral("channelMask"),
                static_cast<qulonglong>(entry->event.region?entry->event.region->channel_mask:0)},
            {QStringLiteral("owner"),owner_key()},{QStringLiteral("instanceId"),instance_key()},
            {QStringLiteral("scope"),scope==ah_insight::AuditionScope::local?QStringLiteral("local"):QStringLiteral("whole")},
            {QStringLiteral("canAudition"),allowAudition&&scope==ah_insight::AuditionScope::local}
        };
    }
};

} // namespace rgsml::app::internal
