#pragma once
#include "../project_session_view_model.hpp"
#include "../mastering_preview_controller.hpp"
#include "rp_dc_repair_coordinator.hpp"
#include "rp_dc_review_candidate.hpp"
#include "rp_private_serial_closure.hpp"
#include <QSignalBlocker>
#include <QPointer>
#include <memory>

namespace rgsml::app::internal {
// Native integration gate only: NOT a Main/QML action, not persistent
// restore and not a grant of automatic repair consent. The actual Product
// must additionally prove terminal/analysis/offline admission before use.
class RpOrdinaryProjectCommit final {
public:
    using Coordinator=RpDcRepairCoordinator;
    // Read-only native replacement preflight, not a publication receipt.
    // Keep the existing DC write paths completely separate.
    [[nodiscard]] static core::Status preflight_serial_native(RpPrivateSerialClosure& closure,
        const RpPrivateSerialClosure::PrefixPin& pin,const std::atomic<bool>* cancel=nullptr)
    {
        return closure.preflight_native(pin,cancel);
    }
    // Read-only complete Project envelope check. This intentionally does
    // not take the M18 lease, install a candidate, retire consumers, issue
    // an applied receipt or permit a subsequent commit by itself.
    [[nodiscard]] static core::Status preflight_serial_project(ProjectSessionViewModel& project,
        RpPrivateSerialClosure& closure,const RpPrivateSerialClosure::PrefixPin& pin,
        const std::atomic<bool>* cancel=nullptr)
    {
        const auto fail=[](const char* reason){return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,reason});};
        const auto stopped=[cancel]{return cancel&&cancel->load(std::memory_order_acquire);};
        const auto ownerCurrent=[&]{
            return QThread::currentThread()==project.thread()&&closure.selector_&&closure.source_&&
                project.source_==closure.source_.data()&&project.playback_==closure.selector_->playback_&&
                project.previewController_&&project.previewController_->thread()==project.thread()&&
                !project.signalsBlocked()&&!project.previewController_->signalsBlocked()&&
                !closure.selector_->signalsBlocked()&&!project.m18ProjectMutationAdmission_&&
                !project.rpReopenQuarantined_&&!project.rpReopenSourceDispatch_&&
                project.rpSerialGateRevision_!=(std::numeric_limits<std::uint64_t>::max)();
        };
        if(!ownerCurrent()||project.rpSerialPreflightActive_||stopped())
            return fail("AH_SERIAL_PROJECT_OWNER_MISMATCH");
        struct Scope final{
            bool& active;
            explicit Scope(bool& flag):active(flag){active=true;}
            ~Scope(){active=false;}
        } scope{project.rpSerialPreflightActive_};
        try{
            const auto prior=closure.root_.predecessor();
            if(!prior)return fail("AH_SERIAL_PROJECT_ROOT_MISSING");
            auto* const preview=project.previewController_;
            const auto projectEpoch=project.m12ProductOwnershipEpoch_;
            const auto gateRevision=project.rpSerialGateRevision_;
            const auto previewGeneration=preview->preview_generation();
            const auto providerRevision=preview->private_rp_snapshot_provider_revision();
            const auto epochCurrent=[&]{
                const auto epoch=closure.fanout_.current_owner_snapshot();
                return epoch&&epoch->epoch==closure.root_.stamp().owner_epoch&&
                    closure.fanout_.can_install_full_product_guards();
            };
            const auto stateCurrent=[&]{
                return !stopped()&&ownerCurrent()&&project.previewController_==preview&&
                    project.m12ProductOwnershipEpoch_==projectEpoch&&
                    project.rpSerialGateRevision_==gateRevision&&
                    preview->preview_generation()==previewGeneration&&
                    preview->private_rp_snapshot_provider_revision()==providerRevision&&
                    project.private_rp_replacement_state_preflight(prior,prior->runtime_restore_candidate())&&
                    preview->private_rp_serial_owner_state(prior)&&epochCurrent();
            };
            if(!stateCurrent())return fail("AH_SERIAL_PROJECT_PREFLIGHT_REFUSED");
            const auto native=preflight_serial_native(closure,pin,cancel);
            if(!native)return native;
            if(!stateCurrent()||!preview->private_rp_serial_can_replace_prepared(prior)||!stateCurrent())
                return fail("AH_SERIAL_PROJECT_PREVIEW_REFUSED");
            // Copy callback: replacement during evaluation is a stale
            // preflight, not a way to invoke a newly installed authority.
            const auto probe=project.m18CanonicalEpochProbe_;
            if(!probe||!probe(closure.root_.stamp().owner_epoch)||!stateCurrent())
                return fail("AH_SERIAL_PROJECT_EPOCH_REFUSED");
            // Revalidate the actual stage/plan after Project-side
            // callbacks, then check local owner state without repeating
            // arbitrary external policy callbacks indefinitely.
            const auto finalNative=preflight_serial_native(closure,pin,cancel);
            if(!finalNative)return finalNative;
            if(!closure.structural_closure_current(pin)||!stateCurrent())
                return fail("AH_SERIAL_PROJECT_PREFLIGHT_STALE");
            return core::Status::success();
        }catch(...){return fail("AH_SERIAL_PROJECT_PREFLIGHT_EXCEPTION");}
    }
    // Exact one-transaction offline history, issued only through a fully
    // reviewed serial plan. Retains the two charged immutable PCM owners;
    // no device installation or physical audition is ever performed.
    class SerialHistory final {
    public:
        SerialHistory(const SerialHistory&)=delete;
        SerialHistory& operator=(const SerialHistory&)=delete;
        [[nodiscard]] bool applied()const noexcept{return applied_;}
    private:
        friend class RpOrdinaryProjectCommit;
        using Carrier=RpPrivateSerialClosure::Carrier;
        SerialHistory(ProjectSessionViewModel& p,AuditionSourceSelector& s,
            const Coordinator::Fanout& f,const AuditionSourceSelector::RawSourceSnapshot& raw,
            Carrier before,Carrier after,std::uint64_t epoch,std::uint64_t projectEpoch)
            :project_(&p),selector_(&s),fanout_(&f),raw_(raw),before_(std::move(before)),
             after_(std::move(after)),epoch_(epoch),projectEpoch_(projectEpoch){}
        QPointer<ProjectSessionViewModel> project_;
        QPointer<AuditionSourceSelector> selector_;
        const Coordinator::Fanout* fanout_;
        AuditionSourceSelector::RawSourceSnapshot raw_;
        Carrier before_,after_;
        std::uint64_t epoch_,projectEpoch_;
        bool applied_=false;
    };
    // Undo/redo must be an explicit request against the exact issued pair.
    // Any new source, unrelated mutation, active transport or other history
    // invalidates this narrow history rather than silently replacing audio.
    [[nodiscard]] static core::Status step_serial_history(ProjectSessionViewModel& project,
        AuditionSourceSelector& selector,const Coordinator::Fanout& fanout,
        SerialHistory& history,bool redo,bool explicitChoice){
        if(!explicitChoice||history.applied_==redo||history.project_.data()!=&project||
           history.selector_.data()!=&selector||history.fanout_!=&fanout)
            return serial_failure("AH_SERIAL_HISTORY_OWNER_OR_CHOICE");
        return replace_serial_pair(project,selector,fanout,history,redo);
    }
