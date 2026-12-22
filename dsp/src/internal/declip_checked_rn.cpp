#include "declip_checked_rn.hpp"
#include <cfenv>
#include <cmath>
#include <limits>

namespace rgsml::dsp::internal {
namespace {
bool operands(double a,double b) noexcept {
    return declip_reference_rn_environment()&&std::isfinite(a)&&std::isfinite(b);
}
constexpr double half_range=0x1p1023;
bool overflow_add(double a,double b) noexcept {
    if(std::signbit(a)!=std::signbit(b))return false;
    a=std::abs(a);b=std::abs(b);
    if(a<half_range&&b<half_range)return false;
    // In the only relevant overflow neighbourhood, halving both
    // dyadics is exact. A smaller addend cannot reach the RN overflow
    // midpoint even from maxFinite. Half-sum itself cannot overflow.
    if(a<0x1p969||b<0x1p969)return false;
    const double half=a*0.5+b*0.5;
    return half>=half_range;
}
bool overflow_scaled(double mantissa,int exponent) noexcept {
    int adjustment=0;
    (void)std::frexp(mantissa,&adjustment);
    return exponent+adjustment>1024;
}
}
bool declip_reference_rn_environment() noexcept {
    return std::numeric_limits<double>::is_iec559&&
        std::numeric_limits<double>::digits==53&&std::numeric_limits<double>::max_exponent==1024&&
        std::fegetround()==FE_TONEAREST;
}
std::optional<double> declip_checked_add(double a,double b) noexcept {
    if(!operands(a,b)||overflow_add(a,b))return {};
    return a+b;
}
std::optional<double> declip_checked_sub(double a,double b) noexcept {
    if(!operands(a,b)||overflow_add(a,-b))return {};
    return a-b;
}
std::optional<double> declip_checked_mul(double a,double b) noexcept {
    if(!operands(a,b))return {};
    if(a!=0.0&&b!=0.0){
        int ea=0,eb=0;
        const double ma=std::frexp(std::abs(a),&ea),mb=std::frexp(std::abs(b),&eb);
        // Normal-range probe; RN scaling is exact at overflow boundary.
        if(overflow_scaled(ma*mb,ea+eb))return {};
    }
    return a*b;
}
std::optional<double> declip_checked_div(double a,double b) noexcept {
    if(!operands(a,b)||b==0.0)return {};
    if(a!=0.0){
        int ea=0,eb=0;
        const double ma=std::frexp(std::abs(a),&ea),mb=std::frexp(std::abs(b),&eb);
        if(overflow_scaled(ma/mb,ea-eb))return {};
    }
    return a/b;
}
}
