#pragma once
#include "l3_native_component_priority.hpp"
#include "l3_m10_original_definition_authority.hpp"

namespace rgsml::app::l3_automatch {
struct NativeResidualFrequency final {double low_hz{},center_hz{},high_hz{};};
[[nodiscard]] inline std::optional<NativeResidualFrequency> residual_frequency(
    const m05m06_real::T01ConfiguredBand& band) noexcept {
    if(!std::isfinite(band.low_hz)||!std::isfinite(band.center_hz)||!std::isfinite(band.high_hz)||
       band.low_hz<=0.0||band.center_hz<=band.low_hz||band.high_hz<=band.center_hz)return {};
    return NativeResidualFrequency{band.low_hz,band.center_hz,band.high_hz};
}
[[nodiscard]] inline std::optional<NativeResidualFrequency> residual_frequency(
    const m05m06_real::NativeFrameBand& band) noexcept {
    // The D10-D12 reducer is on the exact native 1/12-octave grid.
    const double center=1000.0*std::exp2(static_cast<double>(band.exact_canonical_index)/12.0);
    return residual_frequency(m05m06_real::T01ConfiguredBand{
        band.exact_canonical_index,band.low_hz,center,band.high_hz});
}
// Diagnostic geometry only; never generates a frequency coordinate or
// accepts a guessed band center. Coarse T01 fallback remains unlocated.
[[nodiscard]] inline std::optional<NativeResidualFrequency> locate_native_residual_frequency(
    const m11_frozen::NativeFixedPopulation& fixed,const NativeComponentPriority& cell) {
    if(!fixed.exact_independent_fixed_and_endpoint_safety_attested||
       cell.binding_index>=fixed.measured_fixed.size()||cell.binding_index>=m07_frozen::kBindings.size())return {};
    const auto& slot=fixed.measured_fixed[cell.binding_index];
    const auto& binding=m07_frozen::kBindings[cell.binding_index];
    if(slot.binding_id!=binding.binding_id||!slot.feature_authority_attested||
       slot.exact_feature_dependency.empty()||cell.component_index>=slot.configured.size()||
       cell.selector.empty()||slot.configured[cell.component_index].candidate_native.selector!=cell.selector)return {};
    if(cell.binding_index==0U) {
        if(slot.source_feature_id!=binding.source_feature_id||!fixed.original_definition_authority||
           fixed.exact_definition_authority_content.empty())return {};
        const auto& grid=fixed.original_definition_authority->t01.authoritative_primary_grid;
        if(grid.size()!=slot.configured.size()||
           cell.selector!=std::to_string(grid[cell.component_index].canonical_index))return {};
        return residual_frequency(grid[cell.component_index]);
    }
    if(cell.binding_index>=15U&&cell.binding_index<=17U) {
        if(!fixed.measured_fixed_spectral_energy||slot.source_feature_id!=binding.source_feature_id)return {};
        const auto& grid=fixed.measured_fixed_spectral_energy->grid;
        if(grid.size()!=slot.configured.size()||cell.selector!=std::to_string(cell.component_index))return {};
        return residual_frequency(grid[cell.component_index]);
    }
    return {};
}
} // namespace rgsml::app::l3_automatch
