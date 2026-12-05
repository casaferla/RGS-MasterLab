#pragma once
#include "l3_m10_frozen_coordinate_refiner.hpp"
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <optional>

namespace rgsml::app::l3_automatch::canonical {
struct IDIRPolicy final {
    std::uint32_t max_attempts{12U};
    std::uint32_t max_passes{2U};
    double step{0.125};
    double minimum_improvement{1e-6};
    bool balanced_residual_priority{};
    bool coordinate_pair_blocks{};
    bool finer_second_pass{};
    bool gain_coupled_second_pass{};
    bool reserve_second_pass{};
};
[[nodiscard]] inline bool valid_idir_policy(const IDIRPolicy& p) noexcept {
    return p.max_attempts>0U&&p.max_attempts<=m10_frozen::kMaxRenderAnalyzeAttempts&&
        p.max_passes>0U&&p.max_passes<=2U&&std::isfinite(p.step)&&
        p.step>0.0&&p.step<=0.25&&std::isfinite(p.minimum_improvement)&&
        p.minimum_improvement>=0.0&&
        (!p.gain_coupled_second_pass||(p.coordinate_pair_blocks&&p.max_passes==2U))&&
        (!p.reserve_second_pass||(p.coordinate_pair_blocks&&p.finer_second_pass&&p.max_passes==2U));
}
[[nodiscard]] inline double idir_pass_step(const IDIRPolicy& p,std::uint32_t pass) noexcept {
    return p.finer_second_pass&&pass>0U?p.step*0.5:p.step;
}
// Reserve at most a complete fine pair or a complete coupled block,
// leaving an ordinary pair in the first sweep when it fits. A small budget
// inherited after complement screening remains legal and never grows.
[[nodiscard]] inline std::uint32_t idir_pass_attempt_limit(const IDIRPolicy& p,std::uint32_t pass) noexcept {
    if(!p.reserve_second_pass||pass!=0U||p.max_attempts<4U)return p.max_attempts;
    // A factorial block needs four slots. For a five-attempt residual
    // budget (two peak repairs), allow the first sweep to defer its
    // ordinary pair rather than starve the reserved joint experiment.
    if(p.gain_coupled_second_pass)return p.max_attempts-4U;
    return p.max_attempts-2U;
}
struct IDIRSplitPolicy final {
    IDIRPolicy primary;
    IDIRPolicy alternate;
};
// Reserve one complete ordinary pair for a distinct, already measured
// alternate. Leave at least two ordinary pairs on the primary route.
// Both routes consume the original IDIR allowance, not a new budget.
[[nodiscard]] inline std::optional<IDIRSplitPolicy> split_idir_for_alternate(
    const IDIRPolicy& policy) noexcept {
    if(!valid_idir_policy(policy)||!policy.coordinate_pair_blocks||policy.max_attempts<6U)return {};
    auto primary=policy,alternate=policy;
    alternate.max_attempts=policy.max_attempts>=10U?4U:2U;
    alternate.max_passes=1U;
    alternate.gain_coupled_second_pass=false;
    alternate.reserve_second_pass=false;
    alternate.finer_second_pass=false;
    primary.max_attempts-=alternate.max_attempts;
    if(!valid_idir_policy(primary)||!valid_idir_policy(alternate))return {};
    return IDIRSplitPolicy{primary,alternate};
}
enum class IDIRStop:std::uint8_t {
    invalid_input,converged,pass_limit,budget_exhausted,cancelled
};
} // namespace rgsml::app::l3_automatch::canonical
