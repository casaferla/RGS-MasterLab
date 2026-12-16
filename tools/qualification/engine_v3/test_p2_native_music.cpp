// Separate native music-stage witness. It never substitutes for the
// complete P2 Stream safety planner or actual IModule render qualification.
#include "engine_v3/p2_music_prediction.hpp"
#include "research/r1d-p2-live/pinned/music_p2.hpp"
#include <cassert>
#include <vector>
#ifdef NDEBUG
#error P2 witness requires active assertions
#endif
namespace v3=rgsml::app::l3_automatch::engine_v3;
int main(){
    double norm=0.0;
    for(std::size_t phase=0;phase<4U;++phase){
        double sum=0.0;
        for(std::size_t tap=0;tap<12U;++tap)
            sum+=std::abs(research::kTruePeakItu4xPhaseMajor[phase*12U+tap]);
        norm=std::max(norm,sum);
    }
    assert(norm==v3::p2_itu4x_l1_norm);
    for(int rate:{44100,48000,88200,96000,176400,192000})
        for(int channels:{1,2})
            for(double drive_db:{0.0,6.0}){
                const v3::P2Parameters p{-1.0,drive_db,2U,static_cast<std::uint32_t>(rate)};
                const double drive=std::pow(10.0,drive_db/20.0);
                const double ceiling=std::pow(10.0,-1.0/20.0);
                research::PredictiveMusic native(rate,channels,drive_db,ceiling);
                research::Meter meter{};
                const auto delay=static_cast<std::size_t>(std::lround(0.0015*rate));
                assert(native.delay()==delay);
                v3::P2MusicState state;
                std::vector<double> gains;
                std::vector<research::Frame> inputs;
                const auto programme=static_cast<std::size_t>(rate/8);
                double max_error=0.0;
                for(std::size_t i=0;i<programme+delay;++i){
                    research::Frame x{};
                    if(i<programme){
                        const auto t=static_cast<double>(i);
                        const auto amp=i<100U?0.02:i<500U?1.1:0.03;
                        x={amp*std::sin(0.16*t),channels==2?amp*0.7*std::cos(0.19*t):0.0};
                    }
                    const research::Frame driven{x[0]*drive,x[1]*drive};
                    meter.peak=0.0;meter.push(driven,channels);
                    const auto peak=std::max({meter.peak,std::abs(driven[0]),std::abs(driven[1])});
                    const auto next=v3::p2_music_step(peak,state,p);assert(next);
                    state=next->state;
                    gains.push_back(state.gain);inputs.push_back(driven);
                    research::Frame y{};
                    const bool ready=native.push(x,y);
                    assert(ready==(i>=delay));
                    if(!ready)continue;
                    // Independent direct sum, not native compensated ring.
                    double total=0.0;
                    for(std::size_t j=i-delay;j<=i;++j)total+=gains[j];
                    const double g=total/static_cast<double>(delay+1U);
                    for(int ch=0;ch<channels;++ch){
                        const auto c=static_cast<std::size_t>(ch);
                        max_error=std::max(max_error,std::abs(inputs[i-delay][c]*g-y[c]));
                    }
                }
                assert(max_error<2e-11);
            }
}
