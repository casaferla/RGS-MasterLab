#pragma once
#include "l3_canonical_engine_v1_mixed_seeds.hpp"
#include "l3_canonical_engine_v2_activation_seeds.hpp"
#include "l3_canonical_engine_v2_band_growth.hpp"
#include "l3_canonical_engine_v2_retained_pairs.hpp"
#include "l3_canonical_host_seed_output.hpp"

namespace rgsml::app::l3_automatch::canonical {
// A legal additive EQ hypothesis supplies an already allocated, residual-
// driven band payload. Test it inside existing active EQs as a distinct
// measured alternative, not as an assumed equivalent of the new module.
[[nodiscard]] inline std::optional<MixedOrdinarySeedStream> build_v2_reuse_seeds(
    const EngineSeedRequest& request,const MixedOrdinarySeedStream& ordinary,
    const std::atomic<bool>* cancellation=nullptr) {
    if(!valid_host_seed_output(request,ordinary))return {};
    MixedOrdinarySeedStream out;
    if(!request.permissions.allow_existing_band_addition)return out;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const auto& base=request.baseline;
    const auto append=[&](const std::optional<AnchoredOrdinarySeed>& proposal){
        if(!proposal||out.entries.size()>=request.budget.seed_attempts)return;
        if(std::any_of(out.entries.begin(),out.entries.end(),[&](const auto& entry){
            return entry.candidate->candidate_identity==proposal->entry.candidate->candidate_identity;
        }))return;
        out.entries.push_back(proposal->entry);out.anchors.push_back(proposal->anchor);++out.existing;
    };
    for(const auto& entry:ordinary.entries){
        if(stopped())return {};
        if(out.entries.size()>=request.budget.seed_attempts)break;
        const auto& draft=*entry.candidate;
        if(draft.chain.instances().size()==base.chain.instances().size())continue;
        const auto additions=reconstruct_ordinary_additions(base.registry,base.chain,base.bindings,draft.chain,draft.bindings);
        if(!additions)return {};
        for(const auto& add:*additions){
            for(const auto& node:base.chain.instances()){
                if(stopped())return {};
                if(out.entries.size()>=request.budget.seed_attempts)break;
                if(!node.active()||slot_for_type(node.module_type_id())!=slot_for_type(add.type))continue;
                std::vector<V2BandProposal> group;
                if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&add.parameters))
                    for(const auto& band:eq->bands())group.emplace_back(band);
                if(const auto* eq=std::get_if<dsp::DynamicEqParameters>(&add.parameters))
                    for(const auto& band:eq->bands())group.emplace_back(band);
                // Try the largest admissible residual-driven bank prefix.
                // A partly filled instance or coordinate cap may reject
                // the full group without ruling out a shorter legal prefix.
                for(std::size_t count=group.size();count>1U;--count){
                    if(stopped())return {};
                    const auto proposal=build_v2_band_growth_seed(request,node.instance_id(),
                        std::span<const V2BandProposal>{group.data(),count});
                    if(proposal){append(proposal);break;}
                }
                for(const auto& band:group)append(build_v2_band_growth_seed(request,node.instance_id(),band));
            }
        }
    }
    if(stopped()||!valid_host_seed_output(request,out))return {};
    return out;
}

// Stable round robin by source. Reuse/activation receive slots before the
// ordinary fallback, but no source can bypass graph/coordinate checks.
// Candidate identity is exact graph identity; distinct placements remain
// legitimate hypotheses. Never manufacture duplicate trials to fill cap.
[[nodiscard]] inline std::optional<MixedOrdinarySeedStream> merge_v2_seed_sources(
    const EngineSeedRequest& request,const MixedOrdinarySeedStream& ordinary,
    const MixedOrdinarySeedStream& reuse,const MixedOrdinarySeedStream& activation,
    const std::atomic<bool>* cancellation=nullptr,const MixedOrdinarySeedStream* paired=nullptr) {
    const MixedOrdinarySeedStream empty;
    const std::array<const MixedOrdinarySeedStream*,4> sources{&reuse,&activation,&ordinary,paired?paired:&empty};
    for(const auto* source:sources)if(!valid_host_seed_output(request,*source))return {};
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    MixedOrdinarySeedStream out;
    std::array<std::size_t,4> offsets{};
    bool remaining=true;
    while(remaining&&out.entries.size()<request.budget.seed_attempts){
        remaining=false;
        for(std::size_t k=0;k<sources.size()&&out.entries.size()<request.budget.seed_attempts;++k){
            const auto& source=*sources[k];
            while(offsets[k]<source.entries.size()){
                if(stopped())return {};
                remaining=true;
                const auto i=offsets[k]++;
                const auto& item=source.entries[i];
                const auto& draft=*item.candidate;
                if(!direct_endpoint_candidate_permitted(request.baseline,draft,request.permissions,request.corrective))continue;
                if(std::any_of(out.entries.begin(),out.entries.end(),[&](const auto& prior){
                    return prior.candidate->candidate_identity==draft.candidate_identity;
                }))continue;
                out.entries.push_back(item);out.anchors.push_back(source.anchors[i]);
                if(draft.chain.instances().size()==request.baseline.chain.instances().size())++out.existing;
                else ++out.additive;
                break;
            }
        }
    }
    if(stopped()||!valid_host_seed_output(request,out))return {};
    return out;
}

template<class DeriveBank>
[[nodiscard]] inline std::optional<MixedOrdinarySeedStream> build_engine_v2_mixed_seeds(
    const EngineSeedRequest& request,m09_frozen::NativeOwnerAllocations::AllocateUuid allocate,
    DeriveBank&& derive_bank,const std::atomic<bool>* cancellation=nullptr) {
    if(!valid_search_budget(request.budget)||!request.permissions.allow_ordinary_additions)return {};
    const auto ordinary=build_engine_v1_mixed_seeds(request,std::move(allocate),derive_bank,cancellation);
    if(!ordinary)return {};
    const auto reuse=build_v2_reuse_seeds(request,*ordinary,cancellation);
    if(!reuse)return {};
    MixedOrdinarySeedStream activation;
    if(request.permissions.allow_existing_activation){
        auto proposed=build_v2_activation_seeds(request,cancellation);
        if(!proposed)return {};
        activation=std::move(*proposed);
    }
    const auto paired=build_v2_retained_pair_seeds(request,*reuse,activation,*ordinary,cancellation);
    if(!paired)return {};
    return merge_v2_seed_sources(request,*ordinary,*reuse,activation,cancellation,&*paired);
}
} // namespace rgsml::app::l3_automatch::canonical
