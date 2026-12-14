#pragma once
#include "declip_evidence_reference.hpp"
#include <algorithm>
#include <array>
#include <limits>

namespace rgsml::dsp::internal {
// CC1 v0.41 private exact rational outer envelope. Bounds are signed
// polarity coordinates. Numerators are in binary64 quantum 2^-1074
// units divided by the explicit common denominator; never rounded inward.
// Not a joint feasibility proof, detector, actual provider or fit authority.
struct DeclipContextEnvelope final {
    std::uint64_t denominator{};
    std::vector<std::pair<DeclipEvidenceUnits,DeclipEvidenceUnits>> bounds;
};
namespace declip_context_detail {
using namespace declip_evidence_detail;
using Magnitude=DcReferenceExactSum::Magnitude;
[[nodiscard]] inline int magnitude_order(const Magnitude& a,const Magnitude& b)noexcept{
    for(std::size_t j=a.size();j>0;--j)
        if(a[j-1]!=b[j-1])return a[j-1]<b[j-1]?-1:1;
    return 0;
}
[[nodiscard]] inline bool zero(const Magnitude& a)noexcept{
    return std::all_of(a.begin(),a.end(),[](auto limb){return limb==0;});
}
[[nodiscard]] inline Units negate(Units a)noexcept{
    if(!zero(a.magnitude))a.negative=!a.negative;
    return a;
}
[[nodiscard]] inline std::optional<Units> add(Units a,const Units& b)noexcept{
    if(a.negative==b.negative){
        std::uint64_t carry=0;
        for(std::size_t j=0;j<a.magnitude.size();++j){
            const auto v=a.magnitude[j]+b.magnitude[j];
            const auto next=v+carry;
            carry=(v<a.magnitude[j]||next<v)?1U:0U;
            a.magnitude[j]=next;
        }
        if(carry)return {};
        return a;
    }
    const int order=magnitude_order(a.magnitude,b.magnitude);
    if(order==0)return Units{};
    const auto& larger=order>0?a:b;
    const auto& smaller=order>0?b:a;
    Units result{larger.negative,{}};
    std::uint64_t borrow=0;
    for(std::size_t j=0;j<result.magnitude.size();++j){
        const auto v=larger.magnitude[j]-smaller.magnitude[j];
        result.magnitude[j]=v-borrow;
        borrow=(larger.magnitude[j]<smaller.magnitude[j]||v<borrow)?1U:0U;
    }
    return result;
}
[[nodiscard]] inline std::optional<Units> scale(Units x,std::uint64_t k)noexcept{
    Units result{};
    while(k){
        if(k&1U){
            auto next=add(result,x);
            if(!next)return {};
            result=*next;
        }
        k>>=1;
        if(k){
            auto next=add(x,x);
            if(!next)return {};
            x=*next;
        }
    }
    return result;
}
[[nodiscard]] inline std::optional<Units> endpoint(
    const Units& left,const Units& right,const Units& curvature,
    std::uint64_t m,std::uint64_t i)noexcept{
    const auto l=scale(left,2*(m-i)),r=scale(right,2*i);
    const auto bend=scale(curvature,m*i*(m-i));
    if(!l||!r||!bend)return {};
    const auto linear=add(*l,*r);
    if(!linear)return {};
    return add(*linear,negate(*bend));
}
[[nodiscard]] inline std::optional<DeclipContextEnvelope> envelope(
    std::size_t length,Interval left,Interval right,Interval curvature,
    std::size_t cap,const std::atomic<bool>* cancellation){
    // Explicit engineering representability limit (not H11 duration).
    // m <= 2^20: m*i*(m-i) < 2^60 and 34 limbs suffice for
    // all finite binary64 endpoints and their exact two-term anchor sums.
    constexpr std::size_t max_length=(std::size_t{1}<<20)-1;
    if(!length||length>cap||length>max_length||stopped(cancellation)||
       compare(left.lo,left.hi)>0||compare(right.lo,right.hi)>0||
       compare(curvature.lo,curvature.hi)>0)return {};
    const auto m=static_cast<std::uint64_t>(length)+1;
    try{
        DeclipContextEnvelope out{2*m,{}};
        out.bounds.reserve(length);
        for(std::uint64_t i=1;i<m;++i){
            if(stopped(cancellation))return {};
            const auto lo=endpoint(left.lo,right.lo,curvature.hi,m,i);
            const auto hi=endpoint(left.hi,right.hi,curvature.lo,m,i);
            if(!lo||!hi||compare(*lo,*hi)>0)return {};
            out.bounds.emplace_back(*lo,*hi);
        }
        if(stopped(cancellation))return {};
        return out;
    }catch(...){return {};}
}
[[nodiscard]] inline std::optional<Interval> signed_anchor(
    double pcm,double radius,DeclipH10Polarity polarity)noexcept{
    const auto rad=sum(radius);
    if(!rad||compare(*rad,Units{})<0)return {};
    const auto flip=[](double x){return std::bit_cast<double>(
        std::bit_cast<std::uint64_t>(x)^(std::uint64_t{1}<<63));};
    const auto x=polarity==DeclipH10Polarity::negative?flip(pcm):pcm;
    const auto lo=sum(x,flip(radius)),hi=sum(x,radius);
    if(!lo||!hi)return {};
    return Interval{*lo,*hi};
}
} // namespace declip_context_detail
[[nodiscard]] inline std::optional<DeclipContextEnvelope> declip_cc1_reference(
    std::size_t length,DeclipEvidenceInterval left,DeclipEvidenceInterval right,
    DeclipEvidenceInterval curvature,std::size_t cap,
    const std::atomic<bool>* cancellation=nullptr){
    using namespace declip_context_detail;
    const auto l=exact(left),r=exact(right),k=exact(curvature);
    if(!l||!r||!k)return {};
    return envelope(length,*l,*r,*k,cap,cancellation);
}

enum class DeclipContextStatus { invalid,unavailable,conditional };
struct DeclipContextPremises final {
    DeclipEvidenceGate anchors,curvature,binding,coverage;
};
struct DeclipNativeContext final {
    DeclipContextStatus status{DeclipContextStatus::invalid};
    std::optional<DeclipContextEnvelope> envelope;
};
// Validate canonical supplied disjoint records, no reordering or merging.
// No known blocker does not establish a clean anchor. The caller must
// independently justify that the observed anchor +/- radius encloses
// the actual latent anchor; no fit or extrapolation supplies that premise.
[[nodiscard]] inline DeclipNativeContext declip_cc1_native_reference(
    std::span<const std::span<const double>> tap,std::uint64_t fs,
    std::span<const DeclipH10Region> records,std::size_t ordinal,std::int64_t context,
    double left_radius,double right_radius,DeclipEvidenceInterval curvature,
    DeclipContextPremises premises,std::size_t region_cap,std::size_t tap_sample_cap,
    std::size_t record_cap,const std::atomic<bool>* cancellation=nullptr){
    using namespace declip_context_detail;
    using Status=DeclipContextStatus;
    if(stopped(cancellation)||(tap.size()!=1&&tap.size()!=2)||
       (fs!=44100&&fs!=48000&&fs!=88200&&fs!=96000&&fs!=176400&&fs!=192000)||
       ordinal>=records.size()||records.size()>record_cap||context<0)return {};
    const auto frames=tap.front().size();
    if(!frames||frames>tap_sample_cap/tap.size()||
       frames>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()))return {};
    for(const auto plane:tap){
        if(plane.size()!=frames)return {};
        for(const auto v:plane)
            if(stopped(cancellation)||((std::bit_cast<std::uint64_t>(v)>>52)&0x7ffU)==0x7ffU)return {};
    }
    for(std::size_t j=0;j<records.size();++j){
        if(stopped(cancellation))return {};
        const auto& r=records[j];
        if(r.channel>=tap.size()||r.begin<0||r.end<=r.begin||
           static_cast<std::uint64_t>(r.end)>frames||
           (r.polarity!=DeclipH10Polarity::positive&&r.polarity!=DeclipH10Polarity::negative))return {};
        if(j&&(records[j-1].channel>r.channel||
           (records[j-1].channel==r.channel&&records[j-1].end>r.begin)))return {};
    }
    const auto& target=records[ordinal];
    const auto n=static_cast<std::size_t>(target.end-target.begin);
    const auto lr=sum(left_radius),rr=sum(right_radius);
    const auto k=exact(curvature);
    if(n>region_cap||n>((std::size_t{1}<<20)-1)||!lr||!rr||!k||
       compare(*lr,Units{})<0||compare(*rr,Units{})<0)return {};
    bool all_pass=true;
    for(const auto g:{premises.anchors,premises.curvature,premises.binding,premises.coverage}){
        if(!valid_gate(g))return {};
        all_pass=all_pass&&g==DeclipEvidenceGate::pass;
    }
    const bool left_blocked=ordinal&&records[ordinal-1].channel==target.channel&&
        records[ordinal-1].end==target.begin;
    const bool right_blocked=ordinal+1<records.size()&&records[ordinal+1].channel==target.channel&&
        records[ordinal+1].begin==target.end;
    if(stopped(cancellation))return {};
    if(!all_pass||context<1||target.begin==0||static_cast<std::uint64_t>(target.end)==frames||
       left_blocked||right_blocked)return {Status::unavailable,{}};
    const auto plane=tap[target.channel];
    const auto l=signed_anchor(plane[static_cast<std::size_t>(target.begin-1)],left_radius,target.polarity);
    const auto r=signed_anchor(plane[static_cast<std::size_t>(target.end)],right_radius,target.polarity);
    if(!l||!r)return {};
    auto result=envelope(n,*l,*r,*k,region_cap,cancellation);
    if(!result||stopped(cancellation))return {};
    return {Status::conditional,std::move(result)};
}

