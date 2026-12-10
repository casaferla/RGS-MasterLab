#pragma once
#include "rp_dc_reopen_archive_request.hpp"
#include "rp_reopen_file_guard.hpp"
#include "../source_selection_view_model.hpp"

namespace rgsml::app { class ProjectSessionViewModel; }
namespace rgsml::app::internal {
class RpDcProjectReopenSession;
// Scoped one-use offer for the existing checked SOURCE commit cascade.
// Construct only from current asynchronous readback, immediately before
// the physical Project Open transaction. No persistent registration, no
// alternate M18 dispatcher and no automatic use on ordinary SOURCE picks.
// The Product must keep this offer local to that transaction and enforce
// the outer Project lease/consumer retirement; it is not that lease.
class RpDcReopenSourceDispatch final {
public:
    using R=core::Result<RpDcReopenSourceDispatch>;
    using Snapshot=std::shared_ptr<const project::ProjectSnapshot>;
    RpDcReopenSourceDispatch(const RpDcReopenSourceDispatch&)=delete;
    RpDcReopenSourceDispatch& operator=(const RpDcReopenSourceDispatch&)=delete;
    RpDcReopenSourceDispatch(RpDcReopenSourceDispatch&&)=default;
    RpDcReopenSourceDispatch& operator=(RpDcReopenSourceDispatch&&)=delete;
    [[nodiscard]] static R capture(const AuditionSourceSelector& selector,
        const SourceSelectionViewModel& source,const RpDcReopenArchiveRequest& request,const Snapshot& archive,
        const RpDcReopenCoordinator& coordinator,std::uint64_t liveOwnerEpoch,
        std::uint64_t revision) {
        if(QThread::currentThread()!=selector.thread()||QThread::currentThread()!=source.thread()||
           !selector.m18_mutation_admission_installed())
            return R::failure(error("RP_REOPEN_DISPATCH_OWNER"));
        const auto* staged=request.current_for_owner(coordinator,liveOwnerEpoch,revision);
        if(!staged||!request.matches(archive,*staged))
            return R::failure(error("RP_REOPEN_DISPATCH_STALE"));
        return R::success(RpDcReopenSourceDispatch{selector,source,request,archive,*staged,liveOwnerEpoch});
    }
    // Pre-lease check for the Project owner, distinct from the actual
    // checked SOURCE callback. This is read-only and does not consume
    // the offer. Validate the exact immutable archive and already probed
    // SOURCE before the outer batch can retire the previous session.
    [[nodiscard]] bool ready_for_project(const AuditionSourceSelector& selector,
        const SourceSelectionViewModel& source,const Snapshot& archive,
        const audio::SourceResource& candidate)const {
        return QThread::currentThread()==selector.thread()&&QThread::currentThread()==source.thread()&&
            &selector==selector_&&&source==source_&&staged_&&!checked_&&!installed_&&files_current()&&
            request_.matches(archive,*staged_)&&request_.matches_probed_for_owner(selector,candidate);
    }
    // A consumed offer alone is not evidence that adoption succeeded.
    [[nodiscard]] bool installed()const noexcept{return installed_;}
    [[nodiscard]] bool installed_pair_current()const {
        if(!installed_||QThread::currentThread()!=selector_->thread())return false;
        const auto raw=selector_->raw_source_snapshot();
        const auto prepared=selector_->prepared_realization_snapshot();
        return raw&&raw->pcm&&raw->pcm==installedRaw_.lock()&&
            prepared&&prepared==installedPrepared_.lock();
    }
    [[nodiscard]] bool belongs_to_project(const ProjectSessionViewModel& project,
        std::uint64_t epoch)const noexcept {
        return project_==&project&&epoch_==epoch&&staged_&&!checked_&&!installed_&&files_current();
    }
    [[nodiscard]] core::Status preflight(const AuditionSourceSelector& selector,
        const SourceSelectionViewModel& source,const audio::SourceResource& candidate) {
        if(QThread::currentThread()!=selector.thread()||QThread::currentThread()!=source.thread()||
           &selector!=selector_||&source!=source_||!source.rpCandidatePreflightActive_||
           !source.m18SourceAdmitting_||source.m18SourcePublishing_)
            return core::Status::failure(error("RP_REOPEN_DISPATCH_OWNER"));
        if(!staged_||checked_||!files_current()||!request_.matches_probed_for_owner(selector,candidate)){
            staged_.reset();
            return core::Status::failure(error("RP_REOPEN_DISPATCH_PREFLIGHT_REFUSED"));
        }
        checked_=true;
        return core::Status::success();
    }
    [[nodiscard]] core::Status consume(AuditionSourceSelector& selector,
        const SourceSelectionViewModel& source,const core::ResourceReference& committed) {
        if(QThread::currentThread()!=selector.thread()||QThread::currentThread()!=source.thread()||
           &selector!=selector_||&source!=source_||!source.rpCheckedDispatchActive_||
           !source.m18SourcePublishing_||source.m18SourceAdmitting_)
            return core::Status::failure(error("RP_REOPEN_DISPATCH_OWNER"));
        // Clear the offer before any M18 callback/Qt signal. Even a failed
        // physical child admission consumes it; no implicit retry/fallback
        // to uncorrected PREPARED and no additional PCM allocation.
        auto staged=std::move(staged_);
        staged_.reset();
        const auto* probed=source.source_resource();
        if(!checked_||!staged||!files_current()||!source.m18_source_batch_installed()||
           !source.m18_checked_source_committed_installed()||!probed||
           !probed->reference().same_resource_identity(committed))
            return core::Status::failure(error("RP_REOPEN_DISPATCH_SOURCE_MISMATCH"));
        const auto status=request_.adopt_inactive_for_owner(selector,archive_,*probed,*staged);
        installed_=static_cast<bool>(status);
        if(installed_){installedRaw_=staged->raw();installedPrepared_=staged->prepared();}
        return status;
    }
private:
    friend class RpDcProjectReopenSession;
    friend class rgsml::app::ProjectSessionViewModel;
    // The prospective Project owner is bound only by its native session,
    // never by a standalone SOURCE fixture or by a public picker.
    void bind_project(const ProjectSessionViewModel& project,RpReopenFileGuard::Ptr archive,
        RpReopenFileGuard::Ptr source)noexcept{
        project_=&project;archiveGuard_=std::move(archive);sourceGuard_=std::move(source);
    }
    [[nodiscard]] bool files_current()const noexcept {
        return !project_||(archiveGuard_&&sourceGuard_&&archiveGuard_->current()&&sourceGuard_->current());
    }
    RpDcReopenSourceDispatch(const AuditionSourceSelector& selector,
        const SourceSelectionViewModel& source,const RpDcReopenArchiveRequest& request,Snapshot archive,const RpDcReopenJob::Staged& staged,std::uint64_t epoch)
        :selector_(&selector),source_(&source),request_(request),archive_(std::move(archive)),staged_(staged),epoch_(epoch){}
    static core::Error error(const char* reason){return core::Error{core::ErrorCode::InvalidState,reason};}
    const AuditionSourceSelector* selector_;
    const SourceSelectionViewModel* source_;
    RpDcReopenArchiveRequest request_;
    Snapshot archive_;
    std::optional<RpDcReopenJob::Staged> staged_;
    const ProjectSessionViewModel* project_{nullptr};
    RpReopenFileGuard::Ptr archiveGuard_,sourceGuard_;
    std::uint64_t epoch_{};
    std::weak_ptr<const audio::AudioBuffer> installedRaw_;
    std::weak_ptr<const render::RenderResult> installedPrepared_;
    bool checked_{false};
    bool installed_{false};
};
} // namespace rgsml::app::internal
