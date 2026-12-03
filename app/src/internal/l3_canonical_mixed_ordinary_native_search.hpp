#pragma once
#include "l3_canonical_mixed_ordinary_seed_stream.hpp"
#include "l3_canonical_native_bank.hpp"
#include "l3_canonical_native_search_experiment.hpp"
#include <set>

namespace rgsml::app::l3_automatch::canonical {
struct MixedOrdinaryNativeSearch final {
    MixedOrdinarySeedStream stream;
    std::optional<NativeSearchExperiment> experiment;
    [[nodiscard]] bool diagnostic_candidate_ready()const noexcept {
        return experiment&&experiment->diagnostic_candidate_ready();
    }
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

// One measured P/G/F population supplies both existing-instance
// strength probes and ordinary additions. One common seed screen, IDIR
// allowance and reserved independent fresh replay: no parallel solver
// tournament or second unbounded legacy optimization.
[[nodiscard]] inline std::optional<MixedOrdinaryNativeSearch> run_mixed_ordinary_native_search(
    const Baseline& baseline,const m10_frozen::P2NativeProductWorkerScope& owners,
    const OriginalPreparedReferenceNativeFacts& originals,const m11_frozen::NativeFixedPopulation& fixed,
    const ProductNativeOnePassSpec& spec,const std::string& generation,
    const m08_frozen::AmountConfig& amount,const std::array<bool,4>& requested,double independent_ceiling,
    bool file_based_lra_policy_attested,const SearchBudget& budget,const SeedPermissions& permissions,
    m09_frozen::NativeOwnerAllocations::AllocateUuid allocate,std::span<const core::Uuid> project_ids,
    std::optional<m09_frozen::NativeP2CoordinatePolicy> p2_policy={},
    const std::atomic<bool>* cancellation=nullptr,SeedParallelContext* parallel=nullptr,
    IncumbentPreview* preview=nullptr) {
    namespace m=m09_frozen;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!allocate||!permissions.allow_ordinary_additions||!file_based_lra_policy_attested||
       !valid_search_budget(budget)||budget.complement_attempts||budget.peak_repair_attempts||budget.tonal_gain_attempts||
       !qualification_context(owners,fixed,generation,amount,requested,independent_ceiling)||
       baseline.registry!=owners.frozen_registry||!baseline.matches(owners.frozen_manual,owners.frozen_manual_bindings)||
       !original_pair_matches_product_owner(originals,owners.current_owner))return {};
    const auto gate=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!gate.valid_current||gate.all_requested_targets_met)return {};
    const auto rate=owners.current_prepared->view().format().sample_rate().value();
    const auto allowed=direct_endpoint_permissions(permissions,gate.corrective);
    auto existing=existing_instance_seeds(baseline,rate,allowed,gate.corrective,
        budget.refinement.step,budget.seed_attempts,p2_policy);
    if(!existing)return {};
    const auto protected_ids=seed_protected_ids(baseline,project_ids);
    if(!protected_ids)return {};
    // All newly allocated band and module IDs share one collision ledger,
    // including across the bank and proposal-role allocators.
    std::set<core::Uuid> used(protected_ids->begin(),protected_ids->end());
    bool allocation_failed=false;
    const auto checked_allocate=[&]() {
        const auto id=allocate();
        if(id.is_nil()||!used.insert(id).second){allocation_failed=true;return core::Uuid{};}
        return id;
    };
    auto bank=derive_canonical_native_bank(baseline,owners,originals,fixed,spec,generation,
        amount,requested,independent_ceiling,checked_allocate,*protected_ids);
    if(!bank||stopped()||allocation_failed)return {};
    auto requests=domain_seed_requests(baseline,*bank,gate.corrective,false,false);
    if(!requests)return {};
    // An optional new P2 follows the existing validated seed policy; a
    // previously installed terminal is never duplicated or replaced.
    if(gate.corrective[3]&&!baseline.inventory.has_p2()&&allowed.allow_payload_change[6]&&allowed.allow_activation[6]) {
        bank->owned_p2=m::default_native_owned_p2_seed(independent_ceiling);
        if(bank->owned_p2) {
            if(bank->gain) {
                m::AbstractFamilyChoice f;f.loudness=m::LoudnessMode::gain_with_terminal_limiter;
                (*requests)[3].push_back({f});
            }
            m::AbstractFamilyChoice f;f.loudness=m::LoudnessMode::terminal_limiter_only;
            (*requests)[3].push_back({f});
            if(!p2_policy)p2_policy=bank->owned_p2->policy;
        }
    }
    m::NativeOwnerAllocations allocations(checked_allocate,*protected_ids);
    std::vector<AnchoredOrdinarySeed> additions;
    const auto add=[&](const SeedRequest& request) {
        if(stopped()||allocations.failed()||allocation_failed)return false;
        const auto draft=ordinary_addition_family_seed(baseline,*bank,request,allowed,allocations,*protected_ids);
        if(!draft)return false;
        if(std::any_of(additions.begin(),additions.end(),[&](const auto& item){
            return item.entry.candidate->candidate_identity==draft->candidate_identity;
        }))return false;
        const auto anchor=ordinary_addition_inventory(baseline,*draft,rate,allowed,gate.corrective,p2_policy);
        if(!anchor)return false;
        additions.push_back({{request,SeedDisposition::ready,*draft},*anchor});
        return true;
    };
    // Place an actual multidomain additive proposal early in Joint.
    // Use only first individually legal proposals, never combine their
    // scores or treat a same-family payload as an extra measurement.
    SeedRequest joint;
    std::size_t joint_domains=0U;
    for(std::size_t d=0;d<requests->size();++d) {
        for(const auto& req:(*requests)[d]) {
            if(!ordinary_addition_family_seed(baseline,*bank,req,allowed,allocations,*protected_ids))continue;
            const auto& f=req.family;
            if(d==0U)joint.family.tonal_eq_prefix=f.tonal_eq_prefix;
            else if(d==1U){
                joint.family.spectral_dynamic_eq_prefix=f.spectral_dynamic_eq_prefix;
                joint.family.macro=f.macro;joint.family.micro=f.micro;
            }else if(d==2U){
                joint.family.stereo_side_eq_prefix=f.stereo_side_eq_prefix;
                joint.family.stereo_mode_index=f.stereo_mode_index;
            }else joint.family.loudness=f.loudness;
            ++joint_domains;break;
        }
    }
    if(joint_domains>=2U)(void)add(joint);
    const auto ordered=schedule_domain_requests(*requests);
    if(ordered)for(const auto& req:*ordered) {
        if(stopped()||allocation_failed||allocations.failed())return {};
        if(additions.size()>=budget.seed_attempts)break;
        (void)add(req);
    }
    if(stopped()||allocation_failed||allocations.failed())return {};
    auto stream=merge_ordinary_seed_streams(baseline,*existing,additions,rate,allowed,gate.corrective,
        budget.seed_attempts,p2_policy);
    if(!stream)return {};
    MixedOrdinaryNativeSearch out{std::move(*stream),{}};
    if(out.stream.entries.empty())return out;
    out.experiment=run_native_search_experiment(baseline,out.stream.entries,owners,originals,fixed,spec,
        generation,amount,requested,independent_ceiling,file_based_lra_policy_attested,budget,allowed,
        [&](const CandidateDraft& selected){return out.stream.anchor_for(selected);},cancellation,parallel,preview);
    if(!out.experiment)return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