// Same CE1 law, exact common denominator. Rail and observed intervals
// are scaled by the envelope denominator, not converted to binary64.
// Returned rail numerators have this denominator as well.
struct DeclipContextEvidence final {
    std::uint64_t denominator{};
    DeclipEvidenceResult evidence;
};
[[nodiscard]] inline DeclipContextEvidence declip_cc1_ce1_reference(
    const DeclipContextEnvelope& outer,std::span<const DeclipEvidenceInterval> observed,
    DeclipEvidenceInterval rail,std::size_t cap,const std::atomic<bool>* cancellation=nullptr){
    using namespace declip_context_detail;
    if(outer.bounds.empty()||outer.bounds.size()!=observed.size()||
       observed.size()>cap||outer.denominator!=2*(outer.bounds.size()+1)||
       outer.bounds.size()>((std::size_t{1}<<20)-1)||stopped(cancellation))return {};
    const auto scaled=[&](DeclipEvidenceInterval x)->std::optional<Interval>{
        const auto v=exact(x);
        if(!v)return {};
        const auto lo=scale(v->lo,outer.denominator),hi=scale(v->hi,outer.denominator);
        if(!lo||!hi)return {};
        return Interval{*lo,*hi};
    };
    const auto r=scaled(rail);
    if(!r)return {};
    auto evidence=evaluate(observed.size(),*r,[&](std::size_t i)->std::optional<Sample>{
        const auto v=scaled(observed[i]);
        if(!v)return {};
        return Sample{Interval{outer.bounds[i].first,outer.bounds[i].second},*v};
    },cancellation);
    if(evidence.status==DeclipEvidenceStatus::invalid)return {};
    return {outer.denominator,std::move(evidence)};
}
// CC2 v0.41 private non-issuing prerequisite projection. Only the
// reached gate is read; an unavailable prerequisite never authorizes
// dependent assessment, fallback, fitting or any nonzero Amount.
// Combined native CC1/CE2 diagnostic reference. Use the actual signed
// observed samples and exact radii over the same original R. No rounded
// envelope projection; denominator is explicit on the returned receipt.
[[nodiscard]] inline DeclipContextEvidence declip_cc1_ce2_native_reference(
    std::span<const std::span<const double>> tap,std::uint64_t fs,
    std::span<const DeclipH10Region> records,std::size_t ordinal,std::int64_t context,
    double left_radius,double right_radius,DeclipEvidenceInterval curvature,
    DeclipContextPremises context_premises,std::span<const double> observed_radii,
    DeclipEvidenceInterval rail,DeclipEvidencePremises evidence_premises,
    std::size_t region_cap,std::size_t tap_sample_cap,std::size_t record_cap,
    const std::atomic<bool>* cancellation=nullptr){
    using namespace declip_context_detail;
    using Status=DeclipEvidenceStatus;
    auto native=declip_cc1_native_reference(tap,fs,records,ordinal,context,left_radius,right_radius,
        curvature,context_premises,region_cap,tap_sample_cap,record_cap,cancellation);
    if(native.status==DeclipContextStatus::invalid||stopped(cancellation))return {};
    const auto& region=records[ordinal];
    const auto n=static_cast<std::size_t>(region.end-region.begin);
    if(observed_radii.size()!=n)return {};
    const auto r=exact(rail);
    if(!r||compare(r->lo,Units{})<=0)return {};
    bool all_pass=true;
    for(const auto g:{evidence_premises.mechanism,evidence_premises.latent,evidence_premises.observed,
        evidence_premises.binding,evidence_premises.coverage}){
        if(!valid_gate(g))return {};
        all_pass=all_pass&&g==DeclipEvidenceGate::pass;
    }
    const auto observed=[&](std::size_t i)->std::optional<Interval>{
        auto v=signed_anchor(tap[region.channel][static_cast<std::size_t>(region.begin)+i],
            observed_radii[i],region.polarity);
        if(!v||compare(v->lo,Units{})<=0)return {};
        return v;
    };
    if(!all_pass||!native.envelope){
        for(std::size_t i=0;i<n;++i)if(stopped(cancellation)||!observed(i))return {};
        if(stopped(cancellation))return {};
        DeclipEvidenceResult result;
        result.status=Status::withheld;
        result.native_premises=evidence_premises;
        return {0,std::move(result)};
    }
    const auto& env=*native.envelope;
    const auto scaled=[&](const Interval& v)->std::optional<Interval>{
        auto lo=scale(v.lo,env.denominator),hi=scale(v.hi,env.denominator);
        if(!lo||!hi)return {};
        return Interval{*lo,*hi};
    };
    const auto sr=scaled(*r);
    if(!sr)return {};
    auto result=evaluate(n,*sr,[&](std::size_t i)->std::optional<Sample>{
        const auto v=observed(i);
        if(!v)return {};
        const auto sv=scaled(*v);
        if(!sv)return {};
        return Sample{Interval{env.bounds[i].first,env.bounds[i].second},*sv};
    },cancellation);
    if(result.status==Status::invalid)return {};
    result.native_premises=evidence_premises;
    return {env.denominator,std::move(result)};
}

