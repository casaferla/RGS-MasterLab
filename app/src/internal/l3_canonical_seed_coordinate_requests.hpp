#pragma once
#include "l3_canonical_search_coordinates.hpp"
#include "l3_canonical_coordinate_payload.hpp"
#include "l3_canonical_coordinate_priority.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Diagnostic inventory hypothesis: only newly active/changed ordinary
// slots and their newly active/changed bands. Frequency needs original
// M09 interval evidence and is intentionally not invented here.
[[nodiscard]] inline std::optional<CoordinateInventory> seed_strength_coordinates(
    const Baseline& baseline,const CandidateDraft& seed,std::int64_t sample_rate,
    const SeedPermissions& permissions,
    std::optional<m09_frozen::NativeP2CoordinatePolicy> p2_policy={},bool include_active_input_gain=false) {
    using F=m09_frozen::NativeField;
    if(!delta_permitted(baseline,seed,permissions))return {};
    const auto changes=draft_delta(baseline,seed);
    if(!changes)return {};
    std::vector<CoordinateRequest> requests;
    for(const auto& item:*changes) {
        const auto i=slot_index(item.slot);
        const auto position=coordinate_instance_position(seed,
            CoordinateRequest{item.slot,item.instance,F::gain_db,{},{},{}});
        if(!i||!position||!permissions.allow_payload_change[*i]||
           !seed.chain.instances()[*position].active())continue;
        const auto add=[&](F field,std::optional<core::Uuid> band={}) {
            CoordinateRequest req{item.slot,item.instance,field,band,{},
                item.slot==Slot::p2?p2_policy:std::nullopt};
            const auto coordinate=bind_coordinate(seed,req,sample_rate);
            if(!coordinate)return;
            const m09_frozen::NativePhysicalField unchanged{field,band,coordinate->initial_physical};
            const auto decoded=apply_canonical_physical_fields(item.after,
                std::span<const m09_frozen::NativePhysicalField>{&unchanged,1});
            if(decoded&&*decoded==item.after)requests.push_back(std::move(req));
        };
        switch(item.slot) {
        case Slot::input_gain:add(F::gain_db);break;
        case Slot::p2:if(p2_policy)add(F::p2_drive_db);break;
        case Slot::transient:add(F::attack_amount_db);add(F::sustain_amount_db);break;
        case Slot::compressor:add(F::threshold_dbfs);add(F::ratio);add(F::mix_percent);break;
        case Slot::stereo:add(F::mid_gain_db);add(F::side_gain_db);add(F::low_width_percent);break;
        case Slot::peq: {
            const auto* old=std::get_if<dsp::ParametricEqParameters>(&item.before);
            const auto* next=std::get_if<dsp::ParametricEqParameters>(&item.after);
            if(!old||!next)return {};
            for(const auto& band:next->bands()) {
                if(!band.enabled()||(!item.prior_bypass&&
                   std::find(old->bands().begin(),old->bands().end(),band)!=old->bands().end()))continue;
                add(F::gain_db,band.band_id());
            }
            break;
        }
        case Slot::dynamic_eq: {
            const auto* old=std::get_if<dsp::DynamicEqParameters>(&item.before);
            const auto* next=std::get_if<dsp::DynamicEqParameters>(&item.after);
            if(!old||!next)return {};
            for(const auto& band:next->bands()) {
                if(!band.spec().enabled||(!item.prior_bypass&&
                   std::find(old->bands().begin(),old->bands().end(),band)!=old->bands().end()))continue;
                add(F::range_db,band.spec().band_id);add(F::threshold_dbfs,band.spec().band_id);
                add(F::ratio,band.spec().band_id);
            }
            break;
        }
        }
    }
    // An explicitly allowed, already-active ordinary input gain can be
    // explored even when the seed only changed another processor.
    // Never implicitly activate a bypassed gain or invent a P2 slot.
    if(include_active_input_gain&&permissions.allow_payload_change[0]) {
        const auto nodes=seed.chain.instances();
        const bool expanded=!inspect(baseline.chain,baseline.bindings).usable();
        for(std::size_t k=0;k<nodes.size();++k) {
            // Preserve the historical singleton inventory; expanded graphs
            // admit every active gain independently by immutable instance ID.
            if(!expanded&&k!=0U)break;
            if(!nodes[k].active()||slot_for_type(nodes[k].module_type_id())!=Slot::input_gain)continue;
            CoordinateRequest req{Slot::input_gain,nodes[k].instance_id(),F::gain_db,{},{},{}};
            if(std::any_of(requests.begin(),requests.end(),[&](const auto& r){return same_coordinate(r,req);}))continue;
            if(bind_coordinate(seed,req,sample_rate))requests.push_back(req);
        }
    }
    if(requests.empty()||requests.size()>m10_frozen::kMaxActiveCoordinates)return {};
    return search_coordinates(baseline,seed,requests,sample_rate,permissions);
}
} // namespace rgsml::app::l3_automatch::canonical
