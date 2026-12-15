#pragma once
#include "rp_raw_dc_owner_request.hpp"
#include "../audition_source_selector.hpp"

namespace rgsml::app::internal {
// Independent GQ2 owner-capture seam. H1 remains diagnostic-only.
// No inference from observations, no candidate permission, no scope
// truncation or duplicate PCM allocation. Worker holds this immutable
// snapshot through its synchronous read; owner rechecks before offering
// any result. External profile/plan/policy identity is still separate.
class RpDehumGQNativeTap final {
public:
    using Selector=AuditionSourceSelector;
    using Fanout=platform::windows::internal::M18OwnerMutationFanout;
    using Request=dsp::RawDcObservationRequest;
    [[nodiscard]] static std::optional<RpDehumGQNativeTap> capture(
        const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,std::uint64_t revision)
    {
        if(QThread::currentThread()!=selector.thread()||
           QThread::currentThread()!=source.thread())return {};
        const auto request=capture_raw_dc_product_request(source,fanout,revision);
        const auto raw=selector.raw_source_snapshot();
        const auto prepared=selector.prepared_realization_snapshot();
        if(!request||!raw||!raw->pcm||!prepared||!raw->selector_source_epoch||
           !raw->resource.same_resource_identity(request.value()->resource)||
           raw->pcm->view().format()!=request.value()->native_format||
           raw->pcm->view().absolute_range()!=request.value()->source_range||
           prepared->view().format()!=request.value()->native_format||
           prepared->view().absolute_range()!=request.value()->source_range||
           prepared->frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE)return {};
        return RpDehumGQNativeTap{*request.value(),raw->selector_source_epoch,raw->pcm,prepared};
    }
    // Views are non-owning; the snapshot must outlive all readers.
    [[nodiscard]] audio::AudioBufferView native_view()const noexcept{return prepared_->view();}
    [[nodiscard]] const Request& stamp()const noexcept{return request_;}
    [[nodiscard]] std::shared_ptr<const render::RenderResult> predecessor()const noexcept{return prepared_;}
    [[nodiscard]] bool current(const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,std::uint64_t revision)const
    {
        const auto now=capture(selector,source,fanout,revision);
        if(!now)return false;
        const auto& a=request_;const auto& b=now->request_;
        return now->raw_==raw_&&now->prepared_==prepared_&&now->selector_epoch_==selector_epoch_&&
            a.resource.same_resource_identity(b.resource)&&a.owner_epoch==b.owner_epoch&&
            a.source_generation==b.source_generation&&a.request_revision==b.request_revision&&
            a.native_format==b.native_format&&a.source_range==b.source_range&&
            a.analysis_range==b.analysis_range&&a.scope_origin==b.scope_origin;
    }
private:
    RpDehumGQNativeTap(Request request,std::uint64_t epoch,
        std::shared_ptr<const audio::AudioBuffer> raw,
        std::shared_ptr<const render::RenderResult> prepared)
        :request_(std::move(request)),selector_epoch_(epoch),raw_(std::move(raw)),
         prepared_(std::move(prepared)){}
    Request request_;
    std::uint64_t selector_epoch_;
    std::shared_ptr<const audio::AudioBuffer> raw_;
    std::shared_ptr<const render::RenderResult> prepared_;
};
}
