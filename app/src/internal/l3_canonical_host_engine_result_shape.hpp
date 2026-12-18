#pragma once
#include "l3_canonical_search_experiment.hpp"

namespace rgsml::app::l3_automatch::canonical {
// A strategy result is diagnostic data, never trusted authority. Before
// the host indexes the seed stream or dereferences optional observations,
// independently check shape, budget, identity and anchor continuity.
// Exact owner/ticket/context and fresh M13 are still separate host gates.
[[nodiscard]] inline bool valid_host_engine_result_shape(
    const SearchExperiment& result,const std::vector<SeedStreamEntry>& stream,
    const SearchBudget& budget) {
    if(result.host_strategy_proposal) {
        const auto& proposal=*result.host_strategy_proposal;
        if(!valid_search_budget(budget)||
           result.qualification_attempts>budget.total_attempts-budget.reserved_fresh_attempts||
           result.screen.trials.size()>budget.seed_attempts||
           result.screen.winner.has_value()!=result.screen.evidence.has_value()||
           !result.screen.winner||*result.screen.winner>=stream.size()||
           !stream[*result.screen.winner].candidate||
           proposal.anchor.candidate_identity!=stream[*result.screen.winner].candidate->candidate_identity||
           proposal.anchor_ticket.empty()||proposal.candidate_ticket.empty()||
           proposal.candidate.candidate_identity.empty()||
           proposal.coordinates.center_identity!=proposal.anchor.candidate_identity||
           result.refinement||result.original_anchor||result.refinement_seed||
           result.refinement_evidence)return false;
        for(std::size_t i=0;i<result.screen.trials.size();++i) {
            const auto& trial=result.screen.trials[i];
            if(trial.stream_index>=stream.size()||!stream[trial.stream_index].candidate||
               (trial.admissible&&!trial.measured))return false;
            for(std::size_t j=0;j<i;++j)
                if(result.screen.trials[j].stream_index==trial.stream_index)return false;
        }
        const auto& anchor_evidence=*result.screen.evidence;
        return proposal.anchor_ticket==anchor_evidence.ticket&&
            proposal.anchor.candidate_identity==anchor_evidence.candidate_identity&&
            anchor_evidence.pass==QualificationPass::candidate&&anchor_evidence.admissible_diagnostic()&&
            std::any_of(result.screen.trials.begin(),result.screen.trials.end(),[&](const auto& trial){
                return trial.stream_index==*result.screen.winner&&trial.admissible;
            });
    }
    if(!valid_search_budget(budget)||
       result.qualification_attempts>budget.total_attempts-budget.reserved_fresh_attempts||
       result.screen.trials.size()>budget.seed_attempts||
       result.screen.winner.has_value()!=result.screen.evidence.has_value()||
       result.refinement_seed.has_value()!=result.refinement_evidence.has_value()||
       result.refinement.has_value()!=result.original_anchor.has_value())return false;
    for(std::size_t i=0;i<result.screen.trials.size();++i) {
        const auto& trial=result.screen.trials[i];
        if(trial.stream_index>=stream.size()||!stream[trial.stream_index].candidate||
           (trial.admissible&&!trial.measured))return false;
        for(std::size_t j=0;j<i;++j)
            if(result.screen.trials[j].stream_index==trial.stream_index)return false;
    }
    const auto evidence_matches=[](const CandidateDraft& draft,const NativeDraftQualification& evidence){
        return !draft.candidate_identity.empty()&&draft.candidate_identity==evidence.candidate_identity&&
            !evidence.ticket.empty()&&evidence.pass==QualificationPass::candidate&&evidence.admissible_diagnostic();
    };
    if(result.screen.winner) {
        const auto i=*result.screen.winner;
        if(i>=stream.size()||!stream[i].candidate||
           !evidence_matches(*stream[i].candidate,*result.screen.evidence)||
           std::none_of(result.screen.trials.begin(),result.screen.trials.end(),[&](const auto& t){
               return t.stream_index==i&&t.admissible;
           }))return false;
    }
    if(result.refinement_seed&&!evidence_matches(*result.refinement_seed,*result.refinement_evidence))return false;
    const auto repairs=result.mbeq_repairs?result.mbeq_repairs->attempts.size():0U;
    if(repairs>budget.mbeq_repair_attempts)return false;
    if(result.mbeq_repairs){
        const auto& round=*result.mbeq_repairs;
        if(round.cancelled||round.winner.has_value()!=round.evidence.has_value())return false;
        for(std::size_t i=0;i<round.attempts.size();++i){
            const auto& item=round.attempts[i];const auto& p=item.proposal;
            if(p.parent_index>=stream.size()||!stream[p.parent_index].candidate||
               item.trial.stream_index!=i||(item.trial.admissible&&!item.trial.measured)||
               (p.strength!=0.5&&p.strength!=0.25)||p.anchor.center_identity!=p.draft.candidate_identity||
               p.draft.candidate_identity.empty()||
               std::none_of(result.screen.trials.begin(),result.screen.trials.end(),[&](const auto& t){
                   return t.stream_index==p.parent_index&&t.measured&&!t.admissible&&t.observation&&
                       t.observation->native_population_current&&
                       (!t.observation->peak_pass||!t.observation->protected_pass||!t.observation->stereo_pass);
               }))return false;
            for(const auto& seed:stream)if(seed.candidate&&
                seed.candidate->candidate_identity==p.draft.candidate_identity)return false;
            for(std::size_t j=0;j<i;++j)if(round.attempts[j].proposal.draft.candidate_identity==p.draft.candidate_identity)return false;
        }
        if(round.winner&&(*round.winner>=repairs||!round.attempts[*round.winner].trial.admissible||
            !evidence_matches(round.attempts[*round.winner].proposal.draft,*round.evidence)))return false;
    }
    const auto complements=result.complements?result.complements->attempts.size():0U;
    const auto peak=result.peak_repairs?result.peak_repairs->attempts.size():0U;
    const auto gain=result.tonal_gain?result.tonal_gain->attempts.size():0U;
    if((budget.mbeq_repair_attempts||result.mbeq_repairs)&&!result.cancelled&&
       result.qualification_attempts!=result.screen.trials.size()+complements+peak+gain+repairs+
       result.refinement_attempts())return false;
    if(result.tonal_alternate_selected&&!result.discarded_refinement)return false;
    if(result.complements){
        const auto& c=*result.complements;
        if(c.tonal_alternate.has_value()!=c.alternate_domain.has_value()||
           c.tonal_alternate.has_value()!=c.tonal_alternate_evidence.has_value())return false;
        if(c.alternate_domain&&(*c.alternate_domain!=0U&&*c.alternate_domain!=2U))return false;
        if(c.tonal_alternate&&(*c.tonal_alternate>=c.attempts.size()||
           (c.winner&&*c.winner==*c.tonal_alternate)))return false;
    }
    if(result.discarded_refinement){
        if(!result.refinement||!result.complements||!result.complements->tonal_alternate||
           !result.discarded_refinement->reconciled()||
           result.discarded_refinement->stop==IDIRStop::cancelled||
           result.refinement_attempts()>budget.refinement.max_attempts)return false;
        const auto i=*result.complements->tonal_alternate;
        if(i>=result.complements->attempts.size()||
           !result.complements->tonal_alternate_evidence||
           !evidence_matches(result.complements->attempts[i].proposal.draft,*result.complements->tonal_alternate_evidence))return false;
        if(result.tonal_alternate_selected&&(!result.refinement_seed||
           result.refinement_seed->candidate_identity!=result.complements->attempts[i].proposal.draft.candidate_identity))return false;
        for(const auto& attempted:result.discarded_refinement->attempts)
            if(std::any_of(result.refinement->ledger.attempts.begin(),result.refinement->ledger.attempts.end(),
                [&](const auto& kept){return attempted.trial_identity==kept.trial_identity;}))return false;
        if(result.qualification_attempts!=result.screen.trials.size()+result.complements->attempts.size()+repairs+
            result.refinement_attempts())return false;
    }
    if(!result.refinement)return true;
    if(!result.refinement_seed&&!result.screen.winner)return false;
    const auto& seed=result.refinement_seed?*result.refinement_seed:*stream[*result.screen.winner].candidate;
    const auto& refined=*result.refinement;
    return result.original_anchor->center_identity==seed.candidate_identity&&
        evidence_matches(refined.incumbent,refined.evidence)&&refined.ledger.reconciled();
}
} // namespace rgsml::app::l3_automatch::canonical
