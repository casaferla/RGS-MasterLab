#pragma once
#include "l3_canonical_tonal_gain_plan.hpp"
#include <atomic>
#include <functional>

namespace rgsml::app::l3_automatch::canonical {
struct TonalGainAttempt final {
    TonalGainProposal proposal;
    SeedScreenEntry trial;
};
struct TonalGainRound final {
    std::vector<TonalGainAttempt> attempts;
    std::optional<std::size_t> winner;
    std::optional<NativeDraftQualification> evidence;
    bool cancelled{};
};
// Caller owns the native attempt budget and must reserve fresh replay.
// Measured parent scores never transfer to a proposed graph.
template<class Evaluate>
[[nodiscard]] inline std::optional<TonalGainRound> evaluate_tonal_gain_probes(
    const Baseline& baseline,const std::vector<SeedStreamEntry>& stream,
    const SeedScreenResult& screen,const m10_frozen::TargetCost& fixed,
    const SeedPermissions& permissions,double ceiling_db_tp,double target_l01_db,
    std::size_t limit,Evaluate&& evaluate,const std::atomic<bool>* cancellation=nullptr) {
    if(!fixed.valid_measured()||!screen.winner||!screen.evidence||
       *screen.winner>=stream.size()||!stream[*screen.winner].candidate||
       screen.evidence->candidate_identity!=stream[*screen.winner].candidate->candidate_identity||
       !screen.evidence->admissible_diagnostic())return {};
    auto proposals=plan_tonal_gain_probes(baseline,stream,screen,permissions,
        ceiling_db_tp,target_l01_db,limit);
    if(!proposals)return {};
    TonalGainRound out;
    SeedScreenResult reduced;reduced.evidence=screen.evidence;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    for(std::size_t i=0;i<proposals->size();++i) {
        if(stopped()){out.cancelled=true;break;}
        auto& proposal=(*proposals)[i];
        const auto started=std::chrono::steady_clock::now();
        auto evidence=std::invoke(evaluate,proposal.draft);
        const auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now()-started).count();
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
