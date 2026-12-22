#pragma once
#include "rp_dc_o2_pair_readback.hpp"
#include "rp_dc_o2_review_contract.hpp"

namespace rgsml::app::internal {
// Ratified O2-P1, exact actual-delta math; this is a non-issuing numerical
// evaluator, NOT a provider. The caller must independently authenticate
// evidence and bind it to the current exact pair before supplying PASS.
struct RpDcO2P1Policy final {
    using C=RpDcO2ReviewContract;
    using G=C::Gate;
    using R=C::Risk;
    using B=C::Benefit;
    using I=RpDcO2Dyadic;
    struct Premise final {G gate{G::unknown};double lower{},upper{};};
    struct ChannelResult final {
        G impact{G::unknown},evidence{G::unknown},risk_gate{G::unknown};
        R risk{R::unknown};
        bool bound_available{};
        I lower{},upper{},local_upper{};
    };
    struct PairResult final {
        G impact{G::unknown},evidence{G::unknown},risk_gate{G::unknown};
        R risk{R::unknown};
        B benefit{B::unavailable};
        bool global_bound_available{},channel_veto{},global_veto{};
        I lower{},upper{};
        std::array<ChannelResult,2> channel{};
    };
    static I peak_budget(){return I::shifted(1U,1067U);}
    static I ms_budget(){return I::shifted(1U,2134U);}
    static I local_budget(){return I::shifted(1U,2128U);}
    static I quadratic(const I& d,const I& b){return d*d+I::shifted(2U)*b*d;}
    [[nodiscard]] static ChannelResult assess_channel(const RpDcO2PairReadback::Channel& a,
        const Premise& p){
        ChannelResult r;
        if(!a.frames)return r;
        const auto peak=std::max(a.minimum_delta.abs(),a.maximum_delta.abs());
        r.impact=peak<=peak_budget()&&a.squares<=ms_budget()*I::shifted(a.frames)?G::pass:G::fail;
        if(p.gate!=G::unknown&&p.gate!=G::pass&&p.gate!=G::fail){r.evidence=G::fail;return r;}
        if(p.gate==G::fail){r.evidence=G::fail;return r;}
        I l,u;
        if(p.gate==G::pass){
            if(!std::isfinite(p.lower)||!std::isfinite(p.upper)){r.evidence=G::fail;return r;}
            l=I::units(p.lower);u=I::units(p.upper);
            if(l>u){r.evidence=G::fail;return r;}
        }
        if(!a.numeric_changes){
            r.evidence=r.risk_gate=G::pass;r.risk=R::low;r.bound_available=true;return r;
        }
        if(p.gate!=G::pass)return r;
        r.evidence=G::pass;r.bound_available=true;
        const auto twiceSum=I::shifted(2U)*a.sum;
        const auto v=a.squares+l*twiceSum,w=a.squares+u*twiceSum;
        r.lower=std::min(v,w);r.upper=std::max(v,w);
        r.local_upper=std::max({quadratic(a.minimum_delta,l),quadratic(a.minimum_delta,u),
            quadratic(a.maximum_delta,l),quadratic(a.maximum_delta,u)});
        if(r.lower>I{}||r.local_upper>local_budget()){
            r.risk_gate=G::fail;r.risk=R::unbounded;
        }else{r.risk_gate=G::pass;r.risk=r.local_upper<=I{}?R::low:R::bounded;}
        return r;
    }
    [[nodiscard]] static PairResult assess(const RpDcO2PairReadback& pair,
        std::size_t channels,std::uint64_t frames,const std::array<Premise,2>& evidence)noexcept{
        PairResult r;
        if(!pair.complete(channels,frames))return r;
        try{
            r.impact=r.evidence=r.risk_gate=G::pass;
            r.risk=R::low;r.global_bound_available=true;
            const auto fold=[](G a,G b){
                if(a==G::fail||b==G::fail)return G::fail;
                return a==G::unknown||b==G::unknown?G::unknown:G::pass;
            };
            for(std::size_t c=0;c<channels;++c){
                auto& v=r.channel[c];v=assess_channel(pair.channels()[c],evidence[c]);
                r.impact=fold(r.impact,v.impact);r.evidence=fold(r.evidence,v.evidence);
                r.risk_gate=fold(r.risk_gate,v.risk_gate);
                if(v.bound_available){r.lower+=v.lower;r.upper+=v.upper;r.channel_veto|=v.lower>I{};}
                else r.global_bound_available=false;
                if(v.risk==R::bounded&&r.risk==R::low)r.risk=R::bounded;
            }
            if(r.global_bound_available)r.global_veto=r.lower>I{};
            else {r.lower={};r.upper={};}
            if(r.channel_veto||r.global_veto)r.benefit=B::positive_lower;
            else if(r.global_bound_available)r.benefit=B::lower_not_positive;
            if(r.channel_veto||r.global_veto)r.risk_gate=G::fail;
            if(r.risk_gate==G::fail)r.risk=R::unbounded;
            else if(r.risk_gate==G::unknown)r.risk=R::unknown;
            return r;
        }catch(...){return {};}
    }
};
} // namespace rgsml::app::internal
