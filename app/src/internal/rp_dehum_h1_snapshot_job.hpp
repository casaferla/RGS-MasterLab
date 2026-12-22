#pragma once
#include "rp_raw_dc_owner_request.hpp"
#include "../audition_source_selector.hpp"
#include "offline_batch_executor.hpp"
#include <rgsml/analysis/dehum_h1.hpp>
#include <functional>
#include <limits>

namespace rgsml::app::internal {

// Read-only H1 development job. Independent M18 SOURCE stamp is reused
// for metadata only; the measured tap is the actual PREPARED owner.
class RpDehumH1SnapshotJob final {
public:
    using Selector=AuditionSourceSelector;
    using Fanout=platform::windows::internal::M18OwnerMutationFanout;
    using Request=dsp::RawDcObservationRequest;
    using ChannelResult=analysis::DehumH1Observation;
    struct WorkerTrace final {
        std::atomic<unsigned> stage{0},started{0},finished{0};
    };

    class Measurement final {
    public:
        [[nodiscard]] const std::vector<ChannelResult>& channels()const noexcept{return channels_;}
        [[nodiscard]] const Request& stamp()const noexcept{return stamp_;}
    private:
        friend class RpDehumH1SnapshotJob;
        Measurement(std::shared_ptr<const render::RenderResult> owner,
            Request stamp,std::vector<ChannelResult> channels)
            :owner_(std::move(owner)),stamp_(std::move(stamp)),channels_(std::move(channels)){}
        std::shared_ptr<const render::RenderResult> owner_;
        Request stamp_;
        std::vector<ChannelResult> channels_;
    };

    [[nodiscard]] static std::optional<RpDehumH1SnapshotJob> capture(
        const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,std::uint64_t revision,core::FrameRange scope)
    {
        if(QThread::currentThread()!=selector.thread())return {};
        const auto request=capture_raw_dc_product_request(source,fanout,revision,scope);
        if(!request)return {};
        const auto raw=selector.raw_source_snapshot();
        const auto prepared=selector.prepared_realization_snapshot();
        if(!raw||!raw->pcm||!prepared||
           !raw->resource.same_resource_identity(request.value()->resource)||
           raw->pcm->view().format()!=request.value()->native_format||
           raw->pcm->view().absolute_range()!=request.value()->source_range||
           prepared->view().format()!=request.value()->native_format||
           prepared->view().absolute_range()!=request.value()->source_range||
           prepared->frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE)return {};
        return RpDehumH1SnapshotJob{*request.value(),raw->selector_source_epoch,prepared};
    }

    [[nodiscard]] std::size_t channel_count()const noexcept {
        return prepared_->view().format().channel_count();
    }
    [[nodiscard]] std::optional<std::size_t> support_frames()const {
        const auto length=request_.analysis_range.length();
        if(!length||length.value()->value()<3||
           static_cast<std::uint64_t>(length.value()->value())>(std::numeric_limits<std::size_t>::max)())return {};
        return static_cast<std::size_t>(length.value()->value());
    }
    // Read-only presentation identity for pending H1 state; no measured data.
    [[nodiscard]] bool owner_current(const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,std::uint64_t revision)const
    {
        return owner_mismatch(selector,source,fanout,revision)==0;
    }
    [[nodiscard]] const Request& stamp() const noexcept { return request_; }
    // Same exact predicate, decomposed only for diagnostic evidence.
    // No epoch or identity mismatch is made acceptable.
    [[nodiscard]] unsigned owner_mismatch(const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,std::uint64_t revision)const
    {
        const auto now=capture(selector,source,fanout,revision,request_.analysis_range);
        if(!now)return 1U;
        const auto& a=now->request_;const auto& b=request_;
        unsigned mask=0;
        if(now->prepared_!=prepared_)mask|=2U;
        if(now->selector_epoch_!=selector_epoch_)mask|=4U;
        if(!a.resource.same_resource_identity(b.resource))mask|=8U;
        if(a.owner_epoch!=b.owner_epoch)mask|=16U;
        if(a.source_generation!=b.source_generation)mask|=32U;
        if(a.request_revision!=b.request_revision)mask|=64U;
        if(a.native_format!=b.native_format||a.source_range!=b.source_range||
           a.analysis_range!=b.analysis_range||a.scope_origin!=b.scope_origin)mask|=128U;
        return mask;
    }

