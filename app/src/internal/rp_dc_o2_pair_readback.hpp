#pragma once
#include "rp_dc_o2_dyadic.hpp"
#include "rp_dc_o2_fp.hpp"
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
    using Exact=RpDcO2Dyadic;
    struct Channel final {
        std::uint64_t frames{},numeric_changes{};
        double raw_peak{},candidate_peak{};
        Exact sum{},squares{},minimum_delta{},maximum_delta{};
    };
    [[nodiscard]] bool record(std::size_t channel,double raw,double candidate) noexcept {
        if(channel>=channels_.size()||!std::isfinite(raw)||!std::isfinite(candidate)){
            valid_=false;return false;
        }
        auto& c=channels_[channel];
        if(c.frames==(std::numeric_limits<std::uint64_t>::max)()){
            valid_=false;return false;
        }
        try{
            const auto delta=Exact::units(candidate)-Exact::units(raw);
            if(!c.frames)c.minimum_delta=c.maximum_delta=delta;
            else{
                c.minimum_delta=std::min(c.minimum_delta,delta);
                c.maximum_delta=std::max(c.maximum_delta,delta);
            }
            ++c.frames;
            if(!delta.zero())++c.numeric_changes;
            c.sum+=delta;c.squares+=delta*delta;
            // Positive finite binary64 bit patterns preserve magnitude
            // order even for subnormals. Signed zero is numeric zero.
            const auto peak=[](double old,double sample){
                constexpr std::uint64_t magnitude=0x7fffffffffffffffULL;
                return std::bit_cast<double>(std::max(std::bit_cast<std::uint64_t>(old),
                    std::bit_cast<std::uint64_t>(sample)&magnitude));
            };
            c.raw_peak=peak(c.raw_peak,raw);
            c.candidate_peak=peak(c.candidate_peak,candidate);
            return true;
        }catch(...){valid_=false;return false;}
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
    // Ratified O2-P1 cap; the historical 1 FS witness above remains a
    // separate preactivation contract, not authority to monitor O2-P1.
    [[nodiscard]] bool strict_fp()const noexcept{return strictFp_;}
    [[nodiscard]] bool p1_monitor_gain(double gain,std::size_t channels,
        std::uint64_t frames)const noexcept{
        if(!strictFp_||!complete(channels,frames)||!std::isfinite(gain)||!(gain>0.0&&gain<=1.0))return false;
        try{
            const auto g=Exact::units(gain);
            const auto cap=Exact::shifted(1U,2147U);
            for(std::size_t c=0;c<channels;++c)
                if(g*Exact::units(channels_[c].raw_peak)>cap||
                   g*Exact::units(channels_[c].candidate_peak)>cap)return false;
            return true;
        }catch(...){return false;}
    }
private:
    std::array<Channel,2> channels_{};
    bool valid_{true};
    bool strictFp_{rp_dc_o2_strict_binary64()};
};
} // namespace rgsml::app::internal
