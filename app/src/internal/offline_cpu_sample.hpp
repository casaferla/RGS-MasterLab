#pragma once
#include <chrono>
#include <cstdint>
#include <optional>
#include <limits>
#include <algorithm>

namespace rgsml::app::offline {
using CpuClock=std::chrono::steady_clock;
struct CpuCounters final {
    CpuClock::time_point at{};
    std::uint64_t idle{},kernel{},user{};
    std::uint32_t logical_processors{};
};
struct CpuObservation final {
    CpuClock::time_point at{};
    std::uint32_t logical_processors{};
    std::uint32_t idle_basis_points{};
};
inline constexpr auto cpu_min_interval=std::chrono::milliseconds{100};
inline constexpr auto cpu_max_interval=std::chrono::milliseconds{1500};
// Windows kernel includes idle. Samples are cumulative, not percentages.
// Counter resets, topology changes and stale/too-short intervals fail closed.
[[nodiscard]] inline std::optional<CpuObservation> cpu_interval(
    const CpuCounters& before,const CpuCounters& after) noexcept {
    if(!before.logical_processors||before.logical_processors!=after.logical_processors||
       after.at<=before.at||after.at-before.at<cpu_min_interval||
       after.at-before.at>cpu_max_interval||
       after.idle<before.idle||after.kernel<before.kernel||after.user<before.user)return {};
    const auto kernel=after.kernel-before.kernel;
    const auto user=after.user-before.user;
    const auto idle=after.idle-before.idle;
    if(user>(std::numeric_limits<std::uint64_t>::max)()-kernel||idle>kernel)return {};
    const auto total=kernel+user;
    if(!total)return {};
    // Find floor(idle*10000/total) without overflowing either product
    // or rounding a near-full interval up to 100 percent.
    std::uint32_t low=0,high=10000;
    const auto quotient=total/10000U,remainder=total%10000U;
    while(low<high){
        const auto middle=low+(high-low+1U)/2U;
        const auto threshold=quotient*middle+(remainder*middle+9999U)/10000U;
        if(idle>=threshold)low=middle;
        else high=middle-1U;
    }
    const auto bps=low;
    return CpuObservation{after.at,after.logical_processors,bps};
}
[[nodiscard]] inline bool fresh_cpu_observation(const CpuObservation& s,
    CpuClock::time_point now) noexcept {
    return s.logical_processors>0&&s.idle_basis_points<=10000&&
        s.at<=now&&now-s.at<=cpu_max_interval;
}
} // namespace rgsml::app::offline
