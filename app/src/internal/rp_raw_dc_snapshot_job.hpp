#pragma once
#include "../audition_source_selector.hpp"
#include "rp_raw_dc_owner_request.hpp"
#include "rp_raw_shape_observation.hpp"
#include "rp_native_pcm_digest.hpp"

namespace rgsml::app::internal {

// Explicit diagnostic job only. Capture on the selector owner, then move
// the immutable RAW owner to a worker. No automatic observation on load,
// no correction parameters, no QObjects accessed by the worker.
class RpRawDcSnapshotJob final {
public:
    using Snapshot=AuditionSourceSelector::RawSourceSnapshot;
    using Request=dsp::RawDcObservationRequest;

    [[nodiscard]] static core::Result<RpRawDcSnapshotJob> capture(
        const AuditionSourceSelector& selector,const Request& request)
    {
        using R=core::Result<RpRawDcSnapshotJob>;
        const auto raw=selector.raw_source_snapshot();
        if(!raw||!raw->pcm||!raw->resource.same_resource_identity(request.resource)||
           !request.resource.permissions().can_read()||
           !request.owner_epoch||!request.source_generation||!request.request_revision||
           raw->pcm->view().format()!=request.native_format||
           raw->pcm->view().absolute_range()!=request.source_range||
           request.source_range.begin().value()!=0||
           request.analysis_range.begin()<request.source_range.begin()||
           request.analysis_range.end()>request.source_range.end()||
           request.analysis_range.end()<=request.analysis_range.begin()||
           (request.scope_origin!=dsp::DcAnalysisScopeOrigin::full_source&&
            request.scope_origin!=dsp::DcAnalysisScopeOrigin::explicit_selection)||
           (request.scope_origin==dsp::DcAnalysisScopeOrigin::full_source&&
            request.analysis_range!=request.source_range))
            return R::failure(core::Error{core::ErrorCode::InvalidState,
                "RP_RAW_DC_SNAPSHOT_CAPTURE_REFUSED"});
        return R::success(RpRawDcSnapshotJob{*raw,request});
    }

    // Actual Product capture derives the request from current independent
    // source metadata and M18 authority, never from the PCM being measured.
    [[nodiscard]] static core::Result<RpRawDcSnapshotJob> capture_product(
        const AuditionSourceSelector& selector,const SourceSelectionViewModel& sourceOwner,
        const platform::windows::internal::M18OwnerMutationFanout& fanout,
        std::uint64_t revision,std::optional<core::FrameRange> selection=std::nullopt)
    {
        const auto request=capture_raw_dc_product_request(sourceOwner,fanout,revision,selection);
        if(!request)return core::Result<RpRawDcSnapshotJob>::failure(*request.error());
        return capture(selector,*request.value());
    }

    // Presentation-only pending job identity. A current input does not
    // imply a completed observation or correction authority.
    [[nodiscard]] bool owner_current(const AuditionSourceSelector& selector,
        const SourceSelectionViewModel& sourceOwner,
        const platform::windows::internal::M18OwnerMutationFanout& fanout,
        std::uint64_t revision) const {
        const auto now=capture_product(selector,sourceOwner,fanout,revision);
        if(!now)return false;
        const auto& a=*now.value();const auto& b=request_;const auto& c=a.request_;
        return a.raw_.pcm==raw_.pcm&&a.raw_.selector_source_epoch==raw_.selector_source_epoch&&
            c.resource.same_resource_identity(b.resource)&&c.owner_epoch==b.owner_epoch&&
            c.source_generation==b.source_generation&&c.request_revision==b.request_revision&&
            c.native_format==b.native_format&&c.source_range==b.source_range&&
            c.analysis_range==b.analysis_range&&c.scope_origin==b.scope_origin;
    }

    // Bind a measurement to the actual captured PCM, rather than accepting
    // an arbitrary observation with the same metadata. A result itself keeps
    // the measured owner alive until owner readback or discard.
    class Measurement final {
    public:
        [[nodiscard]] const dsp::RawDcObservation& observation() const noexcept {
            return observation_;
        }
        [[nodiscard]] const std::optional<RpRawShapeObservation>& shape()const noexcept{return shape_;}
        [[nodiscard]] const QString& digest()const noexcept{return digest_;}
    private:
        friend class RpRawDcSnapshotJob;
        Measurement(Snapshot raw,dsp::RawDcObservation observed,std::optional<RpRawShapeObservation> shape,QString digest)
            :raw_(std::move(raw)),observation_(std::move(observed)),shape_(std::move(shape)),digest_(std::move(digest)){}
        Snapshot raw_;
        dsp::RawDcObservation observation_;
        std::optional<RpRawShapeObservation> shape_;
        QString digest_;
    };

    // Worker-only calculation, no access to the current selector or M18.
    [[nodiscard]] core::Result<Measurement> measure(const std::atomic<bool>* cancellation=nullptr,bool includeShape=false) const {
        auto observed=dsp::observe_raw_dc_mean_cancellable(raw_.pcm->view(),request_,cancellation);
        if(!observed)return core::Result<Measurement>::failure(*observed.error());
        std::optional<RpRawShapeObservation> shape;
        QString digest;
        if(includeShape){
            if(request_.analysis_range!=request_.source_range||
               !(shape=observe_raw_shape(raw_.pcm->view(),cancellation)))
                return core::Result<Measurement>::failure(core::Error{core::ErrorCode::InvalidState,
                    "RP_RAW_SHAPE_OBSERVATION_REFUSED"});
            digest=rp_native_pcm_sha256_v1(raw_.pcm->view(),cancellation);
            if(digest.isEmpty())return core::Result<Measurement>::failure(core::Error{core::ErrorCode::InvalidState,
                "RP_RAW_DIGEST_REFUSED"});
        }
        return core::Result<Measurement>::success(Measurement{raw_,std::move(*observed.value()),std::move(shape),std::move(digest)});
    }

    [[nodiscard]] const Request& request() const noexcept { return request_; }

    // Owner readback, not a mutation admission or a correction receipt.
    [[nodiscard]] bool current(const AuditionSourceSelector& selector,
        const Request& currentRequest,const Measurement& measured) const {
        const auto now=selector.raw_source_snapshot();
        return now&&now->pcm==raw_.pcm&&measured.raw_.pcm==raw_.pcm&&
            now->selector_source_epoch==raw_.selector_source_epoch&&
            measured.raw_.selector_source_epoch==raw_.selector_source_epoch&&
            now->resource.same_resource_identity(raw_.resource)&&
            measured.observation_.matches_current_request(request_)&&
            measured.observation_.matches_current_request(currentRequest);
    }

    [[nodiscard]] bool current_product(const AuditionSourceSelector& selector,
        const SourceSelectionViewModel& sourceOwner,
        const platform::windows::internal::M18OwnerMutationFanout& fanout,
        std::uint64_t revision,const Measurement& measured,
        std::optional<core::FrameRange> selection=std::nullopt) const {
        const auto request=capture_raw_dc_product_request(sourceOwner,fanout,revision,selection);
        return request&&current(selector,*request.value(),measured);
    }
private:
    RpRawDcSnapshotJob(Snapshot raw,Request request)
        :raw_(std::move(raw)),request_(std::move(request)){}
    Snapshot raw_;
    Request request_;
};
} // namespace rgsml::app::internal
