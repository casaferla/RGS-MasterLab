#pragma once
#include <cfenv>
#if defined(_M_X64)||defined(__x86_64__)
#include <xmmintrin.h>
#endif

namespace rgsml::app::internal {
// O2-P1 requires native binary64 round-to-nearest with gradual underflow.
// No attempt to alter the process/audio-thread floating-point environment.
[[nodiscard]] inline bool rp_dc_o2_strict_binary64()noexcept{
#if defined(__FAST_MATH__) || defined(_M_FP_FAST)
    return false;
#else
    if(std::fegetround()!=FE_TONEAREST)return false;
#if defined(_M_X64)||defined(__x86_64__)
    if((_mm_getcsr()&0xe040U)!=0U)return false; // rounding, FTZ, DAZ
#endif
    return true;
#endif
}
} // namespace rgsml::app::internal
