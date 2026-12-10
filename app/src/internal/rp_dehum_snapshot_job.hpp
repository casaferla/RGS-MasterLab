#pragma once
#include "rp_dehum_observation.hpp"
#include "rp_raw_dc_owner_request.hpp"
#include "rp_product_raw_session.hpp"

namespace rgsml::app::internal {
// H1 observes the current authoritative PREPARED tap, including any
// already accepted DC repair. It does not relabel RAW as stage input or
// claim that this is a full multi-module plan. No worker QObject access.
class RpDehumSnapshotJob final {
public:
    using Selector=AuditionSourceSelector;
    using Fanout=platform::windows::internal::M18OwnerMutationFanout;
    using R=core::Result<RpDehumSnapshotJob>;
    [[nodiscard]] static R capture(const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,std::uint64_t revision,std::optional<core::FrameRange> selection={})
    {
        if(QThread::currentThread()!=selector.thread())return R::failure(error("RP_DEHUM_OWNER"));
        // Reuse existing independent SOURCE geometry/epoch capture, NOT
        // the DC mathematical observation. No new generation minted.
        const auto stamp=capture_raw_dc_product_request(source,fanout,revision,selection);
        if(!stamp)return R::failure(*stamp.error());
        const auto raw=selector.raw_source_snapshot();
        const auto prepared=selector.prepared_realization_snapshot();
        if(!raw||!raw->pcm||!prepared||!raw->resource.same_resource_identity(stamp.value()->resource)||
           raw->pcm->view().format()!=stamp.value()->native_format||
           raw->pcm->view().absolute_range()!=stamp.value()->source_range||
           prepared->view().format()!=stamp.value()->native_format||
           prepared->view().absolute_range()!=stamp.value()->source_range||
           prepared->frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE)
            return R::failure(error("RP_DEHUM_STAGE_INPUT_MISSING"));
        return R::success(RpDehumSnapshotJob{*raw,prepared,*stamp.value()});
    }
    [[nodiscard]] bool current(const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,std::uint64_t revision,std::optional<core::FrameRange> selection={})const
    {
        const auto now=capture(selector,source,fanout,revision,selection);
        if(!now)return false;
        const auto& s=now.value()->stamp_;
        return now.value()->raw_.pcm==raw_.pcm&&now.value()->raw_.selector_source_epoch==raw_.selector_source_epoch&&
            now.value()->prepared_==prepared_&&s.resource.same_resource_identity(stamp_.resource)&&
            s.owner_epoch==stamp_.owner_epoch&&s.source_generation==stamp_.source_generation&&
            s.request_revision==stamp_.request_revision&&s.native_format==stamp_.native_format&&
            s.source_range==stamp_.source_range&&s.analysis_range==stamp_.analysis_range&&s.scope_origin==stamp_.scope_origin;
    }
    [[nodiscard]] core::Result<RpDehumObservation> measure(std::span<const double> frequencies,
        const RpPcmLease& scratch,offline::OfflineBatchExecutor* executor=nullptr,
        const offline::BatchControls& controls={},offline::BatchReceipt* receipt=nullptr)const {
        if(!scratch)return core::Result<RpDehumObservation>::failure(error("RP_DEHUM_SCRATCH_REQUIRED"));
        return observe_dehum_lines(prepared_->view(),stamp_.source_range,stamp_.analysis_range,
            frequencies,executor,controls,receipt);
    }
    [[nodiscard]] std::size_t channel_count()const noexcept{return stamp_.native_format.channel_count();}
private:
    RpDehumSnapshotJob(Selector::RawSourceSnapshot raw,std::shared_ptr<const render::RenderResult> prepared,
        dsp::RawDcObservationRequest stamp):raw_(std::move(raw)),prepared_(std::move(prepared)),stamp_(std::move(stamp)){}
    static core::Error error(const char* reason){return core::Error{core::ErrorCode::InvalidState,reason};}
    Selector::RawSourceSnapshot raw_;
    std::shared_ptr<const render::RenderResult> prepared_;
    dsp::RawDcObservationRequest stamp_;
};
} // namespace rgsml::app::internal
