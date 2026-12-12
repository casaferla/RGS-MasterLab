#pragma once
#include "complex_spectral_prediction.hpp"
#include <numbers>

namespace rgsml::app::l3_automatch::engine_v3 {

enum class AnalysisWindow : std::uint8_t { rectangular, periodic_hann };
struct WindowBin final {
    std::uint32_t rate{};
    std::size_t frames{},bin{};
    AnalysisWindow window{AnalysisWindow::periodic_hann};
    [[nodiscard]] bool valid()const noexcept {
        return supported_rate(rate)&&frames>=16U&&frames<=65536U&&bin<=frames/2U&&
            (window==AnalysisWindow::rectangular||window==AnalysisWindow::periodic_hann);
    }
    [[nodiscard]] double frequency_hz()const noexcept {
        return static_cast<double>(rate)*static_cast<double>(bin)/static_cast<double>(frames);
    }
    friend bool operator==(const WindowBin&,const WindowBin&)=default;
};
// A single finite-window DFT coefficient, normalized by sum of weights.
// No PSD density, integrated power, official D01-D27 metric or stationarity
// claim. Keep the same grid, weights, window range and source population.
[[nodiscard]] inline std::optional<ComplexStereo> window_phasor(
    const WindowBin& b,std::span<const double> l,std::span<const double> r) noexcept {
    if(!b.valid()||l.size()!=b.frames||r.size()!=b.frames)return {};
    ComplexStereo v{};
    double weights=0.0;
    for(std::size_t i=0;i<b.frames;++i){
        if(!std::isfinite(l[i])||!std::isfinite(r[i]))return {};
        const auto phase=2.0*std::numbers::pi_v<double>*static_cast<double>(i)/
            static_cast<double>(b.frames);
        const auto w=b.window==AnalysisWindow::rectangular?1.0:0.5-0.5*std::cos(phase);
        const auto z=w*std::polar(1.0,-phase*static_cast<double>(b.bin));
        v.left+=l[i]*z;v.right+=r[i]*z;weights+=w;
    }
    if(!std::isfinite(weights)||weights<=0.0)return {};
    v.left/=weights;v.right/=weights;
    return finite(v.left)&&finite(v.right)?std::optional{v}:std::nullopt;
}
[[nodiscard]] inline std::optional<CrossSpectrum> phasor_spectrum(
    const ComplexStereo& x) noexcept {
    if(!finite(x.left)||!finite(x.right))return {};
    const CrossSpectrum c{std::norm(x.left),std::norm(x.right),x.left*std::conj(x.right)};
    return factor_spectrum(c)?std::optional{c}:std::nullopt;
}
struct WindowPrediction final {
    WindowBin bin;
    CrossSpectrum estimated;
    // Finite analysis windows do not in general commute with a causal
    // filter. Even an exact LTI transfer is an approximate window model.
    Support support{Support::approximate_local_model};
};
[[nodiscard]] inline std::optional<WindowPrediction> predict_window_bin(
    const WindowBin& b,const Transfer2& h,const ComplexStereo& input) noexcept {
    if(!b.valid())return {};
    const auto c=phasor_spectrum(input);
    if(!c)return {};
    const auto out=propagate_spectrum(h,*c);
    if(!out)return {};
    return WindowPrediction{b,*out,Support::approximate_local_model};
}
struct WindowResidual final {
    double left_power{},right_power{};
    Complex cross_power{};
    double predicted_total{},actual_total{};
};
[[nodiscard]] inline std::optional<WindowResidual> window_residual(
    const WindowPrediction& p,const WindowBin& grid,const ComplexStereo& measured) noexcept {
    if(!grid.valid()||grid!=p.bin||p.support!=Support::approximate_local_model||
       !factor_spectrum(p.estimated))return {};
    const auto actual=phasor_spectrum(measured);
    if(!actual)return {};
    const WindowResidual r{actual->left_power-p.estimated.left_power,
        actual->right_power-p.estimated.right_power,actual->lr-p.estimated.lr,
        p.estimated.left_power+p.estimated.right_power,
        actual->left_power+actual->right_power};
    if(!std::isfinite(r.left_power)||!std::isfinite(r.right_power)||
       !finite(r.cross_power)||!std::isfinite(r.predicted_total)||!std::isfinite(r.actual_total))return {};
    return r;
}
} // namespace rgsml::app::l3_automatch::engine_v3
