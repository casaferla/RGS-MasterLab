#pragma once
#include "l3_canonical_native_scheduled_search.hpp"
#include "l3_canonical_existing_instance_native_search.hpp"
#include "l3_canonical_mixed_ordinary_native_search.hpp"
#include "l3_native_quality_names.hpp"
#include "l3_canonical_topology_recovery_ab.hpp"
#include "l3_canonical_numeric_population_digest.hpp"
#include "l3_native_qt_search_worker.hpp"
#include "l3_canonical_live_registry_scope.hpp"
#include "l3_canonical_apply_preview.hpp"
#include "l3_legacy_ordinary_recovery.hpp"
#include <memory>
#include <QDebug>
#include <QtGlobal>

namespace rgsml::app::l3_automatch::canonical {
// Qualification-only worker on the SAME immutable capture as Product.
// Never mint an M12/M13 receipt or mutate the live ordinary chain.
// Opt-in bounded phase breadcrumbs for Windows crash diagnosis; no PCM,
 // user paths or per-component payloads and no effect on admission.
inline void canonical_owner_trace(const char* phase) {
    if(qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_OWNER_TRACE")==1)
        qInfo("Canonical owner trace: %s",phase);
}
enum class QtDiagnosticPhase:std::uint8_t {
    invalid_capture,originals_unavailable,fixed_unavailable,search_unavailable,
    completed,cancelled
};
struct QtDiagnosticResult final {
    QtDiagnosticPhase phase{QtDiagnosticPhase::invalid_capture};
    std::optional<m10_frozen::TargetCost> fixed_target;
    std::optional<m08_frozen::NativeProximityPopulationResult> fixed_proximity;
    std::optional<m08_frozen::NativeProximityPopulationResult> fixed_global_proximity;
    std::optional<NativeScheduledSearch> search;
    std::int64_t originals_ms{},fixed_ms{},search_ms{};
    bool fixed_already_satisfies{};
    std::string fixed_population_digest;
    // Opt-in owner-bridge evidence, still not an Apply receipt.
    std::shared_ptr<const m11_frozen::NativeFixedPopulation> apply_fixed;
    std::optional<ApplyPreview> apply_preview;
    bool original_pair_dedicated{};
    std::int64_t original_pair_overlap_us{};
    std::vector<OrdinaryTopologyWitness> topology_witnesses;
    std::optional<LegacyOrdinaryRecovery> recovered;
    std::string legacy_recovery_diagnostic;
    bool existing_instance_search{},mixed_ordinary_search{};
    std::size_t existing_seed_count{},additive_seed_count{};
    std::optional<m10_frozen::UnavailableObjectiveEvidence> fixed_objective_unavailable;
    std::optional<double> independently_measured_fixed_peak;
    bool native_v2_owner_bridge{};
    std::optional<MbeqSeedAudit> mbeq_seed_audit;
    // Keep the rejected experimental run's measured budget and terminal visible.
    std::optional<EngineRunSummary> experimental_fallback;
    std::shared_ptr<const SearchExperiment::ExperimentalBudget> experimental_fallback_budget;
    // Host verification is not Apply authority. V2 can enter the existing
    // typed owner-review path only when explicitly admitted by this worker.
    [[nodiscard]] bool proposal_ready_for_owner_review()const noexcept {
        if(!search)return false;
        const auto& run=search->experiment;
        if(run.diagnostic_candidate_ready())return true;
        return native_v2_owner_bridge&&existing_instance_search&&mixed_ordinary_search&&
            uses_v2_seed_generation(run.engine.id)&&registered_engine(run.engine)&&
            run.host_summary().reconciled()&&run.host_verified_proposal_ready();
    }
    [[nodiscard]] bool uses_ordinary_instance_scope()const noexcept {
        return recovered.has_value()||existing_instance_search;
    }
    [[nodiscard]] bool candidate_ready()const noexcept {
        return phase==QtDiagnosticPhase::completed&&apply_fixed&&apply_preview&&
            (recovered?recovered->fresh.conformance().native_numerical_evidence_passed():
             proposal_ready_for_owner_review());
    }
    [[nodiscard]] const CandidateDraft* candidate()const noexcept {
        if(recovered)return &recovered->candidate;
        return search&&search->experiment.selected_candidate?&*search->experiment.selected_candidate:nullptr;
    }
    [[nodiscard]] const NativeDraftQualification* candidate_evidence()const noexcept {
        if(recovered)return &recovered->measured;
        return search&&search->experiment.selected_evidence?&*search->experiment.selected_evidence:nullptr;
    }
    [[nodiscard]] const FreshNativeReplay* candidate_fresh()const noexcept {
        if(recovered)return &recovered->fresh;
        return search&&search->experiment.fresh?&*search->experiment.fresh:nullptr;
    }
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
[[nodiscard]] inline QtDiagnosticResult run_qt_canonical_diagnostic(
    const NativeQtSearchCapture& captured,const NativeQtSearchPolicy& policy,
    const ScheduledSearchPolicy& experiment,const SeedPermissions& permissions,
    m09_frozen::NativeOwnerAllocations::AllocateUuid allocate,std::span<const core::Uuid> protected_ids,
    const std::atomic<bool>* cancellation=nullptr,SeedParallelContext* parallel=nullptr,
    bool qualify_live_owner_bridge=false,IncumbentPreview* preview=nullptr,
    const NativeQtProductSession* ordinary_session=nullptr) {
    QtDiagnosticResult out;
    const auto selected_engine=registered_engine(experiment.engine);
    // V2 and experimental V2-family strategies require the same explicitly
    // qualified mixed ordinary owner bridge. Registration grants no authority.
    const bool native_v2=uses_v2_seed_generation(experiment.engine.id)&&
        qualify_live_owner_bridge&&ordinary_session&&experiment.mixed_ordinary_search&&
        experiment.existing_instance_ordinary&&!experiment.recover_legacy_ordinary;
    if(!selected_engine||(experiment.engine.id!=EngineId::v1&&!native_v2)||
       (experiment.allow_experimental_v2_fallback&&(!native_v2||!uses_experimental_host_search(experiment.engine.id))))return out;
    if(experiment.balance_selection&&(!experiment.mixed_ordinary_search||!experiment.existing_instance_ordinary||
       experiment.allow_experimental_v2_fallback||!std::all_of(policy.requested.begin(),policy.requested.end(),[](bool v){return v;})))return out;
    out.existing_instance_search=experiment.existing_instance_ordinary;
    out.mixed_ordinary_search=experiment.mixed_ordinary_search;
    if(experiment.mixed_ordinary_search&&!experiment.existing_instance_ordinary)return out;
    if(experiment.existing_instance_ordinary&&
       (!qualify_live_owner_bridge||!ordinary_session||&ordinary_session->capture!=&captured||
        &ordinary_session->policy!=&policy||!permissions.allow_ordinary_additions||
        experiment.recover_legacy_ordinary))return out;
    if(!experiment.existing_instance_ordinary&&ordinary_session)return out;
    out.native_v2_owner_bridge=native_v2;
    const auto cancelled=[&](){return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(cancelled()){out.phase=QtDiagnosticPhase::cancelled;return out;}
    if(!captured.execution_registry||!captured.current.job.fixed_only()||
       !m10_frozen::valid_native_definition_policy(policy.definitions)||
       policy.exact_generation.empty()||policy.generation_and_policy.empty()||policy.accepted_dependencies.empty()||
       !policy.exact_current_endpoint_safety_attested||!policy.file_based_lra_policy_attested||
       !valid_search_budget(experiment.budget)||
       (qualify_live_owner_bridge&&(experiment.recovery_terminal_gain!=RecoveryTerminalGain::off||
                                   experiment.recovery_topology_ab)))return out;
    const auto live_scope=qualify_live_owner_bridge?
        (experiment.existing_instance_ordinary?capture_legacy_ordinary_scope(*ordinary_session):
            capture_canonical_live_registry_scope(captured)):std::nullopt;
    if(qualify_live_owner_bridge&&!live_scope)return out;
    const auto owners=live_scope?*live_scope:captured.native_worker_scope();
    const auto baseline=experiment.existing_instance_ordinary?
        capture_legacy_ordinary_baseline(*ordinary_session,owners):
        capture(owners.frozen_registry,owners.frozen_manual,owners.frozen_manual_bindings);
    if(!baseline)return out;
    canonical_owner_trace("worker original pair begin");
    const auto pair_start=std::chrono::steady_clock::now();
    // Reuse the already implemented native PREPARED/REFERENCE pair worker.
    // The launcher opts in; the worker independently checks RAM, commit,
    // playback admission and cancellation before using its companion.
    OriginalPairQualification original_pair{policy.qualify_independent_original_pair&&
        policy.playback_admission&&policy.playback_admission->allows(),false,0,policy.playback_admission,
        policy.processing_profile?policy.processing_profile->requested():offline::ProcessingProfile::automatic};
    const auto pair=[&] {
        const CandidateActivity::Scope global{policy.candidate_activity,candidate_requested_domains(policy.requested)};
        return measure_product_qt_original_pair_native_worker(captured.current,
            captured.common_spec.prepared,captured.common_spec.reference,captured.common_spec.common,
            policy.definitions.exact_density_floor,policy.file_based_lra_policy_attested,
            policy.file_based_lra_policy_attested,cancellation,&original_pair);
    }();
    out.original_pair_dedicated=original_pair.dedicated;
    out.original_pair_overlap_us=original_pair.overlap_us;
    canonical_owner_trace("worker original pair returned");
    out.originals_ms=native_elapsed_ms(pair_start);
    if(cancelled()){out.phase=QtDiagnosticPhase::cancelled;return out;}
    if(!pair){out.phase=QtDiagnosticPhase::originals_unavailable;return out;}
    auto spec=captured.common_spec.prepared;
    spec.candidate_activity=policy.candidate_activity;
    const auto rate=owners.current_prepared->view().format().sample_rate().value();
    if(rate<=0||!bind_product_native_fft_metadata(spec,static_cast<std::uint32_t>(rate))||
       !bind_original_pair_profile_common(spec,*pair.value())){
        out.phase=QtDiagnosticPhase::fixed_unavailable;return out;
    }
    canonical_owner_trace("worker fixed begin");
    const auto fixed_start=std::chrono::steady_clock::now();
    const auto ticket=captured.current.job.ticket_identity();
    const auto fixed=m10_frozen::measure_current_product_fixed(owners,*pair.value(),spec,
        policy.exact_generation,ticket,captured.linked_revision,policy.exact_current_endpoint_safety_attested,
        policy.file_based_lra_policy_attested,[&](const M10P2FullNativeEvidence& measured){
            return m10_frozen::build_current_native_definitions(policy.definitions,*pair.value(),measured,
                owners.current_owner,ticket,spec);
        },cancellation);
    canonical_owner_trace("worker fixed returned");
    out.fixed_ms=native_elapsed_ms(fixed_start);
    if(cancelled()){out.phase=QtDiagnosticPhase::cancelled;return out;}
    if(!fixed){out.phase=QtDiagnosticPhase::fixed_unavailable;return out;}
    const auto gate=m11_frozen::assess_native_fixed_targets(*fixed,policy.amount,policy.requested);
    if(!gate.valid_current){out.phase=QtDiagnosticPhase::fixed_unavailable;return out;}
    out.fixed_population_digest=numerical_population_digest(fixed->measured_fixed);
    out.independently_measured_fixed_peak=fixed->measured_m16_linear_peak;
    out.fixed_target=m10_frozen::diagnostic_native_target_loss(*fixed,fixed->measured_fixed,policy.amount,gate.corrective);
    out.fixed_proximity=m08_frozen::measure_native_gold_proximity(fixed->measured_fixed,policy.requested,true);
    out.fixed_global_proximity=m08_frozen::measure_native_gold_proximity(fixed->measured_fixed,{true,true,true,true},true);
    // Compact support evidence for the diagnostic corpus. Report only
    // authoritative configured components and support; no PCM, coordinates,
    // paths or admission change. In particular a 30 s excerpt cannot
    // qualify native D02 just because the other components are measurable.
    if(qEnvironmentVariableIntValue("RGSML_L3_CORPUS_SUPPORT_TRACE")==1) {
        qInfo("Canonical fixed support target_status=%d",static_cast<int>(out.fixed_target->status));
        for(const auto& slot:fixed->measured_fixed) {
            std::size_t paired=0U,candidate_present=0U;
            double sum=0.0;
            for(const auto& c:slot.configured) {
                if(c.current_valid&&c.paired_native_support>0.0) {
                    ++paired;sum+=c.paired_native_support;
                    if(c.current_candidate_z&&std::isfinite(*c.current_candidate_z))++candidate_present;
                }
            }
            qInfo("Canonical fixed support binding=%s configured=%zu paired=%zu candidate=%zu support_sum=%.17g",
                slot.binding_id.c_str(),slot.configured.size(),paired,candidate_present,sum);
        }
    }
    if(gate.all_requested_targets_met){out.fixed_already_satisfies=true;out.phase=QtDiagnosticPhase::completed;return out;}
    if(!out.fixed_target->valid_measured()||!out.fixed_proximity->canonical_population_current){
        if(out.fixed_proximity->canonical_population_current)
            out.fixed_objective_unavailable=m10_frozen::classify_native_unavailable_objective(gate,*out.fixed_target);
        out.phase=QtDiagnosticPhase::fixed_unavailable;return out;
    }
    if(experiment.mixed_ordinary_search)
        qInfo("AutoMatch engine: %s contract=%u implementation=%u",selected_engine->name.data(),
            static_cast<unsigned>(selected_engine->selection.contract_version),
            static_cast<unsigned>(selected_engine->implementation_version));
    canonical_owner_trace("worker bounded search begin");
    const auto start=std::chrono::steady_clock::now();
    if(experiment.mixed_ordinary_search) {
        const char* mixedStage="not_entered";
        const bool traceDynamics=qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_OWNER_TRACE")==1;
        std::optional<NativeDynamicsSeedAudit> dynamicsAudit;
        auto trace=traceDynamics?std::make_unique<HostAttemptTrace>(HostAttemptTrace::max_events):nullptr;
        std::optional<NativeGoldLedger> gold;
        const auto reportTrace=[&] {
            if(!trace)return;
            const auto events=trace->snapshot();
            qInfo("Canonical attempt trace: events=%zu truncated=%d",events.size(),trace->truncated()?1:0);
            for(const auto& event:events)
                qInfo("Canonical attempt trace: plan=%zu issued=%d stage=%u state=%u reason=%u",
                    event.plan_ordinal,event.execution_issued?1:0,static_cast<unsigned>(event.stage),
                    static_cast<unsigned>(event.value),static_cast<unsigned>(event.reason));
            if(!gold){qInfo("Canonical Gold ledger: unavailable");return;}
            for(std::size_t domain=0;domain<gold->domains.size();++domain) {
                const auto& row=gold->domains[domain];
                const auto actual=gold->canonical.domains[domain].proximity.raw;
                const auto prior=out.fixed_proximity->domains[domain].proximity.raw;
                qInfo("Canonical Gold ledger domain=%zu candidate_available=%d candidate=%.17g fixed_available=%d fixed=%.17g reconciled=%d",
                    domain,actual?1:0,actual.value_or(0.0),prior?1:0,prior.value_or(0.0),
                    row.ordinary_reconciled?1:0);
            }
            for(const auto& row:gold->rows)if(row.contribution_pp)
                qInfo("Canonical Gold contribution binding=%zu component=%zu pp=%.17g",
                    row.binding,row.component,*row.contribution_pp);
        };
        auto run=run_mixed_ordinary_native_search(*baseline,owners,*pair.value(),*fixed,spec,
            policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
            policy.file_based_lra_policy_attested,experiment.budget,permissions,allocate,protected_ids,
            experiment.p2_coordinates,cancellation,parallel,preview,experiment.engine,&mixedStage,
            nullptr,trace.get(),traceDynamics?&gold:nullptr,traceDynamics?&dynamicsAudit:nullptr,experiment.balance_selection);
        reportTrace();
        if(traceDynamics) {
            if(!dynamicsAudit)qInfo("Canonical dynamics seed bank: not observed");
            else {
                for(std::size_t i=0;i<dynamicsAudit->macro.size();++i) {
                    const auto& macro=dynamicsAudit->macro[i];
                    qInfo("Canonical compressor seed mode=%zu available=%d stage=%s reduction=%s",
                        i,dynamicsAudit->compressor_available[i]?1:0,native_macro_stage_name(macro.stage).data(),
                        native_macro_reduction_observed(macro.stage)?
                            native_macro_reduction_name(macro.reduction_reason).data():"not-observed");
                }
                const auto stage=dynamicsAudit->micro_stage;
                qInfo("Canonical transient seed observed=%d stage=%s reason=%s available=%d/%d/%d",
                    dynamicsAudit->micro_observed?1:0,native_micro_stage_name(stage).data(),
                    stage==m09_frozen::NativeMicroStage::reduced?
                        native_micro_reason_name(dynamicsAudit->micro_reason).data():"not-observed",
                    dynamicsAudit->transient_available[0]?1:0,dynamicsAudit->transient_available[1]?1:0,
                    dynamicsAudit->transient_available[2]?1:0);
            }
        }
        // Compact actual search evidence, before any V2 fallback releases
        // the experimental graph. No PCM or paths, no extra render.
        if(run&&run->experiment&&uses_experimental_host_search(experiment.engine.id)) {
            const auto& measured=run->experiment->search.experimental_budget;
            if(measured)qInfo("Experimental ledger: v3_axes=%zu/%zu/%zu/%zu v3=%zu+%zu/%zu v21=%zu/%zu projections=%zu/%zu pareto=%zu/%zu cap=%zu terminal=%s; global reference feasibility not established",
                measured->v3_axes_admitted,measured->v3_axes_attempted,measured->v3_axes_planned,
                measured->v3_axes_inventory,measured->v3_probes,measured->v3_nomination,measured->v3_cap,
                measured->v21_attempts,measured->v21_cap,measured->nomination_projections,
                measured->nomination_projection_cap,measured->pareto.frontier.size(),measured->pareto.observed,
                measured->refinement_cap,engine_terminal_name(run->experiment->host_summary().terminal));
        }
        // A rejected experimental diagnostic cannot enter Apply. The explicit
        // Product menu may request ONE independently budgeted V2 fallback on
        // the same immutable originals/Fixed; never retry the experimental arm.
        if(experiment.allow_experimental_v2_fallback&&run&&run->experiment&&!cancelled()&&
           run->experiment->required_fallback_engine()==EngineId::v2) {
            const auto rejected=run->experiment->host_summary();
            if(!rejected.reconciled())return out;
            out.experimental_fallback=rejected;
            out.experimental_fallback_budget=run->experiment->search.experimental_budget;
            qInfo("AutoMatch explicit fallback: %s terminal=%s evaluations=%zu fresh=%zu cap=%zu -> V2 (separate cap=%u)",
                selected_engine->name.data(),engine_terminal_name(rejected.terminal),
                rejected.evaluations,rejected.fresh_attempts,rejected.evaluation_cap,experiment.budget.total_attempts);
            run.reset();
            const auto fallback=resolve_engine("V2",1U,EngineScope::product);
            if(!fallback)return out;
            run=run_mixed_ordinary_native_search(*baseline,owners,*pair.value(),*fixed,spec,
                policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
                policy.file_based_lra_policy_attested,experiment.budget,permissions,allocate,protected_ids,
                experiment.p2_coordinates,cancellation,nullptr,preview,*fallback,&mixedStage,
                nullptr,trace.get(),traceDynamics?&gold:nullptr);
            reportTrace();
        }
        if(!run)qInfo("Canonical mixed search refused: stage=%s",mixedStage);
        if(run) {
            out.existing_seed_count=run->stream.existing;
            out.additive_seed_count=run->stream.additive;
            if(experiment.engine.id==EngineId::v2||out.experimental_fallback)out.mbeq_seed_audit=run->stream.mbeq_audit;
            if(run->experiment) {
                const auto summary=run->experiment->host_summary();
                if(!summary.reconciled())return out;
                qInfo("AutoMatch host summary: engine=%s terminal=%s cap=%zu reserve=%zu evaluations=%zu receipts=%zu fresh=%zu parallel=%d",
                    registered_engine(summary.engine)->name.data(),engine_terminal_name(summary.terminal),
                    summary.evaluation_cap,summary.reserved_fresh,summary.evaluations,
                    summary.receipts,summary.fresh_attempts,summary.parallel_requested?1:0);
                out.search=NativeScheduledSearch{std::move(run->stream.entries),std::move(*run->experiment),{},{},{},gate.corrective,false};
            }else if(run->stream.entries.empty()) {
                out.search_ms=native_elapsed_ms(start);
                out.phase=cancelled()?QtDiagnosticPhase::cancelled:QtDiagnosticPhase::completed;
                return out;
            }
        }
    }else if(experiment.existing_instance_ordinary) {
        auto run=run_existing_instance_native_search(*baseline,owners,*pair.value(),*fixed,spec,
            policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
            policy.file_based_lra_policy_attested,experiment.budget,permissions,experiment.p2_coordinates,
            cancellation,parallel,preview);
        if(run&&run->experiment) {
            std::vector<SeedStreamEntry> stream;
            stream.reserve(run->seeds.size());
            for(auto& seed:run->seeds)
                stream.push_back({{},SeedDisposition::ready,std::move(seed.candidate)});
            out.search=NativeScheduledSearch{std::move(stream),std::move(*run->experiment),{},{},{},gate.corrective,false};
        }else if(run&&run->seeds.empty()) {
            out.search_ms=native_elapsed_ms(start);
            out.phase=cancelled()?QtDiagnosticPhase::cancelled:QtDiagnosticPhase::completed;
            return out; // measured Fixed, no eligible existing-instance seed
        }
    }else out.search=run_scheduled_native_search(*baseline,owners,*pair.value(),*fixed,spec,policy.exact_generation,
        policy.amount,policy.requested,policy.independent_ceiling_db_tp,policy.file_based_lra_policy_attested,
        experiment,permissions,allocate,protected_ids,cancellation,parallel,preview);
    if(experiment.balance_selection)
        qInfo("AutoMatch Balance: signed weakest-first / non-decreasing four-domain mean; measured winner=%s",
            out.search&&out.search->experiment.balance_selected?"yes":"no");
    canonical_owner_trace("worker bounded search returned");
    out.search_ms=native_elapsed_ms(start);
    // Outside the ordinary search budget; deliberately bounded four-arm
    // research on the same captured prerequisites, never on a live owner.
    if(experiment.recovery_topology_ab&&!cancelled())
        out.topology_witnesses=run_ordinary_topology_recovery_ab(*baseline,owners,*pair.value(),*fixed,spec,
            policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
            policy.file_based_lra_policy_attested,std::move(allocate),protected_ids,cancellation);
    if(cancelled()){out.search.reset();out.phase=QtDiagnosticPhase::cancelled;return out;}
    if(qualify_live_owner_bridge&&out.proposal_ready_for_owner_review()) {
        canonical_owner_trace("worker Apply preview begin");
        const auto& candidate=out.search->experiment;
        const auto empty=dsp::ProcessingChain::restore(*owners.frozen_registry,
            {dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},captured.linked_revision,{});
        if(empty)out.apply_preview=ApplyPreview::stage(*baseline,*candidate.selected_candidate,
            *candidate.selected_evidence,*candidate.fresh,owners,*fixed,policy.exact_generation,
            policy.amount,policy.requested,policy.independent_ceiling_db_tp,*empty.value(),{},permissions,false,
            experiment.existing_instance_ordinary);
        if(!out.apply_preview){out.phase=QtDiagnosticPhase::search_unavailable;return out;}
        canonical_owner_trace("worker Apply preview staged");
        out.apply_fixed=std::make_shared<const m11_frozen::NativeFixedPopulation>(*fixed);
    }
    if(cancelled()){out.search.reset();out.apply_preview.reset();out.apply_fixed.reset();out.phase=QtDiagnosticPhase::cancelled;return out;}
    out.phase=out.search?QtDiagnosticPhase::completed:QtDiagnosticPhase::search_unavailable;
    return out;
}
// Only one optimization engine runs here: the retained legacy solver.
// Its own measured winner is translated and independently checked.
[[nodiscard]] inline QtDiagnosticResult run_legacy_ordinary_diagnostic(
    const NativeQtProductSession& session,const SeedPermissions& permissions,
    m09_frozen::NativeOwnerAllocations::AllocateUuid allocate,
    const std::atomic<bool>* cancellation=nullptr) {
    QtDiagnosticResult out;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()){out.phase=QtDiagnosticPhase::cancelled;return out;}
    if(!permissions.allow_ordinary_additions||!allocate||!capture_legacy_ordinary_scope(session))return out;
    auto completed=run_native_qt_product_session_worker(session,allocate,cancellation);
    out.originals_ms=completed.original_pair_ms;
    out.original_pair_dedicated=completed.original_pair_dedicated;
    out.original_pair_overlap_us=completed.original_pair_overlap_us;
    out.fixed_ms=completed.result.timing.fixed_ms;
    out.search_ms=completed.result.timing.seed_ms+completed.result.timing.search_ms;
    if(stopped()){out.phase=QtDiagnosticPhase::cancelled;return out;}
    if(!completed.originals){out.phase=QtDiagnosticPhase::originals_unavailable;return out;}
    if(!completed.result.fixed){out.phase=QtDiagnosticPhase::fixed_unavailable;return out;}
    const auto& fixed=*completed.result.fixed;
    const auto& policy=session.policy;
    const auto gate=m11_frozen::assess_native_fixed_targets(fixed,policy.amount,policy.requested);
    if(!gate.valid_current){out.phase=QtDiagnosticPhase::fixed_unavailable;return out;}
    out.fixed_population_digest=numerical_population_digest(fixed.measured_fixed);
    out.independently_measured_fixed_peak=fixed.measured_m16_linear_peak;
    out.fixed_target=m10_frozen::diagnostic_native_target_loss(fixed,fixed.measured_fixed,policy.amount,gate.corrective);
    out.fixed_proximity=m08_frozen::measure_native_gold_proximity(fixed.measured_fixed,policy.requested,true);
    out.fixed_global_proximity=m08_frozen::measure_native_gold_proximity(fixed.measured_fixed,{true,true,true,true},true);
    if(native_qt_fixed_only_no_correction(session,completed)){
        out.fixed_already_satisfies=true;out.phase=QtDiagnosticPhase::completed;return out;
    }
    if(out.fixed_proximity->canonical_population_current)
        out.fixed_objective_unavailable=m10_frozen::classify_native_unavailable_objective(gate,*out.fixed_target);
    if(out.fixed_objective_unavailable){out.phase=QtDiagnosticPhase::fixed_unavailable;return out;}
    if(completed.result.phase!=NativeAutoMatchWorkerPhase::search_completed){
        out.phase=QtDiagnosticPhase::search_unavailable;return out;
    }
    if(completed.result.search.status!=m09_frozen::NativeProductSearchStatus::measured_candidate){
        out.phase=QtDiagnosticPhase::completed;return out;
    }
    const auto start=std::chrono::steady_clock::now();
    out.recovered=qualify_legacy_winner_as_ordinary(session,completed,permissions,std::move(allocate),cancellation,&out.legacy_recovery_diagnostic);
    out.search_ms+=native_elapsed_ms(start);
    if(stopped()){out.recovered.reset();out.phase=QtDiagnosticPhase::cancelled;return out;}
    if(!out.recovered){out.phase=QtDiagnosticPhase::search_unavailable;return out;}
    out.apply_fixed=out.recovered->fixed;out.apply_preview=out.recovered->preview;
    out.phase=QtDiagnosticPhase::completed;
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
