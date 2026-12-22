#pragma once
#include "l3_canonical_engine_seed_contract.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Independent host check of strategy output before any trial or indexing.
// Actual graph permissions are rechecked by the native evaluator and
// the final proposal's anchor is reconstructed by HostFinalAssessment.
[[nodiscard]] inline bool valid_host_seed_output(const EngineSeedRequest& request,
    const MixedOrdinarySeedStream& stream) {
    if(!valid_search_budget(request.budget)||stream.entries.size()!=stream.anchors.size()||
       stream.entries.size()>request.budget.seed_attempts||stream.existing>stream.entries.size()||
       stream.additive!=stream.entries.size()-stream.existing)return false;
    std::size_t existing=0U,additive=0U;
    for(std::size_t i=0;i<stream.entries.size();++i) {
        const auto& entry=stream.entries[i];
        if(entry.disposition!=SeedDisposition::ready||!entry.candidate||
           entry.candidate->candidate_identity.empty()||
           entry.candidate->baseline_identity!=request.baseline.graph_identity||
           entry.candidate->registry!=request.baseline.registry||
           stream.anchors[i].center_identity!=entry.candidate->candidate_identity||
           stream.anchors[i].sample_rate!=request.sample_rate||
           stream.anchors[i].bindings.empty())return false;
        for(std::size_t j=0;j<i;++j)
            if(stream.entries[j].candidate->candidate_identity==entry.candidate->candidate_identity)return false;
        const auto n=entry.candidate->chain.instances().size();
        const auto base=request.baseline.chain.instances().size();
        if(n<base)return false;
        if(n==base)++existing;else ++additive;
    }
    return existing==stream.existing&&additive==stream.additive;
}
} // namespace rgsml::app::l3_automatch::canonical
