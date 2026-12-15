#pragma once
#include "rp_private_serial_plan.hpp"
#include "rp_native_pcm_digest.hpp"
#include <rgsml/render/render_result.hpp>
#include "../../../dsp/src/internal/impulse_reference_kernel.hpp"

namespace rgsml::app::internal {
// Private explicit IK study, not a detector, default, order or authority.
// The owner copies the admitted study into an immutable request.
struct RpPrivateImpulseStudy final {
    std::vector<dsp::internal::ImpulseReferenceRecord> records;
    std::vector<dsp::internal::ImpulseReferenceDomain> domains;
    std::vector<std::uint8_t> selected;
    dsp::internal::ImpulseReferenceParameters parameters;
};
struct RpPrivateImpulseInput final {
    std::shared_ptr<const RpPrivateSerialPlan> plan;
    RpPrivateSerialPlan::Intent intent;
    std::size_t ordinal;
    std::shared_ptr<const render::RenderResult> predecessor;
    RpNativePcmDigest digest;
    std::weak_ptr<const void> prefix_generation;
    std::shared_ptr<const RpPrivateImpulseStudy> study;
};
}
