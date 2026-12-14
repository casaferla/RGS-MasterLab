#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace rgsml::app::internal {
// Non-authorizing, bounded readback of the actual native PCM pair.
// Numeric change is deliberately distinct from binary signed-zero change.
// No inference of benefit, policy, gain choice or device/true-peak safety.
class RpDcO2PairReadback final {
public:
    struct Channel final {
        std::uint64_t frames{},numeric_changes{};
        double raw_peak{},candidate_peak{};
    };
    [[nodiscard]] bool record(std::size_t channel,double raw,double candidate) noexcept {
        if(channel>=channels_.size()||!std::isfinite(raw)||!std::isfinite(candidate)){
            valid_=false;return false;
        }
        auto& c=channels_[channel];
        if(c.frames==(std::numeric_limits<std::uint64_t>::max)()){
            valid_=false;return false;
        }
        ++c.frames;
        if(raw!=candidate)++c.numeric_changes;
        c.raw_peak=std::max(c.raw_peak,std::abs(raw));
        c.candidate_peak=std::max(c.candidate_peak,std::abs(candidate));
        return true;
    }
    [[nodiscard]] bool complete(std::size_t channels,std::uint64_t frames)const noexcept{
        if(!valid_||channels==0||channels>channels_.size()||frames==0)return false;
        for(std::size_t c=0;c<channels_.size();++c)
            if(channels_[c].frames!=(c<channels?frames:0U))return false;
        return true;
    }
    [[nodiscard]] const std::array<Channel,2>& channels()const noexcept{return channels_;}
    [[nodiscard]] bool numeric_change()const noexcept{
        return channels_[0].numeric_changes!=0||channels_[1].numeric_changes!=0;
    }
    // Explicit shared gain, no auto normalization. Fused residual avoids
    // accepting a represented product just above 1 that rounds to 1.
    // This is a sample-amplitude check only, not a playback safety claim.
    [[nodiscard]] bool shared_gain_within_sample_limit(double gain,std::size_t channels,
        std::uint64_t frames)const noexcept{
        if(!complete(channels,frames)||!std::isfinite(gain)||!(gain>0.0&&gain<=1.0))return false;
        for(std::size_t c=0;c<channels;++c)
            if(std::fma(gain,channels_[c].raw_peak,-1.0)>0.0||
               std::fma(gain,channels_[c].candidate_peak,-1.0)>0.0)return false;
        return true;
    }
private:
    std::array<Channel,2> channels_{};
    bool valid_{true};
};
} // namespace rgsml::app::internal
