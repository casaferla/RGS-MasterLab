#pragma once
#include "l3_canonical_clean_product_review.hpp"
#include "l3_canonical_actual_verification_job.hpp"
#include "l3_canonical_restored_product_observation_controller.hpp"
#include "l3_canonical_stale_status.hpp"
#include <chrono>
#include <future>
#include <thread>

namespace rgsml::app::l3_automatch::canonical {
// Private opt-in action for clean projects. The legacy Product action
// remains the only production dispatch until this owner lifecycle is qualified.
class CleanProductAction final {
public:
    using Controllers=ProductQtP2NativeAdmission::Controllers;
    using Fanout=ProductQtP2NativeAdmission::Fanout;
    enum class Phase {idle,searching,cancelling,review_ready,no_correction,no_candidate,
        cancelled,stale,failed,awaiting_publication,verifying,numerical_pass,verification_incomplete};
    CleanProductAction(Controllers product,const Fanout& fanout,
        const AuditionSourceSelector& selector,const GoldSelectionViewModel& gold)
        :product_(product),fanout_(fanout),selector_(selector),gold_(gold),history_(product,fanout,selector,gold){}
    CleanProductAction(const CleanProductAction&)=delete;
    CleanProductAction& operator=(const CleanProductAction&)=delete;
    ~CleanProductAction(){if(cancel_)cancel_->store(true,std::memory_order_release);}
    [[nodiscard]] Phase phase()const noexcept{return phase_;}
    [[nodiscard]] const std::string& error()const noexcept{return error_;}
    [[nodiscard]] bool busy()const noexcept {
        return phase_==Phase::searching||phase_==Phase::cancelling||
            phase_==Phase::awaiting_publication||phase_==Phase::verifying||history_.busy();
    }
    [[nodiscard]] const RestoredProductObservationController& restored_history()const noexcept{return history_;}
    [[nodiscard]] std::optional<RestoredProductMeasurementSource> history_measurement_source()const {
        if(!owner()||busy())return {};
        if(auto prior=history_.source())return prior;
        // Only a current independently measured Apply may introduce a new
        // definition source. Subsequent history steps reuse the immutable policy.
        if(!numerical_evidence()||!session_||!review_)return {};
        return RestoredProductMeasurementSource::create(session_,review_->result().apply_fixed);
    }
    void begin_history_observation(bool redo,std::optional<RestoredProductMeasurementSource> source,
        std::shared_ptr<const render::RenderResult> prior,std::optional<core::RealizationId> prior_id) {
        if(!owner()||busy()||phase_!=Phase::idle)return;
        history_.begin(redo,std::move(source),std::move(prior),prior_id);
    }
    [[nodiscard]] const CleanProductReview* review()const noexcept {
        return phase_==Phase::review_ready&&review_?&*review_:nullptr;
    }
    // Immutable diagnostic result for integration qualification, including a
    // measured no-correction/no-candidate outcome. Not a publication ticket.
    [[nodiscard]] std::shared_ptr<const QtDiagnosticResult> diagnostic_owner_for_qualification()const noexcept {
        if(review_)return review_->result_owner();
        return terminal_diagnostic_;
    }
    [[nodiscard]] const QtDiagnosticResult* diagnostic_for_qualification()const noexcept {
        if(review_)return &review_->result();
        return terminal_diagnostic_.get();
    }
    // A provisional display value only while this exact owner is searching.
    // Review and post-Apply evidence use their own authoritative projections.
    [[nodiscard]] std::optional<IncumbentPreviewSnapshot> search_preview()const {
        if(!owner()||phase_!=Phase::searching||!session_||!preview_||!current(*session_))return {};
        return preview_->snapshot();
    }
    [[nodiscard]] const m08_frozen::NativeProximityPopulationResult* review_preview_reporting()const {
        if(!owner()||!review()||!session_||!current(*session_))return nullptr;
        const auto& result=review_->result();
        if(!result.candidate_ready()||!result.candidate_fresh())return nullptr;
        return &result.candidate_fresh()->evidence().proximity;
    }
    // A completed negative search or a declined Review does not alter
    // Fixed. Retain only the authenticated all-domain Fixed measurement;
    // never expose candidate measurements or keep Apply authority.
    [[nodiscard]] const m08_frozen::NativeProximityPopulationResult* global_unchanged_reporting()const {
        if(!owner()||!session_||!current(*session_))return nullptr;
        if(phase_==Phase::cancelled)
            return declined_fixed_&&declined_fixed_->canonical_population_current?&*declined_fixed_:nullptr;
        if((phase_!=Phase::no_candidate&&phase_!=Phase::no_correction)||
           !terminal_diagnostic_||terminal_diagnostic_->phase!=QtDiagnosticPhase::completed||
           !terminal_diagnostic_->fixed_global_proximity||
           !terminal_diagnostic_->fixed_global_proximity->canonical_population_current)return nullptr;
        return &*terminal_diagnostic_->fixed_global_proximity;
    }
    [[nodiscard]] m08_frozen::NativeProximityPopulationResult global_review_reporting()const {
        if(!review_preview_reporting())return {};
        const auto* fresh=review_->result().candidate_fresh();
        if(!fresh||!fresh->conformance().native_numerical_evidence_passed())return {};
        return m08_frozen::measure_native_gold_proximity(fresh->evidence().native_population,{true,true,true,true},true);
    }
    [[nodiscard]] const m08_frozen::AmountConfig* review_preview_amount()const {
        return review_preview_reporting()?&session_->policy.amount:nullptr;
    }
    [[nodiscard]] bool begin(NativeQtProductSession session,ScheduledSearchPolicy experiment,
        SeedPermissions permissions,m09_frozen::NativeOwnerAllocations::AllocateUuid allocate) {
        if(!owner()||busy()||review()||!allocate||!valid_search_budget(experiment.budget)||
           session.expected.exact_existing_linked_snapshot||
           session.baseline.document().referenceMatch!=project::OpaqueJsonValue::empty_object()||
           !current(session))return false;
        const bool instanceScope=experiment.recover_legacy_ordinary||experiment.existing_instance_ordinary;
        if((instanceScope&&!permissions.allow_ordinary_additions)||
           (experiment.recover_legacy_ordinary&&experiment.existing_instance_ordinary))return false;
        const auto owners=instanceScope?capture_legacy_ordinary_scope(session):
            capture_canonical_live_registry_scope(session.capture);
        if(!owners)return false;
        const auto baseline=instanceScope?capture_legacy_ordinary_baseline(session,*owners):
            capture(owners->frozen_registry,owners->frozen_manual,owners->frozen_manual_bindings);
        if(!baseline||!product_permissions_admitted(baseline->inventory,permissions))return false;
        try {
            auto input=std::make_shared<const NativeQtProductSession>(std::move(session));
            auto stop=std::make_shared<std::atomic<bool>>(false);
            auto preview=std::make_shared<IncumbentPreview>();
            auto task=std::async(std::launch::async,[input,stop,preview,experiment,permissions,allocate=std::move(allocate)]()mutable{
                canonical_owner_trace("worker entered");
                if(experiment.recover_legacy_ordinary)
                    return std::make_shared<const QtDiagnosticResult>(
                        run_legacy_ordinary_diagnostic(*input,permissions,std::move(allocate),stop.get()));
                // Reuse the existing AM-PAR opt-in and canonical seed runtime.
                // All resources belong to this search worker; no nested lanes
                // for dependent IDIR, no change to candidate order or budget.
                std::optional<SeedBatchRuntime> runtime;
                std::optional<SeedParallelContext> parallel;
#if defined(_WIN32) && defined(_M_X64)
                const auto& policy=input->policy;
                if(!uses_experimental_host_search(experiment.engine.id)&&
                   policy.qualify_independent_candidate_pairs&&policy.playback_admission&&
                   policy.playback_admission->allows()&&std::thread::hardware_concurrency()>=2U) {
                    const auto view=input->capture.current.source.prepared->view();
                    const auto envelope=offline::candidate_pair_qualification_envelope(
                        static_cast<std::uint64_t>(view.frame_count().value()),
                        static_cast<std::uint64_t>(view.format().channel_count()));
                    if(envelope) {
                        runtime.emplace(*envelope);
                        if(runtime->begin()) {
                            const auto playback=policy.playback_admission;
                            parallel.emplace(SeedParallelContext{*runtime,
                                offline::BatchControls{stop.get(),playback.get(),true},
                                [playback]{return offline::current_resource_sample(playback->allows());},
                                policy.processing_profile});
                        }
                    }
                }
#endif
                auto result=std::make_shared<const QtDiagnosticResult>(
                    run_qt_canonical_diagnostic(input->capture,input->policy,experiment,permissions,
                        std::move(allocate),input->protected_ids,stop.get(),
                        parallel?&*parallel:nullptr,true,preview.get(),
                        experiment.existing_instance_ordinary?input.get():nullptr));
                canonical_owner_trace("worker immutable result ready");
                return result;
            });
            history_.clear();
            session_=std::move(input);cancel_=std::move(stop);preview_=std::move(preview);permissions_=permissions;
            review_.reset();terminal_diagnostic_.reset();declined_fixed_.reset();readback_.reset();evidence_.reset();error_.clear();stale_cancel_=false;
            search_=std::move(task);phase_=Phase::searching;return true;
        }catch(...){return fail(Phase::failed,"L3_CANONICAL_SEARCH_DISPATCH_EXCEPTION");}
    }
    void cancel() {
        if(!owner())return;
        if(history_.busy()){history_.cancel();return;}
        if(phase_==Phase::searching||phase_==Phase::verifying){
            cancel_->store(true,std::memory_order_release);phase_=Phase::cancelling;
        }else if(phase_==Phase::review_ready){
            declined_fixed_.reset();
            if(session_&&review_&&current(*session_)&&
               review_->result().phase==QtDiagnosticPhase::completed)
                declined_fixed_=review_->result().fixed_global_proximity;
            review_.reset();
            if(!declined_fixed_)session_.reset();
            phase_=Phase::cancelled;
        }else if(phase_==Phase::awaiting_publication){
            // Already applied: cancellation cannot silently undo the user's graph.
            phase_=Phase::verification_incomplete;error_="L3_CANONICAL_VERIFICATION_CANCELLED_AFTER_APPLY";
        }
    }
    [[nodiscard]] bool adopt_for_qualification(bool confirmed) {
        if(!owner()||!confirmed||!review()||!session_)return false;
        if(!current(*session_)){
            terminal_diagnostic_=review_->result_owner();
            review_.reset();session_.reset();
            return fail(Phase::stale,"L3_CANONICAL_REVIEW_STALE");
        }
        const auto applied=review_->apply_for_qualification(project_owner(),true);
        if(!applied){
            const auto code=applied.error()->message();
            // The final owner preflight is still authoritative. A stale
            // refusal is recoverable only by a new explicit search.
            if(is_stale_apply_refusal(code)){
                terminal_diagnostic_=review_->result_owner();
                review_.reset();session_.reset();
                return fail(Phase::stale,code);
            }
            return fail(Phase::failed,code);
        }
        phase_=Phase::awaiting_publication;
        publication_started_=std::chrono::steady_clock::now();
        if(!internal::M18ProductCompleteBinding::reconcile_after_product_mutation(product_,fanout_))
            return fail(Phase::verification_incomplete,"L3_CANONICAL_APPLIED_RECONCILIATION_FAILED");
        project_owner().request_private_m12_audition_refresh();
        return true;
    }
    [[nodiscard]] bool evidence_current()const {
        return owner()&&readback_&&session_&&
            selector_.prepared_realization_snapshot()==session_->capture.current.source.prepared&&
            selector_.processed_realization_snapshot()==readback_->actual()&&
            selector_.processed_realization_id()==std::optional<core::RealizationId>{readback_->realization()}&&
            gold_.selection_revision()==session_->capture.current.reference.selection_revision&&
            project_owner().private_canonical_actual_readback_current(*readback_);
    }
    [[nodiscard]] const ActualProductNumericalEvidence* numerical_evidence()const {
        return phase_==Phase::numerical_pass&&evidence_&&evidence_current()?&*evidence_:nullptr;
    }
    // Inspect the actual verification witness without recapturing a search epoch.
    [[nodiscard]] const ActualProductReadback* actual_readback_for_qualification()const {
        return numerical_evidence()?&*readback_:nullptr;
    }
    // Only the independently measured actual publication may feed Achieved.
    [[nodiscard]] const m08_frozen::AmountConfig* measured_amount()const {
        return numerical_evidence()&&session_?&session_->policy.amount:nullptr;
    }
    [[nodiscard]] const m08_frozen::NativeProximityPopulationResult* measured_reporting()const {
        const auto* measured=numerical_evidence();
        return measured?&measured->measured_reporting:nullptr;
    }
    void poll() {
        if(!owner())return;
        history_.poll();
        using namespace std::chrono_literals;
        if(phase_==Phase::searching&&session_&&!current(*session_)){
            stale_cancel_=true;error_="L3_CANONICAL_INPUT_CHANGED";
            cancel_->store(true,std::memory_order_release);phase_=Phase::cancelling;
        }
        if(search_.valid()&&search_.wait_for(0ms)==std::future_status::ready){
            try {
                canonical_owner_trace("owner future ready");
                auto done=search_.get();
                canonical_owner_trace("owner immutable result acquired");
                if(cancel_->load(std::memory_order_acquire)){
                    if(stale_cancel_){terminal_diagnostic_=std::move(done);(void)fail(Phase::stale,"L3_CANONICAL_INPUT_CHANGED");}
                    else phase_=Phase::cancelled;
                    return;
                }
                if(!session_||!current(*session_)){terminal_diagnostic_=std::move(done);(void)fail(Phase::stale,"L3_CANONICAL_INPUT_CHANGED");return;}
                if(!done)return (void)fail(Phase::failed,"L3_CANONICAL_SEARCH_EMPTY_RESULT");
                if(done->phase!=QtDiagnosticPhase::completed){
                    const bool unavailable=done->fixed_objective_unavailable.has_value();
                    terminal_diagnostic_=std::move(done);
                    (void)fail(Phase::failed,unavailable?"L3_CANONICAL_OBJECTIVE_UNAVAILABLE":
                        "L3_CANONICAL_SEARCH_UNAVAILABLE");return;
                }
                if(done->fixed_already_satisfies){terminal_diagnostic_=std::move(done);phase_=Phase::no_correction;return;}
                if(!done->candidate_ready()){
                    terminal_diagnostic_=std::move(done);phase_=Phase::no_candidate;return;
                }
                canonical_owner_trace("owner review staging begin");
                std::string review_failure;
                review_=CleanProductReview::stage(session_,done,permissions_,project_owner(),product_.upstream.chain,&review_failure);
                canonical_owner_trace("owner review staging returned");
                if(!review_){
                    terminal_diagnostic_=std::move(done);
                    (void)fail(Phase::failed,review_failure.empty()?"L3_CANONICAL_REVIEW_STAGE_FAILED":std::move(review_failure));return;
                }
                phase_=Phase::review_ready;
            }catch(...){(void)fail(Phase::failed,"L3_CANONICAL_SEARCH_COMPLETION_EXCEPTION");}
        }
        if(phase_==Phase::review_ready&&session_&&!current(*session_)){
            if(review_)terminal_diagnostic_=review_->result_owner();
            review_.reset();session_.reset();
            (void)fail(Phase::stale,"L3_CANONICAL_REVIEW_STALE");
        }
        if(phase_==Phase::awaiting_publication){
            using P=ProjectSessionViewModel::M12AuditionPublication;
            const auto publication=project_owner().private_m12_audition_publication();
            if(publication==P::pending&&std::chrono::steady_clock::now()-publication_started_<180s)return;
            if(publication!=P::ready){
                (void)fail(Phase::verification_incomplete,std::string{"L3_CANONICAL_PUBLICATION_UNAVAILABLE / "}+
                    project_owner().private_m12_audition_publication_detail().toStdString());return;
            }
            if(!begin_verification())return;
        }
        // Retire stale evidence immediately, rather than finish an expensive
        // analysis of a realization which is no longer authoritative.
        if(phase_==Phase::verifying&&!evidence_current()){
            stale_cancel_=true;error_=actual_invalidation_reason();
            cancel_->store(true,std::memory_order_release);phase_=Phase::cancelling;
        }
        if(verification_.valid()&&verification_.wait_for(0ms)==std::future_status::ready){
            try {
                auto done=verification_.get();
                if(stale_cancel_){
                    // Preserve the exact observed invalidation reason.
                    (void)fail(Phase::verification_incomplete,error_.empty()
                        ?"L3_CANONICAL_ACTUAL_READBACK_STALE":error_);return;
                }
                if(cancel_->load(std::memory_order_acquire)){
                    (void)fail(Phase::verification_incomplete,"L3_CANONICAL_VERIFICATION_CANCELLED_AFTER_APPLY");return;
                }
                if(!done||!done->passes()||!evidence_current()){
                    (void)fail(Phase::verification_incomplete,"L3_CANONICAL_ACTUAL_NUMERICAL_UNAVAILABLE");return;}
                evidence_=std::move(done);phase_=Phase::numerical_pass;
            }catch(...){(void)fail(Phase::verification_incomplete,"L3_CANONICAL_VERIFICATION_COMPLETION_EXCEPTION");}
        }
        if(phase_==Phase::numerical_pass&&!evidence_current()){
            error_=actual_invalidation_reason();
            evidence_.reset();phase_=Phase::stale;
        }
    }
    // After an owner change, release all previous review/evidence only
    // once the worker has joined. No implicit DSP or history mutation.
    [[nodiscard]] bool retire_after_project_open(){
        if(!owner()||busy()||review())return false;
        history_.clear();
        session_.reset();cancel_.reset();preview_.reset();review_.reset();terminal_diagnostic_.reset();declined_fixed_.reset();
        readback_.reset();evidence_.reset();error_.clear();stale_cancel_=false;
        phase_=Phase::idle;return true;
    }
    [[nodiscard]] constexpr bool authorizes_release_verified()const noexcept{return false;}
private:
    [[nodiscard]] std::string actual_invalidation_reason()const {
        // Exact identities, never elapsed time or a guessed hibernation cause.
        if(!session_||!readback_)return "L3_CANONICAL_RESULT_OWNER_CHANGED";
        if(selector_.prepared_realization_snapshot()!=session_->capture.current.source.prepared)
            return "L3_CANONICAL_RESULT_SOURCE_REALIZATION_CHANGED";
        if(gold_.selection_revision()!=session_->capture.current.reference.selection_revision)
            return "L3_CANONICAL_RESULT_REFERENCE_CHANGED";
        const auto& expected=readback_->transaction().typed().staged_ordinary();
        const auto& live=product_.upstream.chain;
        if(live.chain().revision()!=expected.chain().revision()||
           live.execution_bindings()!=expected.execution_bindings())
            return "L3_CANONICAL_RESULT_DSP_CHANGED";
        if(selector_.processed_realization_snapshot()!=readback_->actual()||
           selector_.processed_realization_id()!=std::optional<core::RealizationId>{readback_->realization()})
            return "L3_CANONICAL_RESULT_PROCESSED_REALIZATION_CHANGED";
        return "L3_CANONICAL_RESULT_OWNER_CHANGED";
    }
    [[nodiscard]] bool begin_verification(){
        if(!session_||!review_)return fail(Phase::verification_incomplete,"L3_CANONICAL_APPLIED_REVIEW_MISSING");
        const auto snapshot=project_owner().capture_private_m12_search_baseline();
        const auto now=fanout_.current_owner_snapshot();
        const auto pcm=selector_.processed_realization_snapshot();
        const auto id=selector_.processed_realization_id();
        const auto owners=review_->result().uses_ordinary_instance_scope()?capture_legacy_ordinary_scope(*session_):
            capture_canonical_live_registry_scope(session_->capture);
        if(!snapshot||!now||!id||!owners)return fail(Phase::verification_incomplete,"L3_CANONICAL_READBACK_UNAVAILABLE");
        readback_=ActualProductReadback::capture(review_->transaction(),*snapshot.value(),product_.upstream.chain,
            *owners,pcm,*id,now->epoch);
        if(!readback_||!evidence_current())return fail(Phase::verification_incomplete,"L3_CANONICAL_READBACK_STALE");
        const auto& result=review_->result();
        if(!result.candidate_evidence())return fail(Phase::verification_incomplete,"L3_CANONICAL_ACCEPTED_EVIDENCE_MISSING");
        auto job=ActualProductVerificationJob::create(*readback_,session_,result.apply_fixed,
            *result.candidate_evidence());
        if(!job)return fail(Phase::verification_incomplete,"L3_CANONICAL_VERIFICATION_CAPTURE_FAILED");
        try{
            auto stop=std::make_shared<std::atomic<bool>>(false);
            auto task=std::async(std::launch::async,[job=std::move(*job),stop]{return job.execute(stop.get());});
            cancel_=std::move(stop);verification_=std::move(task);phase_=Phase::verifying;return true;
        }catch(...){return fail(Phase::verification_incomplete,"L3_CANONICAL_VERIFICATION_DISPATCH_EXCEPTION");}
    }
    [[nodiscard]] bool fail(Phase phase,std::string reason){phase_=phase;error_=std::move(reason);return false;}
    [[nodiscard]] ProjectSessionViewModel& project_owner()const noexcept{return product_.upstream.project;}
    [[nodiscard]] bool owner()const noexcept{return QThread::currentThread()==project_owner().thread();}
    [[nodiscard]] bool current(const NativeQtProductSession& session)const {
        return native_qt_search_still_current_on_owner(product_,fanout_,selector_,gold_,session.capture);
    }
    Controllers product_;
    const Fanout& fanout_;
    const AuditionSourceSelector& selector_;
    const GoldSelectionViewModel& gold_;
    Phase phase_{Phase::idle};
    std::string error_;
    bool stale_cancel_{};
    SeedPermissions permissions_;
    std::shared_ptr<const NativeQtProductSession> session_;
    std::shared_ptr<std::atomic<bool>> cancel_;
    std::shared_ptr<IncumbentPreview> preview_;
    std::optional<CleanProductReview> review_;
    std::shared_ptr<const QtDiagnosticResult> terminal_diagnostic_;
    std::optional<m08_frozen::NativeProximityPopulationResult> declined_fixed_;
    std::optional<ActualProductReadback> readback_;
    std::optional<ActualProductNumericalEvidence> evidence_;
    std::chrono::steady_clock::time_point publication_started_{};
    std::future<std::shared_ptr<const QtDiagnosticResult>> search_;
    std::future<std::optional<ActualProductNumericalEvidence>> verification_;
    RestoredProductObservationController history_;
};
} // namespace rgsml::app::l3_automatch::canonical
