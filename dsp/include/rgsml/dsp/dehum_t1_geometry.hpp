#pragma once
#include <cstdint>

namespace rgsml::dsp {

// T1 geometry only. No PCM blend, FP graph, coefficients, chosen ramp
// duration, automatic support, or permission to create a candidate.
struct DehumT1Geometry final {
    std::int64_t source_frames;
    std::int64_t begin;
    std::int64_t end;
    std::int64_t left_ramp;
    std::int64_t right_ramp;
};

[[nodiscard]] constexpr bool dehum_t1_geometry_valid(DehumT1Geometry g) noexcept
{
    if(g.source_frames<=0||g.begin<0||g.end<=g.begin||
       g.end>g.source_frames||g.left_ramp<0||g.right_ramp<0)return false;
    if(g.begin==0?g.left_ramp!=0:g.left_ramp<2)return false;
    if(g.end==g.source_frames?g.right_ramp!=0:g.right_ramp<2)return false;
    const auto length=g.end-g.begin;
    // Subtraction after range proof avoids signed overflow.
    return g.left_ramp<=length&&g.right_ramp<=length-g.left_ramp;
}
} // namespace rgsml::dsp
