#pragma once
#include "l3_canonical_seed_protected_ids.hpp"
#include "l3_m09_native_fixed_seed_geometry.hpp"
#include "l3_m09_native_owner_allocations.hpp"
#include "l3_canonical_tonal_joint_refit.hpp"
#include "l3_canonical_adaptive_dynamics.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Immutable measured inputs for analytical strategies. No owner, renderer,
// session or mutable project. Admission and allocation stay outside.
struct EngineAnalyticalSeedFacts final {
    const Baseline& baseline;
    const m11_frozen::NativeFixedPopulation& fixed;
    const m08_frozen::AmountConfig& amount;
    const std::array<bool,4>& requested;
    const m09_frozen::NativeFixedSeedGeometry& geometry;
    core::SampleRate rate;
    std::uint32_t channels;
    double independent_ceiling;
    bool events_comparable;
};
[[nodiscard]] inline std::optional<m09_frozen::NativeFamilySeedBank>
derive_engine_v1_analytical_bank(const EngineAnalyticalSeedFacts& facts,
    m09_frozen::NativeOwnerAllocations& allocations,const std::vector<core::Uuid>& dynamic_ids,
    bool mixed_direction,bool crest_probe,bool tonal_refit,bool adaptive_dynamics,bool tonal_geometry) {
    namespace m=m09_frozen;
    const auto& baseline=facts.baseline;
    const auto& fixed=facts.fixed;
    const auto& amount=facts.amount;
    const auto& requested=facts.requested;
    const auto& geometry=facts.geometry;
    const auto rate=facts.rate;
    const auto channels=facts.channels;
    const auto independent_ceiling=facts.independent_ceiling;
    const auto events_comparable=facts.events_comparable;
    const auto& nodes=baseline.chain.instances();
    // Do not infer the preterminal population from primary slot positions
    // when an additional active Stereo or P2 processor is present.
    const bool stereo_insertion=std::none_of(nodes.begin(),nodes.end(),[](const auto& node){
        const auto slot=slot_for_type(node.module_type_id());
        return node.active()&&(slot==Slot::stereo||slot==Slot::p2);
    });
    auto bank=m::derive_native_automatic_seed_bank(fixed,amount,requested,geometry.tonal,geometry.side,
        geometry.side_denominator,geometry.common_low,geometry.common_high,rate,
        channels,independent_ceiling,
        events_comparable,stereo_insertion,dynamic_ids,
        [&](auto role,const auto& atom){return allocations.band(role,atom);},mixed_direction,crest_probe);
    if(allocations.failed())return {};
    // The residual is measured on Fixed. Replacing an already active
    // stereo curve would remove part of Fixed, invalidating this proxy.
    // Keep that case on the ordinary seed path.
    if((tonal_refit||tonal_geometry)&&bank&&!bank->tonal.empty()&&!nodes[*baseline.inventory.positions[1]].active()) {
        const auto population=m::native_tonal_fit_population(fixed,amount,requested,geometry.tonal);
        if(!population)return {};
        for(auto& prefix:bank->tonal) {
            const auto fitted=refit_tonal_seed(prefix.payload,population->active,rate,tonal_geometry);
            if(!fitted)return {};
            prefix.canonical_refit_initial_cost=fitted->initial_proxy_cost;
            prefix.canonical_refit_final_cost=fitted->final_proxy_cost;
            prefix.canonical_refit_moves=fitted->accepted_moves;
            prefix.canonical_geometry_moves=fitted->geometry_moves;
            prefix.canonical_gain_only_proxy_cost=fitted->gain_only_proxy_cost;
            if((fitted->accepted_moves||fitted->geometry_moves)&&fitted->payload!=prefix.payload)
                prefix.canonical_refitted_payload=fitted->payload;
        }
    }
    if(adaptive_dynamics&&bank&&!bank->spectral.empty()&&!nodes[*baseline.inventory.positions[2]].active()) {
        auto& prefix=bank->spectral.front();
        prefix.canonical_expansion_payload=adaptive_expansion_payload(prefix,
            static_cast<std::uint32_t>(rate.value()),channels);
    }
    return bank;
}
} // namespace rgsml::app::l3_automatch::canonical
