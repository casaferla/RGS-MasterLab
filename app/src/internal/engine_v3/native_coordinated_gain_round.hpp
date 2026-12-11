#pragma once
#include "coordinated_gain_round.hpp"
#include "../l3_canonical_native_search_experiment.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Qualification-only adapter. Freeze the complete ordered paired stream
// before invoking the existing native host. This is not a new registered
// EngineId and not an autonomous full search or Product selection.
struct NativeCoordinatedGainRound final {
    CoordinatedGainRound plan;
    std::optional<canonical::NativeSearchExperiment> measured;
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<NativeCoordinatedGainRound> run_native_coordinated_gain_round(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& center,
    const canonical::CoordinateInventory& inventory,std::size_t gain_index,std::size_t threshold_index,
    std::span<const double> displacements,std::span<const m10_frozen::ExactCacheBytes> seen,
    const m10_frozen::P2NativeProductWorkerScope& owners,const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,const ProductNativeOnePassSpec& spec,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double independent_ceiling,
    bool file_based_lra_policy_attested,const canonical::SearchBudget& budget,
    const canonical::SeedPermissions& permissions,const std::atomic<bool>* cancellation=nullptr,
    std::string* failure_detail=nullptr) {
    namespace c=canonical;
    if(failure_detail)failure_detail->clear();
    const auto refuse=[&](const std::string& reason)->std::optional<NativeCoordinatedGainRound>{
        if(failure_detail)*failure_detail=reason;
        return {};
    };
    // The existing seed-only qualification adapter consumes only the
    // declared seed allowance. Do not silently drop requested later phases.
    if(!c::valid_search_budget(budget)||budget.complement_attempts||budget.peak_repair_attempts||
       budget.tonal_gain_attempts||budget.mbeq_repair_attempts||!file_based_lra_policy_attested||
       !c::qualification_context(owners,fixed,generation,amount,requested,independent_ceiling)||
       (cancellation&&cancellation->load(std::memory_order_acquire)))return refuse("joint_preflight");
    const auto assessment=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!assessment.valid_current||assessment.all_requested_targets_met)return refuse("joint_fixed_assessment");
    // Authority is derived from actual Fixed; not a caller-invented
    // corrective mask. Both domains must actually be corrective.
    const auto plan=plan_coordinated_gain_round(baseline,center,inventory,gain_index,threshold_index,
        displacements,permissions,assessment.corrective,seen,budget.seed_attempts);
    if(!plan)return refuse("joint_plan");
    NativeCoordinatedGainRound out{*plan,{}};
    if(plan->pairs.empty())return out; // explicit unavailable/deferred
    const auto allowed=c::direct_endpoint_permissions(permissions,assessment.corrective);
    std::vector<c::SeedStreamEntry> stream;
    stream.reserve(plan->planned_claims());
    for(const auto& pair:plan->pairs){
        for(const auto* draft:{&pair.drafts.gain_only,&pair.drafts.translated}){
            if(!c::direct_endpoint_candidate_permitted(baseline,*draft,permissions,assessment.corrective))return refuse("joint_endpoint_candidate");
            stream.push_back({{},c::SeedDisposition::ready,*draft});
        }
    }
    std::vector<c::CoordinateRequest> requests;
    for(const auto& binding:inventory.bindings)requests.push_back(binding.request);
    const auto coordinates=[&](const c::CandidateDraft& d){
        return c::search_coordinates(baseline,d,requests,inventory.sample_rate,allowed);
    };
    // Existing host owns actual evaluation, receipt validation, final
    // diagnostic assessment and independent fresh replay. We never
    // synthesize evidence or let a rejected measurement become a winner.
    out.measured=c::run_native_search_experiment(baseline,stream,owners,originals,fixed,spec,
        generation,amount,requested,independent_ceiling,file_based_lra_policy_attested,
        budget,allowed,coordinates,cancellation,nullptr,nullptr,c::engine_seed.selection,failure_detail);
    if(!out.measured)return {};
    if(!out.measured->search.cancelled&&
       out.measured->host_trial_calls!=plan->planned_claims())return refuse("joint_claim_reconciliation");
    return out;
}
} // namespace rgsml::app::l3_automatch::engine_v3
