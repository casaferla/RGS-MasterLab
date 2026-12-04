#pragma once
#include "l3_canonical_parallel_seed_screen.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct JoinedIDIRBatch final {
    std::vector<TimedSeedObservation> observations;
    std::size_t companion_completed{},serial_fallbacks{};
};
using IDIRBatchEvaluator=std::function<std::optional<JoinedIDIRBatch>(std::span<const CandidateDraft>)>;

// Only drafts from ONE immutable center are dispatched here. The owner
// retains all budget and acceptance decisions, and reduces only after
// joining the entire block. The existing seed runtime owns resources.
template<class Evaluate>
[[nodiscard]] inline std::optional<JoinedIDIRBatch> evaluate_joined_idir_batch(
    std::span<const CandidateDraft> drafts,Evaluate&& evaluate,SeedParallelContext& parallel) {
    if(drafts.empty()||!parallel.sample||!parallel.runtime.ready())return {};
    using Clock=std::chrono::steady_clock;
    JoinedIDIRBatch out;
    out.observations.reserve(drafts.size());
    const auto companions=parallel.runtime.companion_completed();
    const auto fallbacks=parallel.runtime.serial_fallbacks();
    for(std::size_t offset=0;offset<drafts.size();){
        if(parallel.controls.cancelled())return {};
        auto controls=parallel.controls;
        std::size_t width=2U;
        std::optional<SeedBatchRuntime::Sample> sample;
        if(parallel.processing_profile){
            controls.worker_profile=parallel.processing_profile->requested();
            std::optional<offline::CpuObservation> cpu;
            if(parallel.cpu_sample)cpu=parallel.cpu_sample();
            else if(controls.allows_companion()){
                const auto before=offline::current_cpu_counters();
                if(before){
                    std::this_thread::sleep_for(offline::cpu_min_interval);
                    const auto after=offline::current_cpu_counters();
                    if(after)cpu=offline::cpu_interval(*before,*after);
                }
            }
            sample=parallel.sample();
            const auto now=Clock::now();
            const auto cap=offline::profile_lane_cap(controls.worker_profile);
            const auto jobs_left=static_cast<std::uint32_t>((std::min)(offline::OfflineBatchExecutor::max_lanes,drafts.size()-offset));
            const auto memory=parallel.runtime.quote_width(sample,cap,now);
            const auto decision=offline::decide_lanes(offline::LanePolicy{},
                offline::LaneInputs{controls.worker_profile,cpu,memory,jobs_left,
                    controls.allows_companion(),controls.cancelled()},now);
            width=(std::max)(std::size_t{1},static_cast<std::size_t>(decision.lanes));
            controls.worker_profile=decision.effective;
        }
        const auto n=(std::min)(width,drafts.size()-offset);
        std::vector<std::function<TimedSeedObservation()>> jobs;
        for(std::size_t lane=0;lane<n;++lane){
            const auto index=offset+lane;
            jobs.emplace_back([&,index]{
                controls.require_not_cancelled();
                const auto started=Clock::now();
                auto evidence=std::invoke(evaluate,drafts[index]);
                return TimedSeedObservation{std::move(evidence),
                    std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-started).count()};
            });
        }
        try {
            if(!parallel.processing_profile&&n>1U)sample=parallel.sample();
            offline::ScopedWorkerPriority priority(controls.worker_profile);
            auto measured=parallel.runtime.execute(jobs,controls,sample,Clock::now());
            if(controls.cancelled()||measured.size()!=n)return {};
            for(auto& observation:measured)out.observations.push_back(std::move(observation));
        }catch(const offline::BatchCancelled&){return {};}
        offset+=n;
    }
    out.companion_completed=parallel.runtime.companion_completed()-companions;
    out.serial_fallbacks=parallel.runtime.serial_fallbacks()-fallbacks;
    if(!parallel.runtime.clean()||out.observations.size()!=drafts.size()||
       out.companion_completed>drafts.size())return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
