#pragma once
#include "l3_canonical_engine_seed_contract.hpp"
#include "l3_canonical_direct_endpoint_scope.hpp"
#include "l3_canonical_coordinate_decode.hpp"

namespace rgsml::app::l3_automatch::canonical {
// V2 research primitive, not registered/default Product dispatch.
// A bypassed ordinary instance may become an explicitly measured
// alternative; retain identity, ceiling, margin and all unrelated payloads.
// No live state mutation or qualification authority is granted here.
[[nodiscard]] inline std::optional<MixedOrdinarySeedStream> build_v2_activation_seeds(
    const EngineSeedRequest& request,const std::atomic<bool>* cancellation=nullptr) {
    if(!valid_search_budget(request.budget)||!request.permissions.allow_existing_activation||
       !request.baseline.inventory.usable()||
       !request.baseline.matches(request.baseline.chain,request.baseline.bindings))return {};
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const auto& base=request.baseline;
    const auto allowed=direct_endpoint_permissions(request.permissions,request.corrective);
    MixedOrdinarySeedStream out;
    std::vector<AnchoredOrdinarySeed> centers;
    const auto make=[&](const CandidateDraft& draft)->std::optional<AnchoredOrdinarySeed>{
        if(!direct_endpoint_candidate_permitted(base,draft,allowed,request.corrective))return {};
        const auto inventory=seed_strength_coordinates(base,draft,request.sample_rate,allowed,
            request.p2_policy,request.corrective[3]);
        if(!inventory)return {};
        return AnchoredOrdinarySeed{{{},SeedDisposition::ready,draft},*inventory};
    };
    const auto append=[&](const AnchoredOrdinarySeed& proposal){
        if(out.entries.size()>=request.budget.seed_attempts)return;
        if(std::any_of(out.entries.begin(),out.entries.end(),[&](const auto& entry){
            return entry.candidate->candidate_identity==proposal.entry.candidate->candidate_identity;
        }))return;
        out.entries.push_back(proposal.entry);out.anchors.push_back(proposal.anchor);++out.existing;
    };
    const auto nodes=base.chain.instances();
    // Give each legal inactive instance one initial hypothesis before
    // spending the remaining cap on amplitude or coupled probes.
    for(std::size_t i=0;i<nodes.size();++i){
        if(stopped())return {};
        const auto& node=nodes[i];
        const auto slot=slot_for_type(node.module_type_id());
        if(!slot)return {};
        const auto k=*slot_index(*slot);
        if(!node.user_bypass()||!node.enabled()||node.controller_suspended()||
           node.domain_suspended()||!allowed.allow_activation[k]||
           !allowed.allow_payload_change[k])continue;
        const SlotEdit activate{*slot,node.instance_id(),base.bindings[i].parameters,false};
        const auto draft=draft_by_instance(base,std::span<const SlotEdit>{&activate,1});
        if(!draft)continue;
        const auto proposal=make(*draft);
        if(proposal){centers.push_back(*proposal);append(*proposal);}
    }
    const auto step=request.budget.refinement.step;
    // A gain/P2 probe can change both strengths within one same-size
    // graph. It retains the user's terminal ceiling and margin.
    for(const auto& center:centers){
        if(stopped())return {};
        if(out.entries.size()>=request.budget.seed_attempts)break;
        const auto& coordinates=center.anchor.bindings;
        std::optional<std::size_t> p2,gain;
        std::vector<double> u;u.reserve(coordinates.size());
        for(std::size_t i=0;i<coordinates.size();++i){
            u.push_back(coordinates[i].initial_u);
            if(coordinates[i].request.slot==Slot::p2)p2=i;
            if(coordinates[i].request.slot==Slot::input_gain&&!gain)gain=i;
        }
        if(!p2||!gain)continue;
        const auto up=[&](std::size_t i){u[i]=std::clamp(u[i]+step,0.0,1.0);};
        up(*p2);up(*gain);
        const auto candidate=decode_coordinates(base,*center.entry.candidate,center.anchor,u);
        if(candidate)if(const auto proposal=make(*candidate))append(*proposal);
    }
    for(std::size_t axis=0;axis<m10_frozen::kMaxActiveCoordinates;++axis){
        for(const auto& center:centers){
            if(stopped())return {};
            if(out.entries.size()>=request.budget.seed_attempts)return out;
            if(axis>=center.anchor.bindings.size())continue;
            for(double direction:{1.0,-1.0}){
                if(out.entries.size()>=request.budget.seed_attempts)break;
                std::vector<double> u;
                for(const auto& c:center.anchor.bindings)u.push_back(c.initial_u);
                const auto next=std::clamp(u[axis]+direction*step,0.0,1.0);
                if(next==u[axis])continue;
                u[axis]=next;
                const auto candidate=decode_coordinates(base,*center.entry.candidate,center.anchor,u);
                if(candidate)if(const auto proposal=make(*candidate))append(*proposal);
            }
        }
    }
    if(stopped())return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
