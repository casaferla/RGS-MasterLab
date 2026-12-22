#pragma once
// Qt-free transport admission signal. Only the GUI owner publishes.
// A missing, active, invalid or stale transport observation forbids
// NEW concurrent work; already running jobs must join normally.
// Not an audio underrun detector, not cancellation, not DSP authority.
#include <rgsml/core/audio_playback_service.hpp>
#include <atomic>
#include <chrono>
#include <cstdint>
namespace rgsml::app::offline {
[[nodiscard]] inline bool transport_idle_for_concurrency(const core::Result<core::PlaybackSnapshot>& snapshot) noexcept {
    return snapshot&&(snapshot.value()->state==core::PlaybackState::STOPPED||
        snapshot.value()->state==core::PlaybackState::NO_SOURCE);
}
class PlaybackAdmission final {
public:
    using Clock=std::chrono::steady_clock;
    static constexpr auto max_age=std::chrono::milliseconds{500};
    void publish(bool idle,Clock::time_point now=Clock::now()) noexcept {
        const auto ms=milliseconds(now);
        idle_at_.store(idle&&ms>0?ms:0,std::memory_order_release);
    }
    [[nodiscard]] bool allows(Clock::time_point now=Clock::now())const noexcept {
        const auto stamp=idle_at_.load(std::memory_order_acquire);
        const auto current=milliseconds(now);
        return stamp>0&&current>=stamp&&current-stamp<=max_age.count();
    }
private:
    static std::int64_t milliseconds(Clock::time_point t) noexcept {
        return std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count();
    }
    std::atomic<std::int64_t> idle_at_{0};
};
} // namespace rgsml::app::offline
