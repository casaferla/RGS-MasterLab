#pragma once
#include "l3_canonical_delta_permissions.hpp"
#include "l3_canonical_seed_protected_ids.hpp"
#include "l3_canonical_deq_default_reuse.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Independent publication-boundary check for direct Joint / Sequential.
// The selected solver cannot acquire another family's edit authority by
// creating a valid graph, nor edit an unrelated EQ band of a shared family.
// This is topology and payload authority, not a numerical quality policy.
[[nodiscard]] inline bool direct_endpoint_peq_routing_permitted(
    dsp::EqRouting routing,const std::array<bool,4>& domains) noexcept {
    return (routing==dsp::EqRouting::STEREO&&domains[0])||
           (routing==dsp::EqRouting::SIDE&&domains[2]);
}

[[nodiscard]] inline bool direct_endpoint_candidate_permitted(
    const Baseline& baseline,const CandidateDraft& candidate,const SeedPermissions& permissions,
    const std::array<bool,4>& corrective) {
    if(!std::any_of(corrective.begin(),corrective.end(),[](bool selected){return selected;})||
       !product_delta_permitted(baseline,candidate,direct_endpoint_permissions(permissions,corrective)))
        return false;
    if(candidate.chain.instances().size()>baseline.chain.instances().size()){
        const auto adds=reconstruct_ordinary_additions(baseline.registry,baseline.chain,baseline.bindings,
            candidate.chain,candidate.bindings);
        if(!adds)return false;
        for(const auto& add:*adds){
            if(add.type==multiband_eq_type){
                // The V2 predictor currently models stereo bell responses only.
                // Do not infer Side, Left, Right or dynamics authority from
                // the fact that the general typed module can render them.
                const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&add.parameters);
                if(!corrective[0]||!eq)return false;
                for(const auto& band:eq->bands())
                    if(!band.enabled()||band.routing()!=dsp::EqRouting::STEREO||
                       band.filter_type()!=dsp::EqFilterType::BELL)return false;
                continue;
            }
            if(slot_for_type(add.type)!=Slot::peq)continue;
            const auto* eq=std::get_if<dsp::ParametricEqParameters>(&add.parameters);
            if(!eq)return false;
            for(const auto& band:eq->bands())
                if(!direct_endpoint_peq_routing_permitted(band.routing(),corrective))return false;
        }
        return true;
    }
    const auto changes=draft_delta(baseline,candidate);
    if(!changes)return false;
    std::optional<std::vector<core::Uuid>> used;
    const auto new_band=[&](core::Uuid id){
        if(!used)used=seed_protected_ids(baseline,{});
        if(!used||id.is_nil()||std::find(used->begin(),used->end(),id)!=used->end())return false;
        used->push_back(id);return true;
    };
    for(const auto& change:*changes){
        // V1 keeps the previous guard. V2 can explicitly authorize
        // activation, but never override a suspended/disabled instance
        // or activate another family's payload outside the domain mask.
        if(change.next_bypass||(change.prior_bypass&&!permissions.allow_existing_activation))return false;
        if(change.prior_bypass&&!permissions.allow_activation[*slot_index(change.slot)])return false;
        if(std::holds_alternative<dsp::MultiBandEqParameters>(change.before)||
           std::holds_alternative<dsp::MultiBandEqParameters>(change.after)){
            if(change.slot!=Slot::peq||!corrective[0])return false;
            const bool neutral=baseline.native_mbeq==change.instance&&
                valid_native_mbeq_neutral_delta(change.before,change.after,change.prior_bypass,change.next_bypass);
            if(neutral){
                if(!permissions.allow_existing_activation)return false;
                continue;
            }
            if(baseline.native_mbeq==change.instance||!permissions.allow_existing_band_addition||
               !valid_mbeq_append_delta(change.before,change.after,change.prior_bypass,change.next_bypass))return false;
            const auto& before=std::get<dsp::MultiBandEqParameters>(change.before);
            const auto& after=std::get<dsp::MultiBandEqParameters>(change.after);
            for(std::size_t k=before.bands().size();k<after.bands().size();++k)
                if(!new_band(after.bands()[k].band_id()))return false;
            continue;
        }
        if(change.slot==Slot::peq){
            const auto* before=std::get_if<dsp::ParametricEqParameters>(&change.before);
            const auto* after=std::get_if<dsp::ParametricEqParameters>(&change.after);
            if(!before||!after||before->bands().size()>after->bands().size())return false;
            if(before->bands().size()!=after->bands().size()){
                if(!permissions.allow_existing_band_addition||change.prior_bypass)return false;
                for(std::size_t k=before->bands().size();k<after->bands().size();++k){
                    const auto& b=after->bands()[k];
                    if(!b.enabled()||!direct_endpoint_peq_routing_permitted(b.routing(),corrective)||!new_band(b.band_id()))return false;
                }
            }
            for(std::size_t k=0;k<before->bands().size();++k){
                const auto& a=before->bands()[k];
                const auto& b=after->bands()[k];
                // Activation makes even unchanged enabled bands audible.
                if(change.prior_bypass&&b.enabled()&&!direct_endpoint_peq_routing_permitted(b.routing(),corrective))return false;
                if(a==b)continue;
                if(a.band_id()!=b.band_id()||a.routing()!=b.routing()||
                   !a.enabled()||!b.enabled()||
                   !direct_endpoint_peq_routing_permitted(a.routing(),corrective))return false;
            }
        }
        if(change.slot==Slot::dynamic_eq){
            const auto* before=std::get_if<dsp::DynamicEqParameters>(&change.before);
            const auto* after=std::get_if<dsp::DynamicEqParameters>(&change.after);
            if(!before||!after||before->bands().size()>after->bands().size())return false;
            // Preserve all retained band identities even for same-size
            // edits. A changed band ID is not a continuous coordinate.
            for(std::size_t k=0;k<before->bands().size();++k)
                if(before->bands()[k].spec().band_id!=after->bands()[k].spec().band_id)return false;
            if(before->bands().size()!=after->bands().size()){
                if(!permissions.allow_existing_band_addition)return false;
                if(change.prior_bypass){
                    const auto primary=baseline.inventory.positions[*slot_index(Slot::dynamic_eq)];
                    if(!permissions.allow_existing_activation||!deq_factory_default(*before)||!primary||
                       baseline.chain.instances()[*primary].instance_id()!=change.instance)return false;
                }
                for(std::size_t k=0;k<before->bands().size();++k){
                    const auto& a=before->bands()[k].spec();const auto& b=after->bands()[k].spec();
                    if(a.band_id!=b.band_id||a.routing!=b.routing||a.enabled!=b.enabled)return false;
                }
                for(std::size_t k=before->bands().size();k<after->bands().size();++k){
                    const auto& b=after->bands()[k].spec();
                    if(!b.enabled||b.routing!=dsp::EqRouting::STEREO||!new_band(b.band_id))return false;
                }
            }
        }
        if(change.slot==Slot::p2){
            const auto* before=std::get_if<dsp::StreamingTruePeakLimiterParameters>(&change.before);
            const auto* after=std::get_if<dsp::StreamingTruePeakLimiterParameters>(&change.after);
            if(!before||!after||before->ceiling_db_tp()!=after->ceiling_db_tp()||
               before->margin_percent()!=after->margin_percent())return false;
        }
    }
    return true;
}
} // namespace rgsml::app::l3_automatch::canonical
