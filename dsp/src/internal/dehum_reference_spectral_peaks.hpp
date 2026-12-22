#pragma once
#include "dehum_reference_frequency.hpp"
#include <cmath>
#include <array>

namespace rgsml::dsp::internal {
// HE1 nominal (explicit radius-zero) reference only. These names are
// private C++ values, not issued product statuses. Never certify a bound
// or a causal physical line from a sampled maximum.
enum class DehumNominalPeakKind { edge_unassessed,not_strict,strict };
struct DehumNominalPeakRecord final {
    std::size_t probe_index;
    double frequency,amplitude;
    DehumNominalPeakKind kind;
    std::optional<std::pair<double,double>> search_band;
};
[[nodiscard]] inline std::optional<std::vector<DehumNominalPeakRecord>>
dehum_reference_nominal_peaks(
    std::span<const double> frequencies,std::span<const double> amplitudes,
    std::uint64_t fs,std::size_t probe_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!dehum_reference_technical_frequency_band(fs)||
       frequencies.size()<3||frequencies.size()!=amplitudes.size()||
       frequencies.size()>probe_cap)return {};
    const auto nyquist=static_cast<double>(fs)/2.;
    for(std::size_t i=0;i<frequencies.size();++i){
        if(stopped()||!std::isfinite(frequencies[i])||frequencies[i]<=0.||
           frequencies[i]>=nyquist||!std::isfinite(amplitudes[i])||amplitudes[i]<0.||
           (i!=0&&frequencies[i]<=frequencies[i-1]))return {};
    }
    try{
        std::vector<DehumNominalPeakRecord> result;
        result.reserve(frequencies.size());
        for(std::size_t i=0;i<frequencies.size();++i){
            if(stopped())return {};
            DehumNominalPeakRecord record{i,frequencies[i],amplitudes[i],
                DehumNominalPeakKind::edge_unassessed,{}};
            if(i!=0&&i+1<frequencies.size()){
                const bool strict=amplitudes[i]>amplitudes[i-1]&&amplitudes[i]>amplitudes[i+1];
                record.kind=strict?DehumNominalPeakKind::strict:DehumNominalPeakKind::not_strict;
                if(strict)record.search_band=std::pair{frequencies[i-1],frequencies[i+1]};
            }
            result.push_back(record);
        }
        if(stopped())return {};
        return result;
    }catch(...){return {};}
}

// HE1 exact comparisons on represented nonnegative binary64 values.
// Integer units of 2^-1074: 34 limbs cover the sum of three maximum
// finite binary64 values, including carry. No FP addition/subtraction,
// overflow or rounded interval endpoint is used for classification.
using DehumReferenceDyadicSum=std::array<std::uint64_t,34>;
inline void dehum_reference_dyadic_add(DehumReferenceDyadicSum& sum,double x) noexcept
{
    const auto bits=std::bit_cast<std::uint64_t>(x);
    const auto exponent=static_cast<unsigned>((bits>>52)&0x7ffU);
    const auto fraction=bits&((std::uint64_t{1}<<52)-1);
    const auto mantissa=exponent==0?fraction:fraction|(std::uint64_t{1}<<52);
    const auto shift=exponent==0?0U:exponent-1U;
    auto word=static_cast<std::size_t>(shift/64U);
    const auto offset=shift%64U;
    const auto lo=mantissa<<offset;
    const auto hi=offset==0?std::uint64_t{0}:mantissa>>(64U-offset);
    const auto add_word=[&](std::size_t index,std::uint64_t value){
        while(value!=0&&index<sum.size()){
            const auto prior=sum[index];
            sum[index]+=value;
            value=sum[index]<prior?1U:0U;
            ++index;
        }
    };
    add_word(word,lo);
    add_word(word+1,hi);
}
[[nodiscard]] inline int dehum_reference_compare_one_to_three(
    double a,double b,double c,double d) noexcept
{
    DehumReferenceDyadicSum lhs{},rhs{};
    dehum_reference_dyadic_add(lhs,a);
    dehum_reference_dyadic_add(rhs,b);
    dehum_reference_dyadic_add(rhs,c);
    dehum_reference_dyadic_add(rhs,d);
    for(std::size_t i=lhs.size();i>0;--i)
        if(lhs[i-1]!=rhs[i-1])return lhs[i-1]<rhs[i-1]?-1:1;
    return 0;
}
enum class DehumConditionalPeakKind { edge_unassessed,not_strict,strict,unresolved };
struct DehumConditionalPeakRecord final {
    std::size_t probe_index;
    double frequency,amplitude,radius;
    DehumConditionalPeakKind kind;
    std::optional<std::pair<double,double>> search_band;
};
// Explicit supplied radii, not a provider, certificate, or confidence.
// A zero radius is only nominal unless justified outside this function.
[[nodiscard]] inline std::optional<std::vector<DehumConditionalPeakRecord>>
dehum_reference_conditional_peaks(
    std::span<const double> frequencies,std::span<const double> amplitudes,
    std::span<const double> radii,std::uint64_t fs,std::size_t probe_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||radii.size()!=amplitudes.size())return {};
    const auto nominal=dehum_reference_nominal_peaks(frequencies,amplitudes,fs,probe_cap,cancellation);
    if(!nominal)return {};
    for(double r:radii)if(stopped()||!std::isfinite(r)||r<0.)return {};
    try{
        std::vector<DehumConditionalPeakRecord> result;
        result.reserve(frequencies.size());
        for(std::size_t i=0;i<frequencies.size();++i){
            if(stopped())return {};
            DehumConditionalPeakRecord item{i,frequencies[i],amplitudes[i],radii[i],
                DehumConditionalPeakKind::edge_unassessed,{}};
            if(i!=0&&i+1<frequencies.size()){
                const auto a=amplitudes[i],r=radii[i];
                const auto strict_against=[&](std::size_t j){
                    return dehum_reference_compare_one_to_three(a,r,amplitudes[j],radii[j])>0;
                };
                const auto not_strict_against=[&](std::size_t j){
                    return (a==0.&&r==0.)||
                        dehum_reference_compare_one_to_three(amplitudes[j],radii[j],a,r)>=0;
                };
                if(strict_against(i-1)&&strict_against(i+1)){
                    item.kind=DehumConditionalPeakKind::strict;
                    item.search_band=std::pair{frequencies[i-1],frequencies[i+1]};
                }else if(not_strict_against(i-1)||not_strict_against(i+1)){
                    item.kind=DehumConditionalPeakKind::not_strict;
                }else item.kind=DehumConditionalPeakKind::unresolved;
            }
            result.push_back(item);
        }
        if(stopped())return {};
        return result;
    }catch(...){return {};}
}

