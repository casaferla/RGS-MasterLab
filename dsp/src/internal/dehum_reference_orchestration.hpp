#pragma once
#include "dehum_reference_spectral_peaks.hpp"
#include "dehum_reference_search_budget.hpp"

namespace rgsml::dsp::internal {
// GQ1 private HE2 stage: explicit series in support-major/channel-minor
// order, no pooling. Input is trusted study data, not authenticated PCM
// evidence. All counters are abstract work, not host admission.
struct DehumReferenceSeriesInput final {
    std::span<const double> amplitudes,radii;
};
struct DehumReferenceSeriesSets final {
    std::size_t support_ordinal,channel;
    std::vector<DehumConditionalPeakRecord> peaks;
    std::vector<DehumReferenceSearchBand> bands;
    std::vector<std::vector<std::size_t>> sets;
};
struct DehumReferenceHE2Search final {
    DehumReferenceSearchBudget budget;
    std::vector<DehumReferenceSeriesSets> series;
};
[[nodiscard]] inline std::optional<DehumReferenceHE2Search>
dehum_reference_compose_he2(std::span<const double> frequencies,
    std::span<const DehumReferenceSeriesInput> input,std::size_t supports,
    std::size_t channels,std::uint64_t fs,std::size_t set_cardinality,
    DehumReferenceSearchBudget budget,const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||supports==0||(channels!=1&&channels!=2)||
       input.size()%channels!=0||input.size()/channels!=supports||
       set_cardinality==0||!budget.charge({}))return {};
    try{
        DehumReferenceHE2Search out{budget,{}};
        out.series.reserve(input.size());
        for(std::size_t i=0;i<input.size();++i){
            if(stopped())return {};
            auto peaks=dehum_reference_conditional_peaks(frequencies,input[i].amplitudes,
                input[i].radii,fs,frequencies.size(),cancellation);
            if(!peaks)return {};
            DehumReferenceSeriesSets row{i/channels,i%channels,std::move(*peaks),{},{}};
            for(const auto& peak:row.peaks){
                if(stopped())return {};
                if(peak.kind==DehumConditionalPeakKind::strict){
                    if(!peak.search_band)return {};
                    row.bands.push_back({peak.probe_index,peak.search_band->first,peak.search_band->second});
                }
            }
            const auto remaining_cells=out.budget.caps[1]-out.budget.used[1];
            const auto remaining_sets=out.budget.caps[2]-out.budget.used[2];
            if(remaining_cells==0||remaining_sets==0)return {};
            auto sets=dehum_reference_disjoint_sets(row.bands,set_cardinality,
                remaining_cells,remaining_sets,cancellation);
            if(!sets||!out.budget.charge({0,sets->cells,sets->sets.size(),0,0,0,0}))return {};
            row.sets=std::move(sets->sets);
            out.series.push_back(std::move(row));
        }
        if(stopped())return {};
        return out;
    }catch(...){return {};}
}
}
