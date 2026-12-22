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
    // V2 search may later refine a measured non-winning combination.
    // These are a nomination and its actual receipt, not a new winner.
    std::optional<std::size_t> tonal_alternate;
    std::optional<NativeDraftQualification> tonal_alternate_evidence;
    // Historical field names above are kept for the host adapter. The
    // nominated route may now be Tonal (0) or Stereo (2).
    std::optional<std::size_t> alternate_domain;
};
[[nodiscard]] inline bool eligible_spectral_complement_alternate(
    const SeedScreenEntry& trial,std::size_t domain,double parent_proximity,double fixed_balanced) noexcept {
    if(!trial.measured||!trial.admissible||!trial.observation||!trial.balanced_target||
       (domain!=0U&&domain!=2U)||!std::isfinite(*trial.balanced_target)||!std::isfinite(parent_proximity)||
       !std::isfinite(fixed_balanced)||*trial.balanced_target>=fixed_balanced)return false;
    const auto value=trial.observation->domain_proximity[domain];
    return value&&std::isfinite(*value)&&*value>0.0&&*value>parent_proximity;
}
[[nodiscard]] inline bool eligible_tonal_complement_alternate(
    const SeedScreenEntry& trial,double parent_tonal,double fixed_balanced) noexcept {
    return eligible_spectral_complement_alternate(trial,0U,parent_tonal,fixed_balanced);
}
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
    const auto fixed_balanced=m10_frozen::balanced_native_target_loss(fixed,fixed);
    if(!fixed_balanced)return {};
    std::array<std::optional<double>,4> parent_proximity{};
    if(weakest_first&&(requested[0]||requested[2])&&screen.winner){
        const auto row=std::find_if(screen.trials.begin(),screen.trials.end(),[&](const auto& t){
            return t.stream_index==*screen.winner;
        });
        if(row!=screen.trials.end()&&row->observation)
            for(const auto domain:{0U,2U})if(requested[domain])
                parent_proximity[domain]=row->observation->domain_proximity[domain];
    }
    auto proposals=plan_seed_complements(baseline,stream,screen,permissions,requested,limit,admit,weakest_first);
    if(!proposals)return {};
    ComplementRound out;
    // At most two temporary exact receipts. Nominate a distinct alternate
    // after the TOTAL reducer has selected its final complement winner.
    std::vector<std::optional<NativeDraftQualification>> alternate_receipts;
    std::vector<std::optional<std::size_t>> alternate_domains;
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
            // Retain at most one exact additional native receipt. The
            // primary reducer and its strict TOTAL decision are unchanged.
            if((parent_proximity[0]||parent_proximity[2])&&evidence){
                reduce_seed_observation(reduced,proposal.draft,fixed,trial,evidence,elapsed);
            }else{
                reduce_seed_observation(reduced,proposal.draft,fixed,trial,std::move(evidence),elapsed);
            }
            trial=std::move(reduced.trials.back());
            reduced.trials.pop_back();
        }
        std::optional<std::size_t> nominated;
        if(!stopped()&&evidence){
            for(const auto domain:{0U,2U})
                if(parent_proximity[domain]&&eligible_spectral_complement_alternate(
                    trial,domain,*parent_proximity[domain],*fixed_balanced)&&
                   (!nominated||*parent_proximity[domain]<*parent_proximity[*nominated]))
                    nominated=domain;
        }
        alternate_domains.push_back(nominated);
        alternate_receipts.push_back(nominated?std::move(evidence):std::nullopt);
        out.attempts.push_back({std::move(proposal),std::move(trial)});
        if(stopped()){out.cancelled=true;break;}
    }
    if(stopped())out.cancelled=true;
    if(!out.cancelled&&reduced.winner) {
        out.winner=reduced.winner;out.evidence=std::move(reduced.evidence);
    }
    if(!out.cancelled){
        for(std::size_t i=0;i<alternate_receipts.size();++i){
            if(!alternate_receipts[i]||!alternate_domains[i]||(out.winner&&*out.winner==i))continue;
            if(out.tonal_alternate&&*out.attempts[i].trial.balanced_target>=
               *out.attempts[*out.tonal_alternate].trial.balanced_target)continue;
            out.tonal_alternate=i;out.tonal_alternate_evidence=std::move(alternate_receipts[i]);
            out.alternate_domain=alternate_domains[i];
        }
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
