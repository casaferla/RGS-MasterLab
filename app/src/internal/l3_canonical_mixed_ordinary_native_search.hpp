#pragma once
#include "l3_canonical_engine_v1_mixed_seeds.hpp"
#include "l3_canonical_engine_v2_mixed_seeds.hpp"
#include "l3_canonical_engine_v2_frequency.hpp"
#include "l3_canonical_engine_v2_predictive_tonal.hpp"
#include "l3_canonical_engine_v2_mbeq_seed.hpp"
#include "l3_canonical_engine_qualification_existing_seeds.hpp"
#include "l3_canonical_host_seed_output.hpp"
#include "l3_canonical_native_bank.hpp"
#include "l3_native_seed_quality_audit.hpp"
#include "l3_canonical_native_search_experiment.hpp"
#include "l3_canonical_operating_headroom_experiment.hpp"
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
    IncumbentPreview* preview=nullptr,EngineSelection engine={},const char** diagnostic_stage=nullptr,
    OperatingHeadroomExperiment* headroom_experiment=nullptr,HostAttemptTrace* attempt_trace=nullptr,
    std::optional<NativeGoldLedger>* gold_diagnostic=nullptr,
    std::optional<NativeDynamicsSeedAudit>* dynamics_seed_diagnostic=nullptr,bool balance_selection=false) {
    if(gold_diagnostic)gold_diagnostic->reset();
    if(dynamics_seed_diagnostic)dynamics_seed_diagnostic->reset();
    const auto stage=[&](const char* value){if(diagnostic_stage)*diagnostic_stage=value;};
    stage("engine_selection");
    if(!registered_engine(engine)||
       (!uses_shared_refinement(engine.id)&&engine.id!=EngineId::qualification_seed&&
        !uses_experimental_host_search(engine.id))||
       (!uses_shared_refinement(engine.id)&&parallel))return {};
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    stage("qualification_context");
    if(stopped()||!allocate||!permissions.allow_ordinary_additions||!file_based_lra_policy_attested||
       !valid_search_budget(budget)||budget.complement_attempts||budget.peak_repair_attempts||budget.tonal_gain_attempts||budget.mbeq_repair_attempts||
       !qualification_context(owners,fixed,generation,amount,requested,independent_ceiling)||
       baseline.registry!=owners.frozen_registry||!baseline.matches(owners.frozen_manual,owners.frozen_manual_bindings)||
       !original_pair_matches_product_owner(originals,owners.current_owner))return {};
    stage("fixed_targets");
    const auto gate=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!gate.valid_current||gate.all_requested_targets_met)return {};
    const auto rate=owners.current_prepared->view().format().sample_rate().value();
    auto focus=gate.corrective;
    if(balance_selection){
        const auto rank=balance_rank(m08_frozen::measure_native_gold_proximity(fixed.measured_fixed,requested,true));
        if(!rank)return {};
        focus=balance_focus(*rank,focus);
        if(std::none_of(focus.begin(),focus.end(),[](bool v){return v;}))return {};
    }
    const auto allowed=direct_endpoint_permissions(permissions,focus);
    const auto derive_bank=[&](auto checked_allocate,const auto& protected_ids) {
        auto bank=derive_canonical_native_bank(baseline,owners,originals,fixed,spec,generation,
            amount,requested,independent_ceiling,checked_allocate,protected_ids);
        if(bank&&dynamics_seed_diagnostic)
            *dynamics_seed_diagnostic=inspect_native_dynamics_seed_bank(*bank);
        return bank;
    };
    auto effective_budget=engine.id==EngineId::v2&&
        !balance_selection&&std::count(focus.begin(),focus.end(),true)>=2?
        v2_joint_complement_budget(budget,focus[0]&&focus[2]):budget;
    const EngineSeedRequest seed_request{baseline,rate,focus,independent_ceiling,
        effective_budget,allowed,project_ids,p2_policy};
    std::vector<V2FrequencyAuthority> authority;
    stage("seed_dispatch");
    const auto build_v2_seeds=[&]{
        // All V2-family experiments reuse the same legal host seed bank;
        // only canonical V2 receives its complement-specific budget.
        std::optional<m09_frozen::NativeFamilySeedBank> retained_bank;
        const auto v2_bank=[&](auto checked_allocate,const auto& protected_ids){
            auto bank=derive_bank(checked_allocate,protected_ids);
            if(bank){
                const auto geometry=m09_frozen::derive_native_fixed_seed_geometry(fixed,originals,spec,
                    static_cast<std::uint32_t>(rate));
                if(geometry)authority=v2_bank_frequency_authority(*bank,*geometry);
                retained_bank=*bank;
            }
            return bank;
        };
        stage("v2_mixed_seeds");
        const auto protected_ids=seed_protected_ids(baseline,project_ids);
        if(!protected_ids)return std::optional<MixedOrdinarySeedStream>{};
        std::set<core::Uuid> issued(protected_ids->begin(),protected_ids->end());
        const auto operation_allocate=[&](){
            const auto next=allocate();
            return !next.is_nil()&&issued.insert(next).second?next:core::Uuid{};
        };
        auto proposed=build_engine_v2_mixed_seeds(seed_request,operation_allocate,v2_bank,cancellation);
        if(!proposed)return std::optional<MixedOrdinarySeedStream>{};
        stage("v2_frequency_inventories");
        if(!extend_v2_frequency_inventories(seed_request,*proposed,authority,cancellation))
            return std::optional<MixedOrdinarySeedStream>{};
        stage("v2_full_tonal_bank");
        MixedOrdinarySeedStream bank_pool;
        if(retained_bank){
            const auto full=v2_full_tonal_bank_pool(seed_request,*retained_bank,authority,cancellation);
            if(!full)return std::optional<MixedOrdinarySeedStream>{};
            bank_pool=*full;
        }
        stage("v2_tonal_augmentation");
        if(!insert_v2_predictive_tonal_seed(seed_request,*proposed,fixed,amount,cancellation,
                &bank_pool,retained_bank?retained_bank->tonal.size():0U)||
           !insert_v2_m19_compensated_tonal_seed(seed_request,*proposed,fixed,amount,cancellation)||
           !insert_v2_backoff_tonal_seed(seed_request,*proposed,cancellation,&fixed,&amount))
            return std::optional<MixedOrdinarySeedStream>{};
        stage("v2_mbeq_augmentation");
        if(!headroom_experiment){
            const auto prior_budget=effective_budget;
            // Keep the entire old seed stream (including unique family
            // and measured-witness candidates). A full joint pool can
            // spend one existing refinement slot to measure MBEQ.
            if(engine.id==EngineId::v2&&!balance_selection&&focus[0]&&
               std::count(focus.begin(),focus.end(),true)>=2&&
               !v2_mbeq_budget_slot(seed_request,*proposed)){
                if(const auto extended=v2_mbeq_extra_seed_budget(effective_budget))
                    effective_budget=*extended;
            }
            if(!insert_v2_mbeq_seed(seed_request,*proposed,fixed,amount,
                operation_allocate,cancellation))return std::optional<MixedOrdinarySeedStream>{};
            if(proposed->mbeq_audit.state!=MbeqSeedState::inserted)
                effective_budget=prior_budget;
        }
        return proposed;
    };
    auto stream=dispatch_registered_engine(engine,[&]{
        return build_engine_v1_mixed_seeds(seed_request,allocate,derive_bank,cancellation);
    },[]()->std::optional<MixedOrdinarySeedStream>{return {};},[&]{
        return build_qualification_existing_seeds(seed_request,cancellation);
    },build_v2_seeds,build_v2_seeds,build_v2_seeds,build_v2_seeds);
    if(!stream)return {};
    if(headroom_experiment){
        stage("operating_headroom_experiment");
        // No wider endpoint authorization, no parallel experiment, no
        // change to existing production calls. Four prefix render slots
        // are reserved from both diagnostic arms' total 32-call budget.
        if(parallel||preview||!std::all_of(requested.begin(),requested.end(),[](bool v){return v;})||
           budget.total_attempts+OperatingHeadroomExperiment::prefix_cap!=32U||
           !apply_operating_headroom_experiment(seed_request,*stream,
               owners.current_prepared->view(),owners.maximum_block_frames,allocate,*headroom_experiment,cancellation))return {};
    }
    // Reserve repair capacity only when an actual MBEQ seed exists.
    // The total cap and independent fresh reserve are never enlarged.
    if(engine.id==EngineId::v2&&!headroom_experiment&&
       stream->mbeq_audit.state==MbeqSeedState::inserted){
        for(std::uint32_t count:{2U,1U}){
            auto proposal=effective_budget;proposal.mbeq_repair_attempts=count;
            if(valid_search_budget(proposal)){effective_budget=proposal;break;}
        }
    }
    stage("host_seed_validation");
    if(!valid_host_seed_output(seed_request,*stream))return {};
    MixedOrdinaryNativeSearch out{std::move(*stream),{}};
    if(out.stream.entries.empty()){stage("empty_seed_stream");return out;}
    stage("native_search_experiment");
    out.experiment=run_native_search_experiment(baseline,out.stream.entries,owners,originals,fixed,spec,
        generation,amount,requested,independent_ceiling,file_based_lra_policy_attested,effective_budget,allowed,
        [&](const CandidateDraft& selected)->std::optional<CoordinateInventory>{
            if(auto anchor=out.stream.anchor_for(selected))return anchor;
            if(!uses_v2_seed_generation(engine.id))return {};
            return v2_complement_anchor(seed_request,out.stream,selected,authority,cancellation);
        },cancellation,parallel,balance_selection?nullptr:preview,engine,attempt_trace,gold_diagnostic,balance_selection);
    if(!out.experiment)return {};
    stage("completed");
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
