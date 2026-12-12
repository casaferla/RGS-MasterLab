// PMDC-3: local RMS gain/threshold translation law and boundaries.
// Not a global prediction or authorization. Zero lookahead, no intermediate
// nonlinear stage, fresh state, linked RMS and identical remaining controls.
#include "engine_v3/dynamic_control_prediction.hpp"
#include <cassert>
#include <cstdio>
#ifdef NDEBUG
#error V3 RMS translation witness requires active assertions
#endif
namespace v3=rgsml::app::l3_automatch::engine_v3;
int main(){
    std::size_t cases=0;
    for(std::uint32_t rate:{44100U,48000U,88200U,96000U,176400U,192000U})
        for(auto link:{v3::DetectorLink::maximum,v3::DetectorLink::power_mean})
            for(double delta:{-6.0,-1.0,1.0,6.0}){
                const double gain=std::pow(10.0,delta/20.0);
                const v3::CompressorCurve anchor{-20.0,1.5,6.0,{1.0,50.0}};
                auto shifted=anchor;shifted.threshold_dbfs+=delta;
                std::array<double,2> base_power{},shift_power{};
                double base_reduction=0.0,translated_reduction=0.0,unpaired_reduction=0.0;
                double max_translated=0.0,max_unpaired=0.0,max_pcm=0.0;
                for(std::size_t i=0;i<2048U;++i){
                    const double t=static_cast<double>(i);
                    const double env=i<128U?0.0:i<1024U?0.8:0.03;
                    const std::array<double,2> x{env*std::sin(.17*t),env*.67*std::cos(.29*t)};
                    std::array<double,2> m{},n{};
                    for(std::size_t c=0;c<2U;++c){
                        const auto a=v3::compressor_rms_step(x[c],base_power[c],10.0,rate);
                        const auto b=v3::compressor_rms_step(gain*x[c],shift_power[c],10.0,rate);
                        assert(a&&b);base_power[c]=a->power;shift_power[c]=b->power;
                        m[c]=a->magnitude;n[c]=b->magnitude;
                    }
                    const auto ml=v3::link_magnitudes(m,2U,link),nl=v3::link_magnitudes(n,2U,link);
                    assert(ml&&nl);
                    const auto a=v3::compressor_target((*ml)[0],anchor);
                    const auto b=v3::compressor_target((*nl)[0],shifted);
                    const auto c=v3::compressor_target((*nl)[0],anchor);
                    assert(a&&b&&c);
                    const auto ra=v3::held_reduction(base_reduction,*a,anchor.ballistics,rate,1U);
                    const auto rb=v3::held_reduction(translated_reduction,*b,anchor.ballistics,rate,1U);
                    const auto rc=v3::held_reduction(unpaired_reduction,*c,anchor.ballistics,rate,1U);
                    assert(ra&&rb&&rc);base_reduction=*ra;translated_reduction=*rb;unpaired_reduction=*rc;
                    max_translated=std::max(max_translated,std::abs(*ra-*rb));
                    max_unpaired=std::max(max_unpaired,std::abs(*ra-*rc));
                    const auto ga=v3::compressor_mix_gain(*ra,100.0,0.0),gb=v3::compressor_mix_gain(*rb,100.0,0.0);
                    assert(ga&&gb);
                    for(double sample:x)max_pcm=std::max(max_pcm,std::abs((sample*gain)*(*gb)-(sample*(*ga))*gain));
                }
                assert(max_translated<1e-10&&max_pcm<1e-10&&max_unpaired>1e-3);
                std::printf("V3_RMS_TRANSLATION rate=%u link=%u delta=%.0f translated_gr_residual=%.17g unpaired_gr_residual=%.17g scaled_pcm_residual=%.17g\n",
                    rate,static_cast<unsigned>(link),delta,max_translated,max_unpaired,max_pcm);
                ++cases;
            }
    assert(cases==48U);
    // Floor boundary: internal detector magnitude cannot be globally
    // claimed homogeneous, even though these legal thresholds are far
    // above the floor and its resulting target is zero.
    const auto a=v3::compressor_rms_step(0.0,0.0,10.0,48000U);
    const auto b=v3::compressor_rms_step(0.0,0.0,10.0,48000U);
    assert(a&&b&&a->magnitude==b->magnitude&&a->magnitude>0.0);
    assert(b->magnitude!=2.0*a->magnitude);
}