private:
    friend class RpPrivateOfflinePilot;
    [[nodiscard]] static core::Status serial_failure(const char* reason){
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,reason});
    }
    // Called exclusively by the pilot after Plan::inspect has revalidated
    // exact user decisions and the full independent Project preflight.
    [[nodiscard]] static core::Status publish_reviewed_serial(ProjectSessionViewModel& project,
        RpPrivateSerialClosure& closure,const RpPrivateSerialClosure::PrefixPin& pin,
        std::unique_ptr<SerialHistory>& history,const std::atomic<bool>* cancel){
        if(history||!closure.structural_closure_current(pin)||!closure.selector_||
           (cancel&&cancel->load(std::memory_order_acquire)))
            return serial_failure("AH_SERIAL_PUBLICATION_STALE");
        auto& selector=*closure.selector_;
        const auto raw=selector.raw_source_snapshot();
        const auto epoch=closure.fanout_.current_owner_snapshot();
        if(!raw||!epoch||epoch->epoch!=closure.root_.stamp().owner_epoch||
           closure.root_.predecessor()==pin.carrier()||closure.root_.digest()==pin.digest())
            return serial_failure("AH_SERIAL_PUBLICATION_IDENTITY");
        auto pending=std::unique_ptr<SerialHistory>(new SerialHistory(project,selector,closure.fanout_,
            *raw,closure.root_.predecessor(),pin.carrier(),epoch->epoch,project.m12ProductOwnershipEpoch_));
        const auto result=replace_serial_pair(project,selector,closure.fanout_,*pending,true,true,cancel);
        if(result)history=std::move(pending);
        return result;
    }
    [[nodiscard]] static core::Status replace_serial_pair(ProjectSessionViewModel& project,
        AuditionSourceSelector& selector,const Coordinator::Fanout& fanout,
        SerialHistory& history,bool toApplied,bool initialPublication=false,
        const std::atomic<bool>* cancel=nullptr){
        const auto stopped=[cancel]{return cancel&&cancel->load(std::memory_order_acquire);};
        if(stopped()||QThread::currentThread()!=project.thread()||selector.thread()!=project.thread()||
           project.playback_!=selector.playback_||history.projectEpoch_!=project.m12ProductOwnershipEpoch_||
           project.rpSerialPreflightActive_||project.rpReopenQuarantined_||project.rpReopenSourceDispatch_||
           project.m18ProjectMutationAdmission_||project.signalsBlocked()||selector.signalsBlocked()||
           project.canonicalHistory_||project.ordinaryTopologyHistory_||
           !project.previewController_||project.previewController_->signalsBlocked())
            return serial_failure("AH_SERIAL_HISTORY_PROJECT_STATE");
        const auto prior=toApplied?history.before_:history.after_;
        const auto next=toApplied?history.after_:history.before_;
        const auto epoch=fanout.current_owner_snapshot();
        auto* const preview=project.previewController_;
        if(!epoch||epoch->epoch!=history.epoch_||
           !project.private_rp_replacement_state_preflight(prior,prior->runtime_restore_candidate())||
           !preview->private_rp_serial_owner_state(prior)||
           !fanout.can_install_full_product_guards())
            return serial_failure("AH_SERIAL_HISTORY_PREFLIGHT");
        // No arbitrary policy callback after the exact approved plan.
        // On history replay recheck the actual provider; stale mutations
        // during that call cannot cause a different carrier to be installed.
        if(!initialPublication){
            if(!preview->private_rp_serial_can_replace_prepared(prior))
                return serial_failure("AH_SERIAL_HISTORY_PREVIEW");
        }
        if(stopped()||history.projectEpoch_!=project.m12ProductOwnershipEpoch_||
           project.canonicalHistory_||project.ordinaryTopologyHistory_||
           project.previewController_!=preview||!preview->private_rp_serial_owner_state(prior)||
           !project.private_rp_replacement_state_preflight(prior,prior->runtime_restore_candidate()))
            return serial_failure("AH_SERIAL_HISTORY_STALE");
        const auto ready=selector.preflight_inactive_rp_prepared_candidate(history.raw_,prior,next,
            !toApplied&&!next->runtime_restore_candidate());
        if(!ready)return ready;
        if(stopped())return serial_failure("AH_SERIAL_PUBLICATION_CANCELLED");
        const auto status=toApplied?QStringLiteral("Restore applied (runtime only)"):
            QStringLiteral("Restore undone (runtime only)");
        struct Scope final{bool& active;explicit Scope(bool& f):active(f){active=true;}~Scope(){active=false;}};
        bool installed=false,reconciled=false;
        core::Status result=core::Status::success();
        Scope scope{project.m18ProjectOperationActive_};
        {
            const QSignalBlocker selectorBlock{&selector},previewBlock{preview},projectBlock{&project};
            result=fanout.with_exclusive_restore_commit(*epoch,[&]{
                const auto child=selector.install_inactive_rp_prepared_candidate(history.raw_,prior,next,
                    !toApplied&&!next->runtime_restore_candidate());
                if(!child)return child;
                installed=true;
                try{
                    if(preview->private_rp_retire_previous_prepared_preview(prior,next)){
                        project.invalidate_private_canonical_history();
                        ++project.m12ProductOwnershipEpoch_;
                        project.m12ExactReplayReadback_.reset();
                        project.statusText_=status;
                        history.projectEpoch_=project.m12ProductOwnershipEpoch_;
                        history.epoch_=epoch->epoch+1U;
                        history.applied_=toApplied;
                        reconciled=true;
                    }
                }catch(...){}
                if(!reconciled)project.degraded_=true;
                return child;
            });
            if(installed&&!result)project.degraded_=true;
        }
        if(installed){
            // Preview changed is already connected to Project changed. Emit
            // exactly one coherent Project notification after the children.
            {
                const QSignalBlocker projectBlock{&project};
                emit selector.changed();
                emit preview->changed();
            }
            emit project.changed();
        }
        if(!result)return result;
        if(!installed||!reconciled||project.degraded_)
            return serial_failure("AH_SERIAL_HISTORY_CONSUMER_RETIREMENT_FAILED");
        return core::Status::success();
    }
