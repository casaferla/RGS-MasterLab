#pragma once
// Shared diagnostic qualification of real M07 population and full PCM.
// Never grants M10 ranking or Product authority. All existing hard
// constraints are evaluated independently, even when one has failed.
#include "l3_m10_p2_actual_m16_guard.hpp"
#include "l3_m11_actual_native_stereo_safety.hpp"
#include "l3_m10_p2_verified_candidate_triple.hpp"

namespace rgsml::app::l3_automatch {
struct NativeCandidateSafetyAudit final {
    m10_frozen::P2ActualM16SafetyResult peak;
    m11_frozen::NoRegressionResult protected_k;
    std::optional<m11_frozen::NativeStereoSafetyResult> stereo;
    bool stereo_required{};
    std::optional<m11_frozen::NativeStereoRawSafety> stereo_raw{};
    [[nodiscard]] bool passes()const noexcept {
        return peak.passes()&&protected_k.is_admissible()&&
            (!stereo_required||(stereo&&stereo->passes_hard_gate()));
    }
};
[[nodiscard]] inline NativeCandidateSafetyAudit audit_native_observed_safety(
    const m11_frozen::NativeFixedPopulation& fixed,
    const OriginalPreparedReferenceNativeFacts& originals,
    const audio::AudioBufferView& pcm,
    const analysis::BasicLevelAnalysisResult& levels,
    const analysis::TonalStereoAnalysisResult& tonal,
    const m05m06_real::StereoCoherentNativeResult& stereo,
    const std::vector<std::uint64_t>& ordinals,
    const analysis::TruePeakMeasurement& peak,
    const m05m06_real::SourceIdentity& candidate_owner,
    const std::vector<m08_frozen::AuthenticatedPairSlot>& population,
    const m08_frozen::AmountConfig& amount,double ceiling)
{
    NativeCandidateSafetyAudit out;
    out.peak=m10_frozen::check_full_observed_m16(pcm,levels,tonal,peak,ceiling);
    out.stereo_required=originals.prepared.original_m19_m20.channels==2U;
    if(fixed.stereo_safety_required!=out.stereo_required)return out;
    const auto full=m11_frozen::bind_native_fixed_to_candidate(fixed,population,amount);
    if(full) {
        std::vector<m11_frozen::ProtectedComponent> required;
        for(const auto& item:*full)if(item.required_in_frozen_k)required.push_back(item);
        out.protected_k=m11_frozen::verify_frozen_protected_no_regression(required,true,
            fixed.exact_independent_fixed_and_endpoint_safety_attested);
    }
    if(out.stereo_required&&fixed.measured_stereo_safety) {
        const auto imported=m05m06_real::import_actual_full_source(
            levels,tonal,candidate_owner,ordinals);
        if(imported.source) {
            const auto& policy=*fixed.measured_stereo_safety;
            const auto raw=m11_frozen::bind_actual_native_stereo_safety(
                originals.prepared.original_m19_m20,originals.prepared.full_native.s03_s06,
                *imported.source,stereo,
                policy.exact_current_source_candidate_and_canonical_safety_revision,
                policy.no_forbidden_decorrelation_or_haas);
            out.stereo=m11_frozen::verify_m11_native_stereo_hard_safety(raw);
            out.stereo_raw=raw;
        }
    }
    return out;
}
[[nodiscard]] inline NativeCandidateSafetyAudit audit_native_candidate_safety(
    const m11_frozen::NativeFixedPopulation& fixed,
    const OriginalPreparedReferenceNativeFacts& originals,
    const M10P2FullNativeEvidence& measured,
    const m05m06_real::SourceIdentity& candidate_owner,
    const std::vector<m08_frozen::AuthenticatedPairSlot>& population,
    const m08_frozen::AmountConfig& amount,double ceiling)
{
    const auto& actual=measured.native.actual;
    return audit_native_observed_safety(fixed,originals,actual.rendered.view(),
        actual.levels,actual.tonal,measured.native.s03_s06,
        measured.native.selected_original_m20_ordinals,measured.m16_actual_p2_output,
        candidate_owner,population,amount,ceiling);
}
} // namespace rgsml::app::l3_automatch
