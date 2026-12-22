#pragma once
#include "l3_canonical_engine_seed_contract.hpp"
#include "l3_canonical_seed_protected_ids.hpp"
#include <atomic>
#include <cstdint>
#include <set>

namespace rgsml::app::l3_automatch::canonical {
// V1 seed strategy; host admits the original/Fixed owner and supplies
// the authenticated bank builder. No direct owner/session or renderer access.
// The ordering of allocations, existing probes, additions and deduplication
// is deliberately identical to the frozen V1 mixed path.
template<class DeriveBank>
[[nodiscard]] inline std::optional<MixedOrdinarySeedStream> build_engine_v1_mixed_seeds(
    const Baseline& baseline,std::int64_t rate,const std::array<bool,4>& corrective,
    double independent_ceiling,const SearchBudget& budget,const SeedPermissions& allowed,
    m09_frozen::NativeOwnerAllocations::AllocateUuid allocate,std::span<const core::Uuid> project_ids,
    std::optional<m09_frozen::NativeP2CoordinatePolicy> p2_policy,
    DeriveBank&& derive_bank,const std::atomic<bool>* cancellation=nullptr) {
    namespace m=m09_frozen;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    auto existing=existing_instance_seeds(baseline,rate,allowed,corrective,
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
    auto bank=derive_bank(checked_allocate,*protected_ids);
    if(!bank||stopped()||allocation_failed)return {};
    auto requests=domain_seed_requests(baseline,*bank,corrective,false,false);
    if(!requests)return {};
    // An optional new P2 follows the existing validated seed policy; a
    // previously installed terminal is never duplicated or replaced.
    if(corrective[3]&&!baseline.inventory.has_p2()&&allowed.allow_payload_change[6]&&allowed.allow_activation[6]) {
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
        const auto anchor=ordinary_addition_inventory(baseline,*draft,rate,allowed,corrective,p2_policy);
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
    auto stream=merge_ordinary_seed_streams(baseline,*existing,additions,rate,allowed,corrective,
        budget.seed_attempts,p2_policy);
    return stream;
}
template<class DeriveBank>
[[nodiscard]] inline std::optional<MixedOrdinarySeedStream> build_engine_v1_mixed_seeds(
    const EngineSeedRequest& request,m09_frozen::NativeOwnerAllocations::AllocateUuid allocate,
    DeriveBank&& derive_bank,const std::atomic<bool>* cancellation=nullptr) {
    return build_engine_v1_mixed_seeds(request.baseline,request.sample_rate,request.corrective,
        request.independent_ceiling,request.budget,request.permissions,std::move(allocate),
        request.project_ids,request.p2_policy,derive_bank,cancellation);
}
} // namespace rgsml::app::l3_automatch::canonical
