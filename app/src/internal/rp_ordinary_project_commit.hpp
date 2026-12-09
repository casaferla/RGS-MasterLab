#pragma once
#include "../project_session_view_model.hpp"
#include "../mastering_preview_controller.hpp"
#include "rp_dc_repair_coordinator.hpp"
#include <QSignalBlocker>

namespace rgsml::app::internal {
// Native integration gate only: NOT a Main/QML action, not persistent
// restore and not a grant of automatic repair consent. The actual Product
// must additionally prove terminal/analysis/offline admission before use.
class RpOrdinaryProjectCommit final {
public:
    using Coordinator=RpDcRepairCoordinator;
    [[nodiscard]] static core::Status commit(ProjectSessionViewModel& project,
        Coordinator& repair,const Coordinator::OfferIdentity& offer,bool explicitOwnerChoice)
    {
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
        return core::Status::success();
    }
};
} // namespace rgsml::app::internal
