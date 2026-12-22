#pragma once
#include "offline_lane_policy.hpp"
#include <string_view>
namespace rgsml::app::offline {
[[nodiscard]] constexpr std::string_view lane_limit_name(LaneLimit reason) noexcept {
    switch(reason){
    case LaneLimit::none:return "none";
    case LaneLimit::cancelled:return "cancelled";
    case LaneLimit::playback:return "playback";
    case LaneLimit::missing_cpu:return "CPU observation unavailable";
    case LaneLimit::memory:return "RAM/commit headroom";
    case LaneLimit::no_work:return "no independent work";
    case LaneLimit::profile:return "profile cap";
    case LaneLimit::cpu:return "CPU headroom";
    case LaneLimit::recovery:return "recovery hysteresis";
    case LaneLimit::invalid_policy:return "invalid profile policy";
    }
    return "unknown";
}
} // namespace rgsml::app::offline
