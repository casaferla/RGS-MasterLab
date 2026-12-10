#pragma once
#include "dehum_reference_frequency.hpp"
#include <cmath>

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
}
