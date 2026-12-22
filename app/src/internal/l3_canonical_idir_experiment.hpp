#pragma once
#include "l3_canonical_idir_batch.hpp"
#include "l3_canonical_idir_evidence.hpp"
#include "l3_canonical_idir_ledger.hpp"
#include "l3_canonical_idir_priority.hpp"
#include "l3_canonical_balanced_priorities.hpp"
#include "l3_canonical_pair_cursor.hpp"
#include "l3_canonical_m20_residual_priority.hpp"
#include "l3_canonical_parallel_idir_batch.hpp"
#include "l3_canonical_gain_coupled_proposals.hpp"
#include "l3_canonical_incumbent_preview.hpp"
#include <atomic>
#include <chrono>
#include <functional>
#include <optional>

namespace rgsml::app::l3_automatch::canonical {
struct IDIRExperimentResult final {
    CandidateDraft incumbent;
    NativeDraftQualification evidence;
    IDIRDiagnosticScore score;
    IDIRLedger ledger;
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
// Serial qualification experiment. Each same-center block is completely
// compared before acceptance. Dependent blocks always rebind coordinates
// and residuals from the accepted center. No production budget is changed.
template<class Evaluate>
[[nodiscard]] inline std::optional<IDIRExperimentResult> run_idir_experiment(
    const Baseline& baseline,const CandidateDraft& initial,const NativeDraftQualification& measured,
    const m10_frozen::TargetCost& fixed,const CoordinateInventory& original,
    const IDIRPolicy& policy,Evaluate&& evaluate,const std::atomic<bool>* cancellation=nullptr,
    std::span<const m10_frozen::ExactCacheBytes> previously_attempted={},IncumbentPreview* preview=nullptr,
    const m11_frozen::NativeFixedPopulation* spectral_context=nullptr,
    std::span<const m05m06_real::T01ConfiguredBand> side_grid={},
    const IDIRBatchEvaluator& batch={}) {
    if(!valid_idir_policy(policy)||original.center_identity!=initial.candidate_identity)return {};
    auto current=idir_rebind_inventory(baseline,initial,original);
    if(!current)return {};
    // Verify that the initial inventory was not edited by the caller.
    for(std::size_t i=0;i<current->bindings.size();++i) {
        const auto& a=original.bindings[i];const auto& b=current->bindings[i];
        if(a.initial_physical!=b.initial_physical||a.initial_u!=b.initial_u||
           a.reference_u!=b.reference_u)return {};
    }
    const auto first=idir_diagnostic_score(initial,measured,fixed,original,*current);
    if(!first)return {};
    IDIRExperimentResult out{initial,measured,*first,{}};
    const auto cancelled=[&](){return cancellation&&cancellation->load(std::memory_order_acquire);};
    InteractionMask eligible{};
    for(const auto& item:original.bindings) {
        const auto slot=slot_index(item.request.slot);if(!slot)return {};
        eligible[*slot]=true;
    }
    std::uint32_t eligibleMask=0U;
    for(std::size_t i=0;i<eligible.size();++i)
        if(eligible[i])eligibleMask|=1U<<i;
    out.ledger.eligible_slot_mask=eligibleMask;
    auto pending=eligible;
    PairCursor cursor;
    const bool mixed_spectral=spectral_context&&has_mixed_spectral_gain_coordinates(initial,original);
    if(previously_attempted.size()>m10_frozen::kMaxRenderAnalyzeAttempts)return {};
    std::vector<m10_frozen::ExactCacheBytes> seen{initial.candidate_identity};
    for(const auto& prior:previously_attempted) {
        if(prior.empty())return {};
        if(std::find(seen.begin(),seen.end(),prior)==seen.end())seen.push_back(prior);
    }
    for(std::uint32_t pass=0;pass<policy.max_passes;++pass) {
        if(cancelled()){out.ledger.stop=IDIRStop::cancelled;return out;}
        ++out.ledger.passes;
        const auto step=idir_pass_step(policy,pass);
        const auto passLimit=idir_pass_attempt_limit(policy,pass);
        InteractionMask revisit{};
        bool improved=false,examined_pair=false;
        for(std::size_t block_count=0;block_count<eligible.size();++block_count) {
            if(cancelled()){out.ledger.stop=IDIRStop::cancelled;return out;}
            if(out.ledger.attempts.size()>=policy.max_attempts){
                out.ledger.stop=IDIRStop::budget_exhausted;return out;
            }
            if(out.ledger.attempts.size()>=passLimit)break;
            const auto ranks=policy.balanced_residual_priority?
                balanced_idir_priorities(out.evidence.residuals,fixed,out.evidence.target,pending):
                idir_priorities(out.evidence.residuals,pending);
            if(!ranks)return {};
            if(ranks->empty())break;
            auto block=ranks->front().slot;
            std::optional<std::size_t> focused_domain;
            // V2 only: start each pass with the weakest reachable
            // measured corrective domain. A domain without a residual
            // route cannot consume the opportunity of the next one.
            // Subsequent blocks retain the balanced residual order.
            if(spectral_context&&policy.balanced_residual_priority&&block_count==0U){
                const auto proximity=summarize_attempt(out.evidence).domain_proximity;
                const auto weak=weakest_reachable_idir_domain(out.evidence.residuals,fixed,
                    out.evidence.target,pending,proximity);
                if(weak){
                    block=weak->slot;focused_domain=weak->domain;
                }
            }
            if(policy.reserve_second_pass&&policy.gain_coupled_second_pass&&pass>0U&&eligible[0]&&
               policy.max_attempts-out.ledger.attempts.size()>=4U){
                const auto coupled=std::find_if(ranks->begin(),ranks->end(),[](const auto& rank){
                    return rank.slot!=Slot::input_gain&&rank.slot!=Slot::p2;
                });
                // A mixed PEQ can address the weakest spectral domain
                // directly. Do not replace that measured route with a
                // different DSP solely because a factorial block is due.
                if(coupled!=ranks->end()&&!(mixed_spectral&&block==Slot::peq&&
                    focused_domain&&(*focused_domain==0U||*focused_domain==2U))){
                    if(block!=coupled->slot)focused_domain.reset();
                    block=coupled->slot;
                }
            }
            // The alternate already owns measured spectral correction.
            // First test loudness recovery at that unchanged PEQ; on the
            // subsequent fine pass, prioritize authenticated Tonal residuals.
            if(spectral_context&&policy.tonal_alternate_gain_first&&block_count==0U){
                const auto proximity=summarize_attempt(out.evidence).domain_proximity;
                const auto focus=policy.alternate_focus_domain;
                if(pass==0U&&fixed.domain_loss[3]&&proximity[focus]&&
                   std::isfinite(*proximity[focus])&&*proximity[focus]>0.0&&
                   domain_idir_slot(out.evidence.residuals,fixed,out.evidence.target,pending,3U)&&pending[0]){
                    block=Slot::input_gain;focused_domain=3U;
                }else if(pass>0U){
                    const auto spectral=domain_idir_slot(out.evidence.residuals,fixed,out.evidence.target,pending,focus);
                    if(spectral){block=*spectral;focused_domain=focus;}
                }
            }
            const auto index=slot_index(block);if(!index)return {};
            pending[*index]=false;
            current=idir_rebind_inventory(baseline,out.incumbent,original);
            if(!current)return {};
            const auto remaining=static_cast<std::size_t>(passLimit)-out.ledger.attempts.size();
            std::optional<std::vector<CandidateDraft>> drafts;
            bool gain_coupled=false,m20_guided=false,m20_vector=false;
            if(policy.coordinate_pair_blocks) {
                if(policy.gain_coupled_second_pass&&pass>0U&&eligible[0]&&
                   block!=Slot::input_gain&&block!=Slot::p2&&remaining>=1U) {
                    std::vector<std::size_t> preferred;
                    bool spectralPriority=false;
                    if(spectral_context&&(block==Slot::peq||block==Slot::dynamic_eq)){
                        const auto losses=m20_tonal_losses(*spectral_context,out.evidence,fixed,block,side_grid);
                        preferred=m20_domain_probe_order(out.incumbent,*current,losses,block,focused_domain,&spectralPriority);
                    }
                    // Fresh measured priorities outrank a stale positional
                    // cursor. Unchanged or absent spectral evidence keeps
                    // the original deterministic traversal.
                    auto joint=next_gain_coupled_block(baseline,out.incumbent,*current,
                        block,step,spectralPriority?0U:cursor.next[*index],remaining,seen,
                        spectralPriority?std::span<const std::size_t>{preferred}:std::span<const std::size_t>{});
                    if(!joint)return {};
                    out.ledger.coupled_blocks_proposed+=joint->proposed_blocks;
                    if(!joint->drafts.empty()) {
                        cursor.next[*index]=joint->next_position;
                        drafts=std::move(joint->drafts);gain_coupled=true;
                        ++out.ledger.coupled_blocks_dispatched;
                    }
                }
                // Fall back to an entire ordinary pair if no complete
                // novel joint block fits; never dispatch a partial block.
                if(!drafts) {
                    std::vector<std::size_t> preferred;
                    if(spectral_context&&(block==Slot::peq||block==Slot::dynamic_eq)){
                        const auto losses=m20_tonal_losses(*spectral_context,out.evidence,fixed,block,side_grid);
                        preferred=m20_domain_probe_order(out.incumbent,*current,losses,block,focused_domain,&m20_guided);
                    }
                    // One experimental two/three-band direction pair in the
                    // first Tonal-focused block. Keep the same render allowance;
                    // retain ordinary coordinate search on later passes.
                    if(spectral_context&&focused_domain==0U&&block==Slot::peq&&pass==0U&&remaining>=2U){
                        const auto losses=m20_tonal_losses(*spectral_context,out.evidence,fixed,block,side_grid);
                        auto vector=m20_tonal_vector_pair(baseline,out.incumbent,*current,losses,step,seen);
                        if(vector.size()==2U){drafts=std::move(vector);m20_guided=true;m20_vector=true;}
                    }
                    if(!drafts){
                        const auto probe_step=policy.tonal_alternate_gain_first&&block==Slot::peq&&pass==0U?step*0.5:step;
                        if(mixed_spectral&&block==Slot::peq&&m20_guided&&focused_domain&&
                           (*focused_domain==0U||*focused_domain==2U))cursor.next[*index]=0U;
                        auto work=next_slot_pair(baseline,out.incumbent,*current,block,probe_step,cursor,seen,preferred);
                        if(!work)return {};
                        drafts=std::move(work->drafts);
                    }
                }
                examined_pair=examined_pair||!drafts->empty();
            }else drafts=idir_decode_block(baseline,out.incumbent,*current,block,step,remaining,seen);
            if(!drafts)return {};
            if(drafts->size()>remaining){
                // A reserved second-pass allowance is not global budget
                // exhaustion. Never dispatch a partial same-center block.
                if(passLimit<policy.max_attempts)break;
                out.ledger.stop=IDIRStop::budget_exhausted;return out;
            }
            std::optional<CandidateDraft> best_draft;
            std::optional<NativeDraftQualification> best_evidence;
            auto best_score=out.score;
            std::size_t best_index=0U;
            std::optional<JoinedIDIRBatch> joined;
            if(batch&&drafts->size()>1U){
                joined=batch(*drafts);
                if(cancelled()){out.ledger.stop=IDIRStop::cancelled;return out;}
                if(!joined||joined->observations.size()!=drafts->size())return {};
                ++out.ledger.joined_blocks;
                out.ledger.joined_attempts+=drafts->size();
                out.ledger.companion_completed+=joined->companion_completed;
                out.ledger.serial_fallbacks+=joined->serial_fallbacks;
            }
            std::size_t joined_index=0U;
            for(const auto& trial:*drafts) {
                if(cancelled()){out.ledger.stop=IDIRStop::cancelled;return out;}
                seen.push_back(trial.candidate_identity);
                out.ledger.attempts.push_back({block,out.incumbent.candidate_identity,trial.candidate_identity});
                auto& event=out.ledger.attempts.back();
                event.gain_coupled=gain_coupled;
                event.m20_guided=m20_guided;
                event.m20_vector=m20_vector;
                event.pass_index=pass;
                std::optional<NativeDraftQualification> observation;
                if(joined){
                    auto& item=joined->observations[joined_index++];
                    observation=std::move(item.evidence);event.elapsed_us=item.elapsed_us;
                }else{
                    const auto trial_started=std::chrono::steady_clock::now();
                    observation=std::invoke(evaluate,trial);
                    event.elapsed_us=std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now()-trial_started).count();
                }
                if(cancelled()){out.ledger.stop=IDIRStop::cancelled;return out;}
                if(!observation||observation->candidate_identity!=trial.candidate_identity)continue;
                event.measured=observation->target.valid_measured();
                event.observation=summarize_attempt(*observation);
                const auto trial_inventory=idir_rebind_inventory(baseline,trial,original);
                if(!trial_inventory)continue;
                const auto score=idir_diagnostic_score(trial,*observation,fixed,original,*trial_inventory);
                if(!score)continue;
                event.admissible=true;
                if(idir_strict_improvement(best_score,*score,policy.minimum_improvement)) {
                    best_draft=trial;best_evidence=*observation;best_score=*score;
                    best_index=out.ledger.attempts.size()-1U;
                }
            }
            if(cancelled()){out.ledger.stop=IDIRStop::cancelled;return out;}
            if(best_draft&&best_evidence) {
                out.incumbent=std::move(*best_draft);out.evidence=std::move(*best_evidence);
                out.score=best_score;out.ledger.attempts[best_index].accepted=true;improved=true;
                if(preview&&!cancelled())preview->publish(out.evidence,fixed,PreviewPhase::idir);
                auto neighbours=idir_revisit_mask(block);
                if(gain_coupled) {
                    const auto gain_neighbours=idir_revisit_mask(Slot::input_gain);
                    for(std::size_t i=0;i<neighbours.size();++i)neighbours[i]=neighbours[i]||gain_neighbours[i];
                }
                for(std::size_t i=0;i<revisit.size();++i)revisit[i]=revisit[i]||(eligible[i]&&neighbours[i]);
            }
        }
        // A single unsuccessful coordinate pair is not convergence of a
        // multi-coordinate DSP. Permit another bounded sweep; report the
        // pass limit rather than claim exhaustive convergence.
        if(!improved&&(!policy.coordinate_pair_blocks||!examined_pair)&&
           !(policy.finer_second_pass&&pass==0U&&policy.max_passes>1U)){
            out.ledger.stop=IDIRStop::converged;return out;
        }
        pending=(policy.coordinate_pair_blocks||(policy.finer_second_pass&&pass==0U))?eligible:revisit;
    }
    out.ledger.stop=out.ledger.attempts.size()>=policy.max_attempts?IDIRStop::budget_exhausted:IDIRStop::pass_limit;
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
