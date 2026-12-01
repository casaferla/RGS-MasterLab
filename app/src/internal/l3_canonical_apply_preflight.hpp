#pragma once
#include "l3_canonical_candidate_draft.hpp"
namespace rgsml::app::l3_automatch::canonical {
// Pure preflight only. This cannot attest project/session, source,
// reference, numerical results or owner epoch and never commits anything.
[[nodiscard]] inline bool exact_draft_current(const Baseline& baseline,
    const CandidateDraft& candidate,const dsp::ProcessingChain& live,
    std::span<const dsp::ModuleExecutionBinding> live_bindings) {
    if(!baseline.registry||candidate.registry!=baseline.registry||
       !baseline.matches(live,live_bindings)||
       !baseline.matches(baseline.chain,baseline.bindings)||
       candidate.baseline_identity!=baseline.graph_identity||
       baseline.chain.revision()==(std::numeric_limits<std::uint64_t>::max)()||
       candidate.chain.revision()!=baseline.chain.revision()+1U||
       !inspect(candidate.chain,candidate.bindings).usable())return false;
    const auto prior=baseline.chain.instances(),after=candidate.chain.instances();
    const auto prior_inventory=inspect(baseline.chain,baseline.bindings);
    const auto after_inventory=inspect(candidate.chain,candidate.bindings);
    if(!prior_inventory.usable()||prior_inventory.has_p2()!=after_inventory.has_p2()||prior.size()!=after.size())return false;
    bool changed=false;
    for(std::size_t i=0;i<prior.size();++i){
        auto expected=prior[i];
        expected.set_user_bypass(after[i].user_bypass());
        if(expected!=after[i])return false;
        const bool slot_changed=prior[i]!=after[i]||baseline.bindings[i]!=candidate.bindings[i];
        if(slot_changed&&!baseline.registry->create_module(after[i].module_type_id(),candidate.bindings[i].parameters))return false;
        changed|=slot_changed;
        if(!prior[i].enabled()||prior[i].controller_suspended()||prior[i].domain_suspended()){
            if(prior[i]!=after[i]||baseline.bindings[i]!=candidate.bindings[i])return false;
        }
    }
    if(!changed)return false;
    if(prior_inventory.has_p2()) {
        const auto& p=std::get<dsp::StreamingTruePeakLimiterParameters>(baseline.bindings.back().parameters);
        const auto& q=std::get<dsp::StreamingTruePeakLimiterParameters>(candidate.bindings.back().parameters);
        if(p.ceiling_db_tp()!=q.ceiling_db_tp()||p.margin_percent()!=q.margin_percent())return false;
    }
    const auto actual=m10_frozen::exact_native_graph_content(candidate.chain,candidate.bindings,*baseline.registry);
    return actual&&*actual==candidate.candidate_identity;
}
} // namespace rgsml::app::l3_automatch::canonical
