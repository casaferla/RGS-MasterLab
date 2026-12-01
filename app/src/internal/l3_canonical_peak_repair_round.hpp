#pragma once
#include "l3_canonical_peak_repair.hpp"
#include <atomic>
#include <functional>

namespace rgsml::app::l3_automatch::canonical {
struct PeakRepairAttempt final {
    PeakRepairProposal proposal;
    SeedScreenEntry trial;
};
struct PeakRepairRound final {
    std::vector<PeakRepairAttempt> attempts;
    std::optional<std::size_t> winner;
    std::optional<NativeDraftQualification> evidence;
    bool cancelled{};
};
// Same native reducer as the seed screen. The rejected parent never
// enters the incumbent pool. Only newly rendered and fully qualified
// graphs can improve the incumbent, or provide one when none survived.
template<class Evaluate>
[[nodiscard]] inline std::optional<PeakRepairRound> evaluate_peak_repairs(
    const Baseline& baseline,const std::vector<SeedStreamEntry>& stream,
    const SeedScreenResult& screen,const m10_frozen::TargetCost& fixed,
    const SeedPermissions& permissions,double ceiling_db_tp,bool loudness_corrective,
    std::size_t limit,Evaluate&& evaluate,const std::atomic<bool>* cancellation=nullptr) {
    if(!fixed.valid_measured()||screen.cancelled||
       screen.winner.has_value()!=screen.evidence.has_value())return {};
    if(screen.winner&&(*screen.winner>=stream.size()||!stream[*screen.winner].candidate||
       screen.evidence->candidate_identity!=stream[*screen.winner].candidate->candidate_identity||
       !screen.evidence->admissible_diagnostic()))return {};
    auto proposals=plan_peak_repairs(baseline,stream,screen,permissions,ceiling_db_tp,loudness_corrective,limit);
    if(!proposals)return {};
    PeakRepairRound out;
    SeedScreenResult reduced;reduced.evidence=screen.evidence;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    for(std::size_t i=0;i<proposals->size();++i){
        if(stopped()){out.cancelled=true;break;}
        auto& proposal=(*proposals)[i];
        const auto started=std::chrono::steady_clock::now();
        auto evidence=std::invoke(evaluate,proposal.draft);
        const auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now()-started).count();
        SeedScreenEntry trial{i,false,false,{}, {},elapsed};
        if(!stopped()){
            reduce_seed_observation(reduced,proposal.draft,fixed,trial,std::move(evidence),elapsed);
            trial=std::move(reduced.trials.back());
            reduced.trials.pop_back();
        }
        out.attempts.push_back({std::move(proposal),std::move(trial)});
        if(stopped()){out.cancelled=true;break;}
    }
    if(stopped())out.cancelled=true;
    if(!out.cancelled&&reduced.winner){
        out.winner=reduced.winner;out.evidence=std::move(reduced.evidence);
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
