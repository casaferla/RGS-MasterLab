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

// A Sequential Stereo baseline may have no retained M/S instance at all.
// Preserve the original additive placement and allocated role identity,
// but measure weaker continuous payloads as independent hypotheses.
// Only a standalone M/S addition is eligible: never rewrite a composite
// Side-EQ/Mono-Bass proposal or a categorical mute.
[[nodiscard]] inline std::optional<MixedOrdinarySeedStream> build_v2_additive_stereo_backoff(
    const EngineSeedRequest& request,const MixedOrdinarySeedStream& ordinary,
    const std::atomic<bool>* cancellation=nullptr) {
    if(!valid_host_seed_output(request,ordinary))return {};
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped())return {};
    if(!request.corrective[2]||std::count(request.corrective.begin(),request.corrective.end(),true)!=1||
       request.budget.seed_attempts<3U)return ordinary;
    const auto& base=request.baseline;
    const auto allowed=direct_endpoint_permissions(request.permissions,request.corrective);
    const auto protectedIds=seed_protected_ids(base,request.project_ids);
    if(!protectedIds)return {};
    for(std::size_t i=0;i<ordinary.entries.size();++i){
        if(stopped())return {};
        const auto& full=*ordinary.entries[i].candidate;
        if(full.chain.instances().size()!=base.chain.instances().size()+1U)continue;
        const auto additions=reconstruct_ordinary_additions(base.registry,base.chain,base.bindings,
            full.chain,full.bindings);
        if(!additions)return {};
        if(additions->size()!=1U||slot_for_type(additions->front().type)!=Slot::stereo)continue;
        const auto* payload=std::get_if<dsp::StereoMsParameters>(&additions->front().parameters);
        if(!payload||payload->side_muted())continue;
        MixedOrdinarySeedStream out;
        const auto append=[&](const SeedStreamEntry& entry,const CoordinateInventory& anchor){
            if(out.entries.size()>=request.budget.seed_attempts)return;
            if(std::any_of(out.entries.begin(),out.entries.end(),[&](const auto& prior){
                return prior.candidate->candidate_identity==entry.candidate->candidate_identity;
            }))return;
            out.entries.push_back(entry);out.anchors.push_back(anchor);
            if(entry.candidate->chain.instances().size()==base.chain.instances().size())++out.existing;
            else ++out.additive;
        };
        append(ordinary.entries[i],ordinary.anchors[i]);
        for(const double fraction:{0.25,0.5}){
            if(stopped())return {};
            const auto weaker=v2_stereo_strength_backoff(*payload,fraction);
            if(!weaker)continue;
            auto add=additions->front();add.parameters=*weaker;
            const auto graph=stage_ordinary_additions(base.registry,base.chain,base.bindings,
                std::span<const OrdinaryAddition>{&add,1},*protectedIds);
            if(!graph)continue;
            const CandidateDraft draft{graph->registry,graph->chain,graph->bindings,
                graph->before_identity,graph->after_identity};
            if(!direct_endpoint_candidate_permitted(base,draft,allowed,request.corrective))continue;
            const auto anchor=ordinary_addition_inventory(base,draft,request.sample_rate,allowed,
                request.corrective,request.p2_policy);
            if(anchor)append({ordinary.entries[i].request,SeedDisposition::ready,draft},*anchor);
        }
        if(out.entries.size()==1U)continue;
        for(std::size_t j=0;j<ordinary.entries.size();++j){
            if(stopped())return {};
            append(ordinary.entries[j],ordinary.anchors[j]);
        }
        if(!valid_host_seed_output(request,out))return {};
        return out;
    }
    return ordinary;
}

// Prefer the existing factory-default DEQ only when the standalone
// additive proposal is exactly the same processing order and full typed
// payload. The identity of the first band is retained by the existing
// owner. A different insertion across ANY active DSP remains a distinct
// hypothesis; never suppress it merely because it has the same family.
[[nodiscard]] inline bool redundant_default_deq_addition(
    const Baseline& base,const CandidateDraft& added,const CandidateDraft& retained) {
    constexpr auto slot=Slot::dynamic_eq;
    const auto index=base.inventory.positions[*slot_index(slot)];
    const auto nodes=base.chain.instances();
    if(!index||*index>=nodes.size()||*index>=base.bindings.size()||
       added.chain.instances().size()!=nodes.size()+1U||
       retained.chain.instances().size()!=nodes.size()||
       retained.bindings.size()!=base.bindings.size()||
       !nodes[*index].user_bypass()||!nodes[*index].enabled()||
       nodes[*index].controller_suspended()||nodes[*index].domain_suspended())return false;
    const auto additions=reconstruct_ordinary_additions(base.registry,base.chain,base.bindings,
        added.chain,added.bindings);
    if(!additions||additions->size()!=1U)return false;
    const auto& addition=additions->front();
    if(slot_for_type(addition.type)!=slot||addition.original_gap>nodes.size())return false;
    const auto first=(std::min)(*index,addition.original_gap);
    const auto last=(std::max)(*index,addition.original_gap);
    // A gap at index i is immediately before node i.
    for(std::size_t k=first;k<last;++k)
        if(k!=*index&&nodes[k].active())return false;
    const auto expected=v2_default_activation_payload(slot,base.bindings[*index].parameters,
        addition.parameters,true);
    if(!expected)return false;
    const SlotEdit edit{slot,nodes[*index].instance_id(),*expected,false};
    const auto equivalent=draft_by_instance(base,std::span<const SlotEdit>{&edit,1});
    return equivalent&&equivalent->candidate_identity==retained.candidate_identity;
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
            return prior.candidate->candidate_identity==candidate.candidate_identity||
                redundant_default_deq_addition(request.baseline,candidate,*prior.candidate);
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
                if(!slot){
                    // An unchanged optional MBEQ is not a primary family
                    // hypothesis and must not invalidate the entire pool.
                    if(node.module_type_id()!=multiband_eq_type)return {};
                    const auto prior=std::find_if(base.bindings.begin(),base.bindings.end(),[&](const auto& b){
                        return b.instance_id==node.instance_id();
                    });
                    if(prior==base.bindings.end()||*prior!=draft.bindings[k]||
                       base.chain.instances()[static_cast<std::size_t>(prior-base.bindings.begin())]!=node)return {};
                    continue;
                }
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
    const auto stereoOrdinary=build_v2_additive_stereo_backoff(request,*ordinary,cancellation);
    if(!stereoOrdinary)return {};
    auto stream=merge_v2_seed_sources(request,*stereoOrdinary,*reuse,activation,cancellation,&*paired,true);
    if(!stream||!extend_v2_shape_inventories(request,*stream,cancellation))return {};
    return stream;
}
} // namespace rgsml::app::l3_automatch::canonical
