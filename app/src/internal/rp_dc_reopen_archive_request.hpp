#pragma once
#include "rp_dc_project_carrier.hpp"
#include "rp_dc_reopen_job.hpp"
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
    [[nodiscard]] const RpDcReopenJob& job()const noexcept{return job_;}
    [[nodiscard]] bool matches(const std::shared_ptr<const project::ProjectSnapshot>& archive,
        const RpDcReopenJob::Staged& staged)const {
        return archive&&archive==archive_&&staged.matches(archive_->document().sourceResourceId,
            source_,epoch_,recipe_);
    }
    // Native checked-dispatch seam only. The actual Product Project batch
    // must independently establish fresh owner epoch, consent, exclusive
    // SOURCE admission, consumer retirement and the empty DEVICE.
    [[nodiscard]] core::Status adopt_inactive_for_owner(AuditionSourceSelector& selector,
        const std::shared_ptr<const project::ProjectSnapshot>& archive,
        const audio::SourceResource& probed,const RpDcReopenJob::Staged& staged)const {
        if(QThread::currentThread()!=selector.thread()||!matches(archive,staged)||
           !probed.reference().permissions().can_read()||
           !probed.reference().same_resource_identity(source_)||
           probed.wav_info().audio_format()!=recipe_.format()||
           probed.wav_info().frame_count().value()!=recipe_.full().end().value())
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
