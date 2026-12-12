#pragma once
#include "l3_canonical_mbeq_v2_d10.hpp"
#include "l3_canonical_host_seed_output.hpp"
#include "l3_canonical_direct_endpoint_scope.hpp"
#include "l3_canonical_coordinate_decode.hpp"

namespace rgsml::app::l3_automatch::canonical {
// A typed hypothesis, not a measured result. The ordinary owner-issued
// IDs and original graph are mandatory; no legacy PEQ role is repurposed.
[[nodiscard]] inline std::optional<AnchoredOrdinarySeed> stage_v2_mbeq_seed(
    const EngineSeedRequest& request,const dsp::MultiBandEqParameters& payload,
    dsp::ModuleInstanceId instance) {
    const auto& base=request.baseline;
    if(!base.registry||!base.registry->has_factory(multiband_eq_type)||
       !request.corrective[0]||!request.permissions.allow_ordinary_additions)return {};
    const auto allowed=direct_endpoint_permissions(request.permissions,request.corrective);
    if(!allowed.allow_payload_change[1]||!allowed.allow_activation[1])return {};
    const auto protected_ids=seed_protected_ids(base,request.project_ids);
    if(!protected_ids)return {};
    const auto gap=base.chain.instances().size()-(base.inventory.has_p2()?1U:0U);
    const OrdinaryAddition add{gap,instance,std::string(multiband_eq_type),payload};
    const auto graph=stage_ordinary_additions(base.registry,base.chain,base.bindings,
        std::span<const OrdinaryAddition>{&add,1},*protected_ids);
    if(!graph)return {};
    const CandidateDraft draft{graph->registry,graph->chain,graph->bindings,
        graph->before_identity,graph->after_identity};
    if(!direct_endpoint_candidate_permitted(base,draft,allowed,request.corrective))return {};
    std::vector<CoordinateRequest> requests;
    for(const auto& band:payload.bands()){
        if(!band.enabled()||band.routing()!=dsp::EqRouting::STEREO||
           band.filter_type()!=dsp::EqFilterType::BELL)return {};
        requests.push_back({Slot::peq,instance,m09_frozen::NativeField::gain_db,band.band_id(),{},{}});
    }
    const auto anchor=search_coordinates(base,draft,requests,request.sample_rate,allowed);
    if(!anchor||anchor->bindings.size()!=payload.bands().size())return {};
    std::vector<double> center;
    for(const auto& c:anchor->bindings)center.push_back(c.initial_u);
    const auto decoded=decode_coordinates(base,draft,*anchor,center);
    if(!decoded||decoded->candidate_identity!=draft.candidate_identity)return {};
    return AnchoredOrdinarySeed{{{},SeedDisposition::ready,draft},*anchor};
}
// An explicit native slot is eligible only in its exact neutral bypass
// state. Never infer ownership from type, band count or graph position.
[[nodiscard]] inline std::optional<std::size_t> v2_native_mbeq_neutral_position(
    const EngineSeedRequest& request) {
    const auto& base=request.baseline;
    const auto allowed=direct_endpoint_permissions(request.permissions,request.corrective);
    if(!base.native_mbeq||!request.corrective[0]||!allowed.allow_ordinary_additions||
       !allowed.allow_existing_activation||!allowed.allow_payload_change[1]||!allowed.allow_activation[1])return {};
    const auto nodes=base.chain.instances();
    for(std::size_t i=0;i<nodes.size();++i){
        const auto& node=nodes[i];
        if(node.instance_id()!=*base.native_mbeq)continue;
        const auto* old=std::get_if<dsp::MultiBandEqParameters>(&base.bindings[i].parameters);
        if(node.module_type_id()!=multiband_eq_type||!node.enabled()||
           node.controller_suspended()||node.domain_suspended()||!node.user_bypass()||
           !old||!dsp::is_native_mbeq_neutral(*old))return {};
        return i;
    }
    return {};
}
[[nodiscard]] inline std::optional<AnchoredOrdinarySeed> stage_v2_native_mbeq_reuse(
    const EngineSeedRequest& request,const dsp::MultiBandEqParameters& residual) {
    const auto position=v2_native_mbeq_neutral_position(request);
    if(!position)return {};
    const auto& base=request.baseline;
    const auto allowed=direct_endpoint_permissions(request.permissions,request.corrective);
    const auto& node=base.chain.instances()[*position];
    auto bands=std::get<dsp::MultiBandEqParameters>(base.bindings[*position].parameters).bands();
    if(residual.bands().empty()||residual.bands().size()>bands.size())return {};
    std::vector<CoordinateRequest> requests;
    for(std::size_t i=0;i<residual.bands().size();++i){
        const auto& fitted=residual.bands()[i];
        const auto* bell=std::get_if<dsp::BellPayload>(&fitted.payload());
        if(!bell||!fitted.enabled()||fitted.filter_type()!=dsp::EqFilterType::BELL||
           fitted.routing()!=dsp::EqRouting::STEREO)return {};
        const auto id=bands[i].band_id();
        const auto replacement=dsp::EqBandParameters::create(id,true,dsp::EqFilterType::BELL,
            dsp::EqRouting::STEREO,*bell);
        if(!replacement)return {};
        bands[i]=*replacement.value();
        requests.push_back({Slot::peq,node.instance_id(),m09_frozen::NativeField::gain_db,id,{},{}});
    }
    const auto payload=dsp::MultiBandEqParameters::create(std::move(bands));
    if(!payload)return {};
    const SlotEdit edit{Slot::peq,node.instance_id(),*payload.value(),false};
    const auto draft=draft_by_instance(base,std::span<const SlotEdit>{&edit,1});
    if(!draft||!direct_endpoint_candidate_permitted(base,*draft,allowed,request.corrective))return {};
    const auto anchor=search_coordinates(base,*draft,requests,request.sample_rate,allowed);
    if(!anchor||anchor->bindings.size()!=requests.size())return {};
    std::vector<double> center;
    for(const auto& c:anchor->bindings)center.push_back(c.initial_u);
    const auto decoded=decode_coordinates(base,*draft,*anchor,center);
    if(!decoded||decoded->candidate_identity!=draft->candidate_identity)return {};
    return AnchoredOrdinarySeed{{{},SeedDisposition::ready,*draft},*anchor};
}
// Reuse a suitable active module before allocating another module.
// The residual fit models an incremental response on Fixed, so append
// it verbatim instead of overwriting already audible correction.
[[nodiscard]] inline std::optional<AnchoredOrdinarySeed> stage_v2_mbeq_reuse(
    const EngineSeedRequest& request,const dsp::MultiBandEqParameters& residual,
    const std::atomic<bool>* cancellation=nullptr) {
    const auto& base=request.baseline;
    const auto allowed=direct_endpoint_permissions(request.permissions,request.corrective);
    if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
    if(const auto native=stage_v2_native_mbeq_reuse(request,residual))return native;
    if(!request.corrective[0]||!allowed.allow_ordinary_additions||
       !allowed.allow_payload_change[1]||!allowed.allow_existing_band_addition)return {};
    const auto protected_ids=seed_protected_ids(base,request.project_ids);
    if(!protected_ids)return {};
    for(const auto& band:residual.bands())
        if(std::find(protected_ids->begin(),protected_ids->end(),band.band_id())!=protected_ids->end())return {};
    // Prefer the last suitable active MBEQ: closest to the terminal
    // insertion position, without moving any existing processor.
    const auto nodes=base.chain.instances();
    for(std::size_t k=nodes.size();k>0U;--k){
        if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
        const auto i=k-1U;const auto& node=nodes[i];
        // A customized native bank belongs to the manual user, even
        // when they have removed some bands. Append only to extra banks.
        if(base.native_mbeq==node.instance_id()||!node.active()||node.module_type_id()!=multiband_eq_type)continue;
        const auto* old=std::get_if<dsp::MultiBandEqParameters>(&base.bindings[i].parameters);
        if(!old||residual.bands().size()>32U-old->bands().size())continue;
        auto bands=old->bands();
        bands.insert(bands.end(),residual.bands().begin(),residual.bands().end());
        const auto combined=dsp::MultiBandEqParameters::create(std::move(bands));
        if(!combined)continue;
        const SlotEdit edit{Slot::peq,node.instance_id(),*combined.value(),false};
        const auto draft=draft_by_instance(base,std::span<const SlotEdit>{&edit,1});
        if(!draft||!direct_endpoint_candidate_permitted(base,*draft,allowed,request.corrective))continue;
        std::vector<CoordinateRequest> requests;
        for(const auto& b:residual.bands())
            requests.push_back({Slot::peq,node.instance_id(),m09_frozen::NativeField::gain_db,b.band_id(),{},{}});
        const auto anchor=search_coordinates(base,*draft,requests,request.sample_rate,allowed);
        if(!anchor)continue;
        std::vector<double> center;
        for(const auto& c:anchor->bindings)center.push_back(c.initial_u);
        const auto decoded=decode_coordinates(base,*draft,*anchor,center);
        if(!decoded||decoded->candidate_identity!=draft->candidate_identity)continue;
        return AnchoredOrdinarySeed{{{},SeedDisposition::ready,*draft},*anchor};
    }
    return {};
}
// Preserve one original pure Tonal hypothesis and any PEQ witness
// referenced by the subsequent measured repair/backoff diagnostics.
// Never remove a unique Dynamics/Stereo/Loudness or composite seed.
[[nodiscard]] inline std::optional<std::size_t> v2_mbeq_budget_slot(
    const EngineSeedRequest& request,const MixedOrdinarySeedStream& stream) {
    if(!valid_host_seed_output(request,stream)||!request.corrective[0])return {};
    if(stream.entries.size()<request.budget.seed_attempts)return stream.entries.size();
    std::vector<std::size_t> pure;
    const auto& base=request.baseline;
    for(std::size_t i=0;i<stream.entries.size();++i){
        const auto& draft=*stream.entries[i].candidate;
        const auto stereo_only=[](const dsp::ModuleParameterPayload& payload){
            const auto* eq=std::get_if<dsp::ParametricEqParameters>(&payload);
            return eq&&std::all_of(eq->bands().begin(),eq->bands().end(),[](const auto& band){
                return !band.enabled()||band.routing()==dsp::EqRouting::STEREO;
            });
        };
        if(draft.chain.instances().size()>base.chain.instances().size()){
            const auto adds=reconstruct_ordinary_additions(base.registry,base.chain,base.bindings,draft.chain,draft.bindings);
            if(adds&&adds->size()==1U&&adds->front().type==slot_types[1]&&stereo_only(adds->front().parameters))
                pure.push_back(i);
        }else{
            const auto edits=draft_delta(base,draft);
            if(edits&&edits->size()==1U&&edits->front().slot==Slot::peq&&
               stereo_only(edits->front().before)&&stereo_only(edits->front().after))
                pure.push_back(i);
        }
    }
    if(pure.size()<2U)return {};
    for(auto it=pure.rbegin();it!=pure.rend()-1;++it){
        if(stream.predictive_tonal){
            const auto& witness=*stream.predictive_tonal;
            if(*it==witness.stream_index||witness.compensated_stream_index==*it||witness.backoff_stream_index==*it)continue;
        }
        return *it;
    }
    return {};
}

// The maximum free capacity among eligible active modules is a fitting
// constraint, not a limit on the number of ordinary DSP instances.
[[nodiscard]] inline std::size_t v2_mbeq_reuse_capacity(const EngineSeedRequest& request) {
    const auto& base=request.baseline;
    if(v2_native_mbeq_neutral_position(request))return 32U;
    if(!request.corrective[0]||!request.permissions.allow_existing_band_addition||
       !request.permissions.allow_payload_change[1])return 0U;
    std::size_t capacity=0U;
    const auto nodes=base.chain.instances();
    for(std::size_t i=0;i<nodes.size();++i){
        if(base.native_mbeq==nodes[i].instance_id()||!nodes[i].active()||nodes[i].module_type_id()!=multiband_eq_type)continue;
        const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&base.bindings[i].parameters);
        if(eq&&eq->bands().size()<32U)
            capacity=(std::max)(capacity,32U-eq->bands().size());
    }
    return capacity;
}
// One proposal, same host render budget, same strict native screen.
// Failed prediction/graph staging retains all original alternatives.
[[nodiscard]] inline bool insert_v2_mbeq_seed(
    const EngineSeedRequest& request,MixedOrdinarySeedStream& stream,
    const m11_frozen::NativeFixedPopulation& fixed,const m08_frozen::AmountConfig& amount,
    const m09_frozen::NativeOwnerAllocations::AllocateUuid& allocate,
    const std::atomic<bool>* cancellation=nullptr) {
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!valid_host_seed_output(request,stream))return false;
    auto& audit=stream.mbeq_audit;
    if(!request.corrective[0]||!request.permissions.allow_ordinary_additions||
       !request.permissions.allow_payload_change[1]||!request.permissions.allow_activation[1])return true;
    if(!request.baseline.registry||!request.baseline.registry->has_factory(multiband_eq_type)){
        audit.state=MbeqSeedState::unavailable_factory;return true;
    }
    const auto slot=v2_mbeq_budget_slot(request,stream);
    if(!slot){audit.state=MbeqSeedState::no_budget_slot;return true;}
    const auto protected_ids=seed_protected_ids(request.baseline,request.project_ids);
    if(!protected_ids||!allocate)return false;
    std::set<core::Uuid> used(protected_ids->begin(),protected_ids->end());
    // The operation allocator must also protect IDs issued to the bank
    // and unscheduled alternatives; this local ledger is an extra check.
    for(const auto& entry:stream.entries)for(const auto& binding:entry.candidate->bindings){
        used.insert(binding.instance_id.uuid());
        if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&binding.parameters))
            for(const auto& b:eq->bands())used.insert(b.band_id());
        if(const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&binding.parameters))
            for(const auto& b:eq->bands())used.insert(b.band_id());
        if(const auto* eq=std::get_if<dsp::DynamicEqParameters>(&binding.parameters))
            for(const auto& b:eq->bands())used.insert(b.spec().band_id);
    }
    const auto next=[&]()->std::optional<core::Uuid>{
        if(stopped())return {};
        const auto id=allocate();
        return !id.is_nil()&&used.insert(id).second?std::optional{id}:std::nullopt;
    };
    std::vector<core::Uuid> ids;
    for(std::size_t i=0;i<32U;++i){
        const auto id=next();
        if(!id){audit.state=MbeqSeedState::allocation_refused;return !stopped();}
        ids.push_back(*id);
    }
    // First fit to actual residual capacity. No additional DSP is
    // created when an independently screened corrective reuse is viable.
    const auto capacity=v2_mbeq_reuse_capacity(request);
    std::optional<mbeq_v2::AdaptiveProposal> proposal;
    std::optional<AnchoredOrdinarySeed> seed;
    if(capacity){
        proposal=mbeq_v2::adaptive_proposal(fixed,amount,ids,cancellation,capacity);
        if(stopped())return false;
        if(proposal)seed=stage_v2_mbeq_reuse(request,proposal->parameters,cancellation);
    }
    if(stopped())return false;
    if(!seed){
        proposal=mbeq_v2::adaptive_proposal(fixed,amount,ids,cancellation);
        if(stopped())return false;
        if(!proposal){audit.state=MbeqSeedState::no_prediction;return true;}
        const auto instanceId=next();
        if(!instanceId){audit.state=MbeqSeedState::allocation_refused;return !stopped();}
        const auto instance=dsp::ModuleInstanceId::from_uuid(*instanceId);
        if(!instance){audit.state=MbeqSeedState::allocation_refused;return true;}
        seed=stage_v2_mbeq_seed(request,proposal->parameters,*instance.value());
    }
    if(!seed){audit.state=MbeqSeedState::invalid_graph;return true;}
    const auto existing=[&](const SeedStreamEntry& entry){
        return entry.candidate->chain.instances().size()==request.baseline.chain.instances().size();
    };
    if(*slot==stream.entries.size()){
        stream.entries.push_back(seed->entry);stream.anchors.push_back(seed->anchor);
    }else{
        if(existing(stream.entries[*slot]))--stream.existing;else --stream.additive;
        stream.entries[*slot]=seed->entry;stream.anchors[*slot]=seed->anchor;
    }
    if(existing(seed->entry))++stream.existing;else ++stream.additive;
    audit={MbeqSeedState::inserted,*slot,proposal->fitted.cap,proposal->parameters.bands().size(),
        proposal->projected.strength,proposal->fitted.zero_loss,proposal->proxy_cost,existing(seed->entry),capacity};
    return valid_host_seed_output(request,stream);
}
} // namespace rgsml::app::l3_automatch::canonical
