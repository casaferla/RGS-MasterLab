#pragma once
#include "l3_canonical_slots.hpp"
#include <rgsml/dsp/module_parameter_payload.hpp>
#include <algorithm>
#include <set>
#include <cmath>

namespace rgsml::app::l3_automatch::canonical {
// Family authority is distinct from primary-slot identity. Only expanded
// ordinary draft/receipt paths may use this map.
[[nodiscard]] constexpr std::optional<Slot> ordinary_edit_slot(std::string_view type) noexcept {
    return type==multiband_eq_type?std::optional<Slot>{Slot::peq}:slot_for_type(type);
}
// Incremental reuse of a live MBEQ appends the newly fitted residual
// curve. All pre-existing bands (including user routes and disabled bands)
// are immutable; the current operation may refine only the appended IDs.
[[nodiscard]] inline bool valid_mbeq_append_delta(
    const dsp::ModuleParameterPayload& before,const dsp::ModuleParameterPayload& after,
    bool prior_bypass,bool next_bypass) {
    const auto* old=std::get_if<dsp::MultiBandEqParameters>(&before);
    const auto* next=std::get_if<dsp::MultiBandEqParameters>(&after);
    if(!old||!next||prior_bypass||next_bypass||next->bands().size()<=old->bands().size()||
       next->bands().size()>32U||!std::equal(old->bands().begin(),old->bands().end(),next->bands().begin()))return false;
    std::set<core::Uuid> ids;
    for(std::size_t i=0;i<next->bands().size();++i){
        const auto& b=next->bands()[i];
        if(b.band_id().is_nil()||!ids.insert(b.band_id()).second)return false;
        if(i<old->bands().size())continue;
        const auto* bell=std::get_if<dsp::BellPayload>(&b.payload());
        if(!b.enabled()||b.routing()!=dsp::EqRouting::STEREO||
           b.filter_type()!=dsp::EqFilterType::BELL||!bell||
           !std::isfinite(bell->gain_db)||std::abs(bell->gain_db)>3.0)return false;
    }
    return true;
}
} // namespace rgsml::app::l3_automatch::canonical
