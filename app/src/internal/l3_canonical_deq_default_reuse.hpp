#pragma once
#include <rgsml/dsp/dynamic_eq_parameters.hpp>
#include <algorithm>
#include <optional>
#include <span>

namespace rgsml::app::l3_automatch::canonical {
// A factory-default payload is a necessary, not sufficient, condition
// for reuse. Bypass/owner/permission are checked by the graph caller.
[[nodiscard]] inline bool deq_factory_default(const dsp::DynamicEqParameters& value){
    if(value.bands().size()!=1U)return false;
    const auto initial=dsp::DynamicEqParameters::create_default(value.bands().front().spec().band_id);
    return initial&&*initial.value()==value;
}
[[nodiscard]] inline std::optional<dsp::DynamicEqParameters> deq_default_reuse_payload(
    const dsp::DynamicEqParameters& prior,const dsp::DynamicEqParameters& proposed,
    bool allowGrowth,std::span<const core::Uuid> protectedIds={}){
    if(!deq_factory_default(prior)||proposed.bands().empty()||
       (!allowGrowth&&proposed.bands().size()!=1U))return {};
    const auto retained=prior.bands().front().spec().band_id;
    if(retained.is_nil())return {};
    std::vector<dsp::DynamicEqBandParameters> bands;
    bands.reserve(proposed.bands().size());
    for(std::size_t k=0;k<proposed.bands().size();++k){
        auto spec=proposed.bands()[k].spec();
        if(spec.band_id.is_nil()||!spec.enabled||spec.routing!=dsp::EqRouting::STEREO)return {};
        if(k==0U)spec.band_id=retained;
        else if(spec.band_id==retained||
            std::find(protectedIds.begin(),protectedIds.end(),spec.band_id)!=protectedIds.end())return {};
        if(std::any_of(bands.begin(),bands.end(),[&](const auto& band){
            return band.spec().band_id==spec.band_id;
        }))return {};
        const auto band=dsp::DynamicEqBandParameters::create(spec);
        if(!band)return {};
        bands.push_back(*band.value());
    }
    const auto payload=dsp::DynamicEqParameters::create(std::move(bands));
    if(!payload)return {};
    return *payload.value();
}
}
