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
};
[[nodiscard]] inline std::optional<PeakRepairProposal> propose_peak_repair(
    const Baseline& baseline,const CandidateDraft& parent,const SeedScreenEntry& trial,
    const SeedPermissions& permissions,double ceiling_db_tp,bool loudness_corrective) {
    if(!loudness_corrective||baseline.inventory.has_p2()||!trial.measured||trial.admissible||
       !trial.observation||!std::isfinite(ceiling_db_tp)||ceiling_db_tp>0.0||
       !delta_permitted(baseline,parent,permissions))return {};
    const auto& obs=*trial.observation;
    if(obs.peak_pass||!obs.protected_pass||!obs.stereo_pass||
       !obs.raw_target||!std::isfinite(*obs.raw_target)||*obs.raw_target<0.0||
       !obs.full_m16_peak||!std::isfinite(*obs.full_m16_peak)||*obs.full_m16_peak<=0.0)return {};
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
    return PeakRepairProposal{trial.stream_index,*obs.full_m16_peak,attenuation,std::move(*result)};
}
} // namespace rgsml::app::l3_automatch::canonical
