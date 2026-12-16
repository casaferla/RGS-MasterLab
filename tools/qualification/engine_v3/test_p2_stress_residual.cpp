// Standalone characterization: reuse historical P2 adversarial signal
// families, compare complete callback against V3 music-only prediction.
// A refused native epoch is an observation, never publish its partial PCM.
#include "engine_v3/p2_music_prediction.hpp"
#include "research/r1d-p2-live/p2_callback_engine.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
#ifdef NDEBUG
#error V3 P2 stress witness requires active assertions
#endif
#ifndef RESEARCH_P2_PERF_COUNTERS
#error Research path counters must be enabled only for this executable
#endif
namespace v3=rgsml::app::l3_automatch::engine_v3;
namespace p2=rgsml::research::r1d_p2;
using Frame=p2::Frame;
static double peak(std::span<const Frame> x){
    research::Meter m{};
    for(const auto& f:x)m.push(f,2);
    for(std::size_t i=0;i<research::fir_tail;++i)m.push(Frame{},2);
    return m.peak;
}
static std::vector<Frame> predicted(std::span<const Frame> x,const v3::P2Parameters& p){
    const auto delay=static_cast<std::size_t>(std::lround(0.0015*p.sample_rate));
    const auto drive=std::pow(10.0,p.drive_db/20.0);
    v3::P2MusicState state{};
    research::Meter meter{};
    std::vector<double> gains;
    std::vector<Frame> out;
    gains.reserve(x.size()+delay);out.reserve(x.size());
    for(std::size_t i=0;i<x.size()+delay;++i){
        const auto f=i<x.size()?x[i]:Frame{};
        const Frame driven{f[0]*drive,f[1]*drive};
        meter.peak=0.0;meter.push(driven,2);
        const auto s=v3::p2_music_step(std::max({meter.peak,std::abs(driven[0]),std::abs(driven[1])}),state,p);
        assert(s);state=s->state;gains.push_back(state.gain);
        if(i<delay)continue;
        double sum=0.0;
        for(std::size_t j=i-delay;j<=i;++j)sum+=gains[j];
        const double g=sum/static_cast<double>(delay+1U);
        out.push_back({x[i-delay][0]*drive*g,x[i-delay][1]*drive*g});
    }
    assert(out.size()==x.size());
    return out;
}
static std::vector<Frame> input(int rate,unsigned shape){
    constexpr double pi=3.14159265358979323846264338327950288;
    std::vector<Frame> x(static_cast<std::size_t>(rate/8));
    for(std::size_t i=0;i<x.size();++i){
        const double t=static_cast<double>(i)/rate;
        const double impulse=i%static_cast<std::size_t>(rate/3)<60U?0.47:0.0;
        const double l=16.0*(0.68*std::sin(2*pi*79*t)+0.33*std::sin(2*pi*7189*t)+impulse);
        switch(shape){
        case 0U:x[i]={l,-0.61*l+16.0*0.28*std::sin(2*pi*1103*t)};break;
        case 1U:{const double v=i%2U?1.0:-1.0;x[i]={v,-0.75*v};break;}
        case 2U:{const auto period=static_cast<std::size_t>(rate/70);const double v=i%period==0U?20.0:0.0;x[i]={v,(i/period)%2U?-v:v};break;}
        case 3U:{const double v=i%257U<3U?8.0:0.0001;x[i]={v,-v};break;}
        default:assert(false);
        }
    }
    return x;
}
int main(){
    std::size_t cases=0,complete=0,corrected=0,refused=0;
    for(int rate:{44100,48000,88200,96000,176400,192000})
        for(unsigned margin:{2U,5U})
            for(unsigned shape=0;shape<4U;++shape){
                const double drive=shape==0U?18.0:24.0;
                const v3::P2Parameters p{-1.0,drive,margin,static_cast<std::uint32_t>(rate)};
                const double ceiling=std::pow(10.0,p.ceiling_db_tp/20.0);
                const auto x=input(rate,shape),model=predicted(x,p);
                const double model_peak=peak(model);
                assert(std::isfinite(model_peak));
                p2::CallbackEngine native;
                assert(native.prepare({rate,2,static_cast<int>(margin),ceiling,drive,false})==p2::Status::ok);
                const auto latency=native.latency_frames();
                std::vector<Frame> y(x.size()+latency);
                auto status=p2::Status::ok;
                std::size_t accepted=0U;
                while(accepted<x.size()){
                    const auto n=std::min(std::size_t{127},x.size()-accepted);
                    status=native.process(std::span<const Frame>(x).subspan(accepted,n),
                        std::span<Frame>(y).subspan(accepted,n));
                    if(status!=p2::Status::ok)break;
                    accepted+=n;
                }
                if(status==p2::Status::ok)status=native.finish(std::span<Frame>(y).subspan(x.size()));
                const auto counts=native.perf_counters();
                ++cases;
                if(status!=p2::Status::ok){
                    // Report explicit failure with no peak/residual from partial PCM.
                    assert(status==p2::Status::safety_failure);
                    ++refused;
                    std::printf("V3_P2_STRESS rate=%d margin=%u shape=%u status=%u accepted=%zu frames=%zu model_tp=%.17g\n",
                        rate,margin,shape,static_cast<unsigned>(status),accepted,x.size(),model_peak);
                    continue;
                }
                assert(native.is_finished()&&native.input_frames()==x.size()&&native.output_frames()==y.size());
                assert(counts.totalCommittedFrames==x.size());
                const auto actual=std::span<const Frame>(y).subspan(latency);
                const double actual_peak=peak(actual);
                assert(std::isfinite(actual_peak)&&actual_peak<=ceiling);
                double maxerr=0.0,mae=0.0;
                for(std::size_t i=0;i<actual.size();++i)for(std::size_t c=0;c<2U;++c){
                    const double err=std::abs(actual[i][c]-model[i][c]);
                    assert(std::isfinite(err));maxerr=std::max(maxerr,err);mae+=err;
                }
                if(maxerr>1e-10)++corrected;
                ++complete;
                std::printf("V3_P2_STRESS rate=%d margin=%u shape=%u status=0 model_tp=%.17g actual_tp=%.17g max_residual=%.17g mae=%.17g interior=%llu identity=%llu reserve=%llu scaled=%llu repaired=%llu conservative=%llu backup=%llu\n",
                    rate,margin,shape,model_peak,actual_peak,maxerr,mae/static_cast<double>(2U*x.size()),
                    static_cast<unsigned long long>(counts.pathCalls[1]),static_cast<unsigned long long>(counts.pathCalls[2]),
                    static_cast<unsigned long long>(counts.pathCalls[3]),static_cast<unsigned long long>(counts.pathCalls[4]),
                    static_cast<unsigned long long>(counts.pathCalls[5]),static_cast<unsigned long long>(counts.pathCalls[6]),
                    static_cast<unsigned long long>(counts.pathCalls[7]));
            }
    assert(cases==48U&&complete+refused==cases&&complete>0U);
    // Not tuned to force a desired route or nonzero residual. Explicit
    // summary distinguishes coverage from success; a zero correction
    // count means the desired intervention boundary remains unobserved.
    std::printf("V3_P2_STRESS_SUMMARY cases=%zu complete=%zu corrected=%zu refused=%zu\n",cases,complete,corrected,refused);
}
