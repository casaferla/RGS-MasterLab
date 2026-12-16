#include "engine_v3/p2_music_prediction.hpp"
#include <cassert>
#include <limits>
#ifdef NDEBUG
#error V3 P2 tests require active assertions
#endif
using namespace rgsml::app::l3_automatch::engine_v3;

bool near(double a,double b){return std::abs(a-b)<=1e-12*(1.0+std::max(std::abs(a),std::abs(b)));}
int main(){
    for(auto rate:{44100U,48000U,88200U,96000U,176400U,192000U}){
        const P2Parameters p{-1.0,0.0,2U,rate};
        const auto quiet=p2_neutral_screen(0.1,p);
        assert(quiet&&quiet->music_neutral_possible&&quiet->safety_margin_interior);
        const auto hot=p2_neutral_screen(1.0,p);
        assert(hot&&!hot->music_neutral_possible&&!hot->safety_margin_interior);
        auto state=P2MusicState{};
        auto step=p2_music_step(2.0,state,p);
        assert(step&&near(step->state.gain,0.985*std::pow(10.0,-1.0/20.0)/2.0));
        assert(step->state.hold==rate/20U);
        state=step->state;
        const double initial=state.gain;
        // Exact equality at a nonunity demand retriggers hold.
        step=p2_music_step(2.0,state,p);
        assert(step&&step->state.hold==rate/20U&&step->state.gain==initial);
        for(std::uint32_t n=0U;n<rate/20U;++n){
            step=p2_music_step(0.0,state,p);assert(step);
            assert(step->state.gain==initial);state=step->state;
        }
        assert(state.hold==0U);
        for(std::uint32_t n=0U;n<rate/10U;++n){
            step=p2_music_step(0.0,state,p);assert(step);state=step->state;
        }
        assert(near(state.gain,1.0-(1.0-initial)*std::exp(-1.0)));
        const auto louder=p2_music_step(4.0,state,p);
        assert(louder&&louder->state.gain<initial&&louder->state.hold==rate/20U);
        const P2Parameters driven{-1.0,6.0,5U,rate};
        const auto a=p2_neutral_screen(0.2,p),b=p2_neutral_screen(0.2,driven);
        assert(a&&b&&b->driven_sample_peak>a->driven_sample_peak);
        assert(b->safety_nominal_margin_target<a->safety_nominal_margin_target);
        assert(!p2_music_step(-0.1,state,p));
        assert(!p2_music_step(0.1,{1.0,rate/20U+1U},p));
        assert(!p2_music_step(0.1,{1.1,0U},p));
        assert(!p2_neutral_screen(std::numeric_limits<double>::infinity(),p));
    }
    assert(!p2_neutral_screen(0.1,{-12.1,0.0,2U,48000U}));
    assert(!p2_neutral_screen(0.1,{-1.0,0.0,3U,48000U}));
    assert(!p2_prediction_authorizes_apply());
}
