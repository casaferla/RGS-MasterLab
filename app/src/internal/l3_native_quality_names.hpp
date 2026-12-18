#pragma once
#include "l3_native_seed_quality_audit.hpp"
#include <string_view>
namespace rgsml::app::l3_automatch {
inline constexpr std::array<std::string_view,8> native_quality_roles{
    "tonal-peq","dynamic-eq","compressor","transient","side-peq","stereo-ms","gain","streaming-tp"};
[[nodiscard]] constexpr std::string_view native_micro_stage_name(m09_frozen::NativeMicroStage s) noexcept {
    using S=m09_frozen::NativeMicroStage;
    switch(s){
    case S::not_observed:return "not-observed";
    case S::invalid_targets:return "invalid-targets";
    case S::not_corrective:return "not-corrective";
    case S::event_context_unavailable:return "event-context-unavailable";
    case S::missing_protection:return "missing-protection";
    case S::invalid_population:return "invalid-population";
    case S::target_or_current_unavailable:return "target-or-current-unavailable";
    case S::reduced:return "reduced";
    }
    return "unknown";
}
[[nodiscard]] constexpr std::string_view native_macro_stage_name(m09_frozen::NativeMacroStage s) noexcept {
    using S=m09_frozen::NativeMacroStage;
    switch(s){
    case S::not_observed:return "not-observed";
    case S::invalid_mode:return "invalid-mode";
    case S::not_corrective:return "invalid-targets-or-not-corrective";
    case S::missing_protection:return "missing-protection";
    case S::invalid_population:return "invalid-population";
    case S::missing_target:return "missing-target";
    case S::reduction_refused:return "reduction-refused";
    case S::missing_rms:return "missing-rms";
    case S::threshold_refused:return "threshold-refused";
    case S::payload_refused:return "payload-refused";
    case S::ready:return "ready";
    }
    return "unknown";
}
[[nodiscard]] constexpr bool native_macro_reduction_observed(m09_frozen::NativeMacroStage s) noexcept {
    using S=m09_frozen::NativeMacroStage;
    return s==S::reduction_refused||s==S::missing_rms||s==S::threshold_refused||
        s==S::payload_refused||s==S::ready;
}
[[nodiscard]] constexpr std::string_view native_micro_reason_name(m09_frozen::MicroReason r) noexcept {
    using R=m09_frozen::MicroReason;
    switch(r){
    case R::ready:return "ready";
    case R::limited_to_seed_range:return "limited-seed-range";
    case R::missing_exact_fixed_or_event_evidence:return "missing-fixed-or-event-evidence";
    case R::invalid_component:return "invalid-component";
    case R::missing_non_deadband_movement:return "missing-non-deadband-movement";
    case R::incoherent_vector_direction:return "incoherent-vector-direction";
    case R::conflicting_d09_rise_direction:return "conflicting-d09-rise-direction";
    }
    return "unknown";
}
[[nodiscard]] constexpr std::string_view native_macro_reduction_name(m09_frozen::MacroSeedReason r) noexcept {
    using R=m09_frozen::MacroSeedReason;
    switch(r){
    case R::ready:return "ready";
    case R::missing_exact_evidence:return "missing-exact-evidence";
    case R::invalid_frozen_component:return "invalid-frozen-component";
    case R::contradictory_expansion:return "contradictory-expansion";
    case R::insufficient_coherent_distinct_groups:return "insufficient-coherent-groups";
    }
    return "unknown";
}
} // namespace rgsml::app::l3_automatch
