#pragma once
#include "rp_dc_project_carrier.hpp"
#include "rp_dc_reopen_job.hpp"
#include "rp_dc_reopen_coordinator.hpp"
#include "project_external_reference.hpp"
#include <rgsml/audio/source_resource.hpp>

namespace rgsml::app::internal {
// Bind the staged native pair to ONE exact immutable archive snapshot.
// No second copy of optional entries, no reconstructed project metadata,
// no authority to open/commit; actual Project transaction must revalidate
// the same snapshot and live physical owner epoch before publication.
class RpDcReopenArchiveRequest final {
public:
    using R=core::Result<RpDcReopenArchiveRequest>;
    [[nodiscard]] static R capture(std::shared_ptr<const project::ProjectSnapshot> archive,
        std::uint64_t prospectiveEpoch,core::FrameCount block)
    {
        if(!archive)return R::failure(core::Error{core::ErrorCode::InvalidArgument,"RP_REOPEN_ARCHIVE_MISSING"});
        const auto& doc=archive->document();
        const auto recipe=RpDcProjectCarrier::decode_prototype(doc);
        if(!recipe)return R::failure(*recipe.error());
        const auto ref=project_external_reference(doc,doc.sourceResourceId);
        if(!ref)return R::failure(*ref.error());
        auto job=RpDcReopenJob::capture(doc.sourceResourceId,*ref.value(),prospectiveEpoch,*recipe.value(),block);
        if(!job)return R::failure(*job.error());
        return R::success(RpDcReopenArchiveRequest{std::move(archive),*ref.value(),prospectiveEpoch,
            *recipe.value(),std::move(*job.value())});
    }
    // Derive the prospective selector epoch from its real owner rather
    // than allowing a Product caller to guess an epoch from RAW availability.
    [[nodiscard]] static R capture_for_selector(const AuditionSourceSelector& selector,
        std::shared_ptr<const project::ProjectSnapshot> archive,core::FrameCount block) {
        if(QThread::currentThread()!=selector.thread()||!selector.m18MutationAdmission_||
           selector.m18SourceAdmissionActive_||selector.m18SourcePublicationActive_||
           selector.sourceEpoch_==(std::numeric_limits<std::uint64_t>::max)())
            return R::failure(core::Error{core::ErrorCode::InvalidState,"RP_REOPEN_SELECTOR_CAPTURE_DENIED"});
        return capture(std::move(archive),selector.sourceEpoch_+1U,block);
    }
    [[nodiscard]] const RpDcReopenJob& job()const noexcept{return job_;}
    // Bind asynchronous readback to the exact archive owner at dispatch
    // as well as at adoption. A byte-identical independently opened archive
    // cannot borrow a worker result, even if its recipe and epoch coincide.
    [[nodiscard]] bool start_for_owner(RpDcReopenCoordinator& coordinator,
        std::uint64_t liveOwnerEpoch,std::uint64_t chainRevision,bool mayStart,bool transportIdle,
        RpDcReopenCoordinator::Profile profile,
        std::optional<RpDcReopenCoordinator::Ledger::Sample> rawSample,
        RpDcReopenCoordinator::Ledger::Clock::time_point rawNow,
        std::optional<RpDcReopenCoordinator::Ledger::Sample> preparedSample,
        RpDcReopenCoordinator::Ledger::Clock::time_point preparedNow)const {
        return coordinator.start(job_,liveOwnerEpoch,chainRevision,mayStart,transportIdle,
            profile,rawSample,rawNow,preparedSample,preparedNow,archive_);
    }
    [[nodiscard]] const RpDcReopenJob::Staged* current_for_owner(
        const RpDcReopenCoordinator& coordinator,std::uint64_t liveOwnerEpoch,
        std::uint64_t revision)const {
        return coordinator.current(liveOwnerEpoch,revision,archive_->document().sourceResourceId,
            source_,epoch_,recipe_,archive_);
    }
    [[nodiscard]] bool matches(const std::shared_ptr<const project::ProjectSnapshot>& archive,
        const RpDcReopenJob::Staged& staged)const {
        return archive&&archive==archive_&&staged.matches(archive_->document().sourceResourceId,
            source_,epoch_,recipe_);
    }
    [[nodiscard]] bool matches_probed_for_owner(const AuditionSourceSelector& selector,
        const audio::SourceResource& probed)const {
        return QThread::currentThread()==selector.thread()&&selector.m18MutationAdmission_&&
            !selector.m18SourceAdmissionActive_&&!selector.m18SourcePublicationActive_&&
            selector.sourceEpoch_!=(std::numeric_limits<std::uint64_t>::max)()&&
            selector.sourceEpoch_+1U==epoch_&&probed.reference().permissions().can_read()&&
            probed.reference().same_resource_identity(source_)&&
            probed.wav_info().audio_format()==recipe_.format()&&
            probed.wav_info().frame_count().value()==recipe_.full().end().value();
    }
    // Native checked-dispatch seam only. The actual Product Project batch
    // must independently establish fresh owner epoch, consent, exclusive
    // SOURCE admission, consumer retirement and the empty DEVICE.
    [[nodiscard]] core::Status adopt_inactive_for_owner(AuditionSourceSelector& selector,
        const std::shared_ptr<const project::ProjectSnapshot>& archive,
        const audio::SourceResource& probed,const RpDcReopenJob::Staged& staged)const {
        if(!matches_probed_for_owner(selector,probed)||!matches(archive,staged))
            return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
                "RP_REOPEN_ARCHIVE_ADOPTION_MISMATCH"});
        return selector.install_inactive_rp_reopen_pair(source_,epoch_,staged.raw(),staged.prepared());
    }
private:
    RpDcReopenArchiveRequest(std::shared_ptr<const project::ProjectSnapshot> archive,
        core::ResourceReference source,std::uint64_t epoch,RpDcPersistenceRecipe recipe,RpDcReopenJob job)
        :archive_(std::move(archive)),source_(std::move(source)),epoch_(epoch),
         recipe_(std::move(recipe)),job_(std::move(job)){}
    std::shared_ptr<const project::ProjectSnapshot> archive_;
    core::ResourceReference source_;
    std::uint64_t epoch_;
    RpDcPersistenceRecipe recipe_;
    RpDcReopenJob job_;
};
} // namespace rgsml::app::internal
