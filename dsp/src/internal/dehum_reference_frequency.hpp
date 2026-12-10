#pragma once
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <span>

namespace rgsml::dsp::internal {
// GH1 bounded exact positive rational reference domain. No implicit
// conversion from binary64 and no policy/default frequency.
struct DehumReferenceFrequency final {
    std::uint64_t numerator,denominator;
    bool operator==(const DehumReferenceFrequency&) const = default;
};
struct DehumReferenceFrequencyBand final {
    DehumReferenceFrequency low,high;
    bool operator==(const DehumReferenceFrequencyBand&) const = default;
};
[[nodiscard]] inline bool dehum_frequency_valid(DehumReferenceFrequency a) noexcept
{
    return a.numerator!=0&&a.denominator!=0;
}
[[nodiscard]] inline DehumReferenceFrequency dehum_frequency_reduce(DehumReferenceFrequency a) noexcept
{
    const auto g=std::gcd(a.numerator,a.denominator);
    if(g!=0){a.numerator/=g;a.denominator/=g;}
    return a;
}
// Exact comparison via continued fractions; no overflowing cross-product.
[[nodiscard]] inline int dehum_frequency_compare(DehumReferenceFrequency a,DehumReferenceFrequency b) noexcept
{
    if(!dehum_frequency_valid(a)||!dehum_frequency_valid(b))return 0;
    int sign=1;
    for(;;){
        const auto qa=a.numerator/a.denominator,qb=b.numerator/b.denominator;
        if(qa!=qb)return qa<qb?-sign:sign;
        const auto ra=a.numerator%a.denominator,rb=b.numerator%b.denominator;
        if(ra==0||rb==0){
            if(ra==rb)return 0;
            return ra==0?-sign:sign;
        }
        a={a.denominator,ra};
        b={b.denominator,rb};
        sign=-sign;
    }
}
[[nodiscard]] inline std::optional<DehumReferenceFrequency>
dehum_frequency_divide(DehumReferenceFrequency a,std::uint64_t k) noexcept
{
    if(!dehum_frequency_valid(a)||k==0)return {};
    a=dehum_frequency_reduce(a);
    const auto g=std::gcd(a.numerator,k);
    a.numerator/=g;k/=g;
    if(k>std::numeric_limits<std::uint64_t>::max()/a.denominator)return {};
    a.denominator*=k;
    return a;
}
[[nodiscard]] inline bool dehum_frequency_band_valid(
    DehumReferenceFrequencyBand b,DehumReferenceFrequency nyquist) noexcept
{
    return dehum_frequency_valid(b.low)&&dehum_frequency_valid(b.high)&&
        dehum_frequency_valid(nyquist)&&dehum_frequency_compare(b.low,b.high)<=0&&
        dehum_frequency_compare(b.high,nyquist)<0;
}
struct DehumReferenceHarmonicIntersection final {
    // Successful evaluation with no compatible interval is not a diagnosis.
    std::optional<DehumReferenceFrequencyBand> compatible;
};
[[nodiscard]] inline std::optional<DehumReferenceHarmonicIntersection>
dehum_reference_harmonic_intersection(
    std::span<const DehumReferenceFrequencyBand> bands,
    std::span<const std::uint64_t> assignment,
    DehumReferenceFrequencyBand fundamental,DehumReferenceFrequency nyquist) noexcept
{
    if(bands.empty()||bands.size()!=assignment.size()||
       !dehum_frequency_band_valid(fundamental,nyquist))return {};
    // Validate every input before considering any incompatible interval.
    for(std::size_t i=0;i<bands.size();++i){
        if(!dehum_frequency_band_valid(bands[i],nyquist)||assignment[i]==0)return {};
        if(i!=0&&(assignment[i]<=assignment[i-1]||
            dehum_frequency_compare(bands[i-1].high,bands[i].low)>=0))return {};
    }
    fundamental.low=dehum_frequency_reduce(fundamental.low);
    fundamental.high=dehum_frequency_reduce(fundamental.high);
    for(std::size_t i=0;i<bands.size();++i){
        const auto lo=dehum_frequency_divide(bands[i].low,assignment[i]);
        const auto hi=dehum_frequency_divide(bands[i].high,assignment[i]);
        if(!lo||!hi)return {};
        if(dehum_frequency_compare(*lo,fundamental.low)>0)fundamental.low=*lo;
        if(dehum_frequency_compare(*hi,fundamental.high)<0)fundamental.high=*hi;
    }
    if(dehum_frequency_compare(fundamental.low,fundamental.high)>0)
        return DehumReferenceHarmonicIntersection{};
    return DehumReferenceHarmonicIntersection{fundamental};
}
}
