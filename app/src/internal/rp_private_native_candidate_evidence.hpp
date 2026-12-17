#pragma once
#include "rp_private_windows_review_preflight.hpp"
#include <QJsonObject>

namespace rgsml::app::internal {
// Non-audible software evidence for the future controlled audition.
// Not an issuer, transport token, physical protection or consent record.
struct RpPrivateNativeCandidateEvidence final {
    using Probe=RpPrivateWindowsReviewPreflight;
    using Observation=Probe::NativeEndpointReceipt;
    struct Arm final {
        double native_sample_peak{},projected_sample_peak{};
    };
    Observation observation;
    Arm a,b;
private:
    [[nodiscard]] static bool cancelled(const std::atomic<bool>* flag)noexcept{
        return flag&&flag->load(std::memory_order_acquire);
    }
};
}