    // Worker only. Caller must already hold scratch admission for each
    // requested lane and results, and own the optional AM-PAR executor.
    // No implicit frequency list or automatic support/window selection.
    [[nodiscard]] std::optional<Measurement> measure(
        std::size_t fftSize,std::span<const double> frequencies,
        offline::OfflineBatchExecutor* executor=nullptr,
        const offline::BatchControls& controls={},offline::BatchReceipt* receipt=nullptr,
        WorkerTrace* trace=nullptr)const
    {
        if(receipt)*receipt={};
        if(controls.cancelled())return {};
        const auto length=request_.analysis_range.length();
        if(!length)return {};
        const auto sub=prepared_->view().subview(request_.analysis_range.begin(),*length.value());
        if(!sub)return {};
        using Result=std::optional<ChannelResult>;
        std::vector<std::function<Result()>> jobs;
        const auto& view=*sub.value();
        const auto begin=request_.analysis_range.begin().value();
        if(begin<0||static_cast<std::uint64_t>(begin)>(std::numeric_limits<std::size_t>::max)())return {};
        const auto rate=static_cast<double>(view.format().sample_rate().value());
        for(std::size_t c=0;c<view.format().channel_count();++c){
            const auto samples=view.channel(c);
            if(!samples)return {};
            jobs.emplace_back([pcm=*samples.value(),begin,rate,fftSize,frequencies,&controls,trace]{
                if(trace)trace->started.fetch_add(1,std::memory_order_relaxed);
                auto result=analysis::observe_dehum_h1(pcm,static_cast<std::size_t>(begin),
                    rate,fftSize,frequencies,controls.cancellation);
                if(trace)trace->finished.fetch_add(1,std::memory_order_relaxed);
                return result;
            });
        }
        if(jobs.empty())return {};
        std::vector<Result> results;
        if(trace)trace->stage.store(3,std::memory_order_release);
        if(executor)results=executor->execute_with_controls(jobs,controls,receipt);
        else for(auto& task:jobs){
            if(controls.cancelled())return {};
            results.emplace_back(task());
        }
        if(trace)trace->stage.store(4,std::memory_order_release);
        std::vector<ChannelResult> measured;
        for(auto& result:results){
            if(!result||controls.cancelled())return {};
            measured.emplace_back(std::move(*result));
        }
        return Measurement{prepared_,request_,std::move(measured)};
    }

    [[nodiscard]] bool current(const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,std::uint64_t revision,const Measurement& result)const
    {
        return owner_current(selector,source,fanout,revision)&&result.owner_==prepared_&&
            same(result.stamp_,request_);
    }
private:
    RpDehumH1SnapshotJob(Request request,std::uint64_t epoch,
        std::shared_ptr<const render::RenderResult> prepared)
        :request_(std::move(request)),selector_epoch_(epoch),prepared_(std::move(prepared)){}
    [[nodiscard]] static bool same(const Request& a,const Request& b)noexcept{
        return a.resource.same_resource_identity(b.resource)&&a.owner_epoch==b.owner_epoch&&
            a.source_generation==b.source_generation&&a.request_revision==b.request_revision&&
            a.native_format==b.native_format&&a.source_range==b.source_range&&
            a.analysis_range==b.analysis_range&&a.scope_origin==b.scope_origin;
    }
    Request request_;
    std::uint64_t selector_epoch_;
    std::shared_ptr<const render::RenderResult> prepared_;
};
} // namespace rgsml::app::internal
