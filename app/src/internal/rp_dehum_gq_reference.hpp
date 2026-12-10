#pragma once
#include "../../../analysis/src/internal/dehum_he1_reference.hpp"
#include "../../../dsp/src/internal/dehum_reference_orchestration.hpp"
#include <limits>

namespace rgsml::app::internal {
// Private synchronous composition only. No H1 trigger, owner authority,
// policy, authenticated tap, bound provider, worker pool or publication.
[[nodiscard]] inline std::optional<dsp::internal::DehumReferenceIntegratedSearch>
dehum_gq_reference_search(
    std::span<const std::span<const double>> input,
    std::span<const analysis::internal::DehumHE1Support> supports,
    std::uint64_t fs,std::span<const double> frequencies,
    std::span<const std::span<const double>> explicit_radii,
    std::size_t set_cardinality,
    std::span<const dsp::internal::DehumReferenceBranch> branches,
    dsp::internal::DehumReferenceWorkCounts caps,
    const std::atomic<bool>* cancellation=nullptr)
{
    using namespace dsp::internal;
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||(input.size()!=1&&input.size()!=2)||supports.empty()||
       explicit_radii.size()%input.size()!=0||explicit_radii.size()/input.size()!=supports.size()||
       input.front().empty()||input.front().size()>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)())||
       branches.empty()||set_cardinality==0)return {};
    DehumReferenceSearchBudget budget{caps,{}};
    if(!budget.charge({}))return {};
    const auto layout=input.size()==1?audio::ChannelLayout::MONO_C:audio::ChannelLayout::STEREO_LR;
    const auto frames=static_cast<std::int64_t>(input.front().size());
    // Refuse malformed unused branch/radius inputs before scan.
    for(const auto& b:branches){
        if(stopped()||b.divisions==0||!dehum_reference_configuration_valid(fs,layout,
            frames,b.options,b.routes,b.scopes,b.section_cap,caps[5],cancellation))return {};
        if(b.harmonic){
            const auto& hh=*b.harmonic;
            if(hh.indices.empty()||!dehum_frequency_band_valid(hh.fundamental,{fs,2}))return {};
            for(std::size_t i=0;i<hh.indices.size();++i)
                if(stopped()||hh.indices[i]==0||(i!=0&&hh.indices[i]<=hh.indices[i-1]))return {};
        }
    }
    for(const auto radii:explicit_radii){
        if(stopped()||radii.size()!=frequencies.size())return {};
        for(double r:radii)if(stopped()||!std::isfinite(r)||r<0.)return {};
    }
    const auto scan=analysis::internal::dehum_he1_scan(input,supports,fs,frequencies,caps[0],cancellation);
    if(!scan||stopped()||scan->series.size()!=explicit_radii.size()||
       !budget.charge({scan->terms,0,0,0,0,0,0}))return {};
    try{
        std::vector<DehumReferenceSeriesInput> rows;
        rows.reserve(scan->series.size());
        for(std::size_t i=0;i<scan->series.size();++i){
            if(stopped())return {};
            const auto& row=scan->series[i];
            if(row.support_ordinal!=i/input.size()||row.channel!=i%input.size())return {};
            rows.push_back({row.amplitudes,explicit_radii[i]});
        }
        auto he=dehum_reference_compose_he2(frequencies,rows,supports.size(),input.size(),fs,
            set_cardinality,budget,cancellation);
        if(!he||stopped())return {};
        auto result=dehum_reference_compose_gh(std::move(*he),branches,fs,layout,frames,cancellation);
        if(stopped())return {};
        return result;
    }catch(...){return {};}
}
}
