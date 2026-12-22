#pragma once
#include "l3_canonical_seed_permissions.hpp"
#include <cmath>
namespace rgsml::app::l3_automatch::canonical {
enum class GainDestination:std::uint8_t {input_gain,p2_drive};
[[nodiscard]] inline std::optional<SlotEdit> canonical_gain_seed(
    const Baseline& baseline,double residual_db,GainDestination destination,
    const SeedPermissions& permissions) {
    if(!std::isfinite(residual_db)||std::abs(residual_db)>6.0||
       !inspect(baseline.chain,baseline.bindings).usable())return {};
    const auto make=[&](Slot slot,dsp::ModuleParameterPayload payload)->std::optional<SlotEdit>{
        if(!seed_edit_allowed(baseline,slot,payload,false,permissions))return {};
        const auto i=*slot_index(slot);
        return SlotEdit{slot,baseline.bindings[i].instance_id,std::move(payload),false};
    };
    if(destination==GainDestination::input_gain) {
        const auto* prior=std::get_if<dsp::GainParameters>(&baseline.bindings[0].parameters);
        if(!prior)return {};
        const auto next=dsp::GainParameters::create(
            (baseline.chain.instances()[0].active()?prior->gain_db():0.0)+residual_db);
        if(!next)return {};
        return make(Slot::input_gain,*next.value());
    }
    if(destination==GainDestination::p2_drive) {
        if(!inspect(baseline.chain,baseline.bindings).has_p2())return {};
        const auto* prior=std::get_if<dsp::StreamingTruePeakLimiterParameters>(&baseline.bindings[6].parameters);
        if(!prior)return {};
        // Activating P2 changes limiter behavior, not just gain. Always
        // re-render and measure; never assert equivalence with Input Gain.
        const auto next=dsp::StreamingTruePeakLimiterParameters::create(prior->ceiling_db_tp(),
            (baseline.chain.instances()[6].active()?prior->drive_db():0.0)+residual_db,prior->margin_percent());
        if(!next)return {};
        return make(Slot::p2,*next.value());
    }
    return {};
}
} // namespace rgsml::app::l3_automatch::canonical
