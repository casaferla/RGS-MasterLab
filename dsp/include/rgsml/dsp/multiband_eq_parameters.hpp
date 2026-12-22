#pragma once

#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <cstddef>

namespace rgsml::dsp {

// Separate value type and schema. The original PEQ remains capped at six.
class MultiBandEqParameters final {
public:
    static constexpr std::size_t maximum_bands = 32U;
    [[nodiscard]] static core::Result<MultiBandEqParameters> create(
        std::vector<EqBandParameters> bands);

    [[nodiscard]] const std::vector<EqBandParameters>& bands() const noexcept;

    friend bool operator==(const MultiBandEqParameters&, const MultiBandEqParameters&) = default;

private:
    explicit MultiBandEqParameters(std::vector<EqBandParameters> bands) noexcept;
    std::vector<EqBandParameters> bands_;
};

} // namespace rgsml::dsp
