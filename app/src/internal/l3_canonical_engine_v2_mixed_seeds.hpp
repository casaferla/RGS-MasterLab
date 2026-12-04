#pragma once
#include "l3_canonical_engine_v1_mixed_seeds.hpp"
#include "l3_canonical_engine_v2_activation_seeds.hpp"
#include "l3_canonical_engine_v2_band_growth.hpp"
#include "l3_canonical_engine_v2_retained_pairs.hpp"
#include "l3_canonical_engine_v2_geometry.hpp"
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
    // Keep PEQ and DEQ alternatives in distinct bounded pools until the
    // final reuse stream is scheduled. A long PEQ bank or many retained
    // PEQs cannot consume every slot before Dynamics is considered.
    std::array<std::vector<AnchoredOrdinarySeed>,2> families;
    const auto append=[&](std::size_t family,const std::optional<AnchoredOrdinarySeed>& proposal){
        auto& candidates=families[family];
        if(!proposal||candidates.size()>=request.budget.seed_attempts)return;
        if(std::any_of(candidates.begin(),candidates.end(),[&](const auto& item){
            return item.entry.candidate->candidate_identity==proposal->entry.candidate->candidate_identity;
        }))return;
        candidates.push_back(*proposal);
    };
    for(const auto& entry:ordinary.entries){
        if(stopped())return {};
        if(std::all_of(families.begin(),families.end(),[&](const auto& pool){
            return pool.size()>=request.budget.seed_attempts;
        }))break;
        const auto& draft=*entry.candidate;
        if(draft.chain.instances().size()==base.chain.instances().size())continue;
        const auto additions=reconstruct_ordinary_additions(base.registry,base.chain,base.bindings,draft.chain,draft.bindings);
        if(!additions)return {};
        for(const auto& add:*additions){
            const auto slot=slot_for_type(add.type);
            if(slot!=Slot::peq&&slot!=Slot::dynamic_eq)continue;
            const std::size_t family=slot==Slot::peq?0U:1U;
            for(const auto& node:base.chain.instances()){
                if(stopped())return {};
                if(families[family].size()>=request.budget.seed_attempts)break;
                if(!node.active()||slot_for_type(node.module_type_id())!=slot)continue;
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
                    if(proposal){append(family,proposal);break;}
                }
                for(const auto& band:group){
                    if(stopped())return {};
                    if(families[family].size()>=request.budget.seed_attempts)break;
                    append(family,build_v2_band_growth_seed(request,node.instance_id(),band));
                }
            }
        }
    }
    for(std::size_t i=0;i<request.budget.seed_attempts&&out.entries.size()<request.budget.seed_attempts;++i){
        for(const auto& pool:families){
            if(stopped())return {};
            if(i>=pool.size()||out.entries.size()>=request.budget.seed_attempts)continue;
            out.entries.push_back(pool[i].entry);out.anchors.push_back(pool[i].anchor);++out.existing;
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
    const std::atomic<bool>* cancellation=nullptr,const MixedOrdinarySeedStream* paired=nullptr,
    bool cover_families=false) {
    const MixedOrdinarySeedStream empty;
    const std::array<const MixedOrdinarySeedStream*,4> sources{&reuse,&activation,&ordinary,paired?paired:&empty};
    for(const auto* source:sources)if(!valid_host_seed_output(request,*source))return {};
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    MixedOrdinarySeedStream out;
    const auto append=[&](const MixedOrdinarySeedStream& source,std::size_t index){
        if(out.entries.size()>=request.budget.seed_attempts)return false;
        const auto& item=source.entries[index];
        const auto& candidate=*item.candidate;
        if(!direct_endpoint_candidate_permitted(request.baseline,candidate,request.permissions,request.corrective))return false;
        if(std::any_of(out.entries.begin(),out.entries.end(),[&](const auto& prior){
            return prior.candidate->candidate_identity==candidate.candidate_identity;
        }))return false;
        out.entries.push_back(item);out.anchors.push_back(source.anchors[index]);
        if(candidate.chain.instances().size()==request.baseline.chain.instances().size())++out.existing;
        else ++out.additive;
        return true;
    };
    if(cover_families){
        struct CoverageCandidate final {
            const MixedOrdinarySeedStream* source;
            std::size_t index;
            std::array<bool,7> affected{},payload_changed{};
            bool retained{};
        };
        std::vector<CoverageCandidate> pool;
        const auto& base=request.baseline;
        for(const auto* source:sources)for(std::size_t i=0;i<source->entries.size();++i){
            if(stopped())return {};
            const auto& draft=*source->entries[i].candidate;
            if(!direct_endpoint_candidate_permitted(base,draft,request.permissions,request.corrective))continue;
            CoverageCandidate item{source,i,{},{},draft.chain.instances().size()==base.chain.instances().size()};
            for(std::size_t k=0;k<draft.bindings.size();++k){
                const auto& node=draft.chain.instances()[k];
                if(!node.active())continue;
                const auto slot=slot_for_type(node.module_type_id());
                if(!slot)return {};
                const auto family=*slot_index(*slot);
                const auto originals=base.chain.instances();
                const auto prior=std::find_if(originals.begin(),originals.end(),[&](const auto& n){
                    return n.instance_id()==node.instance_id();
                });
                if(prior==originals.end()){
                    item.affected[family]=true;item.payload_changed[family]=true;continue;
                }
                const auto originalIndex=static_cast<std::size_t>(prior-originals.begin());
                const bool changed=base.bindings[originalIndex]!=draft.bindings[k];
                item.payload_changed[family]|=changed;
                item.affected[family]|=changed||!prior->active();
            }
            pool.push_back(item);
        }
        // One independent hypothesis per available family, not a forced
        // activation of every processor. Prefer meaningful retained
        // payload changes, then additive alternatives, over neutral
        // activations. Domain order interleaves Tonal/Dynamics/Stereo/
        // Loudness before returning to other Dynamics processors.
        constexpr std::array<std::size_t,7> familyOrder{1U,2U,5U,0U,3U,4U,6U};
        std::array<bool,7> covered{};
        for(const auto family:familyOrder){
            if(stopped())return {};
            if(covered[family]||out.entries.size()>=request.budget.seed_attempts)continue;
            const CoverageCandidate* best=nullptr;
            unsigned bestRank=0U;
            for(const auto& item:pool){
                if(!item.affected[family])continue;
                const bool single=std::count(item.affected.begin(),item.affected.end(),true)==1;
                const unsigned rank=(item.payload_changed[family]?4U:0U)+(single?2U:0U)+(item.retained?1U:0U);
                if(!best||rank>bestRank){best=&item;bestRank=rank;}
            }
            if(best&&append(*best->source,best->index))
                for(std::size_t k=0;k<covered.size();++k)covered[k]|=best->affected[k];
        }
    }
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
                if(append(source,i))break;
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
        const auto neutral=build_v2_activation_seeds(request,cancellation);
        if(!neutral)return {};
        auto proposed=build_v2_bank_activation_seeds(request,*ordinary,*neutral,cancellation);
        if(!proposed)return {};
        activation=std::move(*proposed);
    }
    const auto paired=build_v2_retained_pair_seeds(request,*reuse,activation,*ordinary,cancellation);
    if(!paired)return {};
    auto stream=merge_v2_seed_sources(request,*ordinary,*reuse,activation,cancellation,&*paired,true);
    if(!stream||!extend_v2_shape_inventories(request,*stream,cancellation))return {};
    return stream;
}
} // namespace rgsml::app::l3_automatch::canonical
