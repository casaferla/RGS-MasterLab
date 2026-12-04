#pragma once
#include "l3_canonical_complement_plan.hpp"
#include "l3_canonical_parallel_idir_batch.hpp"
#include <atomic>
#include <functional>
namespace rgsml::app::l3_automatch::canonical {
struct ComplementAttempt final {
    ComplementProposal proposal;
    SeedScreenEntry trial;
};
struct ComplementRound final {
    std::vector<ComplementAttempt> attempts;
    std::optional<std::size_t> winner;
    std::optional<NativeDraftQualification> evidence;
    bool cancelled{};
    std::size_t joined_attempts{},companion_completed{},serial_fallbacks{};
};
// Evaluate independent proposals against the same seed, then reduce in
// deterministic order. Strictly improve
// the measured seed incumbent; a candidate's isolated domain advantage
// never acts as a score, admission or proof of its joint quality.
template<class Evaluate>
[[nodiscard]] inline std::optional<ComplementRound> evaluate_seed_complements(
    const Baseline& baseline,const std::vector<SeedStreamEntry>& stream,
    const SeedScreenResult& screen,const m10_frozen::TargetCost& fixed,
    const SeedPermissions& permissions,const std::array<bool,4>& requested,
    std::size_t limit,Evaluate&& evaluate,const std::atomic<bool>* cancellation=nullptr,
    const std::function<bool(const CandidateDraft&)>& admit={},bool weakest_first=false,
    const IDIRBatchEvaluator& batch={}) {
    if(!fixed.valid_measured()||!screen.evidence)return {};
    const auto original=m10_frozen::balanced_native_target_loss(fixed,screen.evidence->target);
    if(!original)return {};
    auto proposals=plan_seed_complements(baseline,stream,screen,permissions,requested,limit,admit,weakest_first);
    if(!proposals)return {};
    ComplementRound out;
    SeedScreenResult reduced;
    reduced.evidence=screen.evidence;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    std::optional<JoinedIDIRBatch> joined;
    if(batch&&proposals->size()>1U){
        if(stopped()){out.cancelled=true;return out;}
        std::vector<CandidateDraft> drafts;
        for(const auto& proposal:*proposals)drafts.push_back(proposal.draft);
        joined=batch(drafts);
        if(stopped()){out.cancelled=true;return out;}
        if(!joined||joined->observations.size()!=drafts.size()||
           joined->companion_completed>drafts.size())return {};
        out.joined_attempts=drafts.size();
        out.companion_completed=joined->companion_completed;
        out.serial_fallbacks=joined->serial_fallbacks;
    }
    for(std::size_t i=0;i<proposals->size();++i) {
        if(stopped()){out.cancelled=true;break;}
        auto& proposal=(*proposals)[i];
        std::optional<NativeDraftQualification> evidence;
        std::int64_t elapsed{};
        if(joined){
            auto& item=joined->observations[i];
            evidence=std::move(item.evidence);elapsed=item.elapsed_us;
        }else{
            const auto started=std::chrono::steady_clock::now();
            evidence=std::invoke(evaluate,proposal.draft);
            elapsed=std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now()-started).count();
        }
        SeedScreenEntry trial{i,false,false,{}, {},elapsed};
        if(!stopped()) {
            reduce_seed_observation(reduced,proposal.draft,fixed,trial,std::move(evidence),elapsed);
            trial=std::move(reduced.trials.back());
            reduced.trials.pop_back();
        }
        out.attempts.push_back({std::move(proposal),std::move(trial)});
        if(stopped()){out.cancelled=true;break;}
    }
    if(stopped())out.cancelled=true;
    if(!out.cancelled&&reduced.winner) {
        out.winner=reduced.winner;out.evidence=std::move(reduced.evidence);
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
