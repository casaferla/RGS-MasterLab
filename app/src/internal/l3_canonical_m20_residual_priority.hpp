#pragma once
#include "l3_canonical_coordinate_priority.hpp"
#include "l3_canonical_coordinate_decode.hpp"
#include "l3_canonical_native_qualification.hpp"
#include "l3_native_component_frequency.hpp"
#include <rgsml/dsp/parametric_eq_response.hpp>

namespace rgsml::app::l3_automatch::canonical {
// Scheduling evidence only, not a new loss, target or M11 permission.
// Only exact located M20 T01 cells enter; no fallback-grid invention.
struct M20LocatedLoss final {
    double frequency_hz{},contribution{};
    dsp::EqRouting routing{dsp::EqRouting::STEREO};
    double target_minus_current{}; // signed native residual, not an assumed gain in dB
};
[[nodiscard]] inline std::vector<M20LocatedLoss> m20_tonal_losses(
    const m11_frozen::NativeFixedPopulation& population,const NativeDraftQualification& measured,
    const m10_frozen::TargetCost& fixed,Slot role=Slot::peq,
    std::span<const m05m06_real::T01ConfiguredBand> side_grid={}) {
    std::vector<M20LocatedLoss> out;
    if(role!=Slot::peq&&role!=Slot::dynamic_eq)return out;
    const auto ranked=rank_native_component_residuals(measured.components,measured.residuals,fixed,measured.target);
    if(!ranked)return out;
    for(const auto& cell:*ranked){
        // S03 is native multiband width; S04 correlation is not
        // a direct estimate of a Side EQ's gain effect.
        if(role==Slot::peq&&cell.binding_index<m07_frozen::kBindings.size()&&
           m07_frozen::kBindings[cell.binding_index].binding_id=="rgsml.reference-match.binding.stereo.s03"){
            if(!population.exact_independent_fixed_and_endpoint_safety_attested||
               !population.original_definition_authority||population.exact_definition_authority_content.empty()||
               cell.binding_index>=population.measured_fixed.size()||cell.contribution<=0.0)continue;
            const auto& slot=population.measured_fixed[cell.binding_index];
            const auto& binding=m07_frozen::kBindings[cell.binding_index];
            const auto& indices=population.original_definition_authority->s03_s06.exact_canonical_band_indices;
            if(slot.binding_id!=binding.binding_id||slot.source_feature_id!=binding.source_feature_id||
               !slot.feature_authority_attested||slot.exact_feature_dependency.empty()||
               side_grid.size()!=indices.size()||slot.configured.size()!=indices.size()||
               cell.component_index>=indices.size())continue;
            const auto k=cell.component_index;
            if(side_grid[k].canonical_index!=indices[k]||
               cell.selector!=std::to_string(indices[k])||
               slot.configured[k].candidate_native.selector!=cell.selector)continue;
            const auto location=residual_frequency(side_grid[k]);
            if(location)out.push_back({location->center_hz,cell.contribution,dsp::EqRouting::SIDE});
            continue;
        }
        const bool relevant=role==Slot::peq?cell.binding_index==0U:
            cell.binding_index>=15U&&cell.binding_index<=17U;
        if(!relevant||cell.contribution<=0.0)continue;
        const auto location=locate_native_residual_frequency(population,cell);
        if(location)out.push_back({location->center_hz,cell.contribution,dsp::EqRouting::STEREO,cell.target_minus_current});
    }
    return out;
}
// Use the actual typed filter's unit-gain response as a spatial
// sensitivity proxy. This ranks bands by overlap with measured residual
// loss rather than assuming a narrow band corrects the whole spectrum.
// Both directions still require real native qualification.
[[nodiscard]] inline std::vector<std::size_t> m20_tonal_probe_order(
    const CandidateDraft& center,const CoordinateInventory& inventory,
    std::span<const M20LocatedLoss> cells,Slot role=Slot::peq,bool* used=nullptr) {
    if(used)*used=false;
    auto order=ordered_slot_coordinates(inventory,role);
    if(role!=Slot::peq&&role!=Slot::dynamic_eq)return order;
    if(cells.empty()||inventory.center_identity!=center.candidate_identity)return order;
    const auto fs=core::SampleRate::create(inventory.sample_rate);
    if(!fs)return order;
    std::vector<double> frequencies;
    for(const auto& cell:cells){
        if(!std::isfinite(cell.frequency_hz)||cell.frequency_hz<20.0||
           cell.frequency_hz>(std::min)(20000.0,0.45*static_cast<double>(inventory.sample_rate))||
           !std::isfinite(cell.contribution)||cell.contribution<0.0)return order;
        frequencies.push_back(cell.frequency_hz);
    }
    std::vector<double> weight(inventory.bindings.size(),0.0);
    for(const auto index:order){
        const auto& req=inventory.bindings[index].request;
        if(!req.band)continue;
        const auto pos=coordinate_instance_position(center,req);
        if(!pos)continue;
        // A DEQ unit static shape only identifies spectral locality.
        // It is not a prediction of threshold, envelope or gain reduction.
        std::optional<dsp::EqBandParameters> unit;
        const auto& module=center.bindings[*pos].parameters;
        if(role==Slot::peq){
            const auto* eq=std::get_if<dsp::ParametricEqParameters>(&module);
            if(!eq)continue;
            const auto band=std::find_if(eq->bands().begin(),eq->bands().end(),[&](const auto& item){
                return item.band_id()==*req.band&&item.enabled()&&
                    (item.routing()==dsp::EqRouting::STEREO||item.routing()==dsp::EqRouting::SIDE);
            });
            if(band==eq->bands().end())continue;
            auto payload=band->payload();
            if(auto* bell=std::get_if<dsp::BellPayload>(&payload))bell->gain_db=1.0;
            else if(auto* shelf=std::get_if<dsp::ShelfPayload>(&payload))shelf->gain_db=1.0;
            else continue;
            const auto result=dsp::EqBandParameters::create(band->band_id(),true,band->filter_type(),
                band->routing(),std::move(payload));
            if(result)unit=*result.value();
        }else{
            const auto* eq=std::get_if<dsp::DynamicEqParameters>(&module);
            if(!eq)continue;
            const auto band=std::find_if(eq->bands().begin(),eq->bands().end(),[&](const auto& item){
                const auto& spec=item.spec();
                return spec.band_id==*req.band&&spec.enabled&&spec.routing==dsp::EqRouting::STEREO;
            });
            if(band==eq->bands().end())continue;
            const auto& spec=band->spec();
            using D=dsp::DynamicEqFilterType;
            const auto type=spec.filter_type==D::BELL?dsp::EqFilterType::BELL:
                spec.filter_type==D::LOW_SHELF?dsp::EqFilterType::LOW_SHELF:dsp::EqFilterType::HIGH_SHELF;
            const auto* bell=std::get_if<dsp::DynamicEqBellShape>(&spec.shape);
            const auto* shelf=std::get_if<dsp::DynamicEqShelfShape>(&spec.shape);
            if(!bell&&!shelf)continue;
            const dsp::EqBandPayload payload=bell?
                dsp::EqBandPayload{dsp::BellPayload{bell->frequency_hz,1.0,bell->q}}:
                dsp::EqBandPayload{dsp::ShelfPayload{shelf->frequency_hz,1.0,shelf->shelf_slope}};
            const auto result=dsp::EqBandParameters::create(spec.band_id,true,type,spec.routing,payload);
            if(result)unit=*result.value();
        }
        if(!unit)continue;
        const auto response=dsp::evaluate_band_response(*unit,frequencies,*fs.value());
        if(!response||response.value()->size()!=cells.size())continue;
        double overlap=0.0;
        for(std::size_t i=0;i<cells.size();++i){
            if(cells[i].routing!=unit->routing())continue;
            overlap+=cells[i].contribution*std::abs((*response.value())[i].magnitude_db);
        }
        if(std::isfinite(overlap)&&overlap>0.0){
            weight[index]=overlap;
            if(used)*used=true;
        }
    }
    // Preserve the established coordinate order for equal evidence.
    std::stable_sort(order.begin(),order.end(),[&](auto left,auto right){return weight[left]>weight[right];});
    return order;
}
// Inspect actual editable gain coordinates, not nominal module presence.
[[nodiscard]] inline bool has_mixed_spectral_gain_coordinates(
    const CandidateDraft& center,const CoordinateInventory& inventory) {
    if(inventory.center_identity!=center.candidate_identity)return false;
    bool tonal=false,side=false;
    using F=m09_frozen::NativeField;
    for(const auto& item:inventory.bindings){
        const auto& req=item.request;
        if(req.slot!=Slot::peq||req.field!=F::gain_db||!req.band)continue;
        const auto pos=coordinate_instance_position(center,req);
        if(!pos)continue;
        const auto* eq=std::get_if<dsp::ParametricEqParameters>(&center.bindings[*pos].parameters);
        if(!eq)continue;
        for(const auto& band:eq->bands()){
            if(band.band_id()!=*req.band||!band.enabled())continue;
            tonal=tonal||band.routing()==dsp::EqRouting::STEREO;
            side=side||band.routing()==dsp::EqRouting::SIDE;
        }
    }
    return tonal&&side;
}
// When Tonal or Stereo owns this block, prefer its authenticated
// spectral route. If that route has no usable coordinate overlap,
// fall back to the full measured ordering without inventing evidence.
[[nodiscard]] inline std::vector<std::size_t> m20_domain_probe_order(
    const CandidateDraft& center,const CoordinateInventory& inventory,
    std::span<const M20LocatedLoss> cells,Slot role,
    std::optional<std::size_t> domain,bool* used=nullptr) {
    if(role==Slot::peq&&domain&&(*domain==0U||*domain==2U)){
        const auto route=*domain==0U?dsp::EqRouting::STEREO:dsp::EqRouting::SIDE;
        std::vector<M20LocatedLoss> focused;
        for(const auto& cell:cells)if(cell.routing==route)focused.push_back(cell);
        bool focused_used=false;
        auto order=m20_tonal_probe_order(center,inventory,focused,role,&focused_used);
        if(focused_used){if(used)*used=true;return order;}
    }
    return m20_tonal_probe_order(center,inventory,cells,role,used);
}
// A bounded signed-residual hypothesis, not a predicted gain in dB.
// Only already authorized stereo PEQ gain coordinates can participate.
// Native admission and the existing objective decide both trial results.
[[nodiscard]] inline std::vector<CandidateDraft> m20_tonal_vector_pair(
    const Baseline& baseline,const CandidateDraft& center,const CoordinateInventory& inventory,
    std::span<const M20LocatedLoss> cells,double step,
    const std::vector<m10_frozen::ExactCacheBytes>& seen) {
    std::vector<CandidateDraft> out;
    if(inventory.center_identity!=center.candidate_identity||!std::isfinite(step)||
       step<=0.0||step>0.25)return out;
    const auto fs=core::SampleRate::create(inventory.sample_rate);
    if(!fs)return out;
    std::vector<double> frequencies,sign_mass;
    for(const auto& cell:cells){
        if(cell.routing!=dsp::EqRouting::STEREO)continue;
        if(!std::isfinite(cell.frequency_hz)||cell.frequency_hz<20.0||
           cell.frequency_hz>(std::min)(20000.0,0.45*static_cast<double>(inventory.sample_rate))||
           !std::isfinite(cell.contribution)||cell.contribution<0.0||
           !std::isfinite(cell.target_minus_current))return {};
        if(cell.contribution==0.0||cell.target_minus_current==0.0)continue;
        frequencies.push_back(cell.frequency_hz);
        sign_mass.push_back(std::copysign(cell.contribution,cell.target_minus_current));
    }
    if(frequencies.empty())return out;
    struct Direction final {std::size_t index;double projection;};
    std::vector<Direction> directions;
    using F=m09_frozen::NativeField;
    for(std::size_t i=0;i<inventory.bindings.size();++i){
        const auto& req=inventory.bindings[i].request;
        if(req.slot!=Slot::peq||req.field!=F::gain_db||!req.band)continue;
        const auto pos=coordinate_instance_position(center,req);
        if(!pos)continue;
        const auto* eq=std::get_if<dsp::ParametricEqParameters>(&center.bindings[*pos].parameters);
        if(!eq)continue;
        const auto band=std::find_if(eq->bands().begin(),eq->bands().end(),[&](const auto& item){
            return item.band_id()==*req.band&&item.enabled()&&item.routing()==dsp::EqRouting::STEREO;
        });
        if(band==eq->bands().end())continue;
        auto payload=band->payload();
        if(auto* bell=std::get_if<dsp::BellPayload>(&payload))bell->gain_db=1.0;
        else if(auto* shelf=std::get_if<dsp::ShelfPayload>(&payload))shelf->gain_db=1.0;
        else continue;
        const auto unit=dsp::EqBandParameters::create(band->band_id(),true,band->filter_type(),band->routing(),std::move(payload));
        if(!unit)continue;
        const auto response=dsp::evaluate_band_response(*unit.value(),frequencies,*fs.value());
        if(!response||response.value()->size()!=frequencies.size())continue;
        double projection=0.0;
        for(std::size_t j=0;j<frequencies.size();++j)
            projection+=sign_mass[j]*(*response.value())[j].magnitude_db;
        if(std::isfinite(projection)&&std::abs(projection)>0.0)directions.push_back({i,projection});
    }
    if(directions.size()<2U)return out;
    std::stable_sort(directions.begin(),directions.end(),[](const auto& a,const auto& b){
        return std::abs(a.projection)>std::abs(b.projection);
    });
    if(directions.size()>3U)directions.resize(3U);
    const auto strongest=std::abs(directions.front().projection);
    for(const double sign:{1.0,-1.0}){
        std::vector<double> next;
        for(const auto& binding:inventory.bindings)next.push_back(binding.initial_u);
        std::size_t changed=0U;
        for(const auto& direction:directions){
            const auto prior=next[direction.index];
            // Relative projection scales the step; no unit conversion or
            // extrapolated musical score is used.
            const auto proposed=std::clamp(prior+sign*step*(direction.projection/strongest),0.0,1.0);
            if(proposed!=prior){next[direction.index]=proposed;++changed;}
        }
        if(changed<2U)continue;
        auto draft=decode_coordinates(baseline,center,inventory,next);
        if(!draft||draft->candidate_identity==center.candidate_identity||
           std::find(seen.begin(),seen.end(),draft->candidate_identity)!=seen.end()||
           std::any_of(out.begin(),out.end(),[&](const auto& d){return d.candidate_identity==draft->candidate_identity;}))continue;
        out.push_back(std::move(*draft));
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
