#pragma once
#include "l3_canonical_delta_permissions.hpp"
#include "l3_canonical_seed_screen_reduce.hpp"
#include <algorithm>
#include <cmath>

namespace rgsml::app::l3_automatch::canonical {
// A rejected render is not an admissible candidate. Its independently
// measured peak may only propose a new ordinary Input Gain hypothesis.
// No extrapolation of a nonlinear chain's new peak, loss or safety.
struct PeakRepairProposal final {
    std::size_t parent_index{};
    double measured_peak{}, attenuation_db{};
    CandidateDraft draft;
    double prior_gain_db{},parent_gain_db{},repaired_gain_db{};
};
[[nodiscard]] inline std::optional<PeakRepairProposal> propose_peak_repair(
    const Baseline& baseline,const CandidateDraft& parent,const SeedScreenEntry& trial,
    const SeedPermissions& permissions,double ceiling_db_tp,bool loudness_corrective) {
    if(!loudness_corrective||baseline.inventory.has_p2()||!trial.measured||trial.admissible||
       !trial.observation||!std::isfinite(ceiling_db_tp)||ceiling_db_tp>0.0||
       !delta_permitted(baseline,parent,permissions))return {};
    const auto& obs=*trial.observation;
    if(obs.peak_pass||obs.peak_reason!=m10_frozen::P2ActualM16SafetyReason::exceeded||
       !obs.independent_ceiling||*obs.independent_ceiling!=ceiling_db_tp||
       !obs.protected_pass||!obs.stereo_pass||
       !obs.raw_target||!std::isfinite(*obs.raw_target)||*obs.raw_target<0.0||
       !obs.full_m16_peak||!std::isfinite(*obs.full_m16_peak)||*obs.full_m16_peak<=0.0)return {};
    if(m10_frozen::check_actual_p2_m16_linear_peak(*obs.full_m16_peak,ceiling_db_tp).reason!=
        m10_frozen::P2ActualM16SafetyReason::exceeded)return {};
    const double excess=20.0*std::log10(*obs.full_m16_peak)-ceiling_db_tp;
    if(!std::isfinite(excess)||excess<=0.0)return {};
    constexpr double reserve_db=0.1;
    const double attenuation=excess+reserve_db;
    if(attenuation>6.0||!parent.chain.instances()[0].active()||
       !permissions.allow_payload_change[0])return {};
    const auto* previous=std::get_if<dsp::GainParameters>(&baseline.bindings[0].parameters);
    const auto* gain=std::get_if<dsp::GainParameters>(&parent.bindings[0].parameters);
    if(!previous||!gain)return {};
    const double prior_db=baseline.chain.instances()[0].active()?previous->gain_db():0.0;
    const double repaired=gain->gain_db()-attenuation;
    // Only trim a positive proposed correction, never invert the
    // requested loudness direction or silently attenuate the user's gain.
    if(!std::isfinite(repaired)||repaired<=prior_db||repaired>=gain->gain_db())return {};
    const auto payload=dsp::GainParameters::create(repaired);
    if(!payload)return {};
    auto changes=draft_delta(baseline,parent);
    if(!changes)return {};
    const auto edited=std::find_if(changes->begin(),changes->end(),
        [](const auto& change){return change.slot==Slot::input_gain;});
    if(edited==changes->end())return {};
    edited->after=*payload.value();
    auto result=reconstruct_delta(baseline,*changes);
    if(!result||!delta_permitted(baseline,*result,permissions)||
       result->candidate_identity==parent.candidate_identity)return {};
    if(result->bindings.size()!=parent.bindings.size()||
       result->chain.instances().size()!=parent.chain.instances().size())return {};
    for(std::size_t i=0;i<parent.bindings.size();++i){
        const auto& before=parent.chain.instances()[i];
        const auto& after=result->chain.instances()[i];
        if(before.instance_id()!=after.instance_id()||before.user_bypass()!=after.user_bypass()||
           (i!=0U&&parent.bindings[i]!=result->bindings[i]))return {};
    }
    return PeakRepairProposal{trial.stream_index,*obs.full_m16_peak,attenuation,std::move(*result),
        prior_db,gain->gain_db(),repaired};
}
// At most two new graphs from actually attempted, exclusively peak-
// rejected seeds. Rank by measured raw loss only as a proposal priority;
// do not admit or score the rejected parent. Deduplicate all exact graphs.
[[nodiscard]] inline std::optional<std::vector<PeakRepairProposal>> plan_peak_repairs(
    const Baseline& baseline,const std::vector<SeedStreamEntry>& stream,
    const SeedScreenResult& screen,const SeedPermissions& permissions,
    double ceiling_db_tp,bool loudness_corrective,std::size_t limit) {
    if(screen.cancelled||limit==0U||limit>2U||
       !std::isfinite(ceiling_db_tp)||ceiling_db_tp>0.0)return {};
    std::vector<m10_frozen::ExactCacheBytes> seen;
    std::vector<std::size_t> attempted;
    for(const auto& item:stream)if(item.candidate)seen.push_back(item.candidate->candidate_identity);
    std::vector<const SeedScreenEntry*> ranked;
    for(const auto& trial:screen.trials){
        if(trial.stream_index>=stream.size()||!stream[trial.stream_index].candidate||
           std::find(attempted.begin(),attempted.end(),trial.stream_index)!=attempted.end())return {};
        attempted.push_back(trial.stream_index);
        if(trial.measured&&!trial.admissible&&trial.observation&&trial.observation->raw_target&&
           std::isfinite(*trial.observation->raw_target)&&*trial.observation->raw_target>=0.0)
            ranked.push_back(&trial);
    }
    std::stable_sort(ranked.begin(),ranked.end(),[](const auto* a,const auto* b){
        if(*a->observation->raw_target!=*b->observation->raw_target)
            return *a->observation->raw_target<*b->observation->raw_target;
        return a->stream_index<b->stream_index;
    });
    std::vector<PeakRepairProposal> result;
    for(const auto* trial:ranked) {
        auto proposal=propose_peak_repair(baseline,*stream[trial->stream_index].candidate,
            *trial,permissions,ceiling_db_tp,loudness_corrective);
        if(!proposal||std::find(seen.begin(),seen.end(),proposal->draft.candidate_identity)!=seen.end())continue;
        seen.push_back(proposal->draft.candidate_identity);
        result.push_back(std::move(*proposal));
        if(result.size()==limit)break;
    }
    return result;
}
} // namespace rgsml::app::l3_automatch::canonical
