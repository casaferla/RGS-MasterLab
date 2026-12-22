#include "noise_reference_gain.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace rgsml::dsp::internal {
std::optional<double> noise_reference_gain(double e,double p,double gmin,double weight) noexcept {
    if(!std::isfinite(e)||e<0.0||!std::isfinite(p)||p<0.0||
       !std::isfinite(gmin)||gmin<0.0||gmin>1.0||
       !std::isfinite(weight)||weight<0.0||weight>1.0)return {};
    if(e==0.0||p==0.0||gmin==1.0||weight==0.0)return 1.0;
    const auto g0=p>=e?gmin:std::max(gmin,1.0-p/e);
    if(weight==1.0)return g0;
    const auto gain=1.0-weight*(1.0-g0);
    // No implicit clamp. Mathematical bounds can differ by an ulp
    // under FP; any observed out-of-bound result is a refused scalar.
    if(!std::isfinite(gain)||gain<gmin||gain>1.0)return {};
    return gain;
}
std::optional<double> dehiss_reference_weight(double f,double fs,double lo,double hi) noexcept {
    if(!std::isfinite(fs)||fs<=0.0||!std::isfinite(f)||f<0.0||f>fs/2.0||
       !std::isfinite(lo)||!std::isfinite(hi)||lo<0.0||lo>=hi||hi>fs/2.0)return {};
    if(f<=lo)return 0.0;
    if(f>=hi)return 1.0;
    const auto weight=(1.0-std::cos(std::numbers::pi*((f-lo)/(hi-lo))))/2.0;
    if(!std::isfinite(weight)||weight<0.0||weight>1.0)return {};
    return weight;
}
}