public:
    // Issued only by a successful complete Project transaction, not by
    // a diagnostic observation or selector-only experimental install.
    class AppliedDcReceipt final {
    public:
        [[nodiscard]] const Coordinator::Candidate::AppliedReceipt& applied()const noexcept{return applied_;}
        [[nodiscard]] std::uint64_t committed_epoch()const noexcept{return epoch_;}
        [[nodiscard]] bool owns_transport(const ProjectSessionViewModel& project,
            const PlaybackTransportViewModel& transport)const noexcept{
            return &project==project_&&project.playback_==&transport;
        }
        [[nodiscard]] bool current(const ProjectSessionViewModel& project,
            const Coordinator::Selector& selector,const SourceSelectionViewModel& source,
            const Coordinator::Fanout& fanout)const
        {
            if(&project!=project_||&selector!=selector_||&source!=source_||&fanout!=fanout_||
               QThread::currentThread()!=project.thread()||project.degraded()||
               project.is_committing_project_open()||!applied_.current(selector,source,fanout))
                return false;
            const auto now=fanout.current_owner_snapshot();
            return now&&now->epoch>=epoch_&&
                fanout.only_audition_switches_since(epoch_);
        }
    private:
        friend class RpOrdinaryProjectCommit;
        AppliedDcReceipt(const Coordinator::Candidate::AppliedReceipt& applied,
            const ProjectSessionViewModel& project,const Coordinator::Selector& selector,
            const SourceSelectionViewModel& source,const Coordinator::Fanout& fanout,std::uint64_t epoch)
            :applied_(applied),project_(&project),selector_(&selector),source_(&source),
             fanout_(&fanout),epoch_(epoch){}
        Coordinator::Candidate::AppliedReceipt applied_;
        const ProjectSessionViewModel* project_;
        const Coordinator::Selector* selector_;
        const SourceSelectionViewModel* source_;
        const Coordinator::Fanout* fanout_;
        std::uint64_t epoch_;
    };
    [[nodiscard]] static core::Status commit(ProjectSessionViewModel& project,
        Coordinator& repair,const Coordinator::OfferIdentity& offer,bool explicitOwnerChoice,
        std::optional<AppliedDcReceipt>* appliedReceipt=nullptr)
    {
        if(appliedReceipt)appliedReceipt->reset();
        const auto fail=[](const char* reason){return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,reason});};
        if(QThread::currentThread()!=project.thread()||!repair.owner()||
           !explicitOwnerChoice||project.source_!=&repair.source_||
           !project.previewController_||project.previewController_->thread()!=project.thread()||
           !repair.matches_offer(offer))
            return fail("RP_PROJECT_COMMIT_OWNER_OR_CONSENT");
        const auto predecessor=repair.selector_.prepared_realization_snapshot();
        const auto replacement=repair.current()->prepared_candidate();
        const auto epoch=repair.fanout_.current_owner_snapshot();
        if(!epoch||!project.private_rp_prepared_replacement_available(predecessor)||
           !project.m18CanonicalEpochProbe_(epoch->epoch)||
           !replacement||!replacement->runtime_restore_candidate()||
           project.signalsBlocked()||project.previewController_->signalsBlocked()||
           repair.selector_.signalsBlocked())
            return fail("RP_PROJECT_COMMIT_PREFLIGHT");
        struct Scope final {
            bool& active;
            explicit Scope(bool& flag):active(flag){active=true;}
            ~Scope(){active=false;}
        } scope{project.m18ProjectOperationActive_};
        bool reconciled=false;
        {
            // No intermediate Qt notification: exact PCM replacement,
            // preview retirement and history invalidation share the single
            // physical M18 lease. The three owner notifications follow
            // only after the lease and signal blockers unwind.
            const QSignalBlocker selectorBlock{&repair.selector_};
            const QSignalBlocker previewBlock{project.previewController_};
            const QSignalBlocker projectBlock{&project};
            const auto reconcile=[&]() noexcept {
                try{
                    if(project.previewController_->private_rp_retire_previous_prepared_preview(
                        predecessor,replacement)){
                        project.invalidate_private_canonical_history();
                        ++project.m12ProductOwnershipEpoch_;
                        project.m12ExactReplayReadback_.reset();
                        project.statusText_=QStringLiteral("Restore applied (runtime only)");
                        reconciled=true;
                    }
                }catch(...){}
                // The verified PCM may already be installed. Never assert
                // rollback or reuse the retired Master if a consumer fails.
                if(!reconciled)project.degraded_=true;
            };
            const auto installed=repair.commit_ready_impl(offer,true,true,reconcile);
            if(!installed)return installed;
        }
        emit repair.selector_.changed();
        emit project.previewController_->changed();
        emit project.changed();
        if(!reconciled)return fail("RP_PROJECT_COMMIT_APPLIED_CONSUMER_RETIREMENT_FAILED");
        // Notifications can invalidate a result; do not certify a stale
        // intervention. Failure to issue a receipt is not a fake rollback.
        if(appliedReceipt){
            const auto* evidence=repair.current_applied();
            const auto after=repair.fanout_.current_owner_snapshot();
            if(evidence&&after&&epoch->epoch!=(std::numeric_limits<std::uint64_t>::max)()&&
               after->epoch==epoch->epoch+1U&&!project.degraded()){
                AppliedDcReceipt receipt{*evidence,project,repair.selector_,repair.source_,
                    repair.fanout_,after->epoch};
                if(receipt.current(project,repair.selector_,repair.source_,repair.fanout_))
                    *appliedReceipt=std::move(receipt);
            }
        }
        return core::Status::success();
    }

    // Specialized single-DC review commit. The first veto is backed by an
    // applied receipt; every later action by the exact prior commit receipt.
    // Ordinary install remains unchanged.
    // The external owner must also establish explicit consent and all
    // offline/terminal admission predicates; no Product UI call site yet.
    [[nodiscard]] static core::Status commit_dc_review(ProjectSessionViewModel& project,
        RpDcReviewCandidate::Selector& selector,const SourceSelectionViewModel& source,
        const RpDcReviewCandidate::Fanout& fanout,const RpDcReviewCandidate& candidate,
        const RpDcReviewCandidate::Materialization& value,ah_insight::Projection& projection,
        ah_insight::ReviewHistory& history,bool explicitOwnerChoice,
        RpDcReviewCandidate::ContinuationPtr* successor=nullptr)
    {
        const auto fail=[](const char* reason){return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,reason});};
        if(QThread::currentThread()!=project.thread()||selector.thread()!=project.thread()||
           source.thread()!=project.thread()||project.source_!=&source||
           project.playback_!=selector.playback_||!explicitOwnerChoice||
           !project.previewController_||project.previewController_->thread()!=project.thread()||
           !candidate.history_current(projection,history)||
           !candidate.current(selector,source,fanout,projection,value,true))
            return fail("AH_DC_REVIEW_OWNER_OR_CONSENT");
        const auto& predecessor=candidate.predecessor_;
        const auto& replacement=value.carrier();
        const auto epoch=fanout.current_owner_snapshot();
        if(!epoch||epoch->epoch!=candidate.stamp_.owner_epoch||
           !project.private_rp_replacement_preflight(predecessor,true)||
           !project.m18CanonicalEpochProbe_(epoch->epoch)||
           project.signalsBlocked()||project.previewController_->signalsBlocked()||
           selector.signalsBlocked())
            return fail("AH_DC_REVIEW_PROJECT_PREFLIGHT");
        if(const auto ready=selector.preflight_inactive_rp_prepared_candidate(
            candidate.raw_,predecessor,replacement);!ready)return ready;

        // Bind the acknowledgement to the exact candidate plan, not to
        // a caller-supplied event batch. Prepare it before taking M18.
        const auto& plan=candidate.plan_;
        const auto entry=projection.review_entry(plan.owner,candidate.recipe_.instance);
        if(!entry||plan.sequence==(std::numeric_limits<ah_insight::Id>::max)()||
           epoch->epoch==(std::numeric_limits<ah_insight::Id>::max)())
            return fail("AH_DC_REVIEW_EVENT_IDENTITY");
        auto event=entry->event;
        event.sequence=plan.sequence+1;
        event.stage=plan.changes.front().retained_after
            ? ah_insight::Stage::review_restore_committed
            : ah_insight::Stage::review_veto_committed;
        auto acknowledgement=history.prepare_acknowledgement(plan,{event});
        if(!acknowledgement)return fail("AH_DC_REVIEW_HISTORY_PREFLIGHT");
        // Allocate the successor receipt before entering the physical writer.
        // Never issue it for a failed or degraded transaction.
        RpDcReviewCandidate::ContinuationPtr next;
        if(successor)next=RpDcReviewCandidate::ContinuationPtr(new RpDcReviewCandidate::Continuation(
            candidate.recipe_,candidate.raw_,replacement,epoch->epoch+1,
            candidate.stamp_.source_generation,candidate.stamp_.request_revision,
            event.sequence,projection,history));
        const auto status=QStringLiteral("Restore review applied (runtime only)");
        struct Scope final {
            bool& active;
            explicit Scope(bool& flag):active(flag){active=true;}
            ~Scope(){active=false;}
        } scope{project.m18ProjectOperationActive_};
        bool installed=false,reconciled=false;
        core::Status result=core::Status::success();
        {
            const QSignalBlocker selectorBlock{&selector};
            const QSignalBlocker previewBlock{project.previewController_};
            const QSignalBlocker projectBlock{&project};
            result=fanout.with_exclusive_restore_commit(*epoch,[&]{
                const auto child=selector.install_inactive_rp_prepared_candidate(
                    candidate.raw_,predecessor,replacement);
                if(!child)return child;
                installed=true;
                try {
                    const bool retired=project.previewController_->private_rp_retire_previous_prepared_preview(
                        predecessor,replacement);
                    // Once the actual PCM is installed, acknowledge that
                    // truth even if another consumer fails to retire.
                    const bool published=history.publish_acknowledgement(std::move(*acknowledgement));
                    if(retired&&published){
                        project.invalidate_private_canonical_history();
                        ++project.m12ProductOwnershipEpoch_;
                        project.m12ExactReplayReadback_.reset();
                        project.statusText_=status;
                        reconciled=true;
                    }
                }catch(...){}
                if(!reconciled)project.degraded_=true;
                return child;
            });
            if(installed&&!result)project.degraded_=true;
        }
        if(result&&installed&&reconciled&&successor)*successor=std::move(next);
        if(installed){
            emit selector.changed();
            emit project.previewController_->changed();
            emit project.changed();
        }
        if(!result)return result;
        if(!installed||!reconciled)return fail("AH_DC_REVIEW_APPLIED_CONSUMER_RECONCILIATION_FAILED");
        return core::Status::success();
    }
};
} // namespace rgsml::app::internal
