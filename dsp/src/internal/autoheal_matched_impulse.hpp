#pragma once
#include "impulse_reference_geometry.hpp"
#include "dehum_reference_impact.hpp"
#include <atomic>
#include <bit>
#include <limits>
#include <cmath>

namespace rgsml::dsp::internal {
// AH-C1 restricted exact aligned counterpart path. The independently
// established affected support and transfer are inputs, not inferred
// from PCM. No tolerance, detector threshold, fit, authority or write.
using MatchedImpulsePlanes=std::span<const std::span<const double>>;
namespace matched_impulse_detail {
inline bool stopped(const std::atomic<bool>* c)noexcept{
    return c&&c->load(std::memory_order_acquire);
}
inline bool same(double a,double b)noexcept{
    return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);
}
inline bool geometry(MatchedImpulsePlanes b,MatchedImpulsePlanes a,
    std::span<const ImpulseReferenceRecord> scope,std::size_t sampleCap,std::size_t recordCap,
    const std::atomic<bool>* c)noexcept{
    if(stopped(c)||(b.size()!=1&&b.size()!=2)||a.size()!=b.size()||b.front().empty()||
       b.front().size()>sampleCap/b.size()||
       b.front().size()>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)())||
       scope.empty()||scope.size()>recordCap)return false;
    const auto n=static_cast<std::int64_t>(b.front().size());
    for(std::size_t ch=0;ch<b.size();++ch)
        if(a[ch].size()!=b.front().size()||b[ch].size()!=b.front().size())return false;
    for(std::size_t i=0;i<scope.size();++i){
        const auto& r=scope[i];
        if(stopped(c)||r.channel>=b.size()||r.begin<0||r.begin>=r.end||r.end>n)return false;
        if(i){const auto& p=scope[i-1];
            if(p.channel>r.channel||(p.channel==r.channel&&p.end>=r.begin))return false;}
    }
    return true;
}
inline bool contains(std::span<const ImpulseReferenceRecord> scope,std::size_t& pos,
    std::size_t ch,std::int64_t i)noexcept{
    while(pos<scope.size()&&(scope[pos].channel<ch||(scope[pos].channel==ch&&scope[pos].end<=i)))++pos;
    return pos<scope.size()&&scope[pos].channel==ch&&scope[pos].begin<=i&&i<scope[pos].end;
}
}
// Derive exact differing runs only within independently authorized
// causal scope. Any other difference (including signed zero) refuses.
// Absence of a proposal is not an authorized unchanged disposition.
[[nodiscard]] inline std::optional<std::vector<ImpulseReferenceRecord>>
matched_impulse_records(MatchedImpulsePlanes b,MatchedImpulsePlanes a,
    std::span<const ImpulseReferenceRecord> scope,std::size_t sampleCap,std::size_t recordCap,
    const std::atomic<bool>* cancel=nullptr){
    using namespace matched_impulse_detail;
    if(!geometry(b,a,scope,sampleCap,recordCap,cancel))return {};
    try{
        std::vector<ImpulseReferenceRecord> out;
        std::size_t pos=0;
        for(std::size_t ch=0;ch<b.size();++ch){
            for(std::size_t i=0;i<b[ch].size();++i){
                if(stopped(cancel)||!std::isfinite(b[ch][i])||!std::isfinite(a[ch][i]))return {};
                if(same(b[ch][i],a[ch][i]))continue;
                const auto n=static_cast<std::int64_t>(i);
                if(b[ch][i]==a[ch][i]||!contains(scope,pos,ch,n))return {};
                if(!out.empty()&&out.back().channel==ch&&out.back().end==n)++out.back().end;
                else{
                    if(out.size()==recordCap)return {};
                    out.push_back({ch,n,n+1});
                }
            }
        }
        if(stopped(cancel)||out.empty())return {};
        return out;
    }catch(...){return {};}
}
struct MatchedImpulseBenefit final {std::size_t improved{},equal{},changed{};};
// Exact absolute distance comparison in binary64 integer units; pointwise
// non-worsening plus actual strict improvement implies strict SSE gain.
// This is a conservative conditional certificate, not a local risk/impact
// policy, audibility, intent review or render/stage authority.
[[nodiscard]] inline std::optional<MatchedImpulseBenefit>
matched_impulse_benefit(MatchedImpulsePlanes b,MatchedImpulsePlanes a,MatchedImpulsePlanes candidate,
    std::span<const ImpulseReferenceRecord> mask,std::size_t sampleCap,std::size_t recordCap,
    const std::atomic<bool>* cancel=nullptr){
    using namespace matched_impulse_detail;
    if(!geometry(b,a,mask,sampleCap,recordCap,cancel)||candidate.size()!=b.size())return {};
    for(std::size_t ch=0;ch<b.size();++ch)if(candidate[ch].size()!=b[ch].size())return {};
    MatchedImpulseBenefit result{};
    std::size_t pos=0;
    for(std::size_t ch=0;ch<b.size();++ch)for(std::size_t i=0;i<b[ch].size();++i){
        const auto x=b[ch][i],r=a[ch][i],y=candidate[ch][i];
        if(stopped(cancel)||!std::isfinite(x)||!std::isfinite(r)||!std::isfinite(y))return {};
        const bool selected=contains(mask,pos,ch,static_cast<std::int64_t>(i));
        if(!selected){
            if(!same(x,y)||!same(x,r))return {};
            continue;
        }
        if(x==r)return {}; // exact derived mask only, not a broad write permit
        if(same(x,y))continue;
        if(x==y)return {}; // signed-zero-only edit not a demonstrated improvement
        const auto before=dehum_impact_exact_detail::delta(r,x);
        const auto after=dehum_impact_exact_detail::delta(r,y);
        if(!before||!after)return {};
        const int cmp=dehum_impact_exact_detail::compare(*after,*before);
        if(cmp>0)return {};
        ++result.changed;
        if(cmp<0)++result.improved;else ++result.equal;
    }
    if(stopped(cancel)||!result.improved)return {};
    return result;
}
}
