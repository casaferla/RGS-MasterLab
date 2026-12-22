#pragma once
#include "l3_canonical_pair_decode.hpp"
#include "l3_canonical_coordinate_priority.hpp"

namespace rgsml::app::l3_automatch::canonical {
// A small same-center factorial probe: both signs of one ordinary
// coordinate and both signs of the existing Input Gain. There is no
// assumed gain compensation law for nonlinear processors. All surviving
// exact drafts must be independently measured and compared together.
[[nodiscard]] inline std::optional<std::vector<CandidateDraft>> gain_coupled_proposals(
    const Baseline& baseline,const CandidateDraft& center,const CoordinateInventory& inventory,
    std::size_t target_index,double step,const std::vector<m10_frozen::ExactCacheBytes>& seen) {
    using F=m09_frozen::NativeField;
    if(target_index>=inventory.bindings.size()||inventory.center_identity!=center.candidate_identity||
       !std::isfinite(step)||step<=0.0||step>0.25||
       inventory.bindings[target_index].request.slot==Slot::input_gain||
       inventory.bindings[target_index].request.slot==Slot::p2)return {};
    std::vector<double> values;
    std::optional<std::size_t> gain_index,primary_gain_index;
    std::size_t gain_count=0U;
    const auto primary=baseline.inventory.positions[0];
    if(!primary||*primary>=baseline.chain.instances().size())return {};
    const auto primary_id=baseline.chain.instances()[*primary].instance_id();
    for(std::size_t i=0;i<inventory.bindings.size();++i) {
        const auto& c=inventory.bindings[i];
        values.push_back(c.initial_u);
        if(c.request.slot==Slot::input_gain&&c.request.field==F::gain_db) {
            ++gain_count;
            if(!gain_index)gain_index=i;
            if(c.request.instance==primary_id)primary_gain_index=i;
        }
    }
    const auto exact=decode_coordinates(baseline,center,inventory,values);
    if(!exact||exact->candidate_identity!=center.candidate_identity)return {};
    std::vector<CandidateDraft> out;
    // Keep the historical single-gain block. With multiple gains use the
    // persisted primary identity, not whichever coordinate was emitted first.
    // If it is not eligible, ordinary independent IDIR pairs remain available.
    if(gain_count>1U)gain_index=primary_gain_index;
    if(!gain_index)return out;
    // At most 0.75 dB of input gain per joint probe, even in a coarse pass.
    const auto& g=inventory.bindings[*gain_index];
    const auto gain_delta=(std::min)(0.75,step*(g.transform.upper()-g.transform.lower()));
    for(double target_sign:{-1.0,1.0})for(double gain_sign:{-1.0,1.0}) {
        auto u=values;
        u[target_index]+=target_sign*step;
        const auto normalized=g.transform.to_normalized(g.initial_physical+gain_sign*gain_delta);
        if(u[target_index]<0.0||u[target_index]>1.0||u[target_index]==values[target_index]||
           !normalized||*normalized==values[*gain_index])continue;
        u[*gain_index]=*normalized;
        auto draft=decode_coordinates(baseline,center,inventory,u);
        if(!draft||draft->candidate_identity==center.candidate_identity||
           std::find(seen.begin(),seen.end(),draft->candidate_identity)!=seen.end()||
           std::any_of(out.begin(),out.end(),[&](const auto& d){return d.candidate_identity==draft->candidate_identity;}))continue;
        out.push_back(std::move(*draft));
    }
    return out;
}
// A novel joint graph does not require a novel ordinary one-coordinate
// graph. Traverse the legal coordinates in deterministic cursor order.
struct GainCoupledWork final {
    std::vector<CandidateDraft> drafts;
    std::size_t next_position{};
    std::size_t proposed_blocks{};
};
[[nodiscard]] inline std::optional<GainCoupledWork> next_gain_coupled_block(
    const Baseline& baseline,const CandidateDraft& center,const CoordinateInventory& inventory,
    Slot block,double step,std::size_t start_position,std::size_t remaining,
    const std::vector<m10_frozen::ExactCacheBytes>& seen,
    std::span<const std::size_t> preferred={}) {
    if(block==Slot::input_gain||block==Slot::p2)return {};
    auto ordered=ordered_slot_coordinates(inventory,block);
    if(!preferred.empty()){
        if(preferred.size()!=ordered.size()||
           !std::is_permutation(preferred.begin(),preferred.end(),ordered.begin(),ordered.end()))return {};
        ordered.assign(preferred.begin(),preferred.end());
    }
    GainCoupledWork out;out.next_position=start_position;
    if(ordered.empty())return out;
    for(std::size_t n=0;n<ordered.size();++n) {
        const auto position=(start_position%ordered.size()+n)%ordered.size();
        auto joint=gain_coupled_proposals(baseline,center,inventory,ordered[position],step,seen);
        if(!joint)return {};
        if(joint->empty())continue;
        ++out.proposed_blocks;
        if(joint->size()>remaining)continue;
        out.drafts=std::move(*joint);
        out.next_position=(position+1U)%ordered.size();
        break;
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
