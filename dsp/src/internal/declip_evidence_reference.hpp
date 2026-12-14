#pragma once
#include "dc_reference_exact_sum.hpp"
#include "rgsml/dsp/declip_h10_geometry.hpp"
#include <atomic>
#include <bit>
#include <cmath>
#include <utility>

namespace rgsml::dsp::internal {
// CE1/CE2 v0.40, private conditional ideal common-rail reference.
// Exact represented binary64 inputs and exact signed x +/- radius.
// No detector, inferred rail, confidence, carrier authority or fit.
struct DeclipEvidenceInterval final { double lower,upper; };
struct DeclipEvidenceSample final {
    DeclipEvidenceInterval latent,observed;
};
enum class DeclipEvidenceStrict { excluded,possible,forced };
enum class DeclipEvidenceGate { fail,unknown,pass };
enum class DeclipEvidenceStatus { invalid,withheld,inconsistent,conditional };
struct DeclipEvidencePremises final {
    DeclipEvidenceGate mechanism,latent,observed,binding,coverage;
};
using DeclipEvidenceUnits=DcReferenceExactSum::SignedUnits;
struct DeclipEvidenceResult final {
    DeclipEvidenceStatus status{DeclipEvidenceStatus::invalid};
    std::optional<std::pair<DeclipEvidenceUnits,DeclipEvidenceUnits>> common_rail;
    std::vector<DeclipEvidenceStrict> samples;
    std::optional<DeclipEvidenceStrict> full_strict;
    std::optional<DeclipEvidencePremises> native_premises;
};
namespace declip_evidence_detail {
using Units=DeclipEvidenceUnits;
struct Interval final {Units lo,hi;};
struct Sample final {Interval latent,observed;};
[[nodiscard]] inline int compare(const Units& a,const Units& b)noexcept{
    if(a.negative!=b.negative)return a.negative?-1:1;
    for(std::size_t i=a.magnitude.size();i>0;--i){
        if(a.magnitude[i-1]!=b.magnitude[i-1]){
            const int order=a.magnitude[i-1]<b.magnitude[i-1]?-1:1;
            return a.negative?-order:order;
        }
    }
    return 0;
}
[[nodiscard]] inline Units low(const Units& a,const Units& b)noexcept{return compare(a,b)<=0?a:b;}
[[nodiscard]] inline Units high(const Units& a,const Units& b)noexcept{return compare(a,b)>=0?a:b;}
[[nodiscard]] inline std::optional<Units> sum(double a,double b=0.)noexcept{
    DcReferenceExactSum s;
    if(!s.add(a,2)||!s.add(b,2))return {};
    return s.sum_units();
}
[[nodiscard]] inline std::optional<Interval> exact(DeclipEvidenceInterval x)noexcept{
    const auto a=sum(x.lower),b=sum(x.upper);
    if(!a||!b||compare(*a,*b)>0)return {};
    return Interval{*a,*b};
}
[[nodiscard]] inline bool valid_gate(DeclipEvidenceGate g)noexcept{
    return g==DeclipEvidenceGate::pass||g==DeclipEvidenceGate::fail||g==DeclipEvidenceGate::unknown;
}
[[nodiscard]] inline bool stopped(const std::atomic<bool>* c)noexcept{
    return c&&c->load(std::memory_order_acquire);
}
// Two passes over immutable supplied intervals; no per-sample exact-unit
// allocation. Only the final compact per-sample classification is retained.
// Malformed data/cancellation must never yield a partial conditional result.
template<class Read>
[[nodiscard]] DeclipEvidenceResult evaluate(std::size_t n,Interval rail,Read read,
    const std::atomic<bool>* cancellation){
    using Status=DeclipEvidenceStatus;
    using Strict=DeclipEvidenceStrict;
    DeclipEvidenceResult out;
    const Units zero{};
    if(!n||compare(rail.lo,zero)<=0||compare(rail.lo,rail.hi)>0)return out;
    auto a=rail.lo,b=rail.hi;
    bool impossible=false;
    for(std::size_t i=0;i<n;++i){
        if(stopped(cancellation))return {};
        const auto row=read(i);
        if(!row||compare(row->latent.lo,row->latent.hi)>0||
           compare(row->observed.lo,zero)<=0||
           compare(row->observed.lo,row->observed.hi)>0)return {};
        const auto& l=row->latent.lo;const auto& u=row->latent.hi;
        const auto& w=row->observed.lo;const auto& z=row->observed.hi;
        a=high(a,w);
        if(compare(l,z)>0)b=low(b,z);
        impossible=impossible||compare(u,w)<0;
    }
    if(stopped(cancellation))return {};
    if(impossible||compare(a,b)>0){out.status=Status::inconsistent;return out;}
    out.samples.reserve(n);
    bool all_forced=true,full_possible=true;
    for(std::size_t i=0;i<n;++i){
        if(stopped(cancellation))return {};
        const auto row=read(i);
        if(!row)return {};
        const auto& l=row->latent.lo;const auto& u=row->latent.hi;
        const auto& w=row->observed.lo;const auto& z=row->observed.hi;
        const auto q=high(a,w);
        const bool strict=compare(q,low(b,z))<=0&&compare(q,u)<0;
        const bool nonstrict=compare(high(l,w),low(low(u,z),b))<=0;
        if(!strict&&!nonstrict)return {}; // inconsistent internal witness
        const auto state=!strict?Strict::excluded:nonstrict?Strict::possible:Strict::forced;
        out.samples.push_back(state);
        all_forced=all_forced&&state==Strict::forced;
        full_possible=full_possible&&compare(a,low(b,z))<=0&&compare(a,u)<0;
    }
    if(stopped(cancellation))return {};
    out.common_rail=std::pair{a,b};
    out.full_strict=all_forced?Strict::forced:full_possible?Strict::possible:Strict::excluded;
    out.status=Status::conditional;
    return out;
}
} // namespace declip_evidence_detail

[[nodiscard]] inline DeclipEvidenceResult declip_ce1_reference(
    std::span<const DeclipEvidenceSample> rows,DeclipEvidenceInterval rail,
    std::size_t region_cap,const std::atomic<bool>* cancellation=nullptr){
    using namespace declip_evidence_detail;
    if(rows.empty()||rows.size()>region_cap||stopped(cancellation))return {};
    const auto r=exact(rail);
    if(!r)return {};
    return evaluate(rows.size(),*r,[&](std::size_t i)->std::optional<Sample>{
        const auto l=exact(rows[i].latent),v=exact(rows[i].observed);
        if(!l||!v)return {};
        return Sample{*l,*v};
    },cancellation);
}

// CE2 validates the entire finite native tap, not just a chosen subset.
// Bounds are already in signed polarity coordinates; radius is in FS.
// Full original R is explicit and untrimmed. This helper cannot certify
// that supplied bounds, region, polarity or mechanism are independently true.
[[nodiscard]] inline DeclipEvidenceResult declip_ce2_native_reference(
    std::span<const std::span<const double>> tap,std::uint64_t fs,DeclipH10Region region,
    std::span<const DeclipEvidenceInterval> latent,std::span<const double> radii,
    DeclipEvidenceInterval rail,DeclipEvidencePremises premises,
    std::size_t region_cap,std::size_t tap_sample_cap,
    const std::atomic<bool>* cancellation=nullptr){
    using namespace declip_evidence_detail;
    if(stopped(cancellation)||(tap.size()!=1&&tap.size()!=2)||
       (fs!=44100&&fs!=48000&&fs!=88200&&fs!=96000&&fs!=176400&&fs!=192000)||
       region.channel>=tap.size()||region.begin<0||region.end<=region.begin||
       (region.polarity!=DeclipH10Polarity::positive&&region.polarity!=DeclipH10Polarity::negative))return {};
    const auto frames=tap.front().size();
    if(frames==0||frames>tap_sample_cap/tap.size()||
       static_cast<std::uint64_t>(region.end)>frames)return {};
    const auto n=static_cast<std::size_t>(region.end-region.begin);
    if(n>region_cap||latent.size()!=n||radii.size()!=n)return {};
    for(const auto plane:tap){
        if(plane.size()!=frames)return {};
        for(const auto v:plane){
            // Exact binary64 finite check; no arithmetic or per-frame sum.
            if(stopped(cancellation)||((std::bit_cast<std::uint64_t>(v)>>52)&0x7ffU)==0x7ffU)return {};
        }
    }
    const auto r=exact(rail);
    if(!r||compare(r->lo,Units{})<=0)return {};
    bool all_pass=true;
    for(const auto g:{premises.mechanism,premises.latent,premises.observed,premises.binding,premises.coverage}){
        if(!valid_gate(g))return {};
        all_pass=all_pass&&g==DeclipEvidenceGate::pass;
    }
    const auto read=[&](std::size_t i)->std::optional<Sample>{
        const auto l=exact(latent[i]);
        const auto radius=sum(radii[i]);
        if(!l||!radius||compare(*radius,Units{})<0)return {};
        const double x=tap[region.channel][static_cast<std::size_t>(region.begin)+i];
        // Negate by sign bit to avoid any floating-point rounding or FTZ.
        const auto negate=[](double v){return std::bit_cast<double>(
            std::bit_cast<std::uint64_t>(v)^(std::uint64_t{1}<<63));};
        const auto signed_x=region.polarity==DeclipH10Polarity::negative?negate(x):x;
        const auto lo=sum(signed_x,negate(radii[i])),hi=sum(signed_x,radii[i]);
        if(!lo||!hi||compare(*lo,Units{})<=0)return {};
        return Sample{*l,Interval{*lo,*hi}};
    };
    if(!all_pass){
        // Validate provided geometry and numerical records even when evidence
        // is withheld; never compute or publish conditional strict evidence.
        for(std::size_t i=0;i<n;++i)if(stopped(cancellation)||!read(i))return {};
        DeclipEvidenceResult out;
        if(stopped(cancellation))return {};
        out.status=DeclipEvidenceStatus::withheld;
        out.native_premises=premises;
        return out;
    }
    auto out=evaluate(n,*r,read,cancellation);
    if(out.status!=DeclipEvidenceStatus::invalid)out.native_premises=premises;
    return out;
}
} // namespace rgsml::dsp::internal
