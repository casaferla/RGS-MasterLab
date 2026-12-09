#pragma once
#include "rp_dc_correction_candidate.hpp"
#include "rp_restoration_record.hpp"

namespace rgsml::app::internal {
// Presentation-only projection of an actual owner-revalidated install.
// Requested scope and actual changed coverage are separate. A residual
// is a descriptive output measurement, never an inferred defect verdict.
class RpDcRestorationProjection final {
public:
    using Candidate=RpDcCorrectionCandidate;
    [[nodiscard]] static std::optional<RpDcRestorationProjection> from_current(
        const Candidate::AppliedReceipt& receipt,const Candidate::Selector& selector,
        const SourceSelectionViewModel& source,const Candidate::Fanout& fanout)
    {
        if(!receipt.current(selector,source,fanout))return {};
        const auto stamp=capture_raw_dc_product_request(source,fanout,receipt.revision(),receipt.region());
        if(!stamp||stamp.value()->source_generation!=receipt.source_generation())return {};
        const auto& r=*stamp.value();
        std::array<bool,2> changed{},measured{};
        for(std::size_t channel=0;channel<changed.size();++channel){
            if(channel<r.native_format.channel_count()){
                changed[channel]=receipt.changed_samples()[channel]>0;
                measured[channel]=receipt.after_means()[channel].has_value();
                if(!measured[channel]||!std::isfinite(*receipt.after_means()[channel]))return {};
                if(receipt.changed_coverage()[channel].count()!=receipt.changed_samples()[channel])return {};
            }else if(receipt.changed_samples()[channel]||receipt.after_means()[channel])return {};
        }
        if(!changed[0]&&!changed[1])return {};
        // This is the original request epoch, not the later readback epoch.
        RpRestorationScope applied{r.resource,receipt.request_epoch(),r.source_generation,
            receipt.revision(),r.native_format,r.source_range,r.analysis_range,changed};
        RpRestorationScope residual=applied;
        residual.channels=measured;
        return RpDcRestorationProjection{std::move(applied),std::move(residual),
            receipt.changed_samples(),receipt.changed_coverage(),receipt.after_means()};
    }
    [[nodiscard]] RpRestorationModule module()const noexcept{return RpRestorationModule::dc_offset;}
    [[nodiscard]] RpEvidenceKind applied_kind()const noexcept{return RpEvidenceKind::applied;}
    [[nodiscard]] RpEvidenceKind residual_kind()const noexcept{return RpEvidenceKind::residual;}
    [[nodiscard]] RpEvidenceTap residual_tap()const noexcept{return RpEvidenceTap::stage_output;}
    [[nodiscard]] const RpRestorationScope& requested_scope_with_changed_channels()const noexcept{return applied_;}
    [[nodiscard]] const RpRestorationScope& residual_scope()const noexcept{return residual_;}
    [[nodiscard]] const std::array<std::uint64_t,2>& changed_samples()const noexcept{return changed_;}
    [[nodiscard]] const std::array<RpChangedCoverage,2>& actual_coverage()const noexcept{return coverage_;}
    [[nodiscard]] const std::array<std::optional<double>,2>& residual_means()const noexcept{return residual_means_;}
private:
    RpDcRestorationProjection(RpRestorationScope applied,RpRestorationScope residual,
        std::array<std::uint64_t,2> changed,std::array<RpChangedCoverage,2> coverage,
        std::array<std::optional<double>,2> means)
        :applied_(std::move(applied)),residual_(std::move(residual)),
         changed_(changed),coverage_(std::move(coverage)),residual_means_(means){}
    RpRestorationScope applied_,residual_;
    std::array<std::uint64_t,2> changed_;
    std::array<RpChangedCoverage,2> coverage_;
    std::array<std::optional<double>,2> residual_means_;
};
} // namespace rgsml::app::internal
