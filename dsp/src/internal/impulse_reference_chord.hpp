#pragma once
#include "impulse_reference_observation.hpp"
#include "declip_context_reference.hpp"
#include "dehum_reference_impact.hpp"

namespace rgsml::dsp::internal {
// IO1/IO2 v0.31: exact rational observation, not linear repair,
// detector, causal finding, threshold, write mask or fit authority.
namespace impulse_chord_detail {
using Signed=DeclipEvidenceUnits;
namespace arithmetic=declip_context_detail;
namespace exact=dehum_impact_exact_detail;
inline exact::Units split(const Signed& x)noexcept{
    exact::Units out{};
    for(std::size_t j=0;j<x.magnitude.size();++j){
        out[2*j]=static_cast<std::uint32_t>(x.magnitude[j]);
        out[2*j+1]=static_cast<std::uint32_t>(x.magnitude[j]>>32);
    }
    return out;
}
inline std::array<std::uint32_t,2> scalar(std::uint64_t x)noexcept{
    return {static_cast<std::uint32_t>(x),static_cast<std::uint32_t>(x>>32)};
}
inline std::optional<int> ratio_compare(const exact::Units& a,std::uint64_t ad,
    const exact::Units& b,std::uint64_t bd)noexcept{
    if(!ad||!bd)return {};
    exact::Energy p{},q{};
    if(!exact::add_product(p,a,scalar(bd))||!exact::add_product(q,b,scalar(ad)))return {};
    return exact::compare(p,q);
}
inline bool stopped(const std::atomic<bool>* c)noexcept{
    return c&&c->load(std::memory_order_acquire);
}
}
struct ImpulseChordObservation final {
    ImpulseObservationHypothesis hypothesis;
    std::uint64_t denominator; // m = b-a+1; residual numerators in 2^-1074
    std::vector<DeclipEvidenceUnits> residuals;
    dehum_impact_exact_detail::Units peak_numerator{};
    dehum_impact_exact_detail::Energy energy_numerator{}; // denominator m^2, units 2^-2148
    dehum_impact_exact_detail::Units curvature_numerator{};
    std::uint64_t curvature_denominator{1};
};
[[nodiscard]] inline std::optional<std::vector<ImpulseChordObservation>>
impulse_io1_reference(std::span<const double> input,
    std::span<const ImpulseObservationHypothesis> hypotheses,
    std::size_t count_cap,std::size_t residual_cap,const std::atomic<bool>* cancel=nullptr){
    using namespace impulse_chord_detail;
    if(!impulse_observation_preflight(input,hypotheses,count_cap,residual_cap,cancel))return {};
    // Representability bound only: m <= 2^20, m*i*(m-i) < 2^60.
    // No duration/default adopted. Reject whole request, never truncate.
    for(const auto h:hypotheses)if(h.end-h.begin>((std::size_t{1}<<20)-1))return {};
    try{
        std::vector<ImpulseChordObservation> out;
        out.reserve(hypotheses.size());
        for(const auto h:hypotheses){
            const auto m=static_cast<std::uint64_t>(h.end-h.begin)+1;
            const auto l=declip_evidence_detail::sum(input[h.begin-1]),r=declip_evidence_detail::sum(input[h.end]);
            if(!l||!r||stopped(cancel))return {};
            ImpulseChordObservation row{h,m,{}};
            row.residuals.reserve(h.end-h.begin);
            for(std::uint64_t i=1;i<m;++i){
                if(stopped(cancel))return {};
                const auto x=declip_evidence_detail::sum(input[h.begin-1+static_cast<std::size_t>(i)]);
                if(!x)return {};
                const auto center=arithmetic::scale(*x,m),a=arithmetic::scale(*l,m-i),b=arithmetic::scale(*r,i);
                if(!center||!a||!b)return {};
                const auto chord=arithmetic::add(*a,*b);
                if(!chord)return {};
                const auto residual=arithmetic::add(*center,arithmetic::negate(*chord));
                if(!residual)return {};
                const auto mag=split(*residual);
                if(!exact::add_product(row.energy_numerator,mag,mag))return {};
                if(exact::compare(mag,row.peak_numerator)>0)row.peak_numerator=mag;
                const auto twice=arithmetic::scale(*residual,2);
                if(!twice)return {};
                const auto numerator=split(*twice);
                const auto denominator=m*i*(m-i);
                const auto cmp=ratio_compare(numerator,denominator,row.curvature_numerator,row.curvature_denominator);
                if(!cmp)return {};
                if(*cmp>0){row.curvature_numerator=numerator;row.curvature_denominator=denominator;}
                row.residuals.push_back(*residual);
            }
            out.push_back(std::move(row));
        }
        if(stopped(cancel))return {};
        return out;
    }catch(...){return {};}
}
enum class ImpulseCurvatureState {invalid,unavailable,not_excluded,incompatible};
[[nodiscard]] inline ImpulseCurvatureState impulse_io2_reference(
    const ImpulseChordObservation& row,double curvature_bound,
    bool endpoints_justified,bool bound_justified)noexcept{
    using namespace impulse_chord_detail;
    using State=ImpulseCurvatureState;
    const auto k=declip_evidence_detail::sum(curvature_bound);
    if(!k||k->negative||!row.curvature_denominator||row.denominator<2)return State::invalid;
    if(!endpoints_justified||!bound_justified)return State::unavailable;
    const auto cmp=ratio_compare(row.curvature_numerator,row.curvature_denominator,split(*k),1);
    if(!cmp)return State::invalid;
    return *cmp>0?State::incompatible:State::not_excluded;
}
} // namespace rgsml::dsp::internal
