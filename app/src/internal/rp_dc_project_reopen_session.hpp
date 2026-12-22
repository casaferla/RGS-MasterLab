#pragma once
#include "../project_session_view_model.hpp"
#include "rp_dc_reopen_source_dispatch.hpp"

namespace rgsml::app::internal {
// Qt-owner adapter for the existing Project archive capture and the
// asynchronous two-buffer reconstruction. No QML, physical mutation,
// automatic retry, archive issuing or implicit repair consent.
// A Product caller supplies its actual exclusive offline admission and
// current M18 epoch; Project independently reauthenticates that epoch.
class RpDcProjectReopenSession final {
public:
    using Coordinator=RpDcReopenCoordinator;
    using Ledger=Coordinator::Ledger;
    using Profile=Coordinator::Profile;
    using Offer=RpDcReopenSourceDispatch;
    RpDcProjectReopenSession(ProjectSessionViewModel& project,
        AuditionSourceSelector& selector,SourceSelectionViewModel& source,
        RpProductRawSession& resources)
        :project_(project),selector_(selector),source_(source),coordinator_(resources){}
    RpDcProjectReopenSession(const RpDcProjectReopenSession&)=delete;
    RpDcProjectReopenSession& operator=(const RpDcProjectReopenSession&)=delete;
    [[nodiscard]] bool busy()const noexcept{return coordinator_.busy();}
    [[nodiscard]] Coordinator::State state()const noexcept{return coordinator_.state();}
    [[nodiscard]] bool start(const QUrl& selectedFile,core::FrameCount block,
        std::uint64_t epoch,std::uint64_t chainRevision,bool mayStart,bool idle,
        Profile profile,std::optional<Ledger::Sample> rawSample,Ledger::Clock::time_point rawNow,
        std::optional<Ledger::Sample> preparedSample,Ledger::Clock::time_point preparedNow)
    {
        if(!owner()||busy()||archive_||!mayStart||!idle||!project_.private_rp_reopen_epoch_current(epoch))
            return false;
        if(!selectedFile.isLocalFile())return false;
        const auto fileRef=platform::windows::WindowsResourceReader::make_read_reference(
            selectedFile.toLocalFile().toUtf8().toStdString(),"");
        if(!fileRef)return false;
        auto archiveGuard=RpReopenFileGuard::acquire(*fileRef.value());
        if(!archiveGuard)return false;
        auto archive=project_.capture_private_rp_reopen_archive(selectedFile);
        if(!archive)return false;
        const auto& doc=(*archive.value())->document();
        const auto sourceRef=project_external_reference(doc,doc.sourceResourceId);
        if(!sourceRef)return false;
        auto sourceGuard=RpReopenFileGuard::acquire(*sourceRef.value());
        if(!sourceGuard||!archiveGuard->current()||!sourceGuard->current())return false;
        auto request=RpDcReopenArchiveRequest::capture_for_selector(selector_,*archive.value(),block);
        if(!request||!project_.private_rp_reopen_epoch_current(epoch)||
           !archiveGuard->current()||!sourceGuard->current())return false;
        if(!request.value()->start_for_owner(coordinator_,epoch,chainRevision,mayStart,idle,
                profile,rawSample,rawNow,preparedSample,preparedNow))return false;
        archiveGuard_=std::move(archiveGuard);
        sourceGuard_=std::move(sourceGuard);
        archive_=std::move(*archive.value());
        request_.emplace(std::move(*request.value()));
        epoch_=epoch;
        return true;
    }
    bool poll(std::uint64_t liveEpoch,bool idle) {
        if(!owner())return false;
        const bool current=epoch_&&liveEpoch==epoch_&&project_.private_rp_reopen_epoch_current(epoch_)&&files_current();
        const bool changed=coordinator_.poll(current?epoch_:0,idle);
        if(!busy()&&coordinator_.state()!=Coordinator::State::ready)clear();
        return changed;
    }
    void discard() {
        if(!owner())return;
        coordinator_.discard();
        if(!busy())clear();
    }
    [[nodiscard]] Offer::R take_offer(std::uint64_t liveEpoch,bool mayCommit,bool idle) {
        if(!owner()||!archive_||!request_||!mayCommit||!idle||
           liveEpoch!=epoch_||!project_.private_rp_reopen_epoch_current(epoch_)||!files_current())
            return Offer::R::failure(core::Error{core::ErrorCode::InvalidState,
                "RP_REOPEN_PROJECT_SESSION_STALE_OR_DENIED"});
        auto offer=Offer::capture(selector_,source_,*request_,archive_,coordinator_,epoch_,coordinator_.revision());
        if(offer){offer.value()->bind_project(project_,archiveGuard_,sourceGuard_);coordinator_.discard();clear();}
        return offer;
    }
private:
    ProjectSessionViewModel& project_;
    AuditionSourceSelector& selector_;
    SourceSelectionViewModel& source_;
    // Guards outlive the worker, including cooperative destructor join.
    RpReopenFileGuard::Ptr archiveGuard_,sourceGuard_;
    Coordinator coordinator_;
    std::shared_ptr<const project::ProjectSnapshot> archive_;
    std::optional<RpDcReopenArchiveRequest> request_;
    std::uint64_t epoch_{};
    [[nodiscard]] bool owner()const noexcept {
        return QThread::currentThread()==project_.thread()&&project_.thread()==selector_.thread()&&
            project_.thread()==source_.thread();
    }
    [[nodiscard]] bool files_current()const noexcept {
        return archiveGuard_&&sourceGuard_&&archiveGuard_->current()&&sourceGuard_->current();
    }
    void clear()noexcept{request_.reset();archive_.reset();archiveGuard_.reset();sourceGuard_.reset();epoch_=0;}
};
} // namespace rgsml::app::internal
