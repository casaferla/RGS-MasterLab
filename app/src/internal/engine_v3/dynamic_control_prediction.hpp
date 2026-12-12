#pragma once
#include "prediction_contract.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

[[nodiscard]] inline bool in_range(double x,double lo,double hi) noexcept {
    return std::isfinite(x)&&x>=lo&&x<=hi;
}
[[nodiscard]] inline std::optional<double> time_coefficient(
    std::uint32_t rate,double ms) noexcept {
    if(!supported_rate(rate)||!std::isfinite(ms)||ms<=0.0)return {};
    const auto a=std::exp(-1.0/(0.001*ms*static_cast<double>(rate)));
    if(!in_range(a,0.0,1.0)||a==1.0)return {};
    return a;
}
[[nodiscard]] inline std::optional<double> smooth_constant_target(
    double previous,double target,double a,std::uint64_t frames) noexcept {
    if(!std::isfinite(previous)||!std::isfinite(target)||
       !in_range(a,0.0,1.0)||a==1.0||frames==0U)return {};
    if(frames==1U){
        const double next=a*previous+(1.0-a)*target;
        return std::isfinite(next)?std::optional{next}:std::nullopt;
    }
    const double weight=std::pow(a,static_cast<double>(frames));
    const double next=weight*previous+(1.0-weight)*target;
    return std::isfinite(next)?std::optional{next}:std::nullopt;
}
struct Ballistics final {
    double attack_ms{},release_ms{};
    [[nodiscard]] bool valid()const noexcept {
        return in_range(attack_ms,0.1,500.0)&&in_range(release_ms,1.0,5000.0);
    }
};
// A held target cannot cross the previous state in real arithmetic.
// A block average is NOT a held target; arbitrary signal envelopes need
// ordered native observations or an explicitly approximate surrogate.
[[nodiscard]] inline std::optional<double> held_reduction(
    double previous,double target,Ballistics b,std::uint32_t rate,
    std::uint64_t frames) noexcept {
    if(!b.valid()||!std::isfinite(previous)||!std::isfinite(target)||
       previous<0.0||target<0.0)return {};
    const auto a=time_coefficient(rate,target>previous?b.attack_ms:b.release_ms);
    return a?smooth_constant_target(previous,target,*a,frames):std::nullopt;
}
enum class DetectorLink:std::uint8_t { maximum,power_mean,dual_mono };
[[nodiscard]] inline std::optional<std::array<double,2>> link_magnitudes(
    std::array<double,2> x,std::uint32_t channels,DetectorLink link) noexcept {
    if(channels<1U||channels>2U||!std::isfinite(x[0])||x[0]<0.0||
       !std::isfinite(x[1])||x[1]<0.0)return {};
    if(link!=DetectorLink::maximum&&link!=DetectorLink::power_mean&&
       link!=DetectorLink::dual_mono)return {};
    if(channels==1U)return std::array<double,2>{x[0],0.0};
    if(link==DetectorLink::maximum){
        const auto m=std::max(x[0],x[1]);return std::array<double,2>{m,m};
    }
    if(link==DetectorLink::dual_mono)return x;
    const auto p=(x[0]*x[0]+x[1]*x[1])*0.5;
    if(!std::isfinite(p)||(p==0.0&&(x[0]>0.0||x[1]>0.0)))return {};
    const auto m=std::sqrt(p);return std::array<double,2>{m,m};
}

struct RmsDetectorStep final {
    double power{},magnitude{};
};
// Local detector recurrence, prior state supplied explicitly; the native
// floor applies to the reported magnitude, not to the stored power.
[[nodiscard]] inline std::optional<RmsDetectorStep> compressor_rms_step(
    double sample,double previous_power,double rms_ms,std::uint32_t rate) noexcept {
    if(!std::isfinite(sample)||!std::isfinite(previous_power)||previous_power<0.0||
       !in_range(rms_ms,1.0,500.0))return {};
    const auto a=time_coefficient(rate,rms_ms);
    if(!a)return {};
    const double power=*a*previous_power+(1.0-*a)*(sample*sample);
    if(!std::isfinite(power)||power<0.0)return {};
    return RmsDetectorStep{power,std::sqrt(std::max(power,1e-30))};
}

