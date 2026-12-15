#pragma once
#include "rp_private_serial_plan.hpp"
#include "rp_native_pcm_digest.hpp"
#include <rgsml/render/render_result.hpp>
#include "../../../dsp/src/internal/noise_reference_kernel.hpp"
#include "../../../dsp/src/internal/noise_reference_grid.hpp"
#include <cmath>

namespace rgsml::app::internal {
// Explicit, externally justified reference support on the exact staged
// tap. No noise inference, automatic donor, mode switch or default.
enum class RpPrivateNoiseMode {denoise,dehiss};
struct RpPrivateNoiseStudy final {
    RpPrivateNoiseMode mode;
    std::int64_t window,window_cap,support_begin,support_end;
    std::vector<std::int64_t> starts;
    double minimum_gain;
    std::optional<dsp::internal::NoiseReferenceBand> band;
    std::uint64_t work_cap;
};
struct RpPrivateNoiseInput final {
    std::shared_ptr<const RpPrivateSerialPlan> plan;
    RpPrivateSerialPlan::Intent intent;
    std::size_t ordinal;
    std::shared_ptr<const render::RenderResult> predecessor;
    RpNativePcmDigest digest;
    std::weak_ptr<const void> prefix_generation;
    std::shared_ptr<const RpPrivateNoiseStudy> study;
};
}