// HE2 projection from one canonical series of strict-peak bands. Band
// indices are private positions in that series, not persistent IDs.
struct DehumReferenceSearchBand final {
    std::size_t probe_index;
    double low,high;
};
struct DehumReferenceDisjointSets final {
    std::size_t cells;
    std::vector<std::vector<std::size_t>> sets;
};
[[nodiscard]] inline std::optional<DehumReferenceDisjointSets>
dehum_reference_disjoint_sets(std::span<const DehumReferenceSearchBand> bands,
    std::size_t cardinality_cap,std::size_t cell_cap,std::size_t set_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||cardinality_cap==0||cell_cap==0||set_cap==0)return {};
    const auto p=bands.size(),k=std::min(p,cardinality_cap);
    constexpr auto max=(std::numeric_limits<std::size_t>::max)();
    if(p==max||k==max||p+1>cell_cap/(k+1))return {};
    const auto cols=k+1,cells=(p+1)*cols;
    for(std::size_t i=0;i<p;++i){
        if(stopped()||!std::isfinite(bands[i].low)||!std::isfinite(bands[i].high)||
           bands[i].low<=0.||bands[i].high<=bands[i].low||
           (i!=0&&(bands[i].probe_index<=bands[i-1].probe_index||
             bands[i].low<=bands[i-1].low||bands[i].high<=bands[i-1].high)))return {};
    }
    try{
        std::vector<std::size_t> next(p);
        for(std::size_t i=0;i<p;++i){
            if(stopped())return {};
            // Closed bands must be strictly separated: touching excluded.
            const auto first=bands.begin()+static_cast<std::ptrdiff_t>(i+1);
            const auto hit=std::upper_bound(first,bands.end(),bands[i].high,
                [](double end,const DehumReferenceSearchBand& candidate){return end<candidate.low;});
            next[i]=static_cast<std::size_t>(hit-bands.begin());
        }
        std::vector<std::size_t> dp(cells,0);
        const auto at=[&](std::size_t i,std::size_t j)->std::size_t&{return dp[i*cols+j];};
        for(std::size_t i=0;i<=p;++i)at(i,0)=1;
        for(std::size_t i=p;i>0;--i){
            if(stopped())return {};
            const auto row=i-1;
            for(std::size_t j=1;j<=k;++j){
                if(stopped())return {};
                const auto a=at(row+1,j),b=at(next[row],j-1);
                if(a>set_cap||b>set_cap-a)return {};
                at(row,j)=a+b;
            }
        }
        std::size_t total=0;
        for(std::size_t j=1;j<=k;++j){
            if(at(0,j)>set_cap-total)return {};
            total+=at(0,j);
        }
        DehumReferenceDisjointSets result{cells,{}};
        result.sets.reserve(total);
        // Iterative feasible-prefix DFS, size ascending then lexicographic.
        // Return original probe indices, preserve each alternative.
        for(std::size_t size=1;size<=k;++size){
            if(stopped())return {};
            if(at(0,size)==0)continue;
            std::vector<std::size_t> prefix,cursor{0};
            prefix.reserve(size);cursor.reserve(size+1);
            while(!cursor.empty()){
                if(stopped())return {};
                if(prefix.size()==size){
                    std::vector<std::size_t> selected;
                    selected.reserve(size);
                    for(auto i:prefix)selected.push_back(bands[i].probe_index);
                    if(result.sets.size()>=total)return {};
                    result.sets.push_back(std::move(selected));
                    cursor.pop_back();prefix.pop_back();
                    continue;
                }
                auto& i=cursor.back();
                if(i==p){
                    cursor.pop_back();
                    if(!prefix.empty())prefix.pop_back();
                    continue;
                }
                const auto candidate=i++;
                const auto remaining=size-prefix.size()-1;
                if(at(next[candidate],remaining)==0)continue;
                prefix.push_back(candidate);
                cursor.push_back(next[candidate]);
            }
        }
        if(stopped()||result.sets.size()!=total)return {};
        return result;
    }catch(...){return {};}
}