struct CompressorCurve final {
    double threshold_dbfs{},ratio{},knee_db{};
    Ballistics ballistics;
    [[nodiscard]] bool valid()const noexcept {
        return in_range(threshold_dbfs,-120.0,0.0)&&in_range(ratio,1.0,20.0)&&
            in_range(knee_db,0.0,24.0)&&ballistics.valid();
    }
};
// Native compressor control target: positive gain reduction, NOT gain.
[[nodiscard]] inline std::optional<double> compressor_target(
    double detector_magnitude,const CompressorCurve& p) noexcept {
    if(!p.valid()||!std::isfinite(detector_magnitude)||detector_magnitude<0.0)return {};
    if(detector_magnitude==0.0||p.ratio==1.0)return 0.0;
    const auto d=20.0*std::log10(detector_magnitude)-p.threshold_dbfs;
    const auto slope=1.0-1.0/p.ratio;
    if(p.knee_db==0.0)return std::max(0.0,d)*slope;
    if(d< -p.knee_db*0.5)return 0.0;
    if(d>p.knee_db*0.5)return d*slope;
    const auto t=d+p.knee_db*0.5;
    return slope*t*t/(2.0*p.knee_db);
}
[[nodiscard]] inline std::optional<double> compressor_mix_gain(
    double reduction,double mix_percent,double makeup_db) noexcept {
    if(!std::isfinite(reduction)||reduction<0.0||
       !in_range(mix_percent,0.0,100.0)||!in_range(makeup_db,-24.0,24.0))return {};
    const auto wet=std::pow(10.0,-reduction/20.0)*std::pow(10.0,makeup_db/20.0);
    const auto mix=mix_percent/100.0;
    const auto g=(1.0-mix)+mix*wet;
    return std::isfinite(g)&&g>0.0?std::optional{g}:std::nullopt;
}

struct DynamicEqCurve final {
    double base_db{},range_db{},threshold_dbfs{},ratio{};
    Ballistics ballistics;
    [[nodiscard]] bool valid()const noexcept {
        return in_range(base_db,-18.0,18.0)&&in_range(range_db,-18.0,18.0)&&
            in_range(base_db+range_db,-18.0,18.0)&&
            in_range(threshold_dbfs,-120.0,0.0)&&in_range(ratio,1.0,20.0)&&
            ballistics.valid();
    }
};
struct DynamicEqControl final {
    double target_magnitude_db{},next_magnitude_db{},effective_gain_db{};
};
[[nodiscard]] inline std::optional<DynamicEqControl> dynamic_eq_held_power(
    double linked_power,double previous_magnitude,const DynamicEqCurve& p,
    std::uint32_t rate,std::uint64_t frames) noexcept {
    if(!p.valid()||!std::isfinite(linked_power)||linked_power<0.0||
       !in_range(previous_magnitude,0.0,std::abs(p.range_db)))return {};
    const double excursion=linked_power>0.0?
        std::max(0.0,10.0*std::log10(linked_power)-p.threshold_dbfs):0.0;
    const auto target=std::min(std::abs(p.range_db),(1.0-1.0/p.ratio)*excursion);
    const auto next=held_reduction(previous_magnitude,target,p.ballistics,rate,frames);
    if(!next)return {};
    const double sign=p.range_db>0.0?1.0:p.range_db<0.0?-1.0:0.0;
    return DynamicEqControl{target,*next,p.base_db+sign*(*next)};
}

struct TransientState final {
    double fast{},medium{},long_env{},attack_gain_db{},sustain_gain_db{};
};
struct TransientControl final {
    TransientState state;
    double attack_descriptor{},sustain_descriptor{},linear_gain{};
};
// One frame of C00 control from ordered absolute max magnitude (mono
// magnitude or stereo max). Parameters and history are explicit. This
// is not a D07-D09 predictor and cannot synthesize missing event evidence.
[[nodiscard]] inline std::optional<TransientControl> transient_control_step(
    double peak,TransientState s,double attack_db,double sustain_db,
    std::uint32_t rate) noexcept {
    if(!std::isfinite(peak)||peak<0.0||!std::isfinite(s.fast)||s.fast<0.0||
       !std::isfinite(s.medium)||s.medium<0.0||!std::isfinite(s.long_env)||s.long_env<0.0||
       !in_range(attack_db,-12.0,12.0)||!in_range(sustain_db,-12.0,12.0)||
       !in_range(s.attack_gain_db,std::min(0.0,attack_db),std::max(0.0,attack_db))||
       !in_range(s.sustain_gain_db,std::min(0.0,sustain_db),std::max(0.0,sustain_db)))return {};
    const auto af=time_coefficient(rate,30.0),am=time_coefficient(rate,10.0);
    const auto al=time_coefficient(rate,150.0),ag=time_coefficient(rate,0.25);
    if(!af||!am||!al||!ag)return {};
    const double f=peak>=s.fast?peak:*af*s.fast+(1.0-*af)*peak;
    const double m=*am*s.medium+(1.0-*am)*f;
    const double l=peak>=s.long_env?peak:*al*s.long_env+(1.0-*al)*peak;
    const double da=std::max(f-m,0.0)/(f+1e-9);
    const double ds=std::max(l-f,0.0)/(l+1e-9);
    const double ga=*ag*s.attack_gain_db+(1.0-*ag)*attack_db*da;
    const double gs=*ag*s.sustain_gain_db+(1.0-*ag)*sustain_db*ds;
    const auto g=std::pow(10.0,(ga+gs)/20.0);
    for(double x:{f,m,l,da,ds,ga,gs,g})if(!std::isfinite(x))return {};
    if(!in_range(da,0.0,1.0)||!in_range(ds,0.0,1.0)||g<=0.0)return {};
    return TransientControl{{f,m,l,ga,gs},da,ds,g};
}
[[nodiscard]] constexpr bool dynamic_control_authorizes_apply()noexcept{return false;}
} // namespace rgsml::app::l3_automatch::engine_v3
