#pragma once
#include "l3_canonical_seed_permissions.hpp"
#include <algorithm>
namespace rgsml::app::l3_automatch::canonical {
// Replacing the selected routing is an explicit experiment permission.
// Keep all other routes if the original PEQ is active. When it was
// bypassed, preserve unrelated bands disabled to avoid activating them.
[[nodiscard]] inline std::optional<dsp::ParametricEqParameters> canonical_eq_seed(
    const dsp::ParametricEqParameters& prior,bool prior_bypassed,
    const dsp::ParametricEqParameters* tonal,const dsp::ParametricEqParameters* side) {
    if(!tonal&&!side)return {};
    std::vector<dsp::EqBandParameters> bands;
    for(const auto& band:prior.bands()) {
        if((tonal&&band.routing()==dsp::EqRouting::STEREO)||
           (side&&band.routing()==dsp::EqRouting::SIDE))continue;
        if(prior_bypassed&&band.enabled()) {
            const auto disabled=dsp::EqBandParameters::create(band.band_id(),false,
                band.filter_type(),band.routing(),band.payload());
            if(!disabled)return {};
            bands.push_back(*disabled.value());
        } else bands.push_back(band);
    }
    const auto append=[&](const dsp::ParametricEqParameters* source,dsp::EqRouting route) {
        if(!source)return true;
        if(source->bands().empty())return false;
        for(const auto& band:source->bands()) {
            if(!band.enabled()||band.routing()!=route||band.band_id().is_nil()||
               std::any_of(bands.begin(),bands.end(),[&](const auto& other){return other.band_id()==band.band_id();}))
                return false;
            bands.push_back(band);
        }
        return true;
    };
    if(!append(tonal,dsp::EqRouting::STEREO)||!append(side,dsp::EqRouting::SIDE))return {};
    const auto merged=dsp::ParametricEqParameters::create(std::move(bands));
    if(!merged)return {};
    return *merged.value();
}
} // namespace rgsml::app::l3_automatch::canonical
