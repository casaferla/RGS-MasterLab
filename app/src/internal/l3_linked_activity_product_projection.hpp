#pragma once
// Qt owner-thread boundary: accepted Product and audible transport must agree.
#include "l3_linked_editor_snapshot.hpp"
#include "audition_source_selector.hpp"
#include "playback_transport_view_model.hpp"
#include <rgsml/render/linked_activity_playback_projection.hpp>
#include <QVariantMap>
#include <QVariantList>
#include <cmath>
#include <new>

namespace rgsml::app::l3_automatch {
[[nodiscard]] inline render::linked_activity::LinkedActivityWindow resolve_linked_activity(
    const LinkedEditorSnapshot& snapshot,const MasteringPreviewController& preview,
    const AuditionSourceSelector& selector,const PlaybackTransportViewModel& transport)
{
    if(QThread::currentThread()!=preview.thread()||
       QThread::currentThread()!=selector.thread()||
       QThread::currentThread()!=transport.thread()||
       !preview.published_preview_matches_current_bindings()||
       selector.active_target()!=AuditionTarget::PROCESSED||
       selector.prepared_realization_snapshot()!=snapshot.prepared_owner())
        return {};
    const auto pcm=selector.processed_realization_snapshot();
    const auto id=selector.processed_realization_id();
    const auto rate=transport.linked_activity_source_rate();
    const auto audible=transport.playback_snapshot();
    if(!pcm||!id||!rate||!audible||!preview.published_preview_is_exact_owner(pcm))return {};
    std::string_view identity;
    std::uint64_t revision{};
    if(snapshot.provisional_owner) {
        if(snapshot.exact_owner||preview.private_m12_product_preview_ticket()||
           preview.private_manual_transfer_preview_ticket()!=snapshot.provisional_owner)return {};
        identity=render::linked_activity::kTransferPreviewActivityIdentity;
        revision=snapshot.provisional_owner->capture().native.linked_after.revision();
    } else {
        if(!snapshot.exact_owner||!snapshot.exact_owner->replay||
           preview.private_m12_product_preview_ticket()!=snapshot.exact_owner)return {};
        const auto& replay=*snapshot.exact_owner->replay;
        identity=replay.exact_plan_checksum;
        revision=replay.reference_linked.revision();
    }
    return render::linked_activity::project_linked_activity(*pcm,
        {*id,identity,revision,
         audio::FrameDomainId::SOURCE_PROCESSING_RATE,*rate,true,snapshot.instance.active()},
        *audible.value(),snapshot.instance.instance_id());
}

// MANUAL preview has no M12 ticket. Its authority is the current exact
// published Preview owner, chain revision, node identity and audible NEW PCM.
[[nodiscard]] inline render::linked_activity::LinkedActivityWindow resolve_manual_activity(
    const MasteringChainState& state,const dsp::ModuleInstance& node,
    const MasteringPreviewController& preview,const AuditionSourceSelector& selector,
    const PlaybackTransportViewModel& transport)
{
    if(QThread::currentThread()!=preview.thread()||
       QThread::currentThread()!=selector.thread()||
       QThread::currentThread()!=transport.thread()||
       !node.active()||selector.active_target()!=AuditionTarget::PROCESSED)
        return {};
    const auto pcm=selector.processed_realization_snapshot();
    const auto id=selector.processed_realization_id();
    const auto rate=transport.linked_activity_source_rate();
    const auto audible=transport.playback_snapshot();
    if(!pcm||!id||!rate||!audible||!preview.published_preview_is_exact_owner(pcm))return {};
    std::string_view identity=render::linked_activity::kManualPreviewActivityIdentity;
    auto revision=state.chain().revision();
    if(const auto transfer=preview.private_manual_transfer_preview_ticket()) {
        if(!preview.private_manual_transfer_owner_matches(state)||
           !transfer->matches_prepared(selector.prepared_realization_snapshot()))return {};
        identity=render::linked_activity::kTransferPreviewActivityIdentity;
        revision=transfer->capture().native.linked_after.revision();
    } else if(const auto ticket=preview.private_m12_product_preview_ticket()) {
        if(!ticket->replay||!preview.private_m12_linked_editor_owner_matches(state)||
           ticket->exact_prepared_owner!=selector.prepared_realization_snapshot())return {};
        identity=ticket->replay->exact_plan_checksum;
        revision=ticket->replay->reference_linked.revision();
    }
    return render::linked_activity::project_linked_activity(*pcm,
        {*id,identity,revision,
         audio::FrameDomainId::SOURCE_PROCESSING_RATE,*rate,true,node.active()},
        *audible.value(),node.instance_id());
}

[[nodiscard]] inline QVariantMap project_linked_activity_qt(
    const render::linked_activity::LinkedActivityWindow& window)
try {
    constexpr std::uint64_t safe=9007199254740991ULL;
    const auto fs=window.sample_rate_hz;
    const bool nativeRate=fs==44100U||fs==48000U||fs==88200U||fs==96000U||fs==176400U||fs==192000U;
    if(!window.available()||window.realization_id.value==0||
       window.audible_frame>safe||!nativeRate||
       window.dynamic.size()+window.transient.size()>4096U||
       (!window.dynamic.empty()&&!window.transient.empty()))return {};
    QVariantList buckets;
    std::optional<std::uint64_t> previous_end;
    const auto valid_range=[&](std::uint64_t begin,std::uint64_t end){
        if(begin>=end||end>window.audible_frame||(previous_end&&*previous_end!=begin))
            return false;
        previous_end=end;
        return true;
    };
    const auto valid_gain=[](double low,double last,double high,double limit){
        return std::isfinite(low)&&std::isfinite(last)&&std::isfinite(high)&&
            low>=-limit&&high<=limit&&low<=last&&last<=high;
    };
    for(const auto& b:window.transient) {
        if(!valid_range(b.frame_begin,b.frame_end_exclusive)||
           !valid_gain(b.attack_min_db,b.attack_last_db,b.attack_max_db,12.000001)||
           !valid_gain(b.sustain_min_db,b.sustain_last_db,b.sustain_max_db,12.000001))return {};
        buckets.append(QVariantMap{
            {"frameBegin",double(b.frame_begin)},{"frameEndExclusive",double(b.frame_end_exclusive)},
            {"attackMinDb",b.attack_min_db},{"attackMaxDb",b.attack_max_db},{"attackLastDb",b.attack_last_db},
            {"sustainMinDb",b.sustain_min_db},{"sustainMaxDb",b.sustain_max_db},{"sustainLastDb",b.sustain_last_db}});
    }
    int band_count=0;
    for(const auto& b:window.dynamic) {
        if(!valid_range(b.frame_begin,b.frame_end_exclusive)||b.band_count==0||b.band_count>6)return {};
        if(band_count!=0&&band_count!=static_cast<int>(b.band_count))return {};
        band_count=static_cast<int>(b.band_count);
        QVariantList bands;
        for(std::size_t i=0;i<b.band_count;++i) {
            const auto& v=b.bands[i];
            const auto& first=window.dynamic.front().bands[i];
            const auto route=v.routing;
            if(route!=dsp::EqRouting::STEREO&&route!=dsp::EqRouting::MID&&
               route!=dsp::EqRouting::SIDE&&route!=dsp::EqRouting::LEFT&&
               route!=dsp::EqRouting::RIGHT)return {};
            for(std::size_t j=0;j<i;++j)
                if(b.bands[j].band_id==v.band_id)return {};
            if(v.band_id.is_nil()||v.band_id!=first.band_id||v.routing!=first.routing||
               !valid_gain(v.gain_min_db,v.gain_last_db,v.gain_max_db,18.000001)||
               !std::isfinite(v.effective_gain_last_db)||!std::isfinite(v.signed_target_last_db)||
               std::abs(v.effective_gain_last_db)>18.000001||std::abs(v.signed_target_last_db)>18.000001)return {};
            bands.append(QVariantMap{{"bandId",QString::fromStdString(v.band_id.to_string())},
                {"gainMinDb",v.gain_min_db},{"gainMaxDb",v.gain_max_db},{"gainLastDb",v.gain_last_db},
                {"effectiveGainLastDb",v.effective_gain_last_db},{"signedTargetLastDb",v.signed_target_last_db}});
        }
        buckets.append(QVariantMap{{"frameBegin",double(b.frame_begin)},
            {"frameEndExclusive",double(b.frame_end_exclusive)},{"bands",bands}});
    }
    return {{"available",true},{"buckets",buckets},{"bandCount",band_count},
        {"audibleFrame",double(window.audible_frame)},{"sampleRateHz",int(window.sample_rate_hz)},
        {"realizationId",QString::number(window.realization_id.value)},
        {"stateText",window.paused?QStringLiteral("PAUSED"):QStringLiteral("PLAYBACK SYNCED")}};
} catch(const std::bad_alloc&) {
    // A display-only Activity allocation failure must not disturb Product PCM.
    return {};
}
} // namespace rgsml::app::l3_automatch
