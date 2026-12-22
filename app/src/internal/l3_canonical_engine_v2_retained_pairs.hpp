#pragma once
#include "l3_canonical_engine_seed_contract.hpp"
#include "l3_canonical_direct_endpoint_scope.hpp"
#include "l3_canonical_seed_coordinate_requests.hpp"
#include "l3_canonical_host_seed_output.hpp"

namespace rgsml::app::l3_automatch::canonical {
// A combined retained-graph hypothesis is a new candidate, never the
// sum of individual scores. Disjoint instance edits only, against the
// same immutable baseline. No mixed edit/add topology authority here.
[[nodiscard]] inline std::optional<AnchoredOrdinarySeed> build_v2_retained_pair(
    const EngineSeedRequest& request,const CandidateDraft& first,const CandidateDraft& second) {
    const auto& base=request.baseline;
    if(!valid_search_budget(request.budget)||
       first.chain.instances().size()!=base.chain.instances().size()||
       second.chain.instances().size()!=base.chain.instances().size())return {};
    const auto allowed=direct_endpoint_permissions(request.permissions,request.corrective);
    if(!direct_endpoint_candidate_permitted(base,first,allowed,request.corrective)||
       !direct_endpoint_candidate_permitted(base,second,allowed,request.corrective))return {};
    const auto left=draft_delta(base,first),right=draft_delta(base,second);
    if(!left||!right)return {};
    std::vector<SlotEdit> edits;
    for(const auto& item:*left)edits.push_back({item.slot,item.instance,item.after,item.next_bypass});
    for(const auto& item:*right){
        if(std::any_of(edits.begin(),edits.end(),[&](const auto& edit){return edit.instance==item.instance;}))return {};
        edits.push_back({item.slot,item.instance,item.after,item.next_bypass});
    }
    const auto draft=draft_by_instance(base,edits);
    if(!draft||!direct_endpoint_candidate_permitted(base,*draft,allowed,request.corrective))return {};
    // Recheck all new band identities against project ownership as well
    // as baseline and cross-instance collisions.
    const auto protectedIds=seed_protected_ids(base,request.project_ids);
    if(!protectedIds)return {};
    for(const auto& item:edits){
        const auto check=[&](core::Uuid band){
            if(std::find(protectedIds->begin(),protectedIds->end(),band)==protectedIds->end())return true;
            const auto prior=std::find_if(base.bindings.begin(),base.bindings.end(),
                [&](const auto& binding){return binding.instance_id==item.instance;});
            if(prior==base.bindings.end())return false;
            if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&prior->parameters))
                return std::any_of(eq->bands().begin(),eq->bands().end(),[&](const auto& existing){return existing.band_id()==band;});
            if(const auto* eq=std::get_if<dsp::DynamicEqParameters>(&prior->parameters))
                return std::any_of(eq->bands().begin(),eq->bands().end(),[&](const auto& existing){return existing.spec().band_id==band;});
            return false;
        };
        if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&item.payload))
            for(const auto& band:eq->bands())if(!check(band.band_id()))return {};
        if(const auto* eq=std::get_if<dsp::DynamicEqParameters>(&item.payload))
            for(const auto& band:eq->bands())if(!check(band.spec().band_id))return {};
    }
    const auto anchor=seed_strength_coordinates(base,*draft,request.sample_rate,allowed,
        request.p2_policy,request.corrective[3]);
    if(!anchor)return {};
    return AnchoredOrdinarySeed{{{},SeedDisposition::ready,*draft},*anchor};
}
// Pair alternatives consume the same seed budget as ordinary candidates.
// Bound construction separately from rendering, and avoid spending the
// entire screen on combinations before measuring the original hypotheses.
[[nodiscard]] inline std::optional<MixedOrdinarySeedStream> build_v2_retained_pair_seeds(
    const EngineSeedRequest& request,const MixedOrdinarySeedStream& reuse,
    const MixedOrdinarySeedStream& activation,const MixedOrdinarySeedStream& ordinary,
    const std::atomic<bool>* cancellation=nullptr) {
    if(!valid_host_seed_output(request,reuse)||!valid_host_seed_output(request,activation)||
       !valid_host_seed_output(request,ordinary))return {};
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped())return {};
    MixedOrdinarySeedStream out;
    const auto cap=std::min<std::size_t>(4U,request.budget.seed_attempts/4U);
    if(!cap)return out;
    // Interleave distinct source families before forming pairs. Only
    // retained graphs qualify; ordinary additions keep their own route.
    std::vector<const CandidateDraft*> pool;
    const std::array<const MixedOrdinarySeedStream*,3> streams{&reuse,&activation,&ordinary};
    for(std::size_t i=0;i<request.budget.seed_attempts;++i){
        for(const auto* stream:streams){
            if(stopped())return {};
            if(i>=stream->entries.size())continue;
            const auto& candidate=*stream->entries[i].candidate;
            if(candidate.chain.instances().size()!=request.baseline.chain.instances().size())continue;
            if(std::any_of(pool.begin(),pool.end(),[&](const auto* prior){
                return prior->candidate_identity==candidate.candidate_identity;
            }))continue;
            pool.push_back(&candidate);
        }
    }
    const auto novel=[&](const CandidateDraft& candidate){
        if(std::any_of(pool.begin(),pool.end(),[&](const auto* prior){
            return prior->candidate_identity==candidate.candidate_identity;
        }))return false;
        return std::none_of(out.entries.begin(),out.entries.end(),[&](const auto& entry){
            return entry.candidate->candidate_identity==candidate.candidate_identity;
        });
    };
    for(std::size_t j=1;j<pool.size()&&out.entries.size()<cap;++j){
        for(std::size_t i=0;i<j&&out.entries.size()<cap;++i){
            if(stopped())return {};
            const auto proposal=build_v2_retained_pair(request,*pool[i],*pool[j]);
            if(!proposal||!novel(*proposal->entry.candidate))continue;
            out.entries.push_back(proposal->entry);
            out.anchors.push_back(proposal->anchor);
            ++out.existing;
        }
    }
    if(stopped()||!valid_host_seed_output(request,out))return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
