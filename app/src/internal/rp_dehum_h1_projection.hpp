#pragma once
#include "rp_dehum_h1_coordinator.hpp"
#include "rp_restoration_record.hpp"

namespace rgsml::app::internal {

// Owner-revalidated presentation scope only. No PCM or spectral buffer
// copied, no new persisted ID, detected region or repair authorization.
class RpDehumH1Projection final {
public:
    [[nodiscard]] static std::optional<RpDehumH1Projection> from_current(
        const RpDehumH1Coordinator& coordinator)
    {
        const auto* current=coordinator.current();
        if(!current)return {};
        const auto& stamp=current->stamp();
        const auto& rows=current->channels();
        const auto count=stamp.native_format.channel_count();
        const auto length=stamp.analysis_range.length();
        if(!length||count<1||count>2||rows.size()!=count||
           stamp.analysis_range.begin().value()<0)return {};
        const auto rate=static_cast<double>(stamp.native_format.sample_rate().value());
        std::array<bool,2> channels{};
        for(std::size_t channel=0;channel<rows.size();++channel){
            const auto& row=rows[channel];
            if(row.absolute_begin!=static_cast<std::uint64_t>(stamp.analysis_range.begin().value())||
               row.frame_count!=static_cast<std::uint64_t>(length.value()->value())||
               row.sample_rate_hz!=rate||!std::isfinite(row.bin_spacing_hz)||
               row.bin_spacing_hz<=0.0||row.bins.empty())return {};
            if(channel!=0&&(row.bins.size()!=rows[0].bins.size()||
               row.bin_spacing_hz!=rows[0].bin_spacing_hz))return {};
            for(std::size_t i=0;i<row.bins.size();++i){
                const auto& bin=row.bins[i];
                if(!std::isfinite(bin.requested_hz)||!std::isfinite(bin.measured_bin_hz)||
                   !std::isfinite(bin.one_sided_psd)||bin.one_sided_psd<0.0)return {};
                if(channel!=0&&(bin.requested_hz!=rows[0].bins[i].requested_hz||
                   bin.measured_bin_hz!=rows[0].bins[i].measured_bin_hz))return {};
            }
            channels[channel]=true;
        }
        return RpDehumH1Projection{RpRestorationScope{stamp.resource,stamp.owner_epoch,
            stamp.source_generation,stamp.request_revision,stamp.native_format,
            stamp.source_range,stamp.analysis_range,channels},rows[0].bin_spacing_hz,
            rows[0].bins.size()};
    }
    [[nodiscard]] RpRestorationModule module()const noexcept{return RpRestorationModule::dehum;}
    [[nodiscard]] RpEvidenceKind kind()const noexcept{return RpEvidenceKind::observation;}
    [[nodiscard]] RpEvidenceTap tap()const noexcept{return RpEvidenceTap::stage_input;}
    [[nodiscard]] const RpRestorationScope& scope()const noexcept{return scope_;}
    [[nodiscard]] double bin_spacing_hz()const noexcept{return bin_spacing_hz_;}
    [[nodiscard]] std::size_t frequency_count()const noexcept{return frequency_count_;}
private:
    RpDehumH1Projection(RpRestorationScope scope,double spacing,std::size_t count)
        :scope_(std::move(scope)),bin_spacing_hz_(spacing),frequency_count_(count){}
    RpRestorationScope scope_;
    double bin_spacing_hz_;
    std::size_t frequency_count_;
};
} // namespace rgsml::app::internal
