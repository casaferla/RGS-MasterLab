#include "engine_v3/dynamic_control_prediction.hpp"
#include <cassert>
#include <limits>
#ifdef NDEBUG
#error V3 dynamic tests require active assertions
#endif
using namespace rgsml::app::l3_automatch::engine_v3;

bool close(double a,double b){return std::abs(a-b)<=1e-11*(1.0+std::max(std::abs(a),std::abs(b)));}
int main(){
    const CompressorCurve p{-12.0,4.0,10.0,{10.0,100.0}};
    assert(close(*compressor_target(std::pow(10.0,-17.0/20.0),p),0.0));
    assert(close(*compressor_target(std::pow(10.0,-12.0/20.0),p),0.9375));
    assert(close(*compressor_target(std::pow(10.0,-7.0/20.0),p),3.75));
    assert(close(*compressor_target(1.0,p),9.0));
    assert(*compressor_target(0.0,p)==0.0);
    assert(!compressor_target(-0.1,p));
    assert(close(*compressor_mix_gain(6.0,50.0,6.0),1.0));
    assert(close(*compressor_mix_gain(9.0,0.0,24.0),1.0));
    assert(!compressor_mix_gain(-1.0,100.0,0.0));
    const auto mean=link_magnitudes({0.3,0.4},2U,DetectorLink::power_mean);
    assert(mean&&close((*mean)[0],std::sqrt(0.125))&&(*mean)[0]==(*mean)[1]);
    assert(!link_magnitudes({0.3,0.4},3U,DetectorLink::maximum));
    for(auto rate:{44100U,48000U,88200U,96000U,176400U,192000U}){
        for(const auto previous:{0.0,12.0}){
            const auto closed=held_reduction(previous,6.0,p.ballistics,rate,4096U);
            assert(closed);
            const auto tau=(6.0>previous?0.010:0.100);
            const auto a=std::exp(-1.0/(tau*static_cast<double>(rate)));
            double iter=previous;
            for(unsigned i=0;i<4096U;++i)iter=a*iter+(1.0-a)*6.0;
            assert(close(*closed,iter));
        }
        const auto silence=compressor_rms_step(0.0,0.0,10.0,rate);
        assert(silence&&silence->power==0.0&&std::abs(silence->magnitude/1e-15-1.0)<1e-14);
        const auto rms=compressor_rms_step(0.5,0.0,10.0,rate);
        assert(rms&&rms->power>0.0&&close(rms->magnitude*rms->magnitude,rms->power));
        for(auto range:{-6.0,0.0,6.0}){
            DynamicEqCurve d{1.0,range,-30.0,4.0,{0.1,100.0}};
            const auto result=dynamic_eq_held_power(1.0,0.0,d,rate,4096U);
            assert(result&&close(result->target_magnitude_db,std::abs(range)));
            assert(close(result->effective_gain_db,1.0+range));
            const auto tail=dynamic_eq_held_power(0.0,result->next_magnitude_db,d,rate,4096U);
            assert(tail&&tail->target_magnitude_db==0.0&&tail->next_magnitude_db<=result->next_magnitude_db);
        }
        TransientState state{};
        const auto first=transient_control_step(1.0,state,8.0,-4.0,rate);
        assert(first&&first->attack_descriptor>0.9&&first->linear_gain>1.0);
        state=first->state;
        for(unsigned n=0;n<4096U;++n){
            const auto next=transient_control_step(n<1000U?1.0:0.01,state,8.0,-4.0,rate);
            assert(next);state=next->state;
        }
        assert(state.sustain_gain_db<0.0);
        const auto neutral=transient_control_step(1.0,{},0.0,0.0,rate);
        assert(neutral&&neutral->linear_gain==1.0&&neutral->state.fast==1.0);
    }
    assert(!held_reduction(0.0,1.0,p.ballistics,32000U,1U));
    assert(!held_reduction(0.0,1.0,p.ballistics,48000U,0U));
    assert(!dynamic_eq_held_power(0.0,0.0,{16.0,6.0,-30.0,4.0,{1.0,100.0}},48000U,1U));
    assert(!transient_control_step(std::numeric_limits<double>::quiet_NaN(),{},0.0,0.0,48000U));
    assert(!dynamic_control_authorizes_apply());
}
