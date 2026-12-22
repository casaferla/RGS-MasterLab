#pragma once
// L3-M11 P03: exact protected population with separately bound perceptual
// allowance. Original deadband still defines the protected mask and branch.
// A separate bounded artistic margin is scored, never a physical safety waiver.
// No stale/partial-K shortcut or unlimited aggregate compensation.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace rgsml::app::l3_automatch::m11_frozen {
struct ProtectedComponent final {
    // Canonical ordered K from M05/M06, with exact source/target/Fixed
    // analysis and endpoint validity attested by the Product owner.
    bool required_in_frozen_k{};
    bool protected_by_m11_mask{};
    bool exact_current{};
    double prepared_z{};
    double gold_z{};
    double fixed_z{};
    double candidate_z{};
    double frozen_deadband{};
    double extra_perceptual_slack{}; // native policy, independent of mask
    double artistic_soft_margin{}; // extra bounded region; zero retains V1
    friend bool operator==(const ProtectedComponent&,
                           const ProtectedComponent&)=default;
};
enum class NoRegressionReason:std::uint8_t {
    pass,missing_canonical_population_or_dependency,
    incomplete_required_component,invalid_numeric,
    protected_component_regressed
};
struct NoRegressionResult final {
    NoRegressionReason reason{
        NoRegressionReason::missing_canonical_population_or_dependency};
    std::optional<std::size_t> first_bad_canonical_index;
    std::size_t protected_count{};
    [[nodiscard]] constexpr bool is_admissible() const noexcept {
        return reason==NoRegressionReason::pass;
    }
    [[nodiscard]] constexpr bool authorizes_product_publication()
        const noexcept {return false;}
};
// Excess over the original V1 interval. Both hard cap and artistic
// penalty use the identical interval geometry; nonfinite is invalid.
[[nodiscard]] inline std::optional<double> protected_v1_excess(
    const ProtectedComponent& c) noexcept
{
    const double progress=c.gold_z-c.prepared_z;
    const double distance=c.candidate_z-c.gold_z;
    const double allowance=c.frozen_deadband+c.extra_perceptual_slack;
    if(!std::isfinite(progress)||!std::isfinite(distance)||
       !std::isfinite(allowance)||allowance<0.0)return {};
    if(std::abs(progress)<=c.frozen_deadband)
        return std::max(0.0,std::abs(distance)-allowance);
    const double sign=progress>0.0?1.0:-1.0;
    const double fixed_distance=c.fixed_z-c.gold_z;
    const double floor=std::min(sign*c.fixed_z,sign*c.gold_z)-allowance;
    const double remaining=std::abs(fixed_distance)+allowance;
    if(!std::isfinite(fixed_distance)||!std::isfinite(floor)||!std::isfinite(remaining))return {};
    const double excess=std::max({0.0,floor-sign*c.candidate_z,std::abs(distance)-remaining});
    if(!std::isfinite(excess))return {};
    return excess;
}
[[nodiscard]] inline NoRegressionResult
verify_frozen_protected_no_regression(
    std::span<const ProtectedComponent> canonical_k,
    bool exact_complete_k_and_m11_fixed_mask_current,
    bool endpoint_and_independent_safety_eligibility_attested)
{
    if(!exact_complete_k_and_m11_fixed_mask_current||
       !endpoint_and_independent_safety_eligibility_attested||
       canonical_k.empty())
        return {};
    NoRegressionResult result;
    for(std::size_t i=0;i<canonical_k.size();++i) {
        const auto& c=canonical_k[i];
        if(!c.required_in_frozen_k||!c.exact_current)
            return {NoRegressionReason::incomplete_required_component,i,
                    result.protected_count};
        if(!std::isfinite(c.prepared_z)||
           !std::isfinite(c.gold_z)||
           !std::isfinite(c.fixed_z)||
           !std::isfinite(c.candidate_z)||
           !std::isfinite(c.frozen_deadband)||
           c.frozen_deadband<0.0||!std::isfinite(c.extra_perceptual_slack)||
           c.extra_perceptual_slack<0.0||!std::isfinite(c.artistic_soft_margin)||
           c.artistic_soft_margin<0.0)
            return {NoRegressionReason::invalid_numeric,i,
                    result.protected_count};
        if(!c.protected_by_m11_mask)continue;
        ++result.protected_count;
        const double progress=c.gold_z-c.prepared_z;
        const double distance_gold=c.candidate_z-c.gold_z;
        if(!std::isfinite(progress)||!std::isfinite(distance_gold))
            return {NoRegressionReason::invalid_numeric,i,
                    result.protected_count};
        const double allowance=c.frozen_deadband+c.extra_perceptual_slack;
        if(!std::isfinite(allowance))return {NoRegressionReason::invalid_numeric,i,result.protected_count};
        bool pass=false;
        if(std::abs(progress)<=c.frozen_deadband) {
            // Initially already close: never allow leaving deadband.
            pass=std::abs(distance_gold)<=allowance;
        } else {
            const double sign=progress>0.0?1.0:-1.0;
            const double fixed_distance=c.fixed_z-c.gold_z;
            const double directional_floor=
                std::min(sign*c.fixed_z,sign*c.gold_z)-
                allowance;
            const double remaining=std::abs(fixed_distance)+allowance;
            if(!std::isfinite(fixed_distance)||
               !std::isfinite(directional_floor)||
               !std::isfinite(remaining))
                return {NoRegressionReason::invalid_numeric,i,
                        result.protected_count};
            pass=sign*c.candidate_z>=directional_floor &&
                 std::abs(distance_gold)<=remaining;
        }
        if(!pass) {
            const auto excess=protected_v1_excess(c);
            if(!excess)return {NoRegressionReason::invalid_numeric,i,result.protected_count};
            if(c.artistic_soft_margin<=0.0||*excess>c.artistic_soft_margin)
                return {NoRegressionReason::protected_component_regressed,i,result.protected_count};
        }
    }
    result.reason=NoRegressionReason::pass;
    return result;
}
} // namespace rgsml::app::l3_automatch::m11_frozen
