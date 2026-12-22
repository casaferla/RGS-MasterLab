#include "rp_dc_o2_p1_policy.hpp"
#include <iostream>
#include <string>
#include <cstdlib>
#include <chrono>
#include <bit>
using P=rgsml::app::internal::RpDcO2P1Policy;
using C=P::C;using G=P::G;using R=P::R;using I=P::I;
using Pair=rgsml::app::internal::RpDcO2PairReadback;
double val(const std::string& s){return std::bit_cast<double>(std::stoull(s,nullptr,16));}
int sign(const I& v){return v.zero()?0:v.negative()?-1:1;}
bool same_law(double x,double y,double offset){
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(offset)||std::abs(offset)>0.25)return false;
    return std::bit_cast<std::uint64_t>(offset==0?x:x-offset)==std::bit_cast<std::uint64_t>(y);
}
bool check(bool ok){if(!ok)std::cerr<<"AH_O2_P1_NATIVE_AGGREGATE_FAIL\n";return ok;}
int aggregate(){
    using D=C::Disposition;
    constexpr unsigned K=8;
    const std::array<double,K> offs{1./256,1./1024,1./256,1./1024,1./1024,1./64,0,1./256};
    const std::array<double,K> lo{1./256,0,-1./256,0,1./256,1./64,0,1./256},
        hi{1./256,1./1024,-1./256,0,-1./256,1./64,0,1./256};
    const auto make=[&](unsigned i,unsigned j){
        Pair pair;
        for(unsigned c=0;c<2;++c){
            const auto k=c?j:i;
            for(double x:{0.0,k==7?2.0:0.25,-0.25})
                if(!pair.record(c,x,x-offs[k]))std::exit(2);
        }
        return pair;
    };
    const auto premise=[&](unsigned i){return P::Premise{i==3?G::unknown:G::pass,lo[i],hi[i]};};
    const auto route=[](const Pair& pair,const P::PairResult& p,std::size_t channels,
        std::uint64_t n,bool actual,bool current,bool intent,bool authority){
        const auto g=authority?G::pass:G::unknown;
        return C::classify_intent({current,pair.complete(channels,n),pair.numeric_change(),intent,
            pair.p1_monitor_gain(.5,channels,n)},{g,g,g},
            {G::pass,G::pass,actual?G::pass:G::fail,p.risk_gate,p.impact,p.evidence},p.risk,p.benefit);
    };
    unsigned checks=0;
    for(unsigned i=0;i<K;++i)for(unsigned j=0;j<K;++j){
        const auto pair=make(i,j);
        const auto p=P::assess(pair,2,3,{premise(i),premise(j)});
        for(unsigned mask=0;mask<16;++mask){
            const bool actual=mask&1,current=mask&2,intent=mask&4,authority=mask&8;
            const auto fails=[](unsigned k){return k==2||k==4||k==5||k==7;};
            const auto expected=(!actual||!current||!intent||(i==6&&j==6)||fails(i)||fails(j))?
                D::refused:(i==3||j==3||!authority)?D::unresolved:D::prospective_review_required;
            if(!check(route(pair,p,2,3,actual,current,intent,authority)==expected))return 1;
            ++checks;
        }
    }
    Pair mono;
    for(double x:{0.0,.25,-.25})if(!mono.record(0,x,x-offs[0]))return 2;
    const auto p=P::assess(mono,1,3,{premise(0),{}});
    if(!check(route(mono,p,1,3,true,true,true,true)==D::prospective_review_required))return 1;
    ++checks;
    if(!check(route(mono,P::assess(mono,1,4,{premise(0),{}}),1,4,true,true,true,true)==D::refused))return 1;
    ++checks;
    const auto harmful=make(0,2);
    const auto h=P::assess(harmful,2,3,{premise(0),premise(2)});
    if(!check(h.channel_veto&&route(harmful,h,2,3,true,true,true,true)==D::refused))return 1;
    ++checks;
    // Worst finite binary64 sign changes and endpoint products must fit
    // fixed integer capacity. Independent known limit classifications.
    Pair huge;
    const auto max=(std::numeric_limits<double>::max)();
    if(!check(huge.record(0,max,-max)&&huge.record(0,-max,max)))return 1;
    const auto extreme=P::assess(huge,1,2,{{{G::pass,-max,max},{}}});
    if(!check(extreme.impact==G::fail&&extreme.risk_gate==G::fail&&extreme.channel_veto))return 1;
    ++checks;
    std::cout<<"AH_O2_P1_NATIVE_AGGREGATE_PASS checks="<<checks<<'\n';
    return 0;
}
int main(int argc,char**argv){
    if(!rgsml::app::internal::rp_dc_o2_strict_binary64())return 2;
    if(argc==2&&std::string(argv[1])=="aggregate")return aggregate();
    if(argc==2&&std::string(argv[1])=="bench"){
        Pair pair;constexpr std::uint64_t n=441000;
        const auto t=std::chrono::steady_clock::now();
        for(std::uint64_t i=0;i<n;++i){const double x=double(int(i%997)-498)/1024.;
            if(!pair.record(0,x,x-1./256.))return 3;}
        const auto r=P::assess(pair,1,n,{{{G::pass,1./256.,1./256.},{}}});
        std::cout<<"frames="<<n<<" ds="<<int(r.impact)<<" risk="<<int(r.risk)<<" seconds="<<
            std::chrono::duration<double>(std::chrono::steady_clock::now()-t).count()<<'\n';
        return 0;
    }
    std::string label,sl,su,sg,so,sx,sy;int p;unsigned n;
    while(std::cin>>label>>p>>sl>>su>>sg>>so>>n){
        Pair pair;bool law=true,valid=true;const double off=val(so);
        for(unsigned i=0;i<n;++i){
            if(!(std::cin>>sx>>sy))return 3;
            const double x=val(sx),y=val(sy);law&=same_law(x,y,off);
            valid=pair.record(0,x,y)&&valid;
        }
        const auto l=val(sl),u=val(su);
        if(!valid||(n&&p==1&&(!std::isfinite(l)||!std::isfinite(u)))){
            std::cout<<label<<" INVALID\n";continue;
        }
        const auto premise=P::Premise{p<0||p>2?static_cast<G>(255):static_cast<G>(p),l,u};
        const auto r=P::assess_channel(pair.channels()[0],premise);
        std::cout<<label<<' '<<int(r.impact)<<' '<<int(r.evidence)<<' '<<int(r.risk_gate)<<' '<<int(r.risk)<<' '
            <<r.bound_available<<' '<<(r.bound_available?sign(r.lower):0)<<' '
            <<(r.bound_available?sign(r.upper):0)<<' '<<pair.p1_monitor_gain(val(sg),1,n)<<' '
            <<law<<' '<<pair.channels()[0].numeric_changes<<'\n';
    }
}
