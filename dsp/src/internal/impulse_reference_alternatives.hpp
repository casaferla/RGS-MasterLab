#pragma once
#include "impulse_reference_hypotheses.hpp"
#include "impulse_reference_kernel.hpp"
#include <tuple>

namespace rgsml::dsp::internal {
// IM1 v0.33: finite private alternatives only; never a write mask.
// Trusted structured same-tap premises are symbolic, not authenticated.
struct ImpulseAlternativeCaps final {std::size_t additional,dp_cells,sets,plans;};
struct ImpulseAlternativeReason final {
    ImpulseCurvatureState curvature;
    bool write_protected,endpoint_protected,known_overlap,outside_domain;
    bool admitted;
};
struct ImpulseAlternativePlan final {
    std::size_t frames,channels,dp_cells,expanded_plans;
    bool singleton_record;
    std::vector<ImpulseAlternativeReason> reasons;
    std::vector<ImpulseHypothesisCoordinate> coordinates;
    std::vector<ImpulseReferenceRecord> known;
    std::vector<ImpulseReferenceDomain> domains;
    std::vector<ImpulseReferenceParameters> grid;
    std::vector<std::vector<std::size_t>> alternatives; // original IH ordinals, nonempty
};
namespace impulse_alternative_detail {
using impulse_chord_detail::stopped;
inline auto key(const ImpulseReferenceParameters& p)noexcept{
    return std::tie(p.order,p.ridge_relative,p.rcond,p.min_training_rows,p.min_flank,
        p.max_record,p.max_component,p.sweep_budget,p.matrix_element_cap);
}
inline bool valid(const ImpulseReferenceParameters& p,bool singleton)noexcept{
    return p.singleton_record==singleton&&p.order>0&&p.min_training_rows>=p.order&&
        p.min_flank>=p.order&&p.max_record>0&&p.max_component>=p.max_record&&
        std::isfinite(p.ridge_relative)&&p.ridge_relative>0.&&std::isfinite(p.rcond)&&
        p.rcond>0.&&p.rcond<1.&&p.sweep_budget&&p.matrix_element_cap;
}
inline bool compatible(const ImpulseHypothesisCoordinate& a,const ImpulseHypothesisCoordinate& b)noexcept{
    return a.channel<b.channel||(a.channel==b.channel&&a.end<=b.begin);
}
inline bool overlap(const ImpulseHypothesisCoordinate& h,const ImpulseReferenceRecord& r)noexcept{
    return h.channel==r.channel&&h.begin<static_cast<std::uint64_t>(r.end)&&
        static_cast<std::uint64_t>(r.begin)<h.end;
}
}
[[nodiscard]] inline std::optional<ImpulseAlternativePlan> impulse_im1_reference(
    const ImpulseHypothesisBank& bank,std::span<const ImpulseCurvatureState> curvature,
    std::span<const ImpulseProtectionFlag> protection,
    std::span<const ImpulseReferenceRecord> known,std::span<const ImpulseReferenceDomain> domains,
    std::span<const ImpulseReferenceParameters> grid,bool singleton,bool same_tap_justified,
    ImpulseAlternativeCaps caps,const std::atomic<bool>* cancel=nullptr){
    using namespace impulse_alternative_detail;
    using State=ImpulseCurvatureState;
    constexpr auto max=(std::numeric_limits<std::size_t>::max)();
    if(stopped(cancel)||!same_tap_justified||!bank.frames||
       bank.frames>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)())||
       (bank.channels!=1&&bank.channels!=2)||curvature.size()!=bank.rows.size()||
       protection.size()!=bank.rows.size()||grid.empty()||!caps.additional||!caps.dp_cells||
       !caps.sets||!caps.plans)return {};
    for(std::size_t j=0;j<grid.size();++j)
        if(stopped(cancel)||!valid(grid[j],singleton)||(j&&!(key(grid[j-1])<key(grid[j]))))return {};
    try{
        const std::vector<std::uint8_t> none(known.size(),0);
        const auto& p=grid.front();
        if(!impulse_reference_components(static_cast<std::int64_t>(bank.frames),bank.channels,
            known,domains,none,p.order,p.min_flank,p.max_record,p.max_component,singleton))return {};
        ImpulseAlternativePlan out{bank.frames,bank.channels,0,0,singleton,{},{},{},{},{},{}};
        out.known.assign(known.begin(),known.end());
        out.domains.assign(domains.begin(),domains.end());
        out.grid.assign(grid.begin(),grid.end());
        std::vector<std::size_t> admitted;
        std::size_t terms=0;
        for(std::size_t j=0;j<bank.rows.size();++j){
            if(stopped(cancel))return {};
            const auto& row=bank.rows[j];const auto& h=row.coordinate;
            if(h.channel>=bank.channels||!h.begin||h.begin>=h.end||h.end>=bank.frames||
               row.observation.hypothesis.begin!=h.begin||row.observation.hypothesis.end!=h.end||
               h.end-h.begin>max-terms)return {};
            terms+=h.end-h.begin;
            if(j){
                const auto& v=bank.rows[j-1].coordinate;
                if(!(std::tie(v.channel,v.support,v.begin,v.end)<std::tie(h.channel,h.support,h.begin,h.end))||
                   (v.channel==h.channel&&v.begin>h.begin))return {};
            }
            const auto c=curvature[j];const auto f=protection[j];
            if((c!=State::unavailable&&c!=State::not_excluded&&c!=State::incompatible)||
                f.eligible_for_private_projection!=(!f.write_overlap&&!f.endpoint_overlap))return {};
            bool known_overlap=false,in_domain=false;
            for(const auto& r:known)known_overlap=known_overlap||overlap(h,r);
            for(const auto& d:domains)in_domain=in_domain||(d.channel==h.channel&&
                static_cast<std::uint64_t>(d.begin)<=h.begin&&h.end<=static_cast<std::uint64_t>(d.end));
            const bool ok=c==State::incompatible&&f.eligible_for_private_projection&&!known_overlap&&in_domain;
            out.coordinates.push_back(h);
            out.reasons.push_back({c,f.write_overlap,f.endpoint_overlap,known_overlap,!in_domain,ok});
            if(ok)admitted.push_back(j);
        }
        if(terms!=bank.residual_terms)return {};
        const auto n=admitted.size(),kmax=caps.additional;
        if(n==max||kmax==max||(n+1)>caps.dp_cells/(kmax+1))return {};
        const auto stride=kmax+1;
        out.dp_cells=(n+1)*stride;
        std::vector<std::size_t> next(n),dp(out.dp_cells,0);
        for(std::size_t i=0;i<n;++i){
            if(stopped(cancel))return {};
            auto j=i+1;
            while(j<n&&!compatible(out.coordinates[admitted[i]],out.coordinates[admitted[j]])){
                if(stopped(cancel))return {};
                ++j;
            }
            next[i]=j;
        }
        const auto cell=[&](std::size_t i,std::size_t k)->std::size_t&{return dp[i*stride+k];};
        for(std::size_t i=0;i<=n;++i)cell(i,0)=1;
        for(std::size_t i=n;i>0;){
            --i;
            for(std::size_t k=1;k<=kmax;++k){
                if(stopped(cancel))return {};
                const auto a=cell(i+1,k),b=cell(next[i],k-1);
                if(a>caps.sets||b>caps.sets-a)return {};
                cell(i,k)=a+b;
            }
        }
        std::size_t count=0;
        for(std::size_t k=1;k<=kmax;++k){
            const auto c=cell(0,k);
            if(c>caps.sets-count)return {};
            count+=c;
        }
        if(count>caps.plans/grid.size())return {};
        out.expanded_plans=count*grid.size();
        out.alternatives.reserve(count);
        // Iterative DFS, cardinality then lexicographic original ordinal.
        // DP counts prune dead suffixes; no recursion or truncation.
        for(std::size_t k=1;k<=kmax;++k){
            if(stopped(cancel))return {};
            if(!cell(0,k))continue;
            std::vector<std::size_t> path,cursor{0};
            while(!cursor.empty()){
                if(stopped(cancel))return {};
                if(path.size()==k){
                    std::vector<std::size_t> ordinals;
                    ordinals.reserve(k);
                    for(auto i:path)ordinals.push_back(admitted[i]);
                    out.alternatives.push_back(std::move(ordinals));
                    cursor.pop_back();path.pop_back();continue;
                }
                auto& i=cursor.back();
                const auto remaining=k-path.size();
                if(i==n||!cell(i,remaining)){
                    cursor.pop_back();if(!path.empty())path.pop_back();continue;
                }
                const auto chosen=i++;
                if(!cell(next[chosen],remaining-1))continue;
                path.push_back(chosen);cursor.push_back(next[chosen]);
            }
        }
        if(stopped(cancel)||out.alternatives.size()!=count)return {};
        return out;
    }catch(...){return {};}
}
} // namespace rgsml::dsp::internal
