#pragma once
#include "l3_canonical_seed_coordinate_requests.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Inspect the already accepted Fixed graph without creating a trial or
// granting publication authority. Use the same frozen automatic-use
// coordinate rules and typed round-trip used by ordinary IDIR. No guessed
// frequency ranges, no implicit activation and no ceiling/margin edit.
[[nodiscard]] inline std::optional<std::vector<CoordinateBinding>>
existing_instance_coordinates(const Baseline& baseline,std::int64_t sample_rate,
    const SeedPermissions& permissions,const std::array<bool,4>& requested,
    std::optional<m09_frozen::NativeP2CoordinatePolicy> p2_policy={}) {
    using F=m09_frozen::NativeField;
    if(!baseline.registry||!baseline.inventory.usable()||
       !baseline.matches(baseline.chain,baseline.bindings)||
       (sample_rate!=44100&&sample_rate!=48000&&sample_rate!=88200&&sample_rate!=96000&&
        sample_rate!=176400&&sample_rate!=192000)||
       (p2_policy&&!m09_frozen::valid_native_p2_coordinate_policy(*p2_policy)))return {};
    const auto allowed=direct_endpoint_permissions(permissions,requested);
    const auto nodes=baseline.chain.instances();
    if(nodes.size()!=baseline.bindings.size())return {};
    // This read-only view is deliberately NOT a valid changed draft.
    const CandidateDraft fixed{baseline.registry,baseline.chain,baseline.bindings,
        baseline.graph_identity,baseline.graph_identity};
    std::vector<std::vector<CoordinateBinding>> per_instance(nodes.size());
    for(std::size_t i=0;i<nodes.size();++i) {
        const auto& node=nodes[i];
        const auto slot=slot_for_type(node.module_type_id());
        // Until the separate MBEQ predictive coordinate path is installed,
        // retain its exact existing filters and permit other DSP probes.
        if(!slot){
            if(node.module_type_id()==multiband_eq_type)continue;
            return {};
        }
        if(!node.active()||!allowed.allow_payload_change[*slot_index(*slot)])continue;
        const auto& payload=baseline.bindings[i].parameters;
        const auto add=[&](F field,std::optional<core::Uuid> band={}) {
            CoordinateRequest req{*slot,node.instance_id(),field,band,{},
                *slot==Slot::p2?p2_policy:std::nullopt};
            const auto bound=bind_coordinate(fixed,req,sample_rate);
            if(!bound)return;
            const m09_frozen::NativePhysicalField unchanged{field,band,bound->initial_physical};
            const auto decoded=apply_canonical_physical_fields(payload,
                std::span<const m09_frozen::NativePhysicalField>{&unchanged,1});
            if(decoded&&*decoded==payload)per_instance[i].push_back(*bound);
        };
        switch(*slot) {
        case Slot::input_gain:add(F::gain_db);break;
        case Slot::p2:if(p2_policy)add(F::p2_drive_db);break;
        case Slot::transient:add(F::attack_amount_db);add(F::sustain_amount_db);break;
        case Slot::compressor:add(F::threshold_dbfs);add(F::ratio);add(F::mix_percent);break;
        case Slot::stereo:add(F::mid_gain_db);add(F::side_gain_db);add(F::low_width_percent);break;
        case Slot::peq: {
            const auto* eq=std::get_if<dsp::ParametricEqParameters>(&payload);
            if(!eq)return {};
            for(const auto& band:eq->bands()) {
                // A Tonal-only endpoint cannot edit a SIDE band; a
                // Stereo-only endpoint cannot edit a STEREO band.
                if(band.enabled()&&
                   ((requested[0]&&band.routing()==dsp::EqRouting::STEREO)||
                    (requested[2]&&band.routing()==dsp::EqRouting::SIDE)))
                    add(F::gain_db,band.band_id());
            }
            break;
        }
        case Slot::dynamic_eq: {
            const auto* eq=std::get_if<dsp::DynamicEqParameters>(&payload);
            if(!eq)return {};
            for(const auto& band:eq->bands())if(band.spec().enabled) {
                add(F::range_db,band.spec().band_id);
                add(F::threshold_dbfs,band.spec().band_id);
                add(F::ratio,band.spec().band_id);
            }
            break;
        }
        }
        std::stable_sort(per_instance[i].begin(),per_instance[i].end(),[](const auto& a,const auto& b){
            return coordinate_probe_rank(a.request.field)<coordinate_probe_rank(b.request.field);
        });
    }
    // Stable round-robin across instances: a many-band EQ cannot hide
    // the first eligible coordinate of a later processor.
    std::vector<CoordinateBinding> out;
    for(std::size_t round=0;;++round) {
        bool any=false;
        for(const auto& list:per_instance)if(round<list.size()){
            out.push_back(list[round]);any=true;
        }
        if(!any)break;
    }
    return out;
}

