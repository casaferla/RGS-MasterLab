#pragma once
// Private Product owner-side capture of a diagnostic-only RAW DC request.
// The owner supplies a current M18 epoch and native source generation;
// this value helper neither mints a generation nor grants a mutation lease.
#include "../source_selection_view_model.hpp"
#include <rgsml/dsp/dc_observation.hpp>
#include "m18_product_controller_binding.hpp"
#include <QThread>
#include <optional>

namespace rgsml::app::internal {

[[nodiscard]] inline core::Result<dsp::RawDcObservationRequest>
capture_raw_dc_owner_request(
    const SourceSelectionViewModel& source_owner,
    std::uint64_t owner_epoch,std::uint64_t source_generation,
    std::uint64_t request_revision,
    std::optional<core::FrameRange> selection=std::nullopt)
{
    using R=core::Result<dsp::RawDcObservationRequest>;
    const auto fail=[](const char* reason){
        return R::failure(core::Error{core::ErrorCode::InvalidState,reason});
    };
    if(QThread::currentThread()!=source_owner.thread()||
       !owner_epoch||!source_generation||!request_revision)
        return fail("RP_RAW_DC_OWNER_OR_REVISION_INVALID");
    const auto* source=source_owner.source_resource();
    if(!source||!source->reference().permissions().can_read())
        return fail("RP_RAW_DC_NO_READABLE_SOURCE");
    const auto& info=source->wav_info();
    auto extent=core::FrameRange::create(core::FrameIndex{0},
        core::FrameIndex{info.frame_count().value()});
    if(!extent||extent.value()->end()<=extent.value()->begin())
        return fail("RP_RAW_DC_EMPTY_SOURCE");
    const auto support=selection.value_or(*extent.value());
    if(support.begin()<extent.value()->begin()||
       support.end()>extent.value()->end()||support.end()<=support.begin())
        return fail("RP_RAW_DC_SELECTION_OUTSIDE_SOURCE");
    return R::success(dsp::RawDcObservationRequest{
        source->reference(),owner_epoch,source_generation,request_revision,
        info.audio_format(),*extent.value(),support,
        selection?dsp::DcAnalysisScopeOrigin::explicit_selection:
                  dsp::DcAnalysisScopeOrigin::full_source});
}
// Bind the independent source metadata to the existing M18 authority,
// not to an invented RP source generation. Reconciliation of unrelated
// MASTER state can advance the epoch; exact freshness then conservatively
// refuses the old request until a narrower RAW publication policy exists.
[[nodiscard]] inline core::Result<dsp::RawDcObservationRequest>
capture_raw_dc_product_request(
    const SourceSelectionViewModel& source_owner,
    const platform::windows::internal::M18OwnerMutationFanout& fanout,
    std::uint64_t request_revision,
    std::optional<core::FrameRange> selection=std::nullopt)
{
    using R=core::Result<dsp::RawDcObservationRequest>;
    if(QThread::currentThread()!=source_owner.thread()||
       !source_owner.m18_source_batch_installed()||
       !source_owner.m18_checked_source_committed_installed())
        return R::failure(core::Error{core::ErrorCode::InvalidState,
            "RP_RAW_DC_REQUIRES_BOUND_PRODUCT_SOURCE_OWNER"});
    const auto snapshot=fanout.current_owner_snapshot();
    if(!snapshot||!snapshot->identity.valid())
        return R::failure(core::Error{core::ErrorCode::InvalidState,
            "RP_RAW_DC_M18_SOURCE_IDENTITY_MISSING"});
    return capture_raw_dc_owner_request(source_owner,snapshot->epoch,
        snapshot->identity.source_generation,request_revision,selection);
}
} // namespace rgsml::app::internal
