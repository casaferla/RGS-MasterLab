#pragma once
// Synchronous submission to a persistent single worker. The caller
// owns admission, cache, ranking and publication; one outstanding job
// only, no speculative tasks and no nested submissions. A failed FP
// setup returns no result BEFORE invoking the callable (inline fallback).
#include <cfenv>
#include <cstdint>
#include <optional>
#if defined(_M_X64)||defined(__x86_64__)
#include <xmmintrin.h>
#endif
namespace rgsml::app::offline {
struct FloatingPointContext final {
    std::fenv_t environment{};
    int rounding{};
#if defined(_M_X64)||defined(__x86_64__)
    unsigned mxcsr{};
#endif
    [[nodiscard]] static std::optional<FloatingPointContext> capture() noexcept {
        FloatingPointContext out;
        if(std::fegetenv(&out.environment)!=0)return {};
        out.rounding=std::fegetround();
        if(out.rounding<0)return {};
#if defined(_M_X64)||defined(__x86_64__)
        out.mxcsr=_mm_getcsr();
#endif
        return out;
    }
    [[nodiscard]] bool apply()const noexcept {
        if(std::fesetenv(&environment)!=0)return false;
#if defined(_M_X64)||defined(__x86_64__)
        _mm_setcsr(mxcsr);
        if(_mm_getcsr()!=mxcsr)return false;
#endif
        return std::fegetround()==rounding;
    }
};
class ScopedFloatingPointContext final {
public:
    explicit ScopedFloatingPointContext(const FloatingPointContext& desired) noexcept:
        previous_(FloatingPointContext::capture()),active_(previous_&&desired.apply()) {}
    ~ScopedFloatingPointContext(){if(previous_)(void)previous_->apply();}
    ScopedFloatingPointContext(const ScopedFloatingPointContext&)=delete;
    ScopedFloatingPointContext& operator=(const ScopedFloatingPointContext&)=delete;
    [[nodiscard]] bool active()const noexcept{return active_;}
private:
    std::optional<FloatingPointContext> previous_;
    bool active_{};
};
} // namespace rgsml::app::offline