// HE2 -> GH1 exact dyadic coordinates, bounded to existing uint64
// rational representation. If a positive binary64 coordinate cannot
// be represented exactly, withhold rather than snap or round it.
[[nodiscard]] inline std::optional<DehumReferenceFrequency>
dehum_reference_frequency_from_binary64(double x) noexcept
{
    if(!std::isfinite(x)||x<=0.)return {};
    const auto bits=std::bit_cast<std::uint64_t>(x);
    const auto exponent=static_cast<int>((bits>>52)&0x7ffU);
    auto n=bits&((std::uint64_t{1}<<52)-1);
    if(exponent!=0)n|=std::uint64_t{1}<<52;
    if(n==0)return {};
    int shift=exponent==0?-1074:exponent-1075;
    const auto zeros=static_cast<int>(std::countr_zero(n));
    n>>=zeros;shift+=zeros;
    constexpr auto max=(std::numeric_limits<std::uint64_t>::max)();
    if(shift>=0){
        if(shift>=64||n>(max>>shift))return {};
        return DehumReferenceFrequency{n<<shift,1};
    }
    if(shift<=-64)return {};
    return DehumReferenceFrequency{n,std::uint64_t{1}<<(-shift)};
}
[[nodiscard]] inline std::optional<std::vector<DehumReferenceFrequencyBand>>
dehum_reference_project_disjoint_bands(
    std::span<const DehumReferenceSearchBand> bands,
    std::span<const std::size_t> selected_probe_indices,std::uint64_t fs,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!dehum_reference_technical_frequency_band(fs)||selected_probe_indices.empty())return {};
    // Validate the entire supplied canonical band series even if not selected.
    const auto nyquist=static_cast<double>(fs)/2.;
    for(std::size_t i=0;i<bands.size();++i)
        if(stopped()||!std::isfinite(bands[i].low)||!std::isfinite(bands[i].high)||
           bands[i].low<=0.||bands[i].high<=bands[i].low||bands[i].high>=nyquist||
           (i!=0&&(bands[i].probe_index<=bands[i-1].probe_index||
             bands[i].low<=bands[i-1].low||bands[i].high<=bands[i-1].high)))return {};
    try{
        std::vector<DehumReferenceFrequencyBand> out;
        out.reserve(selected_probe_indices.size());
        std::size_t cursor=0;
        std::optional<double> prior_end;
        for(const auto index:selected_probe_indices){
            if(stopped())return {};
            while(cursor<bands.size()&&bands[cursor].probe_index<index){
                if(stopped())return {};
                ++cursor;
            }
            if(cursor==bands.size()||bands[cursor].probe_index!=index||
               (prior_end&&bands[cursor].low<=*prior_end))return {};
            const auto lo=dehum_reference_frequency_from_binary64(bands[cursor].low);
            const auto hi=dehum_reference_frequency_from_binary64(bands[cursor].high);
            if(!lo||!hi)return {};
            out.push_back({*lo,*hi});
            prior_end=bands[cursor].high;
            ++cursor;
        }
        if(stopped())return {};
        return out;
    }catch(...){return {};}
}
}
