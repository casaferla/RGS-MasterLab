#include "rp_dc_o2_review_contract.hpp"
#include "rp_dc_o2_pair_readback.hpp"
#include <cstdlib>
#include <iostream>

using C=rgsml::app::internal::RpDcO2ReviewContract;
using P=rgsml::app::internal::RpDcO2PairReadback;
using G=C::Gate;
using D=C::Disposition;
using R=C::Risk;
using B=C::Benefit;
static unsigned checks=0;
static void check(bool result){
    ++checks;
    if(!result){std::cerr<<"AH_DC_O2_CONTRACT_FAIL "<<checks<<'\n';std::exit(1);}
}
int main(){
    const C::CandidateFacts actual{true,true,true,true,true};
    const C::Authority permitted{G::pass,G::pass,G::pass};
    const C::HardGates passing{G::pass,G::pass,G::pass,G::pass,G::pass,G::pass};
    const std::array<G,3> values{G::unknown,G::pass,G::fail};
    const std::array<R,4> risks{R::unknown,R::low,R::bounded,R::unbounded};
    const std::array<B,3> benefits{B::unavailable,B::lower_not_positive,B::positive_lower};
    check(C::classify_intent(actual,{},{} )==D::unresolved);
    // Independent exhaustive truth table: nine ternary authority/hard
    // gates, four risks and three benefit statuses. No actual provider.
    for(unsigned ordinal=0;ordinal<19683;++ordinal){
        unsigned n=ordinal;
        std::array<G,9> v{};
        unsigned fails=0,passes=0;
        for(auto& gate:v){
            gate=values[n%3];n/=3;
            fails+=gate==G::fail;passes+=gate==G::pass;
        }
        for(const auto risk:risks)for(const auto benefit:benefits){
            const auto expected=(fails||risk==R::unbounded||benefit==B::positive_lower)?D::refused:
                (passes==9&&risk!=R::unknown)?D::prospective_review_required:D::unresolved;
            check(C::classify_intent(actual,{v[0],v[1],v[2]},
                {v[3],v[4],v[5],v[6],v[7],v[8]},risk,benefit)==expected);
        }
    }
    for(unsigned bit=0;bit<5;++bit){
        std::array<bool,5> v{true,true,true,true,true};v[bit]=false;
        check(C::classify_intent({v[0],v[1],v[2],v[3],v[4]},
            permitted,passing,R::low)==D::refused);
    }
    check(C::classify_intent(actual,{static_cast<G>(255),G::pass,G::pass},passing,R::low)==D::refused);
    check(C::classify_intent(actual,permitted,passing,static_cast<R>(255))==D::refused);
    check(C::classify_intent(actual,permitted,passing,R::low,static_cast<B>(255))==D::refused);

    P neutral;
    check(neutral.record(0,-0.0,0.0));
    check(neutral.complete(1,1)&&!neutral.numeric_change());
    check(!neutral.complete(2,1)&&!neutral.complete(1,2));
    check(neutral.shared_gain_within_sample_limit(1.0,1,1));
    for(double gain:{0.0,-0.5,1.1,std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity()})
        check(!neutral.shared_gain_within_sample_limit(gain,1,1));
    P stereo;
    check(stereo.record(0,-1.0,-1.25));check(stereo.record(0,0.5,0.25));
    check(stereo.record(1,0.75,0.75));check(stereo.record(1,-0.125,-0.125));
    check(stereo.complete(2,2)&&stereo.numeric_change());
    check(stereo.channels()[0].numeric_changes==2&&stereo.channels()[1].numeric_changes==0);
    check(stereo.channels()[0].raw_peak==1.0&&stereo.channels()[0].candidate_peak==1.25);
    check(!stereo.shared_gain_within_sample_limit(1.0,2,2));
    check(stereo.shared_gain_within_sample_limit(0.5,2,2));
    check(!stereo.shared_gain_within_sample_limit(0.5,1,2));
    P rounded;
    const auto nearOne=std::nextafter(1.0,0.0);
    const auto overOne=std::nextafter(1.0,2.0);
    check(rounded.record(0,1.0,overOne));
    check(nearOne*overOne==1.0);
    check(!rounded.shared_gain_within_sample_limit(nearOne,1,1));
    P boundary;
    check(boundary.record(0,-2.0,2.0));
    check(boundary.shared_gain_within_sample_limit(0.5,1,1));
    check(!boundary.shared_gain_within_sample_limit(std::nextafter(0.5,1.0),1,1));
    P invalid;
    check(!invalid.record(0,std::numeric_limits<double>::infinity(),0.0));
    check(invalid.record(0,0.0,0.0));
    check(!invalid.complete(1,1));
    P foreignChannel;
    check(!foreignChannel.record(2,0.0,0.0));
    check(!foreignChannel.complete(0,0));
    std::cout<<"AH_DC_O2_PROSPECTIVE_CONTRACT_PASS checks="<<checks<<'\n';
}
