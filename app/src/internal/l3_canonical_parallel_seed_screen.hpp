#pragma once
#include "l3_canonical_seed_screen_plan.hpp"
#include "l3_canonical_incumbent_preview.hpp"
#include "l3_canonical_seed_batch_runtime.hpp"
#include "offline_processing_profile_request.hpp"
#include <atomic>
#include <functional>

namespace rgsml::app::l3_automatch::canonical {
// All callbacks must be safe for two simultaneous independent jobs.
// Only the coordinator admits, counts and reduces results; neither
// companion nor owner lane may mutate the incumbent or live Product.
struct SeedParallelContext final {
    SeedBatchRuntime& runtime;
    offline::BatchControls controls;
    std::function<std::optional<SeedBatchRuntime::Sample>()> sample;
    std::shared_ptr<const offline::ProcessingProfileRequest> processing_profile{};
};
struct TimedSeedObservation final {
    std::optional<NativeDraftQualification> evidence;
    std::int64_t elapsed_us{};
};
struct ParallelSeedScreen final {
    SeedScreenResult screen;
    std::size_t invocations{},companion_completed{},serial_fallbacks{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
template<class Evaluate>
[[nodiscard]] inline std::optional<ParallelSeedScreen> screen_canonical_seeds_parallel(
    const std::vector<SeedStreamEntry>& stream,const m10_frozen::TargetCost& fixed,
    std::size_t limit,Evaluate&& evaluate,SeedParallelContext& parallel,IncumbentPreview* preview=nullptr) {
    const auto plan=plan_seed_screen(stream,fixed,limit);
    if(!plan||!parallel.sample||!parallel.runtime.ready())return {};
    ParallelSeedScreen out;
    out.screen.budget_exhausted=plan->budget_exhausted;
    using Clock=std::chrono::steady_clock;
    const auto started=Clock::now();
    const auto companion_before=parallel.runtime.companion_completed();
    const auto fallback_before=parallel.runtime.serial_fallbacks();
    std::atomic<std::size_t> invoked{0U};
    const auto finish=[&] {
        out.invocations=invoked.load(std::memory_order_acquire);
        out.companion_completed=parallel.runtime.companion_completed()-companion_before;
        out.serial_fallbacks=parallel.runtime.serial_fallbacks()-fallback_before;
        out.screen.wall_elapsed_us=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-started).count();
    };
    const auto cancel=[&] {
        out.screen.cancelled=true;
        out.screen.winner.reset();out.screen.evidence.reset();finish();
    };
    for(std::size_t offset=0;offset<plan->indices.size();offset+=2U) {
        if(parallel.controls.cancelled()){cancel();return out;}
        const auto n=(std::min)(std::size_t{2},plan->indices.size()-offset);
        std::vector<std::function<TimedSeedObservation()>> jobs;
        jobs.reserve(n);
        for(std::size_t lane=0;lane<n;++lane) {
            const auto index=plan->indices[offset+lane];
            jobs.emplace_back([&,index] {
                parallel.controls.require_not_cancelled();
                invoked.fetch_add(1U,std::memory_order_relaxed);
                const auto t=Clock::now();
                auto evidence=std::invoke(evaluate,*stream[index].candidate);
                return TimedSeedObservation{std::move(evidence),
                    std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-t).count()};
            });
        }
        try {
            // Snapshot only at a joined batch boundary. Never mutate a
            // running candidate or its canonical reduction.
            auto controls=parallel.controls;
            if(parallel.processing_profile)
                controls.worker_profile=parallel.processing_profile->requested();
            const auto sample=n==2U&&offline::profile_allows_companion(controls.worker_profile)
                ?parallel.sample():std::nullopt;
            offline::ScopedWorkerPriority priority(controls.worker_profile);
            auto observations=parallel.runtime.execute(jobs,controls,sample,Clock::now());
            if(parallel.controls.cancelled()){cancel();return out;}
            if(observations.size()!=n)return {};
            // No speculative winner: reduce only the entire joined batch
            // in the original stream order, regardless of completion.
            for(std::size_t lane=0;lane<n;++lane) {
                const auto index=plan->indices[offset+lane];
                SeedScreenEntry entry{index,false,false,{}, {},observations[lane].elapsed_us};
                reduce_seed_observation(out.screen,*stream[index].candidate,fixed,std::move(entry),
                    std::move(observations[lane].evidence),
                    std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-started).count());
            }
            if(preview&&out.screen.evidence&&!parallel.controls.cancelled())
                preview->publish(*out.screen.evidence,fixed,PreviewPhase::seed);
        }catch(const offline::BatchCancelled&) {cancel();return out;}
    }
    if(parallel.controls.cancelled()){cancel();return out;}
    finish();
    if(!parallel.runtime.clean()||out.invocations!=out.screen.trials.size()||
       out.companion_completed>out.invocations)return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
