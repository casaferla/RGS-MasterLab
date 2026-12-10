#pragma once
#include <optional>

namespace rgsml::dsp::internal {
// O04 engineering experiment: check finite binary64 RN operations before
// executing the requested operation. No production certification yet.
// Requires RN, gradual underflow and source-scoped strict FP.
[[nodiscard]] bool declip_reference_rn_environment() noexcept;
[[nodiscard]] std::optional<double> declip_checked_add(double a,double b) noexcept;
[[nodiscard]] std::optional<double> declip_checked_sub(double a,double b) noexcept;
[[nodiscard]] std::optional<double> declip_checked_mul(double a,double b) noexcept;
[[nodiscard]] std::optional<double> declip_checked_div(double a,double b) noexcept;
}
