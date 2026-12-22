#pragma once
#include "declip_context_reference.hpp"
#include "declip_burg_reference.hpp"
#include "dehum_reference_audition.hpp"

namespace rgsml::dsp::internal {
// CB1/CB2 v0.42 private supplied-candidate reference. No reconstruction,
// selector, retry, production policy, authenticated binding or publication.
namespace declip_postfit_detail {
namespace impact=dehum_impact_exact_detail;
using Units=DeclipEvidenceUnits;
using Energy=impact::Energy;
using Interval=declip_evidence_detail::Interval;
struct SignedEnergy final {
    bool negative{};
    Energy magnitude{};
    bool operator==(const SignedEnergy&)const=default;
};
struct Accumulator final {
    Energy positive{},negative{};
    [[nodiscard]] bool product(const Units& a,const Units& b)noexcept{
        const auto split=[](const Units& x){
            impact::Units out{};
            for(std::size_t j=0;j<x.magnitude.size();++j){
                out[2*j]=static_cast<std::uint32_t>(x.magnitude[j]);
                out[2*j+1]=static_cast<std::uint32_t>(x.magnitude[j]>>32);
            }
            return out;
        };
        return impact::add_product(a.negative!=b.negative?negative:positive,split(a),split(b));
    }
    [[nodiscard]] SignedEnergy finish()const noexcept{
        const int order=impact::compare(positive,negative);
        if(!order)return {};
        const auto& larger=order>0?positive:negative;
        const auto& smaller=order>0?negative:positive;
        SignedEnergy out{order<0,{}};
        std::uint64_t borrow=0;
        for(std::size_t j=0;j<out.magnitude.size();++j){
            const auto sub=std::uint64_t(smaller[j])+borrow;
            out.magnitude[j]=static_cast<std::uint32_t>(std::uint64_t(larger[j])-sub);
            borrow=std::uint64_t(larger[j])<sub?1U:0U;
        }
        return out;
    }
};
struct Score final {
    SignedEnergy lower,upper; // exact units 2^-2148 / denominator
    std::uint64_t denominator{1};
};
struct ScoreAccumulator final {
    Accumulator lower,upper;
    std::uint64_t denominator{1};
    [[nodiscard]] bool add(double x,double z,const Interval& latent,DeclipH10Polarity polarity)noexcept{
        using namespace declip_context_detail;
        auto u=sum(x),v=sum(z);
        if(!u||!v)return false;
        if(polarity==DeclipH10Polarity::negative){*u=negate(*u);*v=negate(*v);}
        const auto d=declip_context_detail::add(*v,negate(*u));
        const auto center=declip_context_detail::add(*u,*v);
        if(!d||!center)return false;
        const auto twice_lo=scale(latent.lo,2),twice_hi=scale(latent.hi,2);
        if(!twice_lo||!twice_hi)return false;
        const auto scaled_center=scale(*center,denominator);
        if(!scaled_center)return false;
        const auto at_lo=declip_context_detail::add(*scaled_center,negate(*twice_lo));
        const auto at_hi=declip_context_detail::add(*scaled_center,negate(*twice_hi));
        if(!at_lo||!at_hi)return false;
        return lower.product(*d,d->negative?*at_lo:*at_hi)&&
            upper.product(*d,d->negative?*at_hi:*at_lo);
    }
    [[nodiscard]] Score finish()const noexcept{return {lower.finish(),upper.finish(),denominator};}
};
[[nodiscard]] inline bool finite_pcm(double x)noexcept{
    return ((std::bit_cast<std::uint64_t>(x)>>52)&0x7ffU)!=0x7ffU;
}
[[nodiscard]] inline bool nonnegative(double x)noexcept{
    const auto v=declip_evidence_detail::sum(x);
    return v&&!v->negative;
}
[[nodiscard]] inline bool positive(const SignedEnergy& x)noexcept{
    return !x.negative&&impact::compare(x.magnitude,Energy{})>0;
}
} // namespace declip_postfit_detail

struct DeclipPostfitImpactLimits final {double component_peak,component_ms,global_peak;};
struct DeclipPostfitComponent final {
    DeclipReferenceInterval scope;
    declip_postfit_detail::Score score;
    dehum_impact_exact_detail::Units peak;
    dehum_impact_exact_detail::Energy square_sum;
    bool peak_pass,ms_pass;
};
struct DeclipPostfitResult final {
    declip_postfit_detail::Score full,actual;
    std::vector<DeclipPostfitComponent> components;
    dehum_impact_exact_detail::Units global_peak{};
    std::size_t numerical_changes{},bit_changes{};
    bool global_peak_pass{},impact_pass{};
};
// Full tap bitwise verification, including both channels and samples
// outside R. S is supplied canonical maximal disjoint components within
// R; actual S=R intersect processing scope and authorization are external.
template<class Bounds>
[[nodiscard]] inline std::optional<DeclipPostfitResult> declip_cb1_cb2_exact_reference(
    std::span<const std::span<const double>> x,std::span<const std::span<const double>> y,
    std::uint64_t fs,DeclipH10Region region,std::span<const double> z,
    std::size_t latent_size,std::uint64_t denominator,Bounds bounds_at,
    std::span<const DeclipReferenceInterval> scope,
    DeclipPostfitImpactLimits limits,std::size_t region_cap,std::size_t tap_pair_sample_cap,
    std::size_t component_cap,const std::atomic<bool>* cancellation=nullptr){
    using namespace declip_postfit_detail;
    using declip_evidence_detail::stopped;
    if(stopped(cancellation)||(x.size()!=1&&x.size()!=2)||y.size()!=x.size()||
       (fs!=44100&&fs!=48000&&fs!=88200&&fs!=96000&&fs!=176400&&fs!=192000)||
       region.channel>=x.size()||region.begin<0||region.end<=region.begin||
       (region.polarity!=DeclipH10Polarity::positive&&region.polarity!=DeclipH10Polarity::negative)||
       !nonnegative(limits.component_peak)||!nonnegative(limits.component_ms)||!nonnegative(limits.global_peak))return {};
    const auto frames=x.front().size();
    if(!frames||frames>tap_pair_sample_cap/(2*x.size())||
       static_cast<std::uint64_t>(region.end)>frames)return {};
    const auto begin=static_cast<std::size_t>(region.begin),end=static_cast<std::size_t>(region.end);
    const auto length=end-begin;
    if(length>region_cap||z.size()!=length||latent_size!=length||scope.size()>component_cap||
       !denominator||denominator>(std::uint64_t{1}<<21))return {};
    for(std::size_t j=0;j<scope.size();++j){
        if(stopped(cancellation)||scope[j].start<begin||scope[j].start>=scope[j].end||
           scope[j].end>end||(j&&scope[j-1].end>=scope[j].start))return {};
    }
    for(std::size_t ch=0;ch<x.size();++ch){
        if(x[ch].size()!=frames||y[ch].size()!=frames)return {};
        std::size_t component=0;
        for(std::size_t i=0;i<frames;++i){
            if(stopped(cancellation)||!finite_pcm(x[ch][i])||!finite_pcm(y[ch][i]))return {};
            while(component<scope.size()&&i>=scope[component].end)++component;
            const bool written=ch==region.channel&&component<scope.size()&&i>=scope[component].start;
            const double expected=written?z[i-begin]:x[ch][i];
            if(std::bit_cast<std::uint64_t>(y[ch][i])!=std::bit_cast<std::uint64_t>(expected))return {};
        }
    }
    const auto pbound=impact::delta(0.,limits.component_peak);
    const auto gbound=impact::delta(0.,limits.global_peak);
    if(!pbound||!gbound)return {};
    try{
        DeclipPostfitResult out{};
        ScoreAccumulator full,actual;
        full.denominator=denominator;actual.denominator=denominator;
        out.components.reserve(scope.size());
        for(std::size_t i=0;i<length;++i){
            if(stopped(cancellation)||!finite_pcm(z[i]))return {};
            const auto bounds=bounds_at(i);
            if(!bounds||declip_evidence_detail::compare(bounds->lo,bounds->hi)>0||!full.add(x[region.channel][begin+i],z[i],*bounds,region.polarity))return {};
        }
        out.full=full.finish();
        out.impact_pass=true;
        for(const auto part:scope){
            if(stopped(cancellation))return {};
            DeclipPostfitComponent row{part,{},{},{},false,false};
            ScoreAccumulator score;
            score.denominator=denominator;
            const auto mbound=impact::mean_square_bound(limits.component_ms,part.end-part.start);
            if(!mbound)return {};
            for(std::size_t i=part.start;i<part.end;++i){
                if(stopped(cancellation))return {};
                const auto a=x[region.channel][i],b=y[region.channel][i];
                const auto bounds=bounds_at(i-begin);
                if(!bounds||!actual.add(a,b,*bounds,region.polarity)||!score.add(a,b,*bounds,region.polarity))return {};
                const auto d=impact::delta(a,b);
                if(!d||!impact::add_product(row.square_sum,*d,*d))return {};
                if(impact::compare(*d,impact::Units{})>0)++out.numerical_changes;
                if(std::bit_cast<std::uint64_t>(a)!=std::bit_cast<std::uint64_t>(b))++out.bit_changes;
                if(impact::compare(*d,row.peak)>0)row.peak=*d;
            }
            row.score=score.finish();
            row.peak_pass=impact::compare(row.peak,*pbound)<=0;
            row.ms_pass=impact::compare(row.square_sum,*mbound)<=0;
            out.impact_pass=out.impact_pass&&row.peak_pass&&row.ms_pass;
            if(impact::compare(row.peak,out.global_peak)>0)out.global_peak=row.peak;
            out.components.push_back(std::move(row));
        }
        out.actual=actual.finish();
        out.global_peak_pass=impact::compare(out.global_peak,*gbound)<=0;
        out.impact_pass=out.impact_pass&&out.global_peak_pass;
        if(stopped(cancellation))return {};
        return out;
    }catch(...){return {};}
}
// Binary64 endpoint API retains its original exact dyadic units.
[[nodiscard]] inline std::optional<DeclipPostfitResult> declip_cb1_cb2_reference(
    std::span<const std::span<const double>> x,std::span<const std::span<const double>> y,
    std::uint64_t fs,DeclipH10Region region,std::span<const double> z,
    std::span<const DeclipEvidenceInterval> latent,std::span<const DeclipReferenceInterval> scope,
    DeclipPostfitImpactLimits limits,std::size_t region_cap,std::size_t tap_pair_sample_cap,
    std::size_t component_cap,const std::atomic<bool>* cancellation=nullptr){
    return declip_cb1_cb2_exact_reference(x,y,fs,region,z,latent.size(),1,
        [&](std::size_t i){return declip_evidence_detail::exact(latent[i]);},
        scope,limits,region_cap,tap_pair_sample_cap,component_cap,cancellation);
}
// CC1 exact outer-box endpoints retain their common denominator all the
// way through CB1. This is still supplied conditional evidence, not an
// authenticated statement that the prefit and postfit taps are identical.
[[nodiscard]] inline std::optional<DeclipPostfitResult> declip_cb1_cb2_context_reference(
    std::span<const std::span<const double>> x,std::span<const std::span<const double>> y,
    std::uint64_t fs,DeclipH10Region region,std::span<const double> z,
    const DeclipContextEnvelope& latent,std::span<const DeclipReferenceInterval> scope,
    DeclipPostfitImpactLimits limits,std::size_t region_cap,std::size_t tap_pair_sample_cap,
    std::size_t component_cap,const std::atomic<bool>* cancellation=nullptr){
    if(latent.bounds.empty()||latent.bounds.size()>((std::size_t{1}<<20)-1)||
       latent.denominator!=2*(latent.bounds.size()+1))return {};
    return declip_cb1_cb2_exact_reference(x,y,fs,region,z,latent.bounds.size(),latent.denominator,
        [&](std::size_t i)->std::optional<declip_postfit_detail::Interval>{
            return declip_postfit_detail::Interval{latent.bounds[i].first,latent.bounds[i].second};},
        scope,limits,region_cap,tap_pair_sample_cap,component_cap,cancellation);
}
// CB2 prospective review: the caller independently supplies actual
// positive prefit R11/H11a authority and actual current policy. CC2
// conditional prerequisite readiness is not a substitute. No route fallback.
enum class DeclipPostfitRoute { certified,explicit_intent };
enum class DeclipPostfitRisk { low,bounded,unknown,high };
enum class DeclipPostfitReview { withhold,no_candidate,abstain,review_required };
struct DeclipPostfitPremises final {
    bool complete,current,exact_binding,cancelled;
    bool actual_prefit_positive,actual_private_render_authorized,review_authorized;
    DeclipEvidenceGate full_region_guards,scope_projection,actual_verification,local_risk,impact;
    DeclipPostfitRisk risk;
    DeclipEvidenceGate benefit_evidence;
    bool contrary_evidence,exact_candidate_intent;
};
[[nodiscard]] inline DeclipPostfitReview declip_cb2_review_reference(
    const DeclipPostfitResult& result,DeclipPostfitRoute route,
    const DeclipPostfitPremises& p)noexcept{
    using State=DeclipPostfitReview;
    using Gate=DeclipEvidenceGate;
    using Risk=DeclipPostfitRisk;
    if(!p.complete||!p.current||!p.exact_binding||p.cancelled||
       (route!=DeclipPostfitRoute::certified&&route!=DeclipPostfitRoute::explicit_intent))return State::withhold;
    if(!p.actual_prefit_positive||!p.actual_private_render_authorized||!p.review_authorized)return State::abstain;
    for(const auto g:{p.full_region_guards,p.scope_projection,p.actual_verification,p.local_risk,p.impact})
        if(g!=Gate::pass)return State::abstain;
    if(!result.impact_pass||(p.risk!=Risk::low&&p.risk!=Risk::bounded)||
       p.contrary_evidence||!declip_evidence_detail::valid_gate(p.benefit_evidence)||
       p.benefit_evidence==Gate::fail)return State::abstain;
    if(!result.numerical_changes||result.components.empty())return State::no_candidate;
    if(p.benefit_evidence==Gate::pass&&declip_postfit_detail::positive(result.actual.lower))
        return State::abstain;
    if(route==DeclipPostfitRoute::certified){
        if(p.benefit_evidence!=Gate::pass||!result.actual.upper.negative||
           dehum_impact_exact_detail::compare(result.actual.upper.magnitude,
               dehum_impact_exact_detail::Energy{})==0)return State::abstain;
    }else if(!p.exact_candidate_intent)return State::abstain;
    return State::review_required;
}

// Re-evaluate the exact supplied x/y/z and scope before making a private
// common-gain crop. Whole R available including all affected components;
// no preview-only verification, independent gain, playback or consent.
// The reused low-level projection is mathematical, not device safety.
[[nodiscard]] inline std::optional<DehumReferenceAudition> declip_cb2_audition_reference(
    std::span<const std::span<const double>> x,std::span<const std::span<const double>> y,
    std::uint64_t fs,DeclipH10Region region,std::span<const double> z,
    std::span<const DeclipEvidenceInterval> latent,std::span<const DeclipReferenceInterval> scope,
    DeclipPostfitImpactLimits limits,std::size_t region_cap,std::size_t tap_pair_sample_cap,
    std::size_t component_cap,DeclipPostfitRoute route,const DeclipPostfitPremises& premises,
    std::size_t left_context,std::size_t right_context,double common_gain,
    std::size_t projection_cap,const std::atomic<bool>* cancellation=nullptr){
    const auto result=declip_cb1_cb2_reference(x,y,fs,region,z,latent,scope,limits,
        region_cap,tap_pair_sample_cap,component_cap,cancellation);
    if(!result||declip_cb2_review_reference(*result,route,premises)!=DeclipPostfitReview::review_required||
       declip_evidence_detail::stopped(cancellation))return {};
    const auto begin=static_cast<std::size_t>(region.begin),end=static_cast<std::size_t>(region.end);
    const auto lo=left_context>begin?std::size_t{0}:begin-left_context;
    const auto hi=right_context>x.front().size()-end?x.front().size():end+right_context;
    if(hi-lo>projection_cap/(2*x.size()))return {};
    return dehum_reference_audition(x,y,fs,begin,end,left_context,right_context,
        common_gain,true,tap_pair_sample_cap,cancellation);
}
} // namespace rgsml::dsp::internal
