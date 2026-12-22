#pragma once
#include "offline_lane_policy.hpp"

namespace rgsml::app::offline {
// Owner-side boundary policy. No asynchronous dispatch, no control over
// already running tasks. Recovery needs continuously fresh observations.
class LaneGovernor final {
public:
    using Clock=CpuClock;
    static constexpr auto recovery=std::chrono::seconds{10};
    [[nodiscard]] LaneDecision observe(const LanePolicy& policy,
        const LaneInputs& inputs,Clock::time_point now) noexcept {
        auto decision=decide_lanes(policy,inputs,now);
        const auto proposed=decision.lanes;
        const bool gap=!last_||now<=*last_||now-*last_>cpu_max_interval;
        const bool fresh_interval=inputs.cpu&&fresh_cpu_observation(*inputs.cpu,now)&&
            (!last_cpu_||inputs.cpu->at>*last_cpu_);
        const bool cpu_gap=inputs.cpu&&last_cpu_&&inputs.cpu->at-*last_cpu_>cpu_max_interval;
        if(fresh_interval)last_cpu_=inputs.cpu->at;
        if(gap||cpu_gap){
            lanes_=0;healthy_since_.reset();target_=0;
        }
        last_=now;
        if(proposed<=lanes_){
            lanes_=proposed;healthy_since_.reset();target_=0;
        }else if(fresh_interval){
            // A decreased recovery target restarts the healthy interval.
            if(!healthy_since_||proposed<target_){
                healthy_since_=now;target_=proposed;
            }else if(now-*healthy_since_>=recovery){
                ++lanes_;
                healthy_since_=now;
                target_=proposed;
            }
        }
        if(lanes_<proposed)decision.limit=LaneLimit::recovery;
        decision.lanes=lanes_;
        return decision;
    }
    void reset() noexcept {lanes_=target_=0;last_.reset();last_cpu_.reset();healthy_since_.reset();}
private:
    std::uint32_t lanes_{},target_{};
    std::optional<Clock::time_point> last_,last_cpu_,healthy_since_;
};
} // namespace rgsml::app::offline
