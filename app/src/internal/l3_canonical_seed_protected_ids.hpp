#pragma once
#include "l3_canonical_baseline.hpp"

namespace rgsml::app::l3_automatch::canonical {
// A fresh candidate band must not alias an existing ordinary module or
// band. The owner additionally supplies the other project identities.
[[nodiscard]] inline std::optional<std::vector<core::Uuid>> seed_protected_ids(
    const Baseline& baseline,std::span<const core::Uuid> project_ids) {
    if(!baseline.matches(baseline.chain,baseline.bindings)||!inspect(baseline.chain,baseline.bindings).usable())return {};
    if(std::any_of(project_ids.begin(),project_ids.end(),[](const auto& id){return id.is_nil();}))return {};
    std::vector<core::Uuid> ids(project_ids.begin(),project_ids.end());
    const auto add=[&](core::Uuid id) {
        if(id.is_nil())return false;
        if(std::find(ids.begin(),ids.end(),id)==ids.end())ids.push_back(id);
        return true;
    };
    for(const auto& item:baseline.bindings) {
        if(!add(item.instance_id.uuid()))return {};
        if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&item.parameters))
            for(const auto& band:eq->bands())if(!add(band.band_id()))return {};
        if(const auto* eq=std::get_if<dsp::DynamicEqParameters>(&item.parameters))
            for(const auto& band:eq->bands())if(!add(band.spec().band_id))return {};
    }
    return ids;
}
} // namespace rgsml::app::l3_automatch::canonical