enum class DeclipPrerequisiteStage {
    source_resolution,source_global,dependency,freshness,configuration,carrier,
    authorization,duration,policy,full_strict_evidence,policy_assessment
};
enum class DeclipPrerequisiteStatus {invalid,failed,withheld,validated_neutral,conditional_prerequisites_met};
struct DeclipPrerequisiteInput final {
    std::array<DeclipEvidenceGate,6> preflight;
    bool valid_empty,amount_zero;
    DeclipEvidenceGate authorization,duration,policy;
    DeclipEvidenceGate independent_evidence;
    DeclipEvidenceGate policy_assessment;
};
struct DeclipPrerequisiteResult final {
    DeclipPrerequisiteStatus status{DeclipPrerequisiteStatus::invalid};
    std::optional<DeclipPrerequisiteStage> blocked_at;
};
[[nodiscard]] inline DeclipPrerequisiteResult declip_cc2_prerequisites(
    const DeclipPrerequisiteInput& input,const DeclipEvidenceResult& evidence,
    const std::atomic<bool>* cancellation=nullptr)noexcept{
    using Status=DeclipPrerequisiteStatus;
    using Stage=DeclipPrerequisiteStage;
    using Gate=DeclipEvidenceGate;
    using namespace declip_evidence_detail;
    const auto check=[&](Gate g,Stage stage)->std::optional<DeclipPrerequisiteResult>{
        if(stopped(cancellation)||!valid_gate(g))return DeclipPrerequisiteResult{};
        if(g==Gate::fail)return DeclipPrerequisiteResult{Status::failed,stage};
        if(g==Gate::unknown)return DeclipPrerequisiteResult{Status::withheld,stage};
        return {};
    };
    constexpr std::array<Stage,6> stages{Stage::source_resolution,Stage::source_global,
        Stage::dependency,Stage::freshness,Stage::configuration,Stage::carrier};
    for(std::size_t j=0;j<stages.size();++j)
        if(auto blocked=check(input.preflight[j],stages[j]))return *blocked;
    if(stopped(cancellation))return {};
    if(input.valid_empty||input.amount_zero)return {Status::validated_neutral,{}};
    if(auto blocked=check(input.authorization,Stage::authorization))return *blocked;
    if(auto blocked=check(input.duration,Stage::duration))return *blocked;
    if(auto blocked=check(input.policy,Stage::policy))return *blocked;
    if(auto blocked=check(input.independent_evidence,Stage::full_strict_evidence))return *blocked;
    // Symbolic premises cannot turn a CE1-only receipt into native CE2.
    if(!evidence.native_premises||evidence.status!=DeclipEvidenceStatus::conditional||
       !evidence.full_strict||!evidence.common_rail||evidence.samples.empty())
        return {Status::withheld,Stage::full_strict_evidence};
    const auto& p=*evidence.native_premises;
    for(const auto g:{p.mechanism,p.latent,p.observed,p.binding,p.coverage})
        if(auto blocked=check(g,Stage::full_strict_evidence))return *blocked;
    if(*evidence.full_strict!=DeclipEvidenceStrict::forced||
       !std::all_of(evidence.samples.begin(),evidence.samples.end(),[](auto s){
            return s==DeclipEvidenceStrict::forced;}))
        return {Status::withheld,Stage::full_strict_evidence};
    if(auto blocked=check(input.policy_assessment,Stage::policy_assessment))return *blocked;
    if(stopped(cancellation))return {};
    return {Status::conditional_prerequisites_met,{}};
}
} // namespace rgsml::dsp::internal
