#include "dehum_robust_interval.hpp"
#include <algorithm>
#include <array>
#include <cfenv>
#include <cmath>
#include <limits>

namespace rgsml::dsp::internal {
namespace {
using I=DehumRobustInterval;
constexpr auto inf=std::numeric_limits<double>::infinity();
bool finite(I a) noexcept {
    return std::isfinite(a.lower)&&std::isfinite(a.upper)&&a.lower<=a.upper;
}
I outward(double lo,double hi) noexcept {
    if(!std::isfinite(lo)||!std::isfinite(hi))return {-inf,inf};
    return {std::nextafter(lo,-inf),std::nextafter(hi,inf)};
}
bool zero(I a) noexcept{return a.lower==0.0&&a.upper==0.0;}
I add(I a,I b) noexcept {
    if(!finite(a)||!finite(b))return {-inf,inf};
    if(zero(a))return b;
    if(zero(b))return a;
    return outward(a.lower+b.lower,a.upper+b.upper);
}
I mul(I a,I b) noexcept {
    if(!finite(a)||!finite(b))return {-inf,inf};
    if(zero(a)||zero(b))return {0.0,0.0};
    const std::array<double,4> values{
        a.lower*b.lower,a.lower*b.upper,a.upper*b.lower,a.upper*b.upper};
    for(double value:values)if(!std::isfinite(value))return {-inf,inf};
    const auto [lo,hi]=std::minmax_element(values.begin(),values.end());
    return outward(*lo,*hi);
}
I square(I a) noexcept {
    if(!finite(a))return {-inf,inf};
    if(zero(a))return {0.0,0.0};
    const auto hi=std::max(std::abs(a.lower),std::abs(a.upper));
    const auto lo=a.lower<=0.0&&a.upper>=0.0?0.0:
        std::min(std::abs(a.lower),std::abs(a.upper));
    auto bounds=outward(lo*lo,hi*hi);
    bounds.lower=std::max(0.0,bounds.lower);
    return bounds;
}
}
std::optional<DehumRobustInterval> dehum_robust_interval(
    std::span<const double> x,std::span<const double> y,
    std::span<const double> h,double radius) noexcept
{
    // Reference assumes IEC559 binary64 RN, gradual underflow and no
    // contraction. RN is checked here, full FP environment remains
    // an explicit qualification prerequisite (including FTZ/DAZ).
    if(!std::numeric_limits<double>::is_iec559||std::fegetround()!=FE_TONEAREST||
       x.size()!=y.size()||x.size()!=h.size()||x.empty()||
       !std::isfinite(radius)||radius<0.0)return {};
    I norm{0.0,0.0},dot{0.0,0.0};
    for(std::size_t n=0;n<x.size();++n){
        if(!std::isfinite(x[n])||!std::isfinite(y[n])||!std::isfinite(h[n]))return {};
        // Bound the exact real difference of the two supplied binary64
        // samples, not the rounded difference treated as exact.
        const auto delta=x[n]==y[n]?I{0.0,0.0}:outward(y[n]-x[n],y[n]-x[n]);
        norm=add(norm,square(delta));
        dot=add(dot,mul({h[n],h[n]},delta));
        if(!finite(norm)||!finite(dot))return {};
        norm.lower=std::max(0.0,norm.lower);
    }
    const auto center=add(norm,mul({2.0,2.0},dot));
    if(!finite(center))return {};
    if(radius==0.0||zero(norm))return center;
    const auto root=outward(std::sqrt(norm.lower),std::sqrt(norm.upper));
    const auto spread=mul(mul({2.0,2.0},{radius,radius}),{std::max(0.0,root.lower),root.upper});
    if(!finite(spread))return {};
    const auto result=outward(center.lower-spread.upper,center.upper+spread.upper);
    if(!finite(result))return {};
    return result;
}
}
