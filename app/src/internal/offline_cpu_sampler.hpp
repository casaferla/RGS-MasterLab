#pragma once
#include "offline_windows_cpu.hpp"

namespace rgsml::app::offline {
// One owner samples counters independently of the solver. Short intervals
// preserve the baseline, but stale/reset/invalid intervals invalidate it.
class CpuSampler final {
public:
    [[nodiscard]] std::optional<CpuObservation> observe(
        std::optional<CpuCounters> next) noexcept {
        if(!next){reset();return {};}
        if(!previous_){previous_=next;return {};}
        if(next->at>previous_->at&&next->at-previous_->at<cpu_min_interval&&
           next->logical_processors==previous_->logical_processors&&
           next->idle>=previous_->idle&&next->kernel>=previous_->kernel&&next->user>=previous_->user)
            return {};
        auto value=cpu_interval(*previous_,*next);
        previous_=next;
        return value;
    }
    [[nodiscard]] std::optional<CpuObservation> poll() noexcept {
        return observe(current_cpu_counters());
    }
    void reset() noexcept {previous_.reset();}
private:
    std::optional<CpuCounters> previous_;
};
} // namespace rgsml::app::offline
