#include "noise_reference_kernel.hpp"
#include "noise_reference_gain.hpp"
#include "noise_reference_grid.hpp"
#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <numbers>

namespace rgsml::dsp::internal {
namespace {
using Spectrum=std::vector<std::complex<double>>;
bool stopped(const std::atomic<bool>* flag) noexcept {
    return flag&&flag->load(std::memory_order_acquire);
}
bool valid_rate(double fs) noexcept {
    return fs==44100.0||fs==48000.0||fs==88200.0||
        fs==96000.0||fs==176400.0||fs==192000.0;
}
std::optional<NoiseReferenceGrid> preflight(
    std::span<const std::span<const double>> input,double fs,
    std::int64_t window,std::int64_t cap,const std::atomic<bool>* cancel)
{
    if(stopped(cancel)||!valid_rate(fs)||(input.size()!=1&&input.size()!=2)||
       window>cap||input[0].empty()||
       input[0].size()>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()))return {};
    const auto grid=NoiseReferenceGrid::create(static_cast<std::int64_t>(input[0].size()),window);
    if(!grid)return {};
    for(const auto plane:input){
        if(plane.size()!=input[0].size())return {};
        for(std::size_t n=0;n<plane.size();++n){
            if((n%4096U)==0U&&stopped(cancel))return {};
            if(!std::isfinite(plane[n]))return {};
        }
    }
    return grid;
}
std::vector<double> hann(std::int64_t n) {
    std::vector<double> w(static_cast<std::size_t>(n));
    for(std::int64_t m=0;m<n;++m){
        w[static_cast<std::size_t>(m)]=(1.0-std::cos(2.0*std::numbers::pi*
            static_cast<double>(m)/static_cast<double>(n)))/2.0;
    }
    w[0]=0.0;w[static_cast<std::size_t>(n/2)]=1.0;
    return w;
}
bool finite(std::complex<double> v) noexcept {
    return std::isfinite(v.real())&&std::isfinite(v.imag());
}
std::optional<Spectrum> forward(std::span<const double> x,std::span<const double> w,
    NoiseReferenceGrid::Frame frame,const std::atomic<bool>* cancel)
{
    const auto n=w.size();
    std::vector<double> v(n,0.0);
    for(auto i=frame.read_begin;i<frame.read_end;++i){
        const auto m=static_cast<std::size_t>(i-frame.start);
        v[m]=x[static_cast<std::size_t>(i)]*w[m];
        if(!std::isfinite(v[m]))return {};
    }
    Spectrum result(n/2+1);
    for(std::size_t k=0;k<result.size();++k){
        if(stopped(cancel))return {};
        std::complex<double> sum{0.0,0.0};
        for(std::size_t m=0;m<n;++m){
            const auto theta=-2.0*std::numbers::pi*static_cast<double>(k)*
                static_cast<double>(m)/static_cast<double>(n);
            const auto twiddle=k==0?std::complex<double>{1.0,0.0}:
                k==n/2?std::complex<double>{m%2==0?1.0:-1.0,0.0}:
                std::complex<double>{std::cos(theta),std::sin(theta)};
            sum+=v[m]*twiddle;
            if(!finite(sum))return {};
        }
        result[k]=sum;
    }
    return result;
}
std::optional<std::vector<double>> pooled(std::span<const Spectrum> spectra) {
    std::vector<double> e(spectra[0].size(),0.0);
    for(const auto& spectrum:spectra){
        for(std::size_t k=0;k<e.size();++k){
            const auto v=std::norm(spectrum[k]);
            e[k]+=v;
            if(!std::isfinite(v)||!std::isfinite(e[k]))return {};
        }
    }
    return e;
}
std::optional<double> inverse_at(const Spectrum& s,std::size_t m,std::size_t n) {
    // Hermitian reconstruction; DC and Nyquist counted once.
    double sum=s[0].real();
    for(std::size_t k=1;k<n/2;++k){
        const auto theta=2.0*std::numbers::pi*static_cast<double>(k)*
            static_cast<double>(m)/static_cast<double>(n);
        const auto term=2.0*(s[k].real()*std::cos(theta)-s[k].imag()*std::sin(theta));
        sum+=term;
        if(!std::isfinite(term)||!std::isfinite(sum))return {};
    }
    sum+=m%2==0?s[n/2].real():-s[n/2].real();
    if(!std::isfinite(sum))return {};
    return sum/static_cast<double>(n);
}
}
std::optional<std::vector<double>> noise_reference_profile(
    std::span<const std::span<const double>> input,double fs,std::int64_t window,
    std::int64_t begin,std::int64_t end,std::span<const std::int64_t> starts,
    std::int64_t cap,const std::atomic<bool>* cancel)
{
    const auto grid=preflight(input,fs,window,cap,cancel);
    if(!grid||!grid->profile_support_valid(begin,end,starts))return {};
    try{
        const auto w=hann(window);
        std::vector<double> profile(w.size()/2+1,0.0);
        for(auto start:starts){
            if(stopped(cancel))return {};
            const auto frame=grid->frame(start/grid->hop());
            if(!frame)return {};
            std::vector<Spectrum> spectra;
            for(const auto plane:input){
                auto s=forward(plane,w,*frame,cancel);
                if(!s)return {};
                spectra.push_back(std::move(*s));
            }
            const auto e=pooled(spectra);
            if(!e)return {};
            for(std::size_t k=0;k<profile.size();++k){
                profile[k]+=(*e)[k];
                if(!std::isfinite(profile[k]))return {};
            }
        }
        for(auto& p:profile)p/=static_cast<double>(starts.size());
        if(stopped(cancel))return {};
        return profile;
    }catch(...){return {};}
}
std::optional<std::vector<std::vector<double>>> noise_reference_crop(
    std::span<const std::span<const double>> input,double fs,std::int64_t window,
    std::span<const double> profile,double gmin,std::optional<NoiseReferenceBand> band,
    std::int64_t crop_begin,std::int64_t crop_end,std::int64_t cap,
    const std::atomic<bool>* cancel)
{
    const auto grid=preflight(input,fs,window,cap,cancel);
    if(!grid||crop_begin<0||crop_end<crop_begin||
       static_cast<std::uint64_t>(crop_end)>input[0].size()||
       profile.size()!=static_cast<std::uint64_t>(window/2+1)||
       !std::isfinite(gmin)||gmin<0.0||gmin>1.0)return {};
    for(double p:profile)if(!std::isfinite(p)||p<0.0)return {};
    try{
        std::vector<double> weights(profile.size(),1.0);
        if(band){
            for(std::size_t k=0;k<weights.size();++k){
                const auto f=k==weights.size()-1?fs/2.0:
                    static_cast<double>(k)*fs/static_cast<double>(window);
                const auto weight=dehiss_reference_weight(f,fs,band->first,band->second);
                if(!weight)return {};
                weights[k]=*weight;
            }
        }
        bool neutral=gmin==1.0;
        if(!neutral){
            neutral=true;
            for(std::size_t k=0;k<weights.size();++k)
                if(profile[k]!=0.0&&weights[k]!=0.0){neutral=false;break;}
        }
        if(neutral){
            std::vector<std::vector<double>> out;
            for(auto plane:input){
                const auto slice=plane.subspan(static_cast<std::size_t>(crop_begin),
                    static_cast<std::size_t>(crop_end-crop_begin));
                out.emplace_back(slice.begin(),slice.end());
            }
            if(stopped(cancel))return {};
            return out;
        }
        const auto w=hann(window);
        const auto size=input[0].size();
        std::vector<std::vector<double>> correction(input.size(),std::vector<double>(size,0.0));
        std::vector<double> norm(size,0.0);
        for(auto j=grid->first_index();j<=grid->last_index();++j){
            if(stopped(cancel))return {};
            const auto frame=grid->frame(j);
            if(!frame)return {};
            std::vector<Spectrum> spectra;
            for(auto plane:input){
                auto s=forward(plane,w,*frame,cancel);
                if(!s)return {};
                spectra.push_back(std::move(*s));
            }
            const auto e=pooled(spectra);
            if(!e)return {};
            for(std::size_t k=0;k<profile.size();++k){
                const auto gain=noise_reference_gain((*e)[k],profile[k],gmin,weights[k]);
                if(!gain)return {};
                for(auto& s:spectra){
                    s[k]*=(*gain-1.0);
                    if(!finite(s[k]))return {};
                }
            }
            for(auto i=frame->read_begin;i<frame->read_end;++i){
                if(stopped(cancel))return {};
                const auto n=static_cast<std::size_t>(i);
                const auto m=static_cast<std::size_t>(i-frame->start);
                norm[n]+=w[m]*w[m];
                if(!std::isfinite(norm[n]))return {};
                for(std::size_t ch=0;ch<input.size();++ch){
                    const auto inverse=inverse_at(spectra[ch],m,w.size());
                    if(!inverse)return {};
                    correction[ch][n]+=w[m]*(*inverse);
                    if(!std::isfinite(correction[ch][n]))return {};
                }
            }
        }
        std::vector<std::vector<double>> out(input.size(),
            std::vector<double>(static_cast<std::size_t>(crop_end-crop_begin)));
        for(std::size_t n=0;n<size;++n){
            if((n%4096U)==0U&&stopped(cancel))return {};
            if(!std::isfinite(norm[n])||norm[n]<=0.0)return {};
            for(std::size_t ch=0;ch<input.size();++ch){
                const auto q=correction[ch][n]/norm[n];
                if(!std::isfinite(q))return {};
                const auto value=q==0.0?input[ch][n]:input[ch][n]+q;
                if(!std::isfinite(value))return {};
                if(n>=static_cast<std::uint64_t>(crop_begin)&&n<static_cast<std::uint64_t>(crop_end))
                    out[ch][n-static_cast<std::size_t>(crop_begin)]=value;
            }
        }
        if(stopped(cancel))return {};
        return out;
    }catch(...){return {};}
}
}