struct ExistingInstanceSeed final {
    CoordinateRequest coordinate;
    double target_u{};
    CandidateDraft candidate;
};
// Bounded same-center probes using the existing IDIR normalized step.
// All candidates must still pass the real native measurement, ranking,
// fresh replay and owner Apply gates; this is only seed generation.
[[nodiscard]] inline std::optional<std::vector<ExistingInstanceSeed>>
existing_instance_seeds(const Baseline& baseline,std::int64_t sample_rate,
    const SeedPermissions& permissions,const std::array<bool,4>& requested,
    double step,std::size_t limit,
    std::optional<m09_frozen::NativeP2CoordinatePolicy> p2_policy={}) {
    if(!std::isfinite(step)||step<=0.0||step>0.25||!limit||limit>32U)return {};
    const auto coordinates=existing_instance_coordinates(baseline,sample_rate,permissions,requested,p2_policy);
    if(!coordinates)return {};
    const auto allowed=direct_endpoint_permissions(permissions,requested);
    std::vector<ExistingInstanceSeed> out;
    for(const auto& coordinate:*coordinates) {
        const auto nodes=baseline.chain.instances();
        const auto found=std::find_if(nodes.begin(),nodes.end(),[&](const auto& node){
            return node.instance_id()==coordinate.request.instance;
        });
        if(found==nodes.end())return {};
        const auto i=static_cast<std::size_t>(found-nodes.begin());
        std::vector<ExistingInstanceSeed> pair;
        for(double direction:{-1.0,1.0}) {
            const auto u=std::clamp(coordinate.initial_u+direction*step,0.0,1.0);
            if(u==coordinate.initial_u)continue;
            const auto physical=coordinate.transform.from_normalized(u);
            if(!physical||*physical==coordinate.initial_physical)continue;
            const m09_frozen::NativePhysicalField field{coordinate.request.field,coordinate.request.band,*physical};
            const auto payload=apply_canonical_physical_fields(baseline.bindings[i].parameters,
                std::span<const m09_frozen::NativePhysicalField>{&field,1});
            if(!payload)continue;
            const SlotEdit edit{coordinate.request.slot,coordinate.request.instance,*payload,false};
            auto draft=draft_by_instance(baseline,std::span<const SlotEdit>{&edit,1});
            if(!draft||!product_delta_permitted(baseline,*draft,allowed))continue;
            // A seed must remain addressable by the same frozen rule for
            // the subsequent existing IDIR refinement; do not silently
            // invent a new range or direction after the initial probe.
            const auto rebound=bind_coordinate(*draft,coordinate.request,sample_rate);
            if(!rebound||rebound->transform.kind()!=coordinate.transform.kind()||
               rebound->transform.lower()!=coordinate.transform.lower()||
               rebound->transform.upper()!=coordinate.transform.upper()||
               rebound->weight!=coordinate.weight)continue;
            const auto duplicate=[&](const auto& prior){return prior.candidate.candidate_identity==draft->candidate_identity;};
            if(std::any_of(out.begin(),out.end(),duplicate)||std::any_of(pair.begin(),pair.end(),duplicate))continue;
            pair.push_back({coordinate.request,u,std::move(*draft)});
        }
        if(pair.size()>limit-out.size())continue; // never split a valid pair
        for(auto& seed:pair)out.push_back(std::move(seed));
        if(out.size()==limit)break;
    }
    return out;
}
// Keep the admitted seed's own coordinate in the bounded inventory, then
// use the same domain-scoped, round-robin Fixed inventory for independent
// refinement. No mutation of other fields or hidden reference rebase.
[[nodiscard]] inline std::optional<CoordinateInventory>
existing_instance_refinement_inventory(const Baseline& baseline,const ExistingInstanceSeed& seed,
    std::int64_t sample_rate,const SeedPermissions& permissions,const std::array<bool,4>& requested,
    std::optional<m09_frozen::NativeP2CoordinatePolicy> p2_policy={}) {
    const auto fixed=existing_instance_coordinates(baseline,sample_rate,permissions,requested,p2_policy);
    const auto allowed=direct_endpoint_permissions(permissions,requested);
    if(!fixed||!product_delta_permitted(baseline,seed.candidate,allowed))return {};
    const auto delta=draft_delta(baseline,seed.candidate);
    if(!delta||delta->size()!=1U||delta->front().instance!=seed.coordinate.instance||
       delta->front().slot!=seed.coordinate.slot)return {};
    const auto first=std::find_if(fixed->begin(),fixed->end(),[&](const auto& bound){
        return same_coordinate(bound.request,seed.coordinate)&&bound.request.slot==seed.coordinate.slot;
    });
    if(first==fixed->end())return {};
    const auto anchor=bind_coordinate(seed.candidate,first->request,sample_rate);
    if(!anchor||!std::isfinite(seed.target_u)||
       std::abs(anchor->initial_u-seed.target_u)>1e-12)return {};
    const auto physical=first->transform.from_normalized(seed.target_u);
    if(!physical)return {};
    const m09_frozen::NativePhysicalField field{first->request.field,first->request.band,*physical};
    const auto expected=apply_canonical_physical_fields(delta->front().before,
        std::span<const m09_frozen::NativePhysicalField>{&field,1});
    if(!expected||*expected!=delta->front().after||delta->front().prior_bypass||
       delta->front().next_bypass)return {};
    std::vector<CoordinateRequest> requests{first->request};
    for(const auto& bound:*fixed) {
        if(requests.size()>=m10_frozen::kMaxActiveCoordinates)break;
        if(same_coordinate(bound.request,first->request))continue;
        const auto rebound=bind_coordinate(seed.candidate,bound.request,sample_rate);
        if(!rebound||rebound->transform.kind()!=bound.transform.kind()||
           rebound->transform.lower()!=bound.transform.lower()||
           rebound->transform.upper()!=bound.transform.upper()||
           rebound->weight!=bound.weight)continue;
        requests.push_back(bound.request);
    }
    return search_coordinates(baseline,seed.candidate,requests,sample_rate,allowed);
}
} // namespace rgsml::app::l3_automatch::canonical
