#pragma once
#include "l3_m10_frozen_coordinate_refiner.hpp"
#include <cstddef>
#include <cstdint>
#include <cmath>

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
};
[[nodiscard]] inline bool valid_idir_policy(const IDIRPolicy& p) noexcept {
    return p.max_attempts>0U&&p.max_attempts<=m10_frozen::kMaxRenderAnalyzeAttempts&&
        p.max_passes>0U&&p.max_passes<=2U&&std::isfinite(p.step)&&
        p.step>0.0&&p.step<=0.25&&std::isfinite(p.minimum_improvement)&&
        p.minimum_improvement>=0.0&&
        (!p.gain_coupled_second_pass||(p.coordinate_pair_blocks&&p.max_passes==2U));
}
[[nodiscard]] inline double idir_pass_step(const IDIRPolicy& p,std::uint32_t pass) noexcept {
    return p.finer_second_pass&&pass>0U?p.step*0.5:p.step;
}
enum class IDIRStop:std::uint8_t {
    invalid_input,converged,pass_limit,budget_exhausted,cancelled
};
} // namespace rgsml::app::l3_automatch::canonical
