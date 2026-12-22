#pragma once
#include <string_view>

namespace rgsml::app::l3_automatch::canonical {
// Presentation/recovery classification only: it never authorizes an Apply,
// weakens an owner guard or infers a cause from elapsed wall-clock time.
[[nodiscard]] inline constexpr bool is_stale_apply_refusal(std::string_view code) noexcept {
    return code=="L3_CANONICAL_APPLY_PREFLIGHT_STALE"||
           code=="L3_CANONICAL_REVIEW_STALE";
}
[[nodiscard]] inline constexpr std::string_view stale_status_label(std::string_view code) noexcept {
    if(code=="L3_CANONICAL_RESULT_DSP_CHANGED")return "DSP CHAIN CHANGED";
    if(code=="L3_CANONICAL_RESULT_SOURCE_REALIZATION_CHANGED")return "SOURCE REALIZATION CHANGED";
    if(code=="L3_CANONICAL_RESULT_REFERENCE_CHANGED")return "REFERENCE CHANGED";
    if(code=="L3_CANONICAL_RESULT_PROCESSED_REALIZATION_CHANGED"||
       code=="L3_CANONICAL_RESULT_OWNER_CHANGED")return "RESULT OUTDATED";
    if(is_stale_apply_refusal(code))return "CANDIDATE STALE";
    return "SEARCH CONTEXT CHANGED";
}
} // namespace rgsml::app::l3_automatch::canonical
