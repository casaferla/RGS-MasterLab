#pragma once
#include "rp_raw_shape_hypotheses.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <complex>
#include <numbers>
#include <optional>
#include <span>

namespace rgsml::app::internal {
// Descriptive measurements, not inferred clipping or impulse events.
// Constant storage, native sample coordinates, first occurrence on ties.
struct RpRawSpectralWindow final {
    std::size_t begin{},length{};
    std::optional<double> flatness{},high_fraction{},curvature_outlier_density{};
};
struct RpRawShapeChannel final {
    std::size_t frames{},peak_frame{},peak_run_begin{},peak_run_length{};
    double peak_fs{};
    std::size_t zero_frames{},zero_run_begin{},zero_run_length{};
    std::optional<double> max_normalized_curvature{};
    std::size_t curvature_frame{};
    RpEqualRunShortlist equal_runs{};
    RpCurvatureShortlist curvature_peaks{};
    std::array<RpRawSpectralWindow,3> spectral{};
};
[[nodiscard]] inline std::optional<RpRawShapeChannel> observe_raw_shape_channel(
    std::span<const double> pcm,const std::atomic<bool>* cancellation=nullptr) noexcept {
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(pcm.empty()||stopped())return {};
    RpRawShapeChannel out{};
    out.frames=pcm.size();
    std::size_t run_begin=0,run_length=0;
    double prior=0.;
    for(std::size_t i=0;i<pcm.size();++i){
        if((i%4096U)==0U&&stopped())return {};
        const auto v=pcm[i];
        if(!std::isfinite(v))return {};
        const auto magnitude=std::abs(v);
        if(i&&v==prior)++run_length;
        else{
            if(i)observe_equal_run(out.equal_runs,run_begin,run_length,prior);
            run_begin=i;run_length=1;
        }
        if(magnitude>out.peak_fs){
            out.peak_fs=magnitude;out.peak_frame=i;
            out.peak_run_begin=i;out.peak_run_length=1;
        }
        // Silence is not a rail. Exact equal, signed nonzero runs only.
        if(magnitude>0.&&magnitude==out.peak_fs&&run_length>out.peak_run_length){
            out.peak_run_begin=run_begin;out.peak_run_length=run_length;
        }
        if(v==0.){
            ++out.zero_frames;
            if(run_length>out.zero_run_length){
                out.zero_run_begin=run_begin;out.zero_run_length=run_length;
            }
        }
        prior=v;
    }
    observe_equal_run(out.equal_runs,run_begin,run_length,prior);
    // Normalize by the already validated channel peak before subtracting.
    // Avoid overflow at extreme finite FS values. No detector threshold.
    if(pcm.size()>=3U){
        out.max_normalized_curvature=0.;
        out.curvature_frame=1U;
        if(out.peak_fs>0.){
            RpCurvaturePeaks peaks;
            for(std::size_t i=1;i<pcm.size()-1U;++i){
                if((i%4096U)==0U&&stopped())return {};
                const auto a=pcm[i-1U]/out.peak_fs;
                const auto b=pcm[i]/out.peak_fs;
                const auto c=pcm[i+1U]/out.peak_fs;
                const auto curvature=std::abs((b-a)-(c-b));
                peaks.push(i,curvature);
                if(curvature>*out.max_normalized_curvature){
                    out.max_normalized_curvature=curvature;out.curvature_frame=i;
                }
            }
            out.curvature_peaks=peaks.finish();
        }
    }
    if(stopped())return {};
    return out;
}
// Hann-windowed native PCM spectrum. Flatness and high-band energy
// are numerical noise/hiss observations, not proof of unwanted sound.
[[nodiscard]] inline RpRawSpectralWindow observe_raw_spectral_window(
    std::span<const double> pcm,std::size_t begin,double rate) noexcept {
    constexpr std::size_t n=4096;
    RpRawSpectralWindow out{begin,n};
    if(begin>pcm.size()||pcm.size()-begin<n||rate<=16000.)return {};
    std::array<std::complex<double>,n> a{};
    double peak=0.;
    for(std::size_t i=0;i<n;++i)peak=std::max(peak,std::abs(pcm[begin+i]));
    if(peak==0.)return out;
    // Distinct temporal statistic for crackle review: fraction of second
    // differences exceeding eight times their local RMS. Not a classifier.
    double curvatureEnergy=0.;
    const auto curvature=[&](std::size_t i){return (pcm[begin+i-1]/peak-2.*(pcm[begin+i]/peak)+pcm[begin+i+1]/peak);};
    for(std::size_t i=1;i+1<n;++i){const auto c=curvature(i);curvatureEnergy+=c*c;}
    if(curvatureEnergy>0.){
        const double threshold=8.*std::sqrt(curvatureEnergy/(n-2));
        std::size_t count=0;
        for(std::size_t i=1;i+1<n;++i)if(std::abs(curvature(i))>threshold)++count;
        out.curvature_outlier_density=static_cast<double>(count)/(n-2);
    }
    for(std::size_t i=0;i<n;++i)
        a[i]=(pcm[begin+i]/peak)*(.5-.5*std::cos(2.*std::numbers::pi_v<double>*i/(n-1)));
    for(std::size_t i=1,j=0;i<n;++i){
        std::size_t bit=n>>1;
        for(;j&bit;bit>>=1)j^=bit;
        j^=bit;
        if(i<j)std::swap(a[i],a[j]);
    }
    for(std::size_t len=2;len<=n;len*=2){
        const auto w=std::polar(1.,-2.*std::numbers::pi_v<double>/len);
        for(std::size_t off=0;off<n;off+=len){
            std::complex<double> z{1.,0.};
            for(std::size_t k=0;k<len/2;++k){
                const auto x=a[off+k],y=z*a[off+k+len/2];
                a[off+k]=x+y;a[off+k+len/2]=x-y;z*=w;
            }
        }
    }
    double sum=0.,high=0.,logs=0.;
    constexpr std::size_t bins=n/2-1;
    for(std::size_t k=1;k<=bins;++k){
        const double power=std::norm(a[k]);sum+=power;
        if(k*rate/n>=8000.)high+=power;
    }
    if(sum<=0.)return out;
    const double mean=sum/bins;
    for(std::size_t k=1;k<=bins;++k)
        logs+=std::log(std::max(std::norm(a[k])/mean,1e-24));
    out.flatness=std::clamp(std::exp(logs/bins),0.,1.);
    out.high_fraction=std::clamp(high/sum,0.,1.);
    return out;
}
struct RpRawShapeObservation final {
    std::size_t channels{},frames{};
    std::array<RpRawShapeChannel,2> channel{};
};
template<class View>
[[nodiscard]] inline std::optional<RpRawShapeObservation> observe_raw_shape(
    const View& view,const std::atomic<bool>* cancellation=nullptr) noexcept {
    const auto n=view.frame_count().value();
    const auto channels=view.format().channel_count();
    if(n<=0||channels<1||channels>2||view.absolute_range().begin().value()!=0)return {};
    RpRawShapeObservation out{};
    out.channels=channels;out.frames=static_cast<std::size_t>(n);
    for(std::size_t ch=0;ch<channels;++ch){
        const auto plane=view.channel(ch);
        if(!plane||plane.value()->size()!=out.frames)return {};
        const auto measured=observe_raw_shape_channel(*plane.value(),cancellation);
        if(!measured)return {};
        out.channel[ch]=*measured;
        constexpr std::size_t nfft=4096;
        if(out.frames>=nfft){
            const auto count=std::min<std::size_t>(3,out.frames/nfft);
            const auto rate=static_cast<double>(view.format().sample_rate().value());
            for(std::size_t k=0;k<count;++k){
                if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
                const auto begin=count==1?0U:k==count-1?out.frames-nfft:(out.frames-nfft)/2;
                out.channel[ch].spectral[k]=observe_raw_spectral_window(*plane.value(),begin,rate);
            }
        }
    }
    if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
    return out;
}
}
