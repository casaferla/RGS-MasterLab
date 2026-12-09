#pragma once
#include "../audition_source_selector.hpp"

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

    // Worker-only value calculation, independent of the current selection.
    // The captured shared owner keeps the PCM and its lease alive.
    [[nodiscard]] core::Result<dsp::RawDcObservation> measure() const {
        return dsp::observe_raw_dc_mean(raw_.pcm->view(),request_);
    }

    // Owner readback, not a mutation admission or a reusable correction
    // receipt. Caller must freshly capture current from actual M18 authority
    // and use the exact result returned by this job's measure().
    [[nodiscard]] bool current(const AuditionSourceSelector& selector,
        const Request& currentRequest,const dsp::RawDcObservation& observation) const {
        const auto now=selector.raw_source_snapshot();
        return now&&now->pcm==raw_.pcm&&
            now->selector_source_epoch==raw_.selector_source_epoch&&
            now->resource.same_resource_identity(raw_.resource)&&
            observation.matches_current_request(request_)&&
            observation.matches_current_request(currentRequest);
    }
private:
    RpRawDcSnapshotJob(Snapshot raw,Request request)
        :raw_(std::move(raw)),request_(std::move(request)){}
    Snapshot raw_;
    Request request_;
};
} // namespace rgsml::app::internal
