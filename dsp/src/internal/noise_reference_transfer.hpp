#pragma once
#include "noise_reference_bank.hpp"
#include "noise_reference_gain.hpp"
#include "declip_checked_rn.hpp"
#include <tuple>

namespace rgsml::dsp::internal {
// NT1: conditional pooled target power. Exact dyadic products and
// squares, not per-frame power, phase, time-domain benefit or a provider.
struct NoiseTransferPremise final {double gain_lower,gain_upper,residual;};
using NoiseTransferEnergy=std::array<std::uint32_t,272>;
struct NoiseTransferInterval final {
    NoiseTransferEnergy lower,upper; // units 2^-4296
};
namespace noise_transfer_detail {
namespace impact=dehum_impact_exact_detail;
using Units=DeclipEvidenceUnits;
using Energy=impact::Energy;
[[nodiscard]] inline impact::Units split(const Units& x)noexcept{
    impact::Units out{};
    for(std::size_t j=0;j<x.magnitude.size();++j){
        out[2*j]=static_cast<std::uint32_t>(x.magnitude[j]);
        out[2*j+1]=static_cast<std::uint32_t>(x.magnitude[j]>>32);
    }
    return out;
}
[[nodiscard]] inline Energy subtract(const Energy& larger,const Energy& smaller)noexcept{
    Energy out{};
    std::uint64_t borrow=0;
    for(std::size_t j=0;j<out.size();++j){
        const auto sub=std::uint64_t(smaller[j])+borrow;
        out[j]=static_cast<std::uint32_t>(std::uint64_t(larger[j])-sub);
        borrow=std::uint64_t(larger[j])<sub?1U:0U;
    }
    return out;
}
[[nodiscard]] inline bool finite_nonnegative(double x)noexcept{
    const auto v=declip_evidence_detail::sum(x);
    return v&&!v->negative;
}
}
[[nodiscard]] inline std::optional<NoiseTransferInterval> noise_nt1_reference(
    NoiseNormPremise reference,NoiseTransferPremise transfer,
    bool reference_justified,bool transfer_justified)noexcept{
    using namespace declip_context_detail;
    using namespace noise_transfer_detail;
    if(!reference_justified||!transfer_justified)return {};
    const auto l=sum(reference.lower),u=sum(reference.upper),b=sum(reference.contamination);
    const auto gl=sum(transfer.gain_lower),gu=sum(transfer.gain_upper),eta=sum(transfer.residual);
    if(!l||!u||!b||!gl||!gu||!eta||l->negative||u->negative||b->negative||
       gl->negative||gu->negative||eta->negative||compare(*l,*u)>0||compare(*gl,*gu)>0)return {};
    const auto a=add(*l,negate(*b)),z=add(*u,*b);
    if(!a||!z)return {};
    Energy low{},high{};
    const auto residual=impact::mean_square_bound(transfer.residual,1);
    // mean_square_bound converts represented scalar to units 2^-2148;
    // here the scalar is a norm residual, not an MS limit.
    if(!residual||(!a->negative&&!impact::add_product(low,split(*a),split(*gl)))||
       !impact::add_product(high,split(*z),split(*gu))||
       !impact::add_product(high,*residual,std::array<std::uint32_t,1>{1}))return {};
    low=impact::compare(low,*residual)>0?subtract(low,*residual):Energy{};
    NoiseTransferInterval out{};
    if(!impact::add_product(out.lower,low,low)||!impact::add_product(out.upper,high,high))return {};
    return out;
}
struct NoiseTransferGeometry final {
    double native_rate;
    std::int64_t window;
    std::size_t channels,reference_frames,target_frames; // explicit frame-set cardinalities
};
// Same fixed NK grid/pooling, potentially different reference and target
// frame counts. Actual frame-set identity and normalization provenance
// remain external; no inference from nominal profile similarity.
[[nodiscard]] inline std::optional<std::vector<NoiseTransferInterval>> noise_nt1_profile_reference(
    NoiseTransferGeometry geometry,std::span<const NoiseNormPremise> reference,
    std::span<const NoiseTransferPremise> transfer,std::span<const std::uint8_t> reference_justified,
    std::span<const std::uint8_t> transfer_justified,std::size_t bin_cap,
    const std::atomic<bool>* cancellation=nullptr){
    using noise_bank_detail::stopped;
    if(stopped(cancellation)||!noise_bank_detail::valid_rate(geometry.native_rate)||
       geometry.window<4||geometry.window%4||(geometry.channels!=1&&geometry.channels!=2)||
       !geometry.reference_frames||!geometry.target_frames||
       reference.size()!=static_cast<std::uint64_t>(geometry.window/2)+1||reference.size()>bin_cap||
       transfer.size()!=reference.size()||reference_justified.size()!=reference.size()||
       transfer_justified.size()!=reference.size())return {};
    try{
        std::vector<NoiseTransferInterval> out;
        out.reserve(reference.size());
        for(std::size_t j=0;j<reference.size();++j){
            if(stopped(cancellation)||reference_justified[j]!=1U||transfer_justified[j]!=1U)return {};
            auto result=noise_nt1_reference(reference[j],transfer[j],true,true);
            if(!result)return {};
            out.push_back(std::move(*result));
        }
        if(stopped(cancellation))return {};
        return out;
    }catch(...){return {};}
}

// NT2: explicit fixed-mode Cartesian grid. Power multiplier alpha, not
// amplitude. No NT1 certificate implied by nominal candidate construction.
enum class NoiseCandidateMode {denoise,dehiss};
struct NoiseCandidateCoordinate final {
    std::size_t profile,alpha,floor,band;
    bool operator==(const NoiseCandidateCoordinate&)const=default;
};
struct NoiseCandidateCaps final {std::size_t candidates,bins,output_samples;};
struct NoiseCandidatePlan final {
    std::size_t bins{},output_samples{};
    std::vector<NoiseCandidateCoordinate> coordinates;
};
[[nodiscard]] inline std::optional<NoiseCandidatePlan> noise_nt2_plan(
    const NoiseBankResult& bank,NoiseCandidateMode mode,
    std::span<const double> alphas,std::span<const double> floors,
    std::span<const NoiseReferenceBand> bands,NoiseCandidateCaps caps,
    const std::atomic<bool>* cancellation=nullptr){
    using noise_bank_detail::stopped;
    using noise_transfer_detail::finite_nonnegative;
    const auto grid=NoiseReferenceGrid::create(bank.frames,bank.window);
    if(stopped(cancellation)||!grid||!noise_bank_detail::valid_rate(bank.native_rate)||
       (bank.channels!=1&&bank.channels!=2)||alphas.empty()||floors.empty()||
       !caps.candidates||!caps.bins||!caps.output_samples||
       bank.profiles.size()!=bank.plan.coordinates.size()||bank.plan.counts.profiles!=bank.profiles.size()||
       (mode!=NoiseCandidateMode::denoise&&mode!=NoiseCandidateMode::dehiss)||
       (mode==NoiseCandidateMode::denoise?!bands.empty():bands.empty()))return {};
    for(std::size_t j=0;j<alphas.size();++j)
        if(stopped(cancellation)||!finite_nonnegative(alphas[j])||(j&&alphas[j-1]>=alphas[j]))return {};
    for(std::size_t j=0;j<floors.size();++j)
        if(stopped(cancellation)||!finite_nonnegative(floors[j])||floors[j]>1.||
           (j&&floors[j-1]>=floors[j]))return {};
    for(std::size_t j=0;j<bands.size();++j)
        if(stopped(cancellation)||!finite_nonnegative(bands[j].first)||
           !finite_nonnegative(bands[j].second)||bands[j].first>=bands[j].second||
           bands[j].second>bank.native_rate/2.||(j&&!(bands[j-1]<bands[j])))return {};
    const auto bins=static_cast<std::size_t>(bank.window/2)+1;
    const auto profiles=bank.profiles.size();
    if(profiles>(std::numeric_limits<std::size_t>::max)()/bins||
       bank.plan.counts.bins!=profiles*bins)return {};
    std::size_t contributions=0;
    for(std::size_t j=0;j<profiles;++j){
        if(stopped(cancellation)||bank.profiles[j].size()!=bins)return {};
        const auto& c=bank.plan.coordinates[j];
        if(!c.run_length||c.start<0||c.start%grid->hop()||bank.frames<bank.window||
           c.start>bank.frames-bank.window||
           c.run_length-1>static_cast<std::uint64_t>((bank.frames-bank.window-c.start)/grid->hop())||
           !noise_bank_detail::add_count(contributions,c.run_length,1,
               (std::numeric_limits<std::size_t>::max)()))return {};
        if(j){
            const auto& prev=bank.plan.coordinates[j-1];
            if(!(std::tie(prev.support_ordinal,prev.start,prev.run_length)<
                 std::tie(c.support_ordinal,c.start,c.run_length)))return {};
        }
        for(const auto p:bank.profiles[j])if(stopped(cancellation)||!finite_nonnegative(p))return {};
    }
    if(contributions!=bank.plan.counts.contributions)return {};
    const auto band_count=mode==NoiseCandidateMode::denoise?std::size_t{1}:bands.size();
    std::size_t count=profiles;
    for(const auto factor:{alphas.size(),floors.size(),band_count}){
        if(count>caps.candidates/factor)return {};
        count*=factor;
    }
    if(count>caps.bins/bins)return {};
    const auto frames=static_cast<std::size_t>(bank.frames);
    if(count&&(frames>caps.output_samples/bank.channels||
       count>caps.output_samples/(frames*bank.channels)))return {};
    try{
        NoiseCandidatePlan out{count*bins,count?count*frames*bank.channels:0,{}};
        out.coordinates.reserve(count);
        for(std::size_t p=0;p<profiles;++p)
            for(std::size_t a=0;a<alphas.size();++a)
                for(std::size_t f=0;f<floors.size();++f)
                    for(std::size_t b=0;b<band_count;++b){
                        if(stopped(cancellation))return {};
                        out.coordinates.push_back({p,a,f,b});
                    }
        if(stopped(cancellation)||out.coordinates.size()!=count)return {};
        return out;
    }catch(...){return {};}
}
struct NoiseCandidateResult final {
    NoiseCandidateCoordinate coordinate;
    bool validated_neutral,bitwise_identity;
    std::vector<std::vector<double>> pcm;
};
struct NoiseCandidateBank final {
    NoiseCandidatePlan plan;
    std::vector<NoiseCandidateResult> candidates;
};
// Reuse NK1 on the immutable original for every candidate, including
// neutral aliases. No chain of candidate outputs, selection or publication.
// Entire request fails on any malformed/nonfinite candidate or cancel.
[[nodiscard]] inline std::optional<NoiseCandidateBank> noise_nt2_reference(
    std::span<const std::span<const double>> input,double fs,std::int64_t window,
    const NoiseBankResult& bank,NoiseCandidateMode mode,
    std::span<const double> alphas,std::span<const double> floors,
    std::span<const NoiseReferenceBand> bands,NoiseCandidateCaps caps,
    std::int64_t window_cap,std::size_t tap_sample_cap,
    const std::atomic<bool>* cancellation=nullptr){
    using noise_bank_detail::stopped;
    if(stopped(cancellation)||fs!=bank.native_rate||window!=bank.window||
       window>window_cap||input.size()!=bank.channels||(input.size()!=1&&input.size()!=2)||
       input.front().empty()||input.front().size()!=static_cast<std::uint64_t>(bank.frames)||
       input.front().size()>tap_sample_cap/input.size())return {};
    for(const auto plane:input){
        if(plane.size()!=input.front().size())return {};
        for(const auto sample:plane)
            if(stopped(cancellation)||((std::bit_cast<std::uint64_t>(sample)>>52)&0x7ffU)==0x7ffU)return {};
    }
    auto plan=noise_nt2_plan(bank,mode,alphas,floors,bands,caps,cancellation);
    if(!plan)return {};
    try{
        NoiseCandidateBank out{std::move(*plan),{}};
        out.candidates.reserve(out.plan.coordinates.size());
        for(const auto& c:out.plan.coordinates){
            if(stopped(cancellation))return {};
            std::vector<double> profile;
            profile.reserve(bank.profiles[c.profile].size());
            for(const auto p:bank.profiles[c.profile]){
                if(stopped(cancellation))return {};
                const auto scaled=declip_checked_mul(p,alphas[c.alpha]);
                if(!scaled||!noise_transfer_detail::finite_nonnegative(*scaled))return {};
                profile.push_back(*scaled);
            }
            const auto band=mode==NoiseCandidateMode::denoise?std::optional<NoiseReferenceBand>{}:
                std::optional<NoiseReferenceBand>{bands[c.band]};
            bool active=false;
            for(std::size_t j=0;j<profile.size();++j){
                if(stopped(cancellation))return {};
                double weight=1.;
                if(band){
                    const double f=j==profile.size()-1?fs/2.:
                        static_cast<double>(j)*fs/static_cast<double>(window);
                    const auto w=dehiss_reference_weight(f,fs,band->first,band->second);
                    if(!w)return {};
                    weight=*w;
                }
                active=active||(profile[j]!=0.&&weight!=0.);
            }
            const bool neutral=floors[c.floor]==1.||!active;
            auto pcm=noise_reference_crop(input,fs,window,profile,floors[c.floor],band,
                0,bank.frames,window_cap,cancellation);
            if(!pcm||pcm->size()!=input.size())return {};
            bool identity=true;
            for(std::size_t ch=0;ch<input.size();++ch){
                if((*pcm)[ch].size()!=input[ch].size())return {};
                for(std::size_t j=0;j<input[ch].size();++j){
                    if(stopped(cancellation))return {};
                    identity=identity&&(std::bit_cast<std::uint64_t>((*pcm)[ch][j])==
                        std::bit_cast<std::uint64_t>(input[ch][j]));
                }
            }
            if(neutral&&!identity)return {};
            out.candidates.push_back({c,neutral,identity,std::move(*pcm)});
        }
        if(stopped(cancellation))return {};
        return out;
    }catch(...){return {};}
}
} // namespace rgsml::dsp::internal
