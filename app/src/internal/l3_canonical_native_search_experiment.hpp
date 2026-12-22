#pragma once
#include "l3_canonical_engine_v1_search.hpp"
#include "l3_canonical_engine_qualification_probe.hpp"
#include "l3_canonical_engine_qualification_seed.hpp"
#include "l3_canonical_engine_registry.hpp"
#include "l3_canonical_fresh_native_replay.hpp"
#include "l3_canonical_search_final_choice.hpp"
#include "l3_canonical_l01_target.hpp"
#include "l3_canonical_host_trial_evaluator.hpp"
#include "l3_canonical_host_trial_budget.hpp"
#include "l3_canonical_host_engine_result_shape.hpp"
#include "l3_canonical_experimental_engine_search.hpp"
#include "l3_canonical_host_native_receipts.hpp"
#include "l3_canonical_engine_v1_final_adapter.hpp"
#include "l3_canonical_host_final_assessment.hpp"
#include "l3_canonical_engine_run_summary.hpp"
#include "l3_canonical_attempt_trace.hpp"
#include "l3_canonical_native_gold_ledger.hpp"
#include "l3_canonical_balance_policy.hpp"
#include <mutex>
#include "l3_m09_native_fixed_seed_geometry.hpp"
#include <chrono>

namespace rgsml::app::l3_automatch::canonical {
struct NativeSearchExperiment final {
    SearchExperiment search;
    std::optional<CanonicalDiagnosticTotal> total;
    std::optional<FreshNativeReplay> fresh;
    std::size_t fresh_attempts{};
    std::optional<SearchFinalChoice> choice;
    std::optional<CandidateDraft> selected_candidate;
    std::optional<NativeDraftQualification> selected_evidence;
    std::int64_t fresh_elapsed_us{};
    EngineSelection engine{};
    std::size_t host_trial_calls{},host_receipts_retained{};
    std::size_t evaluation_cap{},reserved_fresh{};
    bool balance_selected{};
    [[nodiscard]] std::size_t total_attempts()const noexcept {
        return search.qualification_attempts+fresh_attempts;
    }
    [[nodiscard]] bool host_verified_proposal_ready()const noexcept {
        return !search.cancelled&&!search.no_improvement&&choice&&selected_candidate&&selected_evidence&&total&&fresh&&
            fresh->conformance().native_numerical_evidence_passed();
    }
    [[nodiscard]] EngineRunSummary host_summary()const noexcept {
        const auto terminal=search.cancelled?EngineTerminal::cancelled:
            host_verified_proposal_ready()?EngineTerminal::verified_candidate:
            fresh_attempts?EngineTerminal::fresh_rejected:
            search.no_improvement?EngineTerminal::no_improvement:
            host_receipts_retained==0U?EngineTerminal::no_admissible_candidate:EngineTerminal::no_proposal;
        return {engine,terminal,evaluation_cap,reserved_fresh,host_trial_calls,
            host_receipts_retained,fresh_attempts,search.parallel_seeds_requested};
    }
    // Experimental selection is qualification-only. A rejected experiment
    // names its canonical fallback; it never silently publishes the anchor.
    // V2 must be run independently by the caller, with its own declared budget.
    [[nodiscard]] std::optional<EngineId> required_fallback_engine()const noexcept {
        if(uses_experimental_host_search(engine.id)&&!search.cancelled&&!host_verified_proposal_ready())
            return EngineId::v2;
        return {};
    }
    [[nodiscard]] bool diagnostic_candidate_ready()const noexcept {
        return engine.id==EngineId::v1&&(search.refinement||balance_selected)&&host_verified_proposal_ready();
    }
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
// Actual native P/G/F qualification for each trial, then a distinct
// fresh replay. No REF_LINKED candidate, no authoritative M10 receipt.
template<class Coordinates>
[[nodiscard]] inline std::optional<NativeSearchExperiment> run_native_search_experiment(
    const Baseline& baseline,const std::vector<SeedStreamEntry>& stream,
    const m10_frozen::P2NativeProductWorkerScope& owners,const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,const ProductNativeOnePassSpec& spec,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double independent_ceiling,
    bool file_based_lra_policy_attested,const SearchBudget& budget,const SeedPermissions& permissions,
    Coordinates&& coordinates,const std::atomic<bool>* cancellation=nullptr,SeedParallelContext* parallel=nullptr,
    IncumbentPreview* preview=nullptr,EngineSelection engine={},HostAttemptTrace* attempt_trace=nullptr,
    std::optional<NativeGoldLedger>* gold_diagnostic=nullptr,bool balance_selection=false) {
    if(gold_diagnostic)gold_diagnostic->reset();
    if(!registered_engine(engine)||(!uses_shared_refinement(engine.id)&&parallel)||
       (budget.mbeq_repair_attempts&&engine.id!=EngineId::v2))return {};
    if(!file_based_lra_policy_attested||!valid_search_budget(budget))return {};
    if(balance_selection&&(!std::all_of(requested.begin(),requested.end(),[](bool v){return v;})||
       (!uses_shared_refinement(engine.id)&&!uses_experimental_host_search(engine.id))))return {};
    const auto context=qualification_context(owners,fixed,generation,amount,requested,independent_ceiling);
    if(!context)return {};
    const auto assessment=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!assessment.valid_current||assessment.all_requested_targets_met)return {};
    auto focus=assessment.corrective;
    if(balance_selection){
        const auto rank=balance_rank(m08_frozen::measure_native_gold_proximity(fixed.measured_fixed,requested,true));
        if(!rank)return {};
        focus=balance_focus(*rank,focus);
        if(std::none_of(focus.begin(),focus.end(),[](bool v){return v;}))return {};
    }
    const auto fixed_target=m10_frozen::diagnostic_native_target_loss(
        fixed,fixed.measured_fixed,amount,assessment.corrective);
    const auto stopped=[&](){return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(attempt_trace) {
        AttemptTraceContext trace_context;
        trace_context.generation=context->generation;
        trace_context.fixed_ticket=context->fixed_ticket;
        trace_context.fixed_graph=context->fixed_graph;
        trace_context.definition_authority=context->definition_authority;
        trace_context.amount_global=context->amount.global;
        trace_context.amount_domains=context->amount.domains;
        trace_context.amount_revision=context->amount.independent_amount_revision;
        trace_context.requested=context->requested;
        trace_context.ceiling=context->ceiling;
        trace_context.sample_rate=static_cast<std::uint32_t>(
            context->prepared->view().format().sample_rate().value());
        attempt_trace->begin_invocation(engine,baseline.graph_identity,std::move(trace_context));
    }
    HostTrialBudget host_budget(budget.total_attempts-budget.reserved_fresh_attempts);
    HostReceiptStore<NativeDraftQualification> receipts(budget.total_attempts-budget.reserved_fresh_attempts);
    std::vector<m10_frozen::ExactCacheBytes> experimental_attempted;
    using MeasuredDraft=std::pair<CandidateDraft,HostReceiptStore<NativeDraftQualification>::Receipt>;
    std::vector<MeasuredDraft> balance_pool;
    std::mutex balance_mutex;
    const auto measure=[&](const CandidateDraft& trial)->std::optional<NativeDraftQualification> {
        if(uses_experimental_host_search(engine.id)) {
            const auto prior=std::find(experimental_attempted.begin(),experimental_attempted.end(),
                trial.candidate_identity);
            if(prior!=experimental_attempted.end()) {
                const auto receipt=receipts.find_unique([&](const auto& observed){
                    return observed.candidate_identity==trial.candidate_identity&&observed.context&&
                        observed.context->matches(*context)&&observed.pass==QualificationPass::candidate&&
                        observed.admissible_diagnostic();
                });
                return receipt?std::optional<NativeDraftQualification>{*receipt}:std::nullopt;
            }
            experimental_attempted.push_back(trial.candidate_identity);
        }
        std::optional<std::uint64_t> trace_execution;
        if(attempt_trace) {
            std::size_t plan=HostAttemptTrace::no_plan;
            for(std::size_t i=0;i<stream.size();++i)
                if(stream[i].candidate&&stream[i].candidate->candidate_identity==trial.candidate_identity){
                    plan=i;break;
                }
            const auto family=plan==HostAttemptTrace::no_plan?
                std::optional<m09_frozen::AbstractFamilyChoice>{}:
                std::optional{stream[plan].request.family};
            trace_execution=attempt_trace->begin_attempt(trial.candidate_identity,plan,family);
            attempt_trace->record(*trace_execution,AttemptTraceStage::schedule,
                AttemptTraceValue::observed);
        }
        if(!host_budget.try_claim()) {
            if(trace_execution)attempt_trace->record(*trace_execution,AttemptTraceStage::claim,
                AttemptTraceValue::rejected,AttemptTraceReason::budget_denied);
            return {};
        }
        if(trace_execution)attempt_trace->record(*trace_execution,AttemptTraceStage::claim,
            AttemptTraceValue::observed);
        if(!delta_permitted(baseline,trial,permissions)) {
            if(trace_execution)attempt_trace->record(*trace_execution,AttemptTraceStage::permission,
                AttemptTraceValue::rejected,AttemptTraceReason::permission_denied);
            return {};
        }
        if(trace_execution)attempt_trace->record(*trace_execution,AttemptTraceStage::permission,
            AttemptTraceValue::observed);
        std::string failure_detail;
        auto observed=evaluate_host_native_trial(baseline,trial,owners,originals,fixed,spec,generation,
            amount,requested,independent_ceiling,file_based_lra_policy_attested,*context,cancellation,
            trace_execution?&failure_detail:nullptr);
        if(!observed) {
            if(trace_execution) {
                attempt_trace->record(*trace_execution,AttemptTraceStage::evaluation,
                    AttemptTraceValue::rejected,
                    failure_detail=="job_recreate"?AttemptTraceReason::job_recreate:
                    failure_detail=="cancelled"?AttemptTraceReason::cancelled:
                    failure_detail=="render_analysis_or_m16"?AttemptTraceReason::unknown:
                    failure_detail.starts_with("native_target_cost")?AttemptTraceReason::native_target_cost:
                        AttemptTraceReason::producer_rejected,
                    failure_detail);
                attempt_trace->record(*trace_execution,AttemptTraceStage::render_enter,
                    AttemptTraceValue::unknown,AttemptTraceReason::unknown,failure_detail);
                attempt_trace->record(*trace_execution,AttemptTraceStage::render_complete,
                    AttemptTraceValue::unknown,AttemptTraceReason::unknown,failure_detail);
            }
            return {};
        }
        if(trace_execution) {
            attempt_trace->record(*trace_execution,AttemptTraceStage::evaluation,
                AttemptTraceValue::observed);
            attempt_trace->record(*trace_execution,AttemptTraceStage::render_enter,
                AttemptTraceValue::observed);
            attempt_trace->record(*trace_execution,AttemptTraceStage::render_complete,
                AttemptTraceValue::observed);
            attempt_trace->record(*trace_execution,AttemptTraceStage::qualification,
                AttemptTraceValue::observed);
            const auto& safety=observed->safety;
            attempt_trace->record(*trace_execution,AttemptTraceStage::admission,
                safety.peak.passes()?AttemptTraceValue::observed:AttemptTraceValue::rejected,
                safety.peak.passes()?AttemptTraceReason::none:AttemptTraceReason::peak_failed);
            attempt_trace->record(*trace_execution,AttemptTraceStage::admission,
                safety.protected_k.is_admissible()?AttemptTraceValue::observed:AttemptTraceValue::rejected,
                safety.protected_k.is_admissible()?AttemptTraceReason::none:AttemptTraceReason::protected_failed);
            const bool stereo_pass=!safety.stereo_required||
                (safety.stereo&&safety.stereo->passes_hard_gate());
            attempt_trace->record(*trace_execution,AttemptTraceStage::admission,
                stereo_pass?AttemptTraceValue::observed:AttemptTraceValue::rejected,
                stereo_pass?AttemptTraceReason::none:AttemptTraceReason::stereo_failed);
            attempt_trace->record(*trace_execution,AttemptTraceStage::admission,
                observed->target.valid_measured()?AttemptTraceValue::observed:AttemptTraceValue::unknown,
                observed->target.valid_measured()?AttemptTraceReason::none:AttemptTraceReason::target_unavailable);
            const bool coverage_matches=observed->target.effective_coverage==fixed_target.effective_coverage;
            attempt_trace->record(*trace_execution,AttemptTraceStage::admission,
                coverage_matches?AttemptTraceValue::observed:AttemptTraceValue::rejected,
                coverage_matches?AttemptTraceReason::none:AttemptTraceReason::coverage_mismatch);
            const bool residuals_reconcile=reconcile_binding_residuals(
                observed->residuals,observed->target);
            attempt_trace->record(*trace_execution,AttemptTraceStage::admission,
                residuals_reconcile?AttemptTraceValue::observed:AttemptTraceValue::rejected,
                residuals_reconcile?AttemptTraceReason::none:AttemptTraceReason::residual_mismatch);
        }
        if(observed&&observed->admissible_diagnostic()) {
            // Preserve an immutable host-issued receipt; the V1 adapter
            // still consumes a value copy for its legacy internal strategy.
            const auto receipt=receipts.retain(std::move(*observed));
            if(trace_execution)attempt_trace->record(*trace_execution,AttemptTraceStage::receipt,
                receipt?AttemptTraceValue::observed:AttemptTraceValue::rejected,
                receipt?AttemptTraceReason::none:AttemptTraceReason::receipt_refused);
            if(!receipt)return {};
            if(balance_selection){
                std::lock_guard lock(balance_mutex);
                balance_pool.emplace_back(trial,receipt);
            }
            return *receipt;
        }
        if(trace_execution)attempt_trace->record(*trace_execution,AttemptTraceStage::admission,
            AttemptTraceValue::unknown,AttemptTraceReason::unknown,
            "composite admissibility failed; see independent gate observations");
        return observed;
    };
    const auto target_l01=budget.tonal_gain_attempts&&(!balance_selection||focus[0])?
        corrective_l01_target(fixed,amount,requested):std::nullopt;
    const EngineSearchRequest request{baseline,stream,fixed_target,budget,permissions,
        focus,independent_ceiling,target_l01};
    const auto run_experimental=[&]() -> std::optional<SearchExperiment>{
        if(!fixed_target.valid_measured())return std::optional<SearchExperiment>{std::in_place};
        const auto kind=engine.id==EngineId::v21?ExperimentalSearchKind::v21:
            engine.id==EngineId::v3?ExperimentalSearchKind::v3:ExperimentalSearchKind::hybrid;
        return run_experimental_engine_search(kind,request,baseline,owners,originals,fixed,
            *context,receipts,measure,coordinates,cancellation);
    };
    auto search=uses_experimental_host_search(engine.id)?run_experimental():
        dispatch_registered_engine(engine,[&]{
        return run_engine_v1_search(request,measure,coordinates,cancellation,parallel,preview);
    },[&]{
        return run_engine_qualification_probe(request,measure,cancellation);
    },[&]{
        return run_engine_qualification_seed(request,measure,cancellation);
    },[&]{
        // Exact S03 grid resolution comes from the same immutable
        // original/spec authority as M09. No index-only inference.
        const auto geometry=m09_frozen::derive_native_fixed_seed_geometry(fixed,originals,spec,
            static_cast<std::uint32_t>(owners.current_prepared->view().format().sample_rate().value()));
        const auto side=geometry?std::span<const m05m06_real::T01ConfiguredBand>{geometry->side}:
            std::span<const m05m06_real::T01ConfiguredBand>{};
        return run_search_experiment(request.baseline,request.stream,request.fixed,
            request.budget,request.permissions,measure,coordinates,cancellation,parallel,
            request.corrective,request.independent_ceiling,request.target_l01_db,preview,&fixed,side);
    });
    if(search&&uses_experimental_host_search(engine.id)){
        search->qualification_attempts=host_budget.issued();
        if(!fixed_target.valid_measured()){
            search->refinement_unavailable=true;
            search->cancelled=stopped();
        }
        if(search->experimental_budget&&!search->experimental_budget->reconciled())return {};
    }
    if(attempt_trace&&search) {
        for(std::size_t i=0;i<stream.size();++i) {
            const auto& entry=stream[i];
            if(entry.candidate) {
                const auto& identity=entry.candidate->candidate_identity;
                attempt_trace->set_plan_ordinal(identity,i);
                if(!attempt_trace->latest_execution(identity))
                    attempt_trace->record_unissued(identity,i,
                        "no host evaluation observed; exclusion cause not inferred",
                        AttemptTraceStage::schedule,AttemptTraceValue::unknown,
                        AttemptTraceReason::unknown,entry.request.family);
            } else if(entry.disposition==SeedDisposition::duplicate) {
                attempt_trace->record_unissued({},i,"producer reported duplicate",
                    AttemptTraceStage::generation,AttemptTraceValue::rejected,
                    AttemptTraceReason::duplicate,entry.request.family);
            } else if(entry.disposition==SeedDisposition::budget_excluded) {
                attempt_trace->record_unissued({},i,"producer reported budget exclusion",
                    AttemptTraceStage::schedule,AttemptTraceValue::rejected,
                    AttemptTraceReason::cap_excluded,entry.request.family);
            } else {
                attempt_trace->record_unissued({},i,"producer did not provide a candidate",
                    AttemptTraceStage::generation,AttemptTraceValue::unknown,
                    AttemptTraceReason::unknown,entry.request.family);
            }
        }
        if(uses_experimental_host_search(engine.id)) {
            std::vector<std::uint64_t> unplanned;
            for(const auto& event:attempt_trace->snapshot())
                if(event.execution_issued&&event.plan_ordinal==HostAttemptTrace::no_plan&&
                   std::find(unplanned.begin(),unplanned.end(),event.execution)==unplanned.end())
                    unplanned.push_back(event.execution);
            std::sort(unplanned.begin(),unplanned.end());
            for(std::size_t i=0;i<unplanned.size();++i)
                attempt_trace->set_plan_ordinal(unplanned[i],stream.size()+i);
        }
        if(search->refinement)
            for(std::size_t i=0;i<search->refinement->ledger.attempts.size();++i)
                attempt_trace->set_plan_ordinal(search->refinement->ledger.attempts[i].trial_identity,
                    stream.size()+i);
    }
    if(!search||host_budget.denied()||
       (!search->cancelled&&!stopped()&&
        (host_budget.issued()!=search->qualification_attempts||
         !valid_host_engine_result_shape(*search,stream,budget)||
         !restore_host_engine_evidence(*search,stream,*context,receipts))))return {};
    const auto retained=receipts.size();
    NativeSearchExperiment out{std::move(*search),{},{},0U,{},{},{},0,engine,host_budget.issued(),retained,budget.total_attempts,budget.reserved_fresh_attempts};
    if(out.search.cancelled||stopped()){out.search.cancelled=true;return out;}
    if(balance_selection){
        const auto fixed_measurement=m08_frozen::measure_native_gold_proximity(fixed.measured_fixed,requested,true);
        const auto fixed_rank=balance_rank(fixed_measurement);
        const auto fixed_balanced=m10_frozen::balanced_native_target_loss(fixed_target,fixed_target);
        if(!fixed_rank||!fixed_balanced){out.search.no_improvement=true;return out;}
        std::optional<BalanceRank> best;
        // Exact identity sorting makes equal-rank outcomes independent of
        // seed completion order (parallel and serial use the same tie rule).
        std::sort(balance_pool.begin(),balance_pool.end(),[](const auto& a,const auto& b){
            return a.first.candidate_identity<b.first.candidate_identity;
        });
        const auto strategy=adapt_v1_final_proposal(out.search,stream);
        for(const auto& [draft,receipt]:balance_pool){
            if(stopped()){out.search.cancelled=true;return out;}
            if(!receipt||!receipt->context||!receipt->context->matches(*context))continue;
            const auto measured=balance_rank(receipt->proximity);
            if(!measured||!balance_eligible(*fixed_rank,*measured)||
               !balance_preserves_strong_domains(*fixed_rank,*measured)||
               (best&&!balance_beats(*best,*measured)))continue;
            // Each offered graph still needs authentic host coordinates and
            // an unambiguous owner-bound receipt. A refined graph uses the
            // verified strategy anchor when its own seed inventory is absent.
            std::optional<HostFinalAssessment> verified;
            bool seed=true;
            if(auto inventory=std::invoke(coordinates,draft)){
                const EngineFinalProposal offer{{draft,receipt->ticket},{draft,receipt->ticket},*inventory};
                verified=assess_host_final_proposal(offer,baseline,owners,fixed,*context,permissions,receipts);
            }
            if(!verified&&strategy){
                const EngineFinalProposal offer{strategy->anchor,{draft,receipt->ticket},strategy->coordinates};
                verified=assess_host_final_proposal(offer,baseline,owners,fixed,*context,permissions,receipts);
                seed=draft.candidate_identity==strategy->anchor.draft.candidate_identity;
            }
            if(!verified||!(verified->candidate_total.balanced_target<*fixed_balanced))continue;
            best=*measured;
            out.choice=seed?SearchFinalChoice::seed:SearchFinalChoice::refined;
            out.selected_candidate=draft;
            out.selected_evidence=*verified->candidate_evidence;
            out.total=verified->candidate_total;
        }
        balance_pool.clear();
        if(!best){out.search.no_improvement=true;return out;}
        out.search.no_improvement=false;
        out.balance_selected=true;
    }else{
        if(out.search.cancelled||out.search.no_improvement)return out;
        if(engine.id==EngineId::qualification_probe)return out;
        if(uses_shared_refinement(engine.id)&&!out.search.refinement)return out;
        if(uses_experimental_host_search(engine.id)&&!out.search.host_strategy_proposal)return out;
        if(engine.id==EngineId::qualification_seed&&!out.search.screen.winner)return out;
        if(stopped()){out.search.cancelled=true;out.search.refinement.reset();out.search.original_anchor.reset();return out;}
        std::optional<CoordinateInventory> qualification_anchor;
        if(engine.id==EngineId::qualification_seed) {
            const auto i=*out.search.screen.winner;
            if(i>=stream.size()||!stream[i].candidate)return {};
            qualification_anchor=std::invoke(coordinates,*stream[i].candidate);
            if(!qualification_anchor){out.search.refinement_unavailable=true;return out;}
        }
        const auto proposal=uses_shared_refinement(engine.id)||uses_experimental_host_search(engine.id)?
            adapt_v1_final_proposal(out.search,stream):
            adapt_qualification_seed_proposal(out.search,stream,*qualification_anchor);
        if(!proposal)return {};
        auto assessed=assess_host_final_proposal(*proposal,baseline,owners,fixed,*context,permissions,receipts);
        if(!assessed)return out;
        out.choice=uses_experimental_host_search(engine.id)?
            choose_final_diagnostic(assessed->anchor_total,assessed->candidate_total):
            dispatch_registered_engine(engine,[&]{
                return choose_final_diagnostic(assessed->anchor_total,assessed->candidate_total);
            },[]()->std::optional<SearchFinalChoice>{return {};},[]()->std::optional<SearchFinalChoice>{
                return SearchFinalChoice::seed;
            },[&]{
                return choose_final_diagnostic(assessed->anchor_total,assessed->candidate_total);
            });
        if(!out.choice)return out;
        if(uses_experimental_host_search(engine.id)&&
           (*out.choice!=SearchFinalChoice::refined||
            proposal->anchor.draft.candidate_identity==proposal->candidate.draft.candidate_identity)) {
            out.search.no_improvement=true;
            out.choice.reset();
            return out;
        }
        const bool refined=*out.choice==SearchFinalChoice::refined;
        const auto& final_draft=refined?proposal->candidate.draft:proposal->anchor.draft;
        const auto final_evidence=refined?assessed->candidate_evidence:assessed->anchor_evidence;
        const auto& final_total=refined?assessed->candidate_total:assessed->anchor_total;
        const auto fixed_balanced=m10_frozen::balanced_native_target_loss(fixed_target,fixed_target);
        if(!fixed_balanced)return {};
        if(!(final_total.balanced_target<*fixed_balanced)){out.search.no_improvement=true;out.choice.reset();return out;}
        out.selected_candidate=final_draft;out.selected_evidence=*final_evidence;out.total=final_total;
        assessed.reset();
    
    }
    const auto final_draft=*out.selected_candidate;
    if(gold_diagnostic)*gold_diagnostic=project_native_gold_ledger(
        baseline,final_draft,owners,fixed,*context,requested,receipts);
    if(attempt_trace)if(const auto execution=attempt_trace->latest_execution(final_draft.candidate_identity)) {
        attempt_trace->record(*execution,AttemptTraceStage::ranking,AttemptTraceValue::observed,
            AttemptTraceReason::selected);
        for(const auto& event:attempt_trace->snapshot())
            if(event.stage==AttemptTraceStage::receipt&&
               event.value==AttemptTraceValue::observed&&event.execution!=*execution)
                attempt_trace->record(event.execution,AttemptTraceStage::ranking,
                    AttemptTraceValue::unknown,AttemptTraceReason::unknown,
                    "strategy ranking comparator detail not captured");
    }
    // Release exploratory evidence before the independent replay.
    receipts.clear();
    if(out.total_attempts()>=budget.total_attempts)return {};
    ++out.fresh_attempts;
    const auto fresh_started=std::chrono::steady_clock::now();
    out.fresh=FreshNativeReplay::execute(baseline,final_draft,*out.selected_evidence,owners,originals,
        fixed,spec,generation,amount,requested,independent_ceiling,file_based_lra_policy_attested,cancellation);
    out.fresh_elapsed_us=std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now()-fresh_started).count();
    if(stopped()){out.search.cancelled=true;out.search.refinement.reset();out.search.original_anchor.reset();out.search.refinement_seed.reset();out.search.refinement_evidence.reset();out.total.reset();out.fresh.reset();out.choice.reset();out.selected_candidate.reset();out.selected_evidence.reset();}
    if(attempt_trace)if(const auto execution=attempt_trace->latest_execution(final_draft.candidate_identity)) {
        const bool verified=!stopped()&&out.fresh&&
            out.fresh->conformance().native_numerical_evidence_passed();
        attempt_trace->record(*execution,AttemptTraceStage::fresh,
            verified?AttemptTraceValue::observed:AttemptTraceValue::rejected,
            verified?AttemptTraceReason::none:
                stopped()?AttemptTraceReason::cancelled:AttemptTraceReason::fresh_rejected);
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
