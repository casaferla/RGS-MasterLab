#pragma once
#include "prediction_contract.hpp"
#include <complex>
#include <limits>
#include <span>

namespace rgsml::app::l3_automatch::engine_v3 {

using Complex = std::complex<double>;
[[nodiscard]] inline bool finite(Complex x) noexcept {
    return std::isfinite(x.real()) && std::isfinite(x.imag());
}
struct ComplexStereo final { Complex left{}, right{}; };
struct Transfer2 final {
    Complex ll{1.0,0.0}, lr{}, rl{}, rr{1.0,0.0};
    [[nodiscard]] bool valid() const noexcept {
        return finite(ll)&&finite(lr)&&finite(rl)&&finite(rr);
    }
};
[[nodiscard]] inline std::optional<ComplexStereo> apply_transfer(
    const Transfer2& h, const ComplexStereo& x) noexcept {
    if(!h.valid()||!finite(x.left)||!finite(x.right))return {};
    ComplexStereo y{h.ll*x.left+h.lr*x.right,h.rl*x.left+h.rr*x.right};
    if(!finite(y.left)||!finite(y.right))return {};
    return y;
}
// Later stage on the LEFT. Mixed L/R and M/S filters do not commute.
[[nodiscard]] inline std::optional<Transfer2> compose(
    const Transfer2& later,const Transfer2& earlier) noexcept {
    if(!later.valid()||!earlier.valid())return {};
    const auto l=apply_transfer(later,{earlier.ll,earlier.rl});
    const auto r=apply_transfer(later,{earlier.lr,earlier.rr});
    if(!l||!r)return {};
    return Transfer2{l->left,r->left,l->right,r->right};
}
enum class SpectralRoute:std::uint8_t { stereo,mid,side,left,right };
[[nodiscard]] inline std::optional<Transfer2> ms_transfer(Complex mid,Complex side) noexcept {
    if(!finite(mid)||!finite(side))return {};
    const auto sum=0.5*mid+0.5*side, diff=0.5*mid-0.5*side;
    Transfer2 h{sum,diff,diff,sum};
    return h.valid()?std::optional{h}:std::nullopt;
}
[[nodiscard]] inline std::optional<Transfer2> routed_transfer(
    SpectralRoute route,Complex h) noexcept {
    if(!finite(h))return {};
    switch(route) {
    case SpectralRoute::stereo:return Transfer2{h,{}, {},h};
    case SpectralRoute::mid:return ms_transfer(h,{1.0,0.0});
    case SpectralRoute::side:return ms_transfer({1.0,0.0},h);
    case SpectralRoute::left:return Transfer2{h,{}, {},{1.0,0.0}};
    case SpectralRoute::right:return Transfer2{{1.0,0.0},{},{},h};
    }
    return {};
}

// One frequency on one shared input population: C=E[X X^H].
// lr means E[L conj(R)], not its conjugate, coherence or correlation.
struct CrossSpectrum final {
    double left_power{},right_power{};
    Complex lr{};
};
inline constexpr double psd_roundoff=32.0*std::numeric_limits<double>::epsilon();

// Factor into at most two coherent vectors. A roundoff-scale excess of
// normalized coherence over unity is projected onto the PSD boundary;
// larger excess is refused. No empirical model error is implied.
[[nodiscard]] inline std::optional<std::array<ComplexStereo,2>> factor_spectrum(
    const CrossSpectrum& c) noexcept {
    if(!std::isfinite(c.left_power)||!std::isfinite(c.right_power)||
       c.left_power<0.0||c.right_power<0.0||!finite(c.lr))return {};
    const double l=std::sqrt(c.left_power),r=std::sqrt(c.right_power);
    if(l==0.0||r==0.0){
        if(c.lr!=Complex{})return {};
        return std::array<ComplexStereo,2>{{{{l,0.0},{}},{{},{r,0.0}}}};
    }
    // Divide by the larger amplitude first, avoiding l*r overflow.
    auto rho=(c.lr/std::max(l,r))/std::min(l,r);
    const auto coherence=std::abs(rho);
    if(!std::isfinite(coherence)||coherence>1.0+psd_roundoff)return {};
    if(coherence>1.0)rho/=coherence;
    const auto rem=std::sqrt(std::max(0.0,1.0-std::min(1.0,std::norm(rho))));
    return std::array<ComplexStereo,2>{{{{l,0.0},r*std::conj(rho)},{{},{r*rem,0.0}}}};
}
[[nodiscard]] inline std::optional<CrossSpectrum> propagate_spectrum(
    const Transfer2& h,const CrossSpectrum& c) noexcept {
    if(!h.valid())return {};
    const auto f=factor_spectrum(c);
    if(!f)return {};
    const auto a=apply_transfer(h,(*f)[0]),b=apply_transfer(h,(*f)[1]);
    if(!a||!b)return {};
    const CrossSpectrum y{std::norm(a->left)+std::norm(b->left),
                          std::norm(a->right)+std::norm(b->right),
                          a->left*std::conj(a->right)+b->left*std::conj(b->right)};
    if(!factor_spectrum(y))return {};
    return y;
}
// These are steady-state local spectral transformations. A finite STFT
// population or nonlinear downstream response is approximate, not exact.
[[nodiscard]] constexpr bool spectral_authorizes_apply() noexcept{return false;}

} // namespace rgsml::app::l3_automatch::engine_v3
