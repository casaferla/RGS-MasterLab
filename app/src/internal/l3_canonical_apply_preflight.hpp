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
       candidate.chain.context()!=baseline.chain.context())return false;
    const auto prior=baseline.chain.instances(),after=candidate.chain.instances();
    if(prior.size()!=after.size()||baseline.bindings.size()!=prior.size()||
       candidate.bindings.size()!=after.size())return false;
    auto prior_inventory=inspect(baseline.chain,baseline.bindings);
    auto after_inventory=inspect(candidate.chain,candidate.bindings);
    if(!prior_inventory.usable()){
        if(!baseline.inventory.usable())return false;
        std::array<std::optional<dsp::ModuleInstanceId>,7> primary{};
        for(std::size_t k=0;k<primary.size();++k)if(baseline.inventory.positions[k]){
            const auto i=*baseline.inventory.positions[k];
            if(i>=prior.size())return false;
            primary[k]=prior[i].instance_id();
        }
        const auto before=capture_additive_baseline(baseline.registry,baseline.chain,baseline.bindings,primary,baseline.native_mbeq);
        const auto next=capture_additive_baseline(baseline.registry,candidate.chain,candidate.bindings,primary,baseline.native_mbeq);
        if(!before||!next||before->inventory.positions!=baseline.inventory.positions)return false;
        prior_inventory=before->inventory;
        after_inventory=next->inventory;
    }
    if(!after_inventory.usable()||prior_inventory.positions!=after_inventory.positions)return false;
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
