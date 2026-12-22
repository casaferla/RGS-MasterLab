#pragma once
#include "l3_m06_real_windowed_rms_crest.hpp"
#include "l3_m09_p02_macro_reduction.hpp"
#include "l3_m09_abstract_family_enumeration.hpp"
#include "l3_m11_native_fixed_assessment.hpp"
#include <rgsml/dsp/compressor_parameters.hpp>
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace rgsml::app::l3_automatch::m09_frozen {
enum class NativeMacroStage : std::uint8_t {
    not_observed,invalid_mode,not_corrective,missing_protection,
    invalid_population,missing_target,reduction_refused,missing_rms,
    threshold_refused,payload_refused,ready
};
struct NativeMacroAudit final {
    NativeMacroStage stage{NativeMacroStage::not_observed};
    MacroSeedReason reduction_reason{MacroSeedReason::missing_exact_evidence};
    ThresholdSeedReason threshold_reason{ThresholdSeedReason::missing_exact_native_rms};
    std::uint32_t coherent_groups{};
    bool mixed_direction_proposal{};
};
struct NativeCompressorSeed final {
    dsp::CompressorParameters payload;
    double required_movement{};
    double raw_threshold_dbfs{};
    bool threshold_limited{};
    bool mixed_direction_proposal{};
};
[[nodiscard]] inline std::optional<std::vector<double>>
fixed_native_rms_for_macro(const m11_frozen::NativeFixedPopulation& fixed,
                           const m08_frozen::AuthenticatedPairSlot& d03)
{
    if(!fixed.measured_fixed_native_windows||d03.configured.size()!=1U)return {};
    const auto& series=*fixed.measured_fixed_native_windows;
    const auto& native=d03.configured.front().candidate_native;
    if(series.problem!=m05m06_real::NativeWindowProblem::none||
       native.selector!="P95-P10"||
       native.valid_count!=std::optional<std::uint64_t>{series.valid_rms_windows}||
       native.configured_count!=std::optional<std::uint64_t>{series.complete_native_windows.size()})
        return {};
    m05m06_real::NativeMembershipIdentity membership{"D03-RMS-grid400-hop100/1"};
    std::vector<double> rms;
    rms.reserve(series.complete_native_windows.size());
    for(const auto& window:series.complete_native_windows) {
        if(window.absolute_start_frame<0)return {};
        membership.append(static_cast<std::uint64_t>(window.absolute_start_frame));
        membership.append(window.rms_dbfs.has_value()?1U:0U);
        if(window.rms_dbfs) {
            if(!std::isfinite(*window.rms_dbfs))return {};
            rms.push_back(*window.rms_dbfs);
        }
    }
    if(rms.empty()||rms.size()!=series.valid_rms_windows||
       membership.finish()!=native.population_identity)return {};
    const auto selectors=m05m06_real::extract_d03_d04_type7(series);
    if(!selectors.d03_type7_rms_p95_minus_p10_db||
       selectors.d03_type7_rms_p95_minus_p10_db!=d03.configured.front().current_candidate_z)
        return {};
    return rms;
}
[[nodiscard]] inline std::optional<NativeCompressorSeed>
derive_native_macro_seed(
    const m11_frozen::NativeFixedPopulation& fixed,
    const m08_frozen::AmountConfig& amount,const std::array<bool,4>& requested,
    MacroMode mode,bool stereo_input,NativeMacroAudit* audit=nullptr,
    bool allow_mixed_direction_proposal=false)
{
    const auto stage=[&](NativeMacroStage value){if(audit)audit->stage=value;};
    if(audit)*audit={};
    stage(NativeMacroStage::invalid_mode);
    if(mode==MacroMode::none||(!stereo_input&&mode==MacroMode::stereo_mean)||
       (mode!=MacroMode::linked_max&&mode!=MacroMode::stereo_mean))return {};
    constexpr auto domain=static_cast<std::size_t>(m07_frozen::Domain::dynamics);
    const auto targets=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    stage(NativeMacroStage::not_corrective);
    if(!targets.valid_current||!targets.corrective[domain])return {};
    const auto protection=m11_frozen::bind_native_fixed_to_candidate(fixed,fixed.measured_fixed,amount);
    stage(NativeMacroStage::missing_protection);
    if(!protection)return {};
    stage(NativeMacroStage::invalid_population);
    constexpr std::array<std::string_view,6> ids{
        "rgsml.reference-match.binding.dynamics.d01","rgsml.reference-match.binding.dynamics.d02",
        "rgsml.reference-match.binding.dynamics.d03","rgsml.reference-match.binding.dynamics.d04",
        "rgsml.reference-match.binding.dynamics.d05","rgsml.reference-match.binding.dynamics.d06"};
    std::array<MacroGroup,6> groups{};
    const m08_frozen::AuthenticatedPairSlot* d03=nullptr;
    std::size_t offset=0;
    for(std::size_t i=0;i<fixed.measured_fixed.size();++i) {
        const auto& slot=fixed.measured_fixed[i];
        const auto& binding=m07_frozen::kBindings[i];
        const auto found=std::find(ids.begin(),ids.end(),slot.binding_id);
        if(found!=ids.end()) {
            const auto group=static_cast<std::size_t>(found-ids.begin());
            const auto n=slot.configured.size();
            if(n==0U||offset+n>protection->size()||!groups[group].components.empty())return {};
            if(group==2U)d03=&slot;
            const double mass=static_cast<double>(binding.domain_mass.numerator)/
                static_cast<double>(binding.domain_mass.denominator)/static_cast<double>(n);
            for(std::size_t j=0;j<n;++j) {
                const auto& part=slot.configured[j];
                const auto& guard=(*protection)[offset+j];
                MacroComponent out{};
                out.requested=guard.required_in_frozen_k;
                out.protected_from_action=guard.protected_by_m11_mask;
                if(out.requested&&!out.protected_from_action) {
                    const auto desired=m08_frozen::desired_for_component(amount,domain,part.prepared,part.reference);
                    if(!desired.value||!part.current_candidate_z){stage(NativeMacroStage::missing_target);return {};}
                    out.exact_current=guard.exact_current;
                    out.z_fixed=*part.current_candidate_z;
                    out.z_optimization=desired.value->constraint_adjusted_z.value_or(desired.value->desired_z);
                    out.comparison_scale=binding.scale;
                    out.frozen_deadband=binding.deadband;
                    out.configured_mass=mass;
                    out.paired_support=part.paired_native_support;
                }
                groups[group].components.push_back(out);
            }
        }
        offset+=slot.configured.size();
    }
    const auto reduction=reduce_macro_p02(groups,true);
    if(audit){audit->reduction_reason=reduction.reason;audit->coherent_groups=reduction.coherent_distinct_groups;}
    stage(NativeMacroStage::reduction_refused);
    // Keep the frozen analytic refusal intact. A separately enabled
    // measured-search proposal is allowed only with two distinct coherent
    // reduction groups. Contradictions remain in the full native objective.
    const bool mixed=allow_mixed_direction_proposal&&
        reduction.reason==MacroSeedReason::contradictory_expansion&&
        reduction.coherent_distinct_groups>=2U;
    if((!reduction.required_movement&&!mixed)||!d03)return {};
    stage(NativeMacroStage::missing_rms);
    const auto rms=fixed_native_rms_for_macro(fixed,*d03);
    if(!rms)return {};
    constexpr double knee=6.0;
    const auto threshold=compressor_threshold_type7_p75(*rms,knee,true);
    if(audit)audit->threshold_reason=threshold.reason;
    stage(NativeMacroStage::threshold_refused);
    if(!threshold.threshold_dbfs)return {};
    // 1/3 is a conservative proposal anchor, not an inferred target movement.
    const double movement=mixed?1.0/3.0:*reduction.required_movement;
    const double ratio=movement<=1.0/3.0?1.25:movement<=2.0/3.0?1.5:2.0;
    const double bounded=std::clamp(*threshold.threshold_dbfs,-120.0,0.0);
    auto payload=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
        mode==MacroMode::linked_max?dsp::CompressorChannelLink::LINKED_MAX:
        dsp::CompressorChannelLink::LINKED_MEAN,bounded,ratio,knee,30.0,200.0,50.0,5.0,100.0,0.0);
    stage(NativeMacroStage::payload_refused);
    if(!payload)return {};
    stage(NativeMacroStage::ready);
    if(audit)audit->mixed_direction_proposal=mixed;
    return NativeCompressorSeed{*payload.value(),movement,*threshold.threshold_dbfs,
                                bounded!=*threshold.threshold_dbfs,mixed};
}
} // namespace rgsml::app::l3_automatch::m09_frozen
