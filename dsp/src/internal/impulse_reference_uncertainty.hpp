#pragma once
#include "impulse_reference_score.hpp"

namespace rgsml::dsp::internal {
// IR1 v0.35: uncertain anchor radii independently supplied, not a
// provider or permission to use a known defective anchor in IK fitting.
struct ImpulseUncertainAnchor final {
    std::size_t channel,left,right;
    double curvature,left_radius,right_radius;
    bool anchors_justified,curvature_justified;
};
[[nodiscard]] inline std::optional<ImpulseCleanBox> impulse_ir1_box(
    std::span<const std::span<const double>> tap,
    std::span<const ImpulseUncertainAnchor> anchors,bool common_binding_justified,
    std::size_t coordinate_cap,std::size_t sample_cap,const std::atomic<bool>* cancel=nullptr){
    using namespace impulse_score_detail;
    if(!common_binding_justified||!coordinate_cap||!valid_tap(tap,sample_cap,cancel))return {};
    const auto frames=tap.front().size();
    std::uint64_t denominator=1;
    std::size_t count=0;
    for(std::size_t j=0;j<anchors.size();++j){
        const auto& a=anchors[j];
        const auto k=declip_evidence_detail::sum(a.curvature);
        const auto ra=declip_evidence_detail::sum(a.left_radius);
        const auto rb=declip_evidence_detail::sum(a.right_radius);
        if(stopped(cancel)||a.channel>=tap.size()||a.left>=a.right||a.right>=frames||
           a.right-a.left<2||a.right-a.left>(std::size_t{1}<<20)||
           !k||k->negative||!ra||ra->negative||!rb||rb->negative||
           !a.anchors_justified||!a.curvature_justified)return {};
        if(j){const auto& p=anchors[j-1];
            if(p.channel>a.channel||(p.channel==a.channel&&p.right>a.left+1))return {};
        }
        const auto n=a.right-a.left-1;
        if(n>coordinate_cap-count||!common_denominator(denominator,2*(static_cast<std::uint64_t>(n)+1)))return {};
        count+=n;
    }
    try{
        ImpulseCleanBox out{frames,tap.size(),denominator,{}};
        out.coordinates.reserve(count);
        for(const auto& a:anchors){
            if(stopped(cancel))return {};
            // Exact represented PCM +/- represented radius; no rounded
            // floating-point addition. Reuse CC1 endpoint arithmetic only.
            const auto l=declip_evidence_detail::sum(tap[a.channel][a.left]);
            const auto r=declip_evidence_detail::sum(tap[a.channel][a.right]);
            const auto ra=declip_evidence_detail::sum(a.left_radius);
            const auto rb=declip_evidence_detail::sum(a.right_radius);
            const auto k=declip_evidence_detail::sum(a.curvature);
            if(!l||!r||!ra||!rb||!k)return {};
            const auto ll=arithmetic::add(*l,arithmetic::negate(*ra));
            const auto lu=arithmetic::add(*l,*ra);
            const auto rl=arithmetic::add(*r,arithmetic::negate(*rb));
            const auto ru=arithmetic::add(*r,*rb);
            if(!ll||!lu||!rl||!ru)return {};
            const auto m=static_cast<std::uint64_t>(a.right-a.left);
            for(std::uint64_t i=1;i<m;++i){
                if(stopped(cancel))return {};
                const auto lo=arithmetic::endpoint(*ll,*rl,*k,m,i);
                const auto hi=arithmetic::endpoint(*lu,*ru,arithmetic::negate(*k),m,i);
                if(!lo||!hi||declip_evidence_detail::compare(*lo,*hi)>0)return {};
                out.coordinates.push_back({a.channel,a.left+static_cast<std::size_t>(i),*lo,*hi,2*m});
            }
        }
        if(stopped(cancel)||out.coordinates.size()!=count)return {};
        return out;
    }catch(...){return {};}
}
} // namespace rgsml::dsp::internal
