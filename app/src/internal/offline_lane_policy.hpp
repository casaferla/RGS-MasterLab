#pragma once
#include "offline_processing_profile.hpp"
#include "offline_cpu_sample.hpp"
#include <algorithm>
#include <optional>
#include <cstdint>
namespace rgsml::app::offline {
// Qualification policy only; values are tunable, not PO-frozen defaults.
// No product activation; zero means no optional batch admission.
enum class LaneLimit : std::uint8_t {
    none, cancelled, playback, missing_cpu, memory, no_work, profile, cpu, recovery, invalid_policy
};
struct LanePolicy final {
    std::uint32_t maximum{max_offline_lanes},background_cap{4},balanced_cap{8};
    std::uint32_t background_spare{2},balanced_spare{1},high_spare{1};
    std::uint32_t auto_high_idle_bps{7500},auto_balanced_idle_bps{4000};
};
[[nodiscard]] constexpr bool valid_lane_policy(const LanePolicy& p) noexcept {
    return p.maximum<=max_offline_lanes&&p.background_cap<=p.balanced_cap&&
        p.balanced_cap<=max_offline_lanes&&p.auto_balanced_idle_bps<=p.auto_high_idle_bps&&
        p.auto_high_idle_bps<=10000U;
}
struct LaneInputs final {
    ProcessingProfile request{ProcessingProfile::automatic};
    std::optional<CpuObservation> cpu;
    std::uint32_t memory_lanes{},independent_jobs{};
    bool playback_idle{},cancelled{};
};
struct LaneDecision final {
    ProcessingProfile requested{ProcessingProfile::automatic};
    ProcessingProfile effective{ProcessingProfile::automatic};
    std::uint32_t lanes{};
    LaneLimit limit{LaneLimit::none};
};
[[nodiscard]] inline LaneDecision decide_lanes(const LanePolicy& policy,
    const LaneInputs& in,CpuClock::time_point now) noexcept {
    const auto request=valid_profile(in.request)?in.request:ProcessingProfile::automatic;
    LaneDecision out{request,request,0,LaneLimit::none};
    if(in.cancelled){out.limit=LaneLimit::cancelled;return out;}
    if(!valid_lane_policy(policy)){out.limit=LaneLimit::invalid_policy;return out;}
    if(!in.independent_jobs||!policy.maximum){out.limit=LaneLimit::no_work;return out;}
    if(!in.playback_idle){out.limit=LaneLimit::playback;return out;}
    if(!in.memory_lanes){out.limit=LaneLimit::memory;return out;}
    if(!in.cpu||!fresh_cpu_observation(*in.cpu,now)){out.limit=LaneLimit::missing_cpu;return out;}
    const auto& cpu=*in.cpu;
    const auto idle_cores=static_cast<std::uint32_t>(
        static_cast<std::uint64_t>(cpu.logical_processors)*cpu.idle_basis_points/10000U);
    const auto available_after=[&](std::uint32_t spare){return idle_cores>spare?idle_cores-spare:0U;};
    if(request==ProcessingProfile::automatic){
        const auto capacity=(std::min)({in.memory_lanes,in.independent_jobs,policy.maximum});
        const auto high=(std::min)(capacity,available_after(policy.high_spare));
        const auto balanced=(std::min)(capacity,available_after(policy.balanced_spare));
        out.effective=high>policy.balanced_cap&&cpu.idle_basis_points>=policy.auto_high_idle_bps?
            ProcessingProfile::high_performance:
            balanced>policy.background_cap&&cpu.idle_basis_points>=policy.auto_balanced_idle_bps?
                ProcessingProfile::balanced:ProcessingProfile::background;
    }
    std::uint32_t cap=(std::min)(policy.maximum,max_offline_lanes),spare=policy.high_spare;
    if(out.effective==ProcessingProfile::background){
        cap=(std::min)(cap,policy.background_cap);spare=policy.background_spare;
    }else if(out.effective==ProcessingProfile::balanced){
        cap=(std::min)(cap,policy.balanced_cap);spare=policy.balanced_spare;
    }
    const auto cpu_lanes=available_after(spare);
    out.lanes=(std::min)({cap,cpu_lanes,in.memory_lanes,in.independent_jobs});
    if(out.lanes==in.memory_lanes)out.limit=LaneLimit::memory;
    else if(out.lanes==cpu_lanes)out.limit=LaneLimit::cpu;
    else if(out.lanes==cap)out.limit=LaneLimit::profile;
    return out;
}
} // namespace rgsml::app::offline
