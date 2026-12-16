#pragma once
#include "l3_canonical_engine_seed_contract.hpp"
#include "l3_canonical_direct_endpoint_scope.hpp"
#include "l3_canonical_coordinate_decode.hpp"
#include "l3_canonical_host_seed_output.hpp"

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
        if(!slot){
            // MBEQ has separate append-only Tonal authority. An existing
            // optional instance is neither a primary-slot activation
            // hypothesis nor an unknown graph type.
            if(node.module_type_id()==multiband_eq_type)continue;
            return {};
        }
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
// A bypassed factory-default DSP is an unused processing opportunity.
// Transfer an already authorized analytical payload as a separate
// retained-graph hypothesis. Never replace a custom bypassed payload;
// EQ identities and terminal ceiling/margin must remain user-owned.
[[nodiscard]] inline std::optional<dsp::ModuleParameterPayload> v2_default_activation_payload(
    Slot slot,const dsp::ModuleParameterPayload& original,const dsp::ModuleParameterPayload& hypothesis,
    bool allowGrowth=false,std::span<const core::Uuid> protectedIds={}) {
    switch(slot){
    case Slot::transient:{
        const auto initial=dsp::TransientShaperParameters::create_default();
        if(initial&&original==dsp::ModuleParameterPayload{*initial.value()}&&
           std::holds_alternative<dsp::TransientShaperParameters>(hypothesis))return hypothesis;
        break;
    }
    case Slot::compressor:{
        const auto initial=dsp::CompressorParameters::create_default();
        if(initial&&original==dsp::ModuleParameterPayload{*initial.value()}&&
           std::holds_alternative<dsp::CompressorParameters>(hypothesis))return hypothesis;
        break;
    }
    case Slot::stereo:{
        const auto initial=dsp::StereoMsParameters::create_default();
        if(initial&&original==dsp::ModuleParameterPayload{*initial.value()}&&
           std::holds_alternative<dsp::StereoMsParameters>(hypothesis))return hypothesis;
        break;
    }
    case Slot::dynamic_eq:{
        const auto* prior=std::get_if<dsp::DynamicEqParameters>(&original);
        const auto* proposed=std::get_if<dsp::DynamicEqParameters>(&hypothesis);
        if(!prior||!proposed)break;
        const auto payload=deq_default_reuse_payload(*prior,*proposed,allowGrowth,protectedIds);
        if(payload)return dsp::ModuleParameterPayload{*payload};
        break;
    }
    default:break;
    }
    return {};
}
// Back off a continuous M/S hypothesis before screening, not after a
// rejected seed. Preserve the crossover topology and never interpolate a
// categorical Side mute. Every alternative still requires native M11/M16.
[[nodiscard]] inline std::optional<dsp::StereoMsParameters> v2_stereo_strength_backoff(
    const dsp::StereoMsParameters& seed,double fraction) {
    if(!(fraction>0.0&&fraction<1.0)||seed.side_muted())return {};
    const auto candidate=dsp::StereoMsParameters::create(
        fraction*seed.mid_gain_db(),fraction*seed.side_gain_db(),false,
        seed.mono_bass_mode(),seed.mono_bass_cutoff_hz(),
        100.0+fraction*(seed.low_band_width_percent()-100.0));
    if(!candidate||*candidate.value()==seed)return {};
    return *candidate.value();
}
[[nodiscard]] inline std::optional<MixedOrdinarySeedStream> build_v2_bank_activation_seeds(
    const EngineSeedRequest& request,const MixedOrdinarySeedStream& ordinary,
    const MixedOrdinarySeedStream& neutral,const std::atomic<bool>* cancellation=nullptr) {
    if(!valid_host_seed_output(request,ordinary)||!valid_host_seed_output(request,neutral))return {};
    MixedOrdinarySeedStream out;
    if(!request.permissions.allow_existing_activation)return out;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const auto& base=request.baseline;
    const auto allowed=direct_endpoint_permissions(request.permissions,request.corrective);
    std::array<std::optional<AnchoredOrdinarySeed>,7> family;
    const auto protectedIds=seed_protected_ids(base,request.project_ids);
    if(!protectedIds)return {};
    const auto nodes=base.chain.instances();
    for(const auto& item:ordinary.entries){
        if(stopped())return {};
        const auto& candidate=*item.candidate;
        if(candidate.chain.instances().size()<=nodes.size())continue;
        const auto additions=reconstruct_ordinary_additions(base.registry,base.chain,base.bindings,
            candidate.chain,candidate.bindings);
        if(!additions)return {};
        for(const auto& addition:*additions){
            const auto slot=slot_for_type(addition.type);
            if(!slot)continue;
            const auto k=*slot_index(*slot);
            if(!allowed.allow_activation[k]||!allowed.allow_payload_change[k])continue;
            // Do not let an early one-band DEQ bank permanently hide a
            // later full-bank alternative. Keep one bounded family slot.
            if(family[k]){
                if(*slot!=Slot::dynamic_eq)continue;
                const auto* proposed=std::get_if<dsp::DynamicEqParameters>(&addition.parameters);
                const auto primary=base.inventory.positions[k];
                if(!proposed||!primary)continue;
                const auto* retained=std::get_if<dsp::DynamicEqParameters>(
                    &family[k]->entry.candidate->bindings[*primary].parameters);
                if(!retained||retained->bands().size()>=proposed->bands().size())continue;
            }
            for(std::size_t i=0;i<nodes.size();++i){
                if(stopped())return {};
                const auto& node=nodes[i];
                if(!node.user_bypass()||!node.enabled()||node.controller_suspended()||node.domain_suspended()||
                   slot_for_type(node.module_type_id())!=slot)continue;
                // The preinstalled DEQ is identified by its explicit
                // primary role, never merely by being the first bypassed
                // instance of this family in an expanded graph.
                if(*slot==Slot::dynamic_eq&&base.inventory.positions[k]!=i)continue;
                const auto payload=v2_default_activation_payload(*slot,base.bindings[i].parameters,
                    addition.parameters,allowed.allow_existing_band_addition,*protectedIds);
                if(!payload||*payload==base.bindings[i].parameters)continue;
                const SlotEdit edit{*slot,node.instance_id(),*payload,false};
                const auto draft=draft_by_instance(base,std::span<const SlotEdit>{&edit,1});
                if(!draft||!direct_endpoint_candidate_permitted(base,*draft,allowed,request.corrective))continue;
                const auto anchor=seed_strength_coordinates(base,*draft,request.sample_rate,allowed,
                    request.p2_policy,request.corrective[3]);
                if(!anchor)continue;
                family[k]=AnchoredOrdinarySeed{{{},SeedDisposition::ready,*draft},*anchor};break;
            }
        }
    }
    const auto append=[&](const SeedStreamEntry& entry,const CoordinateInventory& anchor){
        if(out.entries.size()>=request.budget.seed_attempts)return;
        if(std::any_of(out.entries.begin(),out.entries.end(),[&](const auto& prior){
            return prior.candidate->candidate_identity==entry.candidate->candidate_identity;
        }))return;
        out.entries.push_back(entry);out.anchors.push_back(anchor);++out.existing;
    };
    // One bank-derived candidate per available factory-default family;
    // retain neutral and coupled Gain/P2 alternatives in the same cap.
    for(const auto& proposal:family)if(proposal)append(proposal->entry,proposal->anchor);
    // Stereo-only: reserve bounded weaker alternatives of the analytical
    // retained M/S seed ahead of neutral axis probes. Joint ordering and
    // custom active/bypassed user payloads are unchanged.
    if(request.corrective[2]&&std::count(request.corrective.begin(),request.corrective.end(),true)==1&&family[5]){
        const auto& full=*family[5]->entry.candidate;
        for(std::size_t k=0;k<nodes.size();++k){
            if(stopped())return {};
            if(slot_for_type(nodes[k].module_type_id())!=Slot::stereo||!nodes[k].user_bypass()||
               !full.chain.instances()[k].active()||full.bindings[k]==base.bindings[k])continue;
            const auto* stereo=std::get_if<dsp::StereoMsParameters>(&full.bindings[k].parameters);
            if(!stereo)continue;
            for(const double fraction:{0.25,0.5}){
                if(stopped())return {};
                if(out.entries.size()>=request.budget.seed_attempts)break;
                const auto weaker=v2_stereo_strength_backoff(*stereo,fraction);
                if(!weaker)continue;
                const SlotEdit edit{Slot::stereo,nodes[k].instance_id(),dsp::ModuleParameterPayload{*weaker},false};
                const auto draft=draft_by_instance(base,std::span<const SlotEdit>{&edit,1});
                if(!draft||!direct_endpoint_candidate_permitted(base,*draft,allowed,request.corrective))continue;
                const auto anchor=seed_strength_coordinates(base,*draft,request.sample_rate,allowed,
                    request.p2_policy,request.corrective[3]);
                if(anchor)append({{},SeedDisposition::ready,*draft},*anchor);
            }
        }
    }
    for(std::size_t i=0;i<neutral.entries.size();++i){
        if(stopped())return {};
        append(neutral.entries[i],neutral.anchors[i]);
    }
    if(stopped()||!valid_host_seed_output(request,out))return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
