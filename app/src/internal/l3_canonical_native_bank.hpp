#pragma once
#include "l3_canonical_qualification_context.hpp"
#include "l3_canonical_seed_protected_ids.hpp"
#include "l3_m09_native_fixed_seed_geometry.hpp"
#include "l3_m09_native_owner_allocations.hpp"
#include "l3_native_event_context.hpp"
#include "l3_canonical_tonal_joint_refit.hpp"
#include "l3_canonical_adaptive_dynamics.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Derive hypotheses from the actual independent Fixed and P/G sources.
// Never copy a qualified REF_LINKED winner or invent event evidence.
[[nodiscard]] inline std::optional<m09_frozen::NativeFamilySeedBank> derive_canonical_native_bank(
    const Baseline& baseline,const m10_frozen::P2NativeProductWorkerScope& owners,
    const OriginalPreparedReferenceNativeFacts& originals,const m11_frozen::NativeFixedPopulation& fixed,
    const ProductNativeOnePassSpec& spec,const std::string& generation,
    const m08_frozen::AmountConfig& amount,const std::array<bool,4>& requested,double independent_ceiling,
    m09_frozen::NativeOwnerAllocations::AllocateUuid allocate,std::span<const core::Uuid> project_ids,
    bool mixed_direction=false,bool crest_probe=false,bool tonal_refit=false,bool adaptive_dynamics=false,bool tonal_geometry=false) {
    namespace m=m09_frozen;
    if(!qualification_context(owners,fixed,generation,amount,requested,independent_ceiling)||
       baseline.registry!=owners.frozen_registry||!baseline.matches(owners.frozen_manual,owners.frozen_manual_bindings)||
       !original_pair_matches_product_owner(originals,owners.current_owner))return {};
    if(!baseline.inventory.usable())return {};
    const auto& nodes=baseline.chain.instances();
    for(std::size_t k=0;k<6U;++k)
        if(!baseline.inventory.positions[k]||*baseline.inventory.positions[k]>=nodes.size()||
           slot_for_type(nodes[*baseline.inventory.positions[k]].module_type_id())!=static_cast<Slot>(k))return {};
    if(baseline.inventory.has_p2()&&(*baseline.inventory.positions[6]>=nodes.size()||
       slot_for_type(nodes[*baseline.inventory.positions[6]].module_type_id())!=Slot::p2))return {};
    const auto empty=dsp::ProcessingChain::restore(*owners.frozen_registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},1U,{});
    if(!empty)return {};
    const auto fixed_job=M10P2RealNativeProductJob::create_preserving_user_terminal(
        owners.current_owner,owners.current_prepared,owners.frozen_registry,
        owners.frozen_manual,owners.frozen_manual_bindings,*empty.value(),{},
        fixed.exact_fixed_ticket,owners.maximum_block_frames,true);
    if(!fixed_job||fixed_job.value()->exact_fixed_graph_content()!=
        std::optional<m10_frozen::ExactCacheBytes>{fixed.exact_fixed_graph_content})return {};
    const auto protected_ids=seed_protected_ids(baseline,project_ids);
    if(!protected_ids)return {};
    m::NativeOwnerAllocations allocations(std::move(allocate),*protected_ids);
    std::vector<core::Uuid> dynamic_ids;
    for(std::size_t i=0;i<3U;++i) {
        const auto id=allocations.dynamic_band(i);
        if(!id)return {};
        dynamic_ids.push_back(*id);
    }
    const auto format=owners.current_prepared->view().format();
    const auto rate=format.sample_rate();
    const auto geometry=m::derive_native_fixed_seed_geometry(fixed,originals,spec,
        static_cast<std::uint32_t>(rate.value()));
    if(!geometry)return {};
    const auto events=inspect_native_event_context(originals,fixed,owners.current_owner,generation);
    // Do not infer the preterminal population from primary slot positions
    // when an additional active Stereo or P2 processor is present.
    const bool stereo_insertion=std::none_of(nodes.begin(),nodes.end(),[](const auto& node){
        const auto slot=slot_for_type(node.module_type_id());
        return node.active()&&(slot==Slot::stereo||slot==Slot::p2);
    });
    auto bank=m::derive_native_automatic_seed_bank(fixed,amount,requested,geometry->tonal,geometry->side,
        geometry->side_denominator,geometry->common_low,geometry->common_high,rate,
        static_cast<std::uint32_t>(format.channel_count()),independent_ceiling,
        events.exact_comparable,stereo_insertion,dynamic_ids,
        [&](auto role,const auto& atom){return allocations.band(role,atom);},mixed_direction,crest_probe);
    if(allocations.failed())return {};
    // The residual is measured on Fixed. Replacing an already active
    // stereo curve would remove part of Fixed, invalidating this proxy.
    // Keep that case on the ordinary seed path.
    if((tonal_refit||tonal_geometry)&&bank&&!bank->tonal.empty()&&!nodes[*baseline.inventory.positions[1]].active()) {
        const auto population=m::native_tonal_fit_population(fixed,amount,requested,geometry->tonal);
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
            static_cast<std::uint32_t>(rate.value()),static_cast<std::uint32_t>(format.channel_count()));
    }
    return bank;
}
} // namespace rgsml::app::l3_automatch::canonical
