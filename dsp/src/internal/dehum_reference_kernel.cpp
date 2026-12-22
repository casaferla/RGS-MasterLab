#include "dehum_reference_kernel.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <limits>

namespace rgsml::dsp::internal {
namespace {
struct State final {double s1{},s2{};};
bool stopped(const std::atomic<bool>* flag) noexcept {
    return flag&&flag->load(std::memory_order_acquire);
}
bool stable(const BiquadCoefficients& c) noexcept {
    return std::isfinite(c.b0)&&std::isfinite(c.b1)&&std::isfinite(c.b2)&&
        std::isfinite(c.a1)&&std::isfinite(c.a2)&&
        (1.0+c.a1+c.a2)>0.0&&(1.0-c.a1+c.a2)>0.0&&(1.0-c.a2)>0.0;
}
bool step(const BiquadCoefficients& c,State& s,double& x) noexcept {
    // Match the existing DF2T expression order, but check private state.
    const double y=c.b0*x+s.s1;
    const double s1=c.b1*x-c.a1*y+s.s2;
    const double s2=c.b2*x-c.a2*y;
    if(!std::isfinite(y)||!std::isfinite(s1)||!std::isfinite(s2))return false;
    s={s1,s2};x=y;return true;
}
double ramp(std::int64_t j,std::int64_t n) noexcept {
    if(j==0)return 0.0;
    if(j==n-1)return 1.0;
    return (1.0-std::cos(std::numbers::pi*static_cast<double>(j)/
                         static_cast<double>(n-1)))/2.0;
}
double weight(DehumT1Geometry g,std::int64_t n) noexcept {
    if(n<g.begin||n>=g.end)return 0.0;
    if(n-g.begin<g.left_ramp)return ramp(n-g.begin,g.left_ramp);
    if(g.end-1-n<g.right_ramp)return ramp(g.end-1-n,g.right_ramp);
    return 1.0;
}
bool mix(double x,double z,double w,double& y) noexcept {
    if(w==0.0){y=x;return true;}
    if(w==1.0){y=z;return true;}
    const double delta=z-x;
    if(!std::isfinite(delta))return false;
    if(delta==0.0){y=x;return true;}
    y=x+w*delta;return std::isfinite(y);
}
bool reference_rate(double fs) noexcept {
    return fs==44100.0||fs==48000.0||fs==88200.0||
        fs==96000.0||fs==176400.0||fs==192000.0;
}
}
std::optional<std::vector<std::vector<double>>> dehum_reference_crop(
    std::span<const std::span<const double>> input,double fs,
    EqRouting routing,std::span<const DehumSectionPreflight> sections,
    DehumT1Geometry region,std::int64_t crop_begin,std::int64_t crop_end,
    const std::atomic<bool>* cancellation)
{
    if(stopped(cancellation)||!reference_rate(fs)||(input.size()!=1&&input.size()!=2)||
       !dehum_t1_geometry_valid(region)||crop_begin<0||crop_end<crop_begin||
       crop_end>region.source_frames)return {};
    const auto layout=input.size()==1?audio::ChannelLayout::MONO_C:audio::ChannelLayout::STEREO_LR;
    if(!dehum_p1_p3_structurally_valid(routing,sections,fs,layout))return {};
    for(const auto plane:input){
        if(static_cast<std::uint64_t>(region.source_frames)!=plane.size())return {};
        for(std::size_t n=0;n<plane.size();++n){
            if((n%4096U)==0U&&stopped(cancellation))return {};
            if(!std::isfinite(plane[n]))return {};
        }
    }
    try{
        std::array<BiquadCoefficients,12> bank{};
        std::array<std::array<State,2>,12> states{};
        std::size_t count=0;
        for(const auto& section:sections){
            const auto coefficients=section.shape==EqFilterType::NOTCH?
                make_notch_section(section.frequency_hz,section.q,fs):
                make_bell_section(section.frequency_hz,*section.depth_db,section.q,fs);
            if(!coefficients||!stable(coefficients.value()->coeffs))return {};
            if(section.enabled)bank[count++]=coefficients.value()->coeffs;
        }
        const auto outputSize=static_cast<std::size_t>(crop_end-crop_begin);
        std::vector<std::vector<double>> out(input.size(),std::vector<double>(outputSize));
        const auto cascade=[&](double& value,std::size_t lane){
            for(std::size_t k=0;k<count;++k)
                if(!step(bank[k],states[k][lane],value))return false;
            return true;
        };
        // Full origin even for a short crop; no warmup, reset, guessed
        // checkpoint, or reuse of a repaired input. Iterate to physical end
        // so an invalid canonical result cannot become a valid crop.
        for(std::int64_t frame=0;frame<region.source_frames;++frame){
            if((frame%4096)==0&&stopped(cancellation))return {};
            const auto n=static_cast<std::size_t>(frame);
            std::array<double,2> x{input[0][n],input.size()==2?input[1][n]:0.0},z=x,y=x;
            if(count){
                switch(routing){
                case EqRouting::STEREO:
                    if(!cascade(z[0],0)||(input.size()==2&&!cascade(z[1],1)))return {};
                    break;
                case EqRouting::LEFT:if(!cascade(z[0],0))return {};break;
                case EqRouting::RIGHT:if(!cascade(z[1],1))return {};break;
                case EqRouting::MID:case EqRouting::SIDE:{
                    double mid=(x[0]+x[1])/std::numbers::sqrt2;
                    double side=(x[0]-x[1])/std::numbers::sqrt2;
                    if(!std::isfinite(mid)||!std::isfinite(side))return {};
                    if(routing==EqRouting::MID?!cascade(mid,0):!cascade(side,1))return {};
                    z={(mid+side)/std::numbers::sqrt2,(mid-side)/std::numbers::sqrt2};
                    if(!std::isfinite(z[0])||!std::isfinite(z[1]))return {};
                    break;
                }
                default:return {};
                }
                const auto w=weight(region,frame);
                for(std::size_t channel=0;channel<input.size();++channel){
                    if((routing==EqRouting::LEFT&&channel==1)||(routing==EqRouting::RIGHT&&channel==0))continue;
                    if(!mix(x[channel],z[channel],w,y[channel]))return {};
                }
            }
            if(frame>=crop_begin&&frame<crop_end)
                for(std::size_t channel=0;channel<input.size();++channel)
                    out[channel][static_cast<std::size_t>(frame-crop_begin)]=y[channel];
        }
        if(stopped(cancellation))return {};
        return out;
    }catch(...){return {};}
}
}
