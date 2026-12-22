#pragma once
#include "rp_dc_restoration_projection.hpp"
#include <vector>

namespace rgsml::app::internal {
// Derived UI coordinates only: no persistent identity, no repair policy,
// no authority to alter audio. Keep native frame endpoints exact until paint.
struct RpAppliedVisualRun final {
    RpRestorationModule module;
    std::size_t channel;
    std::int64_t begin,end;
};
struct RpAppliedVisualCoverage final {
    std::int64_t source_begin,source_end;
    std::array<bool,2> channel_complete;
    std::vector<RpAppliedVisualRun> runs;
};

// Accept a receipt, not an arbitrary observation or requested scope. The
// native owner is rechecked on every call; do not cache across owner changes.
[[nodiscard]] inline std::optional<RpAppliedVisualCoverage> rp_dc_applied_visual_coverage(
    const RpDcCorrectionCandidate::AppliedReceipt& receipt,
    const RpDcCorrectionCandidate::Selector& selector,
    const SourceSelectionViewModel& source,
    const RpDcCorrectionCandidate::Fanout& fanout)
{
    const auto projection=RpDcRestorationProjection::from_current(receipt,selector,source,fanout);
    if(!projection)return {};
    const auto& scope=projection->requested_scope_with_changed_channels();
    const auto start=scope.source_range.begin().value(),end=scope.source_range.end().value();
    if(start>=end)return {};
    RpAppliedVisualCoverage output{start,end,{true,true},{}};
    for(std::size_t channel=0;channel<scope.native_format.channel_count();++channel){
        const auto& coverage=projection->actual_coverage()[channel];
        output.channel_complete[channel]=coverage.complete();
        // Omit incomplete channel rather than paint a misleading prefix.
        if(!coverage.complete())continue;
        std::uint64_t total=0;
        auto previous=start;
        for(const auto& run:coverage.runs()){
            if(run.begin<previous||run.end<=run.begin||run.end>end||
               run.begin<scope.region.begin().value()||run.end>scope.region.end().value())return {};
            total+=static_cast<std::uint64_t>(run.end-run.begin);
            previous=run.end;
            output.runs.push_back({RpRestorationModule::dc_offset,channel,run.begin,run.end});
        }
        if(total!=coverage.count())return {};
    }
    return output;
}
} // namespace rgsml::app::internal
