#pragma once
#include <rgsml/dsp/dc_observation.hpp>
#include <array>
#include <cmath>
#include <optional>

namespace rgsml::app::internal {
// Runtime presentation vocabulary, NOT persistent module IDs. A measured
// region is not a detected defect, and a planned scope is not applied PCM.
enum class RpRestorationModule {dc_offset,dehum,declip,denoise,dehiss,declick,decrackle};
enum class RpEvidenceKind {observation,detected,planned,applied,residual};
enum class RpEvidenceTap {raw,stage_input,stage_output};
struct RpRestorationScope final {
    core::ResourceReference resource;
    std::uint64_t owner_epoch;
    std::uint64_t source_generation;
    std::uint64_t request_revision;
    audio::AudioFormat native_format;
    core::FrameRange source_range;
    core::FrameRange region;
    std::array<bool,2> channels;
};

// First concrete projection. Only this read-only record is currently
// issuable. Applied/residual records must later bind the actual committed
// realization and verification; never manufacture them from this value.
// No PCM ownership or allocation is added by the presentation record.
class RpRestorationObservation final {
public:
    [[nodiscard]] static std::optional<RpRestorationObservation> from_dc(
        const dsp::RawDcObservation& observation)
    {
        const auto& r=observation.request();
        const auto& m=observation.measurement();
        const auto count=m.format.channel_count();
        if(count!=1&&count!=2)return {};
        std::array<bool,2> channels{};
        for(std::size_t c=0;c<channels.size();++c){
            if(c<count){
                if(!m.means_fs[c]||!std::isfinite(*m.means_fs[c]))return {};
                channels[c]=true;
            }else if(m.means_fs[c])return {};
        }
        return RpRestorationObservation{RpRestorationScope{r.resource,r.owner_epoch,
            r.source_generation,r.request_revision,r.native_format,r.source_range,
            r.analysis_range,channels},m.means_fs};
    }
    [[nodiscard]] RpRestorationModule module()const noexcept{return RpRestorationModule::dc_offset;}
    [[nodiscard]] RpEvidenceKind kind()const noexcept{return RpEvidenceKind::observation;}
    [[nodiscard]] RpEvidenceTap tap()const noexcept{return RpEvidenceTap::raw;}
    [[nodiscard]] const RpRestorationScope& scope()const noexcept{return scope_;}
    [[nodiscard]] const std::array<std::optional<double>,2>& dc_mean_fs()const noexcept{return means_;}
private:
    RpRestorationObservation(RpRestorationScope scope,std::array<std::optional<double>,2> means)
        :scope_(std::move(scope)),means_(means){}
    RpRestorationScope scope_;
    std::array<std::optional<double>,2> means_;
};
} // namespace rgsml::app::internal
