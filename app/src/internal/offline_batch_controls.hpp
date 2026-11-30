#pragma once
#include "offline_playback_admission.hpp"
#include "offline_processing_profile.hpp"
#include <atomic>
#include <stdexcept>
namespace rgsml::app::offline {
class BatchCancelled final:public std::runtime_error {
public:
    BatchCancelled():std::runtime_error("offline batch cancelled"){}
};
// Non-owning references must outlive the synchronous batch. Existing
// qualification callers remain unguarded until explicitly migrated.
struct BatchControls final {
    const std::atomic<bool>* cancellation{};
    const PlaybackAdmission* playback{};
    bool require_idle{};
    ProcessingProfile worker_profile{ProcessingProfile::automatic};
    [[nodiscard]] bool cancelled()const noexcept {
        return cancellation&&cancellation->load(std::memory_order_acquire);
    }
    [[nodiscard]] bool allows_companion()const noexcept {
        return !cancelled()&&(!require_idle||(playback&&playback->allows()));
    }
    void require_not_cancelled()const {
        if(cancelled())throw BatchCancelled{};
    }
};
} // namespace rgsml::app::offline
