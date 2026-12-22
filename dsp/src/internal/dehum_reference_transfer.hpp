#pragma once
#include "dehum_reference_impact.hpp"
#include <bit>
#include <cmath>

namespace rgsml::dsp::internal {
// TR1 private arithmetic on independently supplied represented binary64
// bounds. The caller must establish the profile, geometry, operator and
// residual premises; this function is not an evidence provider.
struct DehumReferenceTransferPremises final {
    bool exact_binding,independent_profile,profile_error_justified,
        operator_bound_justified,residual_bound_justified;
};
struct DehumReferenceTransferBound final {
    dehum_impact_exact_detail::Energy exact_units; // units of 2^-2148
    std::optional<double> finite_upper; // least binary64 >= exact radius
};
[[nodiscard]] inline std::optional<DehumReferenceTransferBound>
dehum_reference_transfer_bound(double k,double rho,double eta,
    const DehumReferenceTransferPremises& premises) noexcept
{
    using namespace dehum_impact_exact_detail;
    if(!premises.exact_binding||!premises.independent_profile||
       !premises.profile_error_justified||!premises.operator_bound_justified||
       !premises.residual_bound_justified)return {};
    if(!std::isfinite(k)||!std::isfinite(rho)||!std::isfinite(eta)||
       k<0.||rho<0.||eta<0.)return {};
    const auto a=delta(0.,k),b=delta(0.,rho),c=delta(0.,eta),one=delta(0.,1.);
    Energy exact{};
    if(!a||!b||!c||!one||!add_product(exact,*a,*b)||
       !add_product(exact,*c,*one))return {};
    DehumReferenceTransferBound out{exact,{}};
    const auto bit=[&exact](std::size_t i) noexcept {
        return ((exact[i/32]>>(i%32))&std::uint32_t{1})!=0;
    };
    std::size_t width=exact.size()*32;
    while(width!=0&&!bit(width-1))--width;
    if(width==0){out.finite_upper=0.;return out;}
    const auto high=width-1;
    // Max finite has its leading bit at 1023+2148. Never issue an
    // infinite bound as finite evidence; retain exact arithmetic.
    if(high>3171)return out;
    const bool normal=high>=1126;
    const auto shift=normal?high-52:std::size_t{1074};
    std::uint64_t sig=0;
    if(high>=shift)
        for(std::size_t i=high+1;i>shift;--i)
            sig=(sig<<1)|static_cast<std::uint64_t>(bit(i-1));
    for(std::size_t i=0;i<shift;++i)
        if(bit(i)){++sig;break;}
    if(!normal){out.finite_upper=std::bit_cast<double>(sig);return out;}
    auto exponent=static_cast<std::uint64_t>(high-1125);
    if(sig==(std::uint64_t{1}<<53)){sig>>=1;++exponent;}
    if(exponent>=2047)return out;
    out.finite_upper=std::bit_cast<double>((exponent<<52)|
        (sig&((std::uint64_t{1}<<52)-1)));
    return out;
}
}
