#pragma once
#include "l3_canonical_native_bank.hpp"
#include "l3_canonical_diverse_joint_schedule.hpp"
#include "l3_canonical_native_search_experiment.hpp"
#include "l3_canonical_seed_coordinate_requests.hpp"
#include "l3_canonical_gain_hypotheses.hpp"
#include "l3_canonical_headroom_gain.hpp"
#include "l3_canonical_role_coverage_schedule.hpp"
#include "l3_canonical_seed_archive.hpp"
#include "l3_canonical_dynamics_pair_schedule.hpp"

namespace rgsml::app::l3_automatch::canonical {
enum class RecoveryTerminalGain:std::uint8_t {off,drive,input};
struct ScheduledSearchPolicy final {
    SearchBudget budget{};
    bool allow_combined_stereo_hypothesis{};
    bool allow_mixed_direction_proposal{};
    bool allow_crest_probe{};
    std::array<std::size_t,4> domain_order{0U,1U,2U,3U};
    std::optional<m09_frozen::NativeP2CoordinatePolicy> p2_coordinates;
    bool diversified_joint_hypotheses{};
    bool bounded_input_gain_hypotheses{};
    bool standalone_role_coverage{};
    bool refine_unchanged_active_input_gain{};
    bool fixed_headroom_gain_hypotheses{};
    bool joint_headroom_gain_hypothesis{};
    bool robust_tonal_refit{};
    bool adaptive_dynamics{};
    bool tonal_geometry{};
    RecoveryTerminalGain recovery_terminal_gain{RecoveryTerminalGain::off};
    bool recovery_topology_ab{};
    bool recover_legacy_ordinary{}; // explicit qualification route, not a second solver
    bool existing_instance_ordinary{}; // explicit existing-instance qualification route
    bool mixed_ordinary_search{}; // shared existing/additions screen, requires ordinary instance scope
    EngineSelection engine{}; // immutable selection for the direct mixed route
    bool balance_selection{}; // Explicit four-domain measured host ranking.
    bool allow_experimental_v2_fallback{}; // explicit NON-FQ Product menu opt-in; separate bounded V2 run
};
struct GainHypothesisContext final {
    std::optional<double> fixed_peak_linear,residual_db;
    double prior_input_gain_db{};
};
struct NativeScheduledSearch final {
    std::vector<SeedStreamEntry> stream;
    NativeSearchExperiment experiment;
    GainHypothesisContext gain_context;
    struct TonalRefitAudit final {
        std::size_t prefix{},moves{};
        double initial_proxy_cost{},final_proxy_cost{};
        bool changed{};
        std::size_t geometry_moves{};
        double gain_only_proxy_cost{};
    };
    std::vector<TonalRefitAudit> tonal_refit_audit{};
    SeedArchiveNominations archive_nominations{};
    std::array<bool,4> corrective_domains{};
    bool adaptive_expansion_available{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
// Actual P/G/F-derived seed generation and bounded canonical search,
// with an explicit experimental policy. Does not publish to Product.
[[nodiscard]] inline std::optional<NativeScheduledSearch> run_scheduled_native_search(
    const Baseline& baseline,const m10_frozen::P2NativeProductWorkerScope& owners,
    const OriginalPreparedReferenceNativeFacts& originals,const m11_frozen::NativeFixedPopulation& fixed,
    const ProductNativeOnePassSpec& spec,const std::string& generation,
    const m08_frozen::AmountConfig& amount,const std::array<bool,4>& requested,double independent_ceiling,
    bool file_based_lra_policy_attested,const ScheduledSearchPolicy& policy,const SeedPermissions& permissions,
    m09_frozen::NativeOwnerAllocations::AllocateUuid allocate,std::span<const core::Uuid> project_ids,
    const std::atomic<bool>* cancellation=nullptr,SeedParallelContext* parallel=nullptr,
    IncumbentPreview* preview=nullptr) {
    const auto stopped=[&](){return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!registered_engine(policy.engine)||policy.engine.id!=EngineId::v1||!file_based_lra_policy_attested||!valid_search_budget(policy.budget)||
       policy.existing_instance_ordinary||policy.mixed_ordinary_search||
       (policy.tonal_geometry&&(!policy.robust_tonal_refit||policy.adaptive_dynamics))||
       (policy.fixed_headroom_gain_hypotheses&&policy.bounded_input_gain_hypotheses)||
       (policy.joint_headroom_gain_hypothesis&&!policy.fixed_headroom_gain_hypotheses)||
       (policy.p2_coordinates&&!m09_frozen::valid_native_p2_coordinate_policy(*policy.p2_coordinates)))return {};
    const auto gate=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!gate.valid_current||gate.all_requested_targets_met)return {};
    const auto bank=derive_canonical_native_bank(baseline,owners,originals,fixed,spec,generation,
        amount,requested,independent_ceiling,std::move(allocate),project_ids,
        policy.allow_mixed_direction_proposal,policy.allow_crest_probe,policy.robust_tonal_refit,policy.adaptive_dynamics,policy.tonal_geometry);
    if(!bank||stopped())return {};
    auto by_domain=domain_seed_requests(baseline,*bank,gate.corrective,policy.allow_combined_stereo_hypothesis,
        policy.p2_coordinates.has_value()&&permissions.allow_payload_change[6]);
    if(!by_domain)return {};
    // Deliberately isolated topology experiment: same search cap and
    // objective, first loudness hypothesis uses the real terminal.
    // Product's protected-P2 admission remains unchanged.
    if(policy.recovery_terminal_gain!=RecoveryTerminalGain::off) {
        if(!baseline.inventory.has_p2()||baseline.chain.instances().back().active()||
           !policy.p2_coordinates||!permissions.allow_payload_change[6]||
           !permissions.allow_activation[6])return {};
        for(auto& req:(*by_domain)[3]) {
            if(req.family.loudness!=m09_frozen::LoudnessMode::gain)continue;
            req.family.loudness=m09_frozen::LoudnessMode::gain_with_terminal_limiter;
            req.gain_destination=policy.recovery_terminal_gain==RecoveryTerminalGain::drive?
                GainDestination::p2_drive:GainDestination::input_gain;
        }
    }
    auto order=policy.diversified_joint_hypotheses?
        diverse_joint_seed_schedule(baseline,*bank,*by_domain,permissions,policy.domain_order):
        joint_seed_schedule(baseline,*bank,*by_domain,permissions,policy.domain_order);
    if(!order)return {};
    if(policy.standalone_role_coverage&&!prioritize_standalone_roles(baseline,*bank,permissions,*order))return {};
    if(policy.bounded_input_gain_hypotheses&&!insert_bounded_input_gain_hypotheses(*order))return {};
    if(policy.fixed_headroom_gain_hypotheses&&
       (!fixed.measured_m16_linear_peak||
        !insert_headroom_gain_hypotheses(baseline,*bank,permissions,*fixed.measured_m16_linear_peak,independent_ceiling,*order)))return {};
    if(policy.joint_headroom_gain_hypothesis&&
       !insert_joint_headroom_gain_hypothesis(baseline,*bank,permissions,*order))return {};
    if(policy.adaptive_dynamics&&!insert_dynamics_pair_hypotheses(baseline,*bank,*by_domain,permissions,
        fixed.measured_m16_linear_peak,independent_ceiling,*order))return {};
    auto stream=canonical_seed_stream(baseline,*bank,*order,permissions,policy.budget.seed_attempts);
    if(!stream||stopped())return {};
    const auto rate=owners.current_prepared->view().format().sample_rate().value();
    auto result=run_native_search_experiment(baseline,*stream,owners,originals,fixed,spec,generation,
        amount,requested,independent_ceiling,file_based_lra_policy_attested,policy.budget,permissions,
        [&](const CandidateDraft& seed) {
            return seed_strength_coordinates(baseline,seed,rate,permissions,policy.p2_coordinates,
                policy.refine_unchanged_active_input_gain&&gate.corrective[3]);
        },cancellation,parallel,preview,policy.engine);
    if(!result)return {};
    const auto& prior=std::get<dsp::GainParameters>(baseline.bindings[0].parameters);
    GainHypothesisContext gain_context{fixed.measured_m16_linear_peak,
        bank->gain?std::optional<double>{bank->gain->payload.gain_db()}:std::nullopt,
        baseline.chain.instances()[0].active()?prior.gain_db():0.0};
    std::vector<NativeScheduledSearch::TonalRefitAudit> refit_audit;
    for(std::size_t i=0;i<bank->tonal.size();++i) {
        const auto& p=bank->tonal[i];
        if(p.canonical_refit_initial_cost&&p.canonical_refit_final_cost&&p.canonical_gain_only_proxy_cost)
            refit_audit.push_back({i+1U,p.canonical_refit_moves,*p.canonical_refit_initial_cost,
                *p.canonical_refit_final_cost,p.canonical_refitted_payload.has_value(),p.canonical_geometry_moves,*p.canonical_gain_only_proxy_cost});
    }
    const auto nominations=nominate_seed_centers(*stream,result->search.screen,requested);
    return NativeScheduledSearch{std::move(*stream),std::move(*result),gain_context,std::move(refit_audit),nominations,gate.corrective,!bank->spectral.empty()&&bank->spectral.front().canonical_expansion_payload.has_value()};
}
} // namespace rgsml::app::l3_automatch::canonical
