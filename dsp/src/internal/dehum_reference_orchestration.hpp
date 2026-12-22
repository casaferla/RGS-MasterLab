#pragma once
#include "dehum_reference_spectral_peaks.hpp"
#include "dehum_reference_search_budget.hpp"
#include "dehum_reference_plan.hpp"
#include "dehum_reference_selection.hpp"
#include "dehum_reference_strict_benefit.hpp"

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
            if(remaining_cells==0||(remaining_sets==0&&!row.bands.empty()))return {};
            auto sets=dehum_reference_disjoint_sets(row.bands,set_cardinality,
                remaining_cells,std::max(remaining_sets,std::size_t{1}),cancellation);
            if(!sets||!out.budget.charge({0,sets->cells,sets->sets.size(),0,0,0,0}))return {};
            row.sets=std::move(sets->sets);
            out.series.push_back(std::move(row));
        }
        if(stopped())return {};
        return out;
    }catch(...){return {};}
}

// GQ1 explicit branch configuration. Presence of harmonic fields selects
// harmonic mode; independent is explicit absence, never an auto-switch.
struct DehumReferenceHarmonicBranch final {
    DehumReferenceFrequencyBand fundamental;
    std::vector<std::uint64_t> indices;
};
struct DehumReferenceBranch final {
    std::optional<DehumReferenceHarmonicBranch> harmonic;
    std::uint64_t divisions;
    std::size_t section_cap;
    std::vector<DehumReferenceShapeOption> options;
    std::vector<EqRouting> routes;
    std::vector<DehumT1Geometry> scopes;
};
struct DehumReferenceIntegratedPlan final {
    std::size_t ordinal,support_ordinal,channel,branch_ordinal,local_ordinal;
    std::vector<std::size_t> probes;
    std::vector<std::uint64_t> assignment;
    std::optional<DehumReferenceFrequency> fundamental;
    DehumReferencePhysicalPlan plan;
};
struct DehumReferenceIntegratedSearch final {
    DehumReferenceSearchBudget budget;
    std::vector<DehumReferenceIntegratedPlan> plans;
};
[[nodiscard]] inline std::optional<DehumReferenceIntegratedSearch>
dehum_reference_compose_gh(DehumReferenceHE2Search search,
    std::span<const DehumReferenceBranch> branches,std::uint64_t fs,
    audio::ChannelLayout layout,std::int64_t source_frames,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||branches.empty()||!search.budget.charge({}))return {};
    // Validate even unused branches, including empty strict projection.
    for(const auto& b:branches){
        if(stopped()||b.divisions==0||!dehum_reference_configuration_valid(fs,layout,
            source_frames,b.options,b.routes,b.scopes,b.section_cap,search.budget.caps[5],cancellation))return {};
        if(b.harmonic){
            const auto& hh=*b.harmonic;
            if(hh.indices.empty()||!dehum_frequency_band_valid(hh.fundamental,{fs,2}))return {};
            for(std::size_t i=0;i<hh.indices.size();++i)
                if(stopped()||hh.indices[i]==0||(i!=0&&hh.indices[i]<=hh.indices[i-1]))return {};
        }
    }
    try{
        DehumReferenceIntegratedSearch out{search.budget,{}};
        for(const auto& row:search.series)
            for(const auto& set:row.sets){
                if(stopped())return {};
                const auto bands=dehum_reference_project_disjoint_bands(row.bands,set,fs,cancellation);
                if(!bands)return {};
                for(std::size_t bindex=0;bindex<branches.size();++bindex){
                    if(stopped())return {};
                    const auto& b=branches[bindex];
                    const auto assignments=out.budget.caps[3]-out.budget.used[3];
                    const auto cap=std::min(out.budget.caps[4]-out.budget.used[4],
                                            out.budget.caps[5]-out.budget.used[5]);
                    if(assignments==0||cap==0)return {};
                    if(b.harmonic){
                        const auto& hh=*b.harmonic;
                        auto p=dehum_reference_materialize_harmonic(*bands,hh.indices,hh.fundamental,
                            fs,layout,source_frames,b.divisions,b.options,b.routes,b.scopes,
                            b.section_cap,assignments,cap,cap,cancellation);
                        if(!p||!out.budget.charge({0,0,0,p->assignments,p->grid_nodes,p->plans.size(),0}))return {};
                        for(auto& local:p->plans){
                            if(stopped())return {};
                            out.plans.push_back({out.plans.size(),row.support_ordinal,row.channel,bindex,
                                local.ordinal,set,std::move(local.assignment),local.fundamental,std::move(local.plan)});
                        }
                    }else{
                        auto p=dehum_reference_materialize_independent(*bands,fs,layout,source_frames,
                            b.divisions,b.options,b.routes,b.scopes,b.section_cap,assignments,cap,cap,cancellation);
                        // Python GH independent mode charges one assignment and
                        // original-band grid work, not the clipped node count.
                        if(!p||!out.budget.charge({0,0,0,1,p->grid_work_upper,p->plans.size(),0}))return {};
                        for(auto& local:p->plans){
                            if(stopped())return {};
                            out.plans.push_back({out.plans.size(),row.support_ordinal,row.channel,bindex,
                                local.provenance.ordinal,set,{},std::nullopt,std::move(local)});
                        }
                    }
                }
            }
        if(stopped()||!out.budget.charge({0,0,0,0,0,0,out.plans.size()}))return {};
        return out;
    }catch(...){return {};}
}

// Private RE1/S-B receipt adapter. The caller supplies the actual full
// native pair and independently justified evidence and hard-gate inputs.
// No provenance or owner authentication, rendering, policy issuance,
// nominal-to-certified promotion, or publication is performed here.
struct DehumReferenceReceiptPremises final {
    bool exact_study_binding,complete,current,actual_pair_verified,independent_bound;
    std::optional<bool> technical,spectral,local;
};
[[nodiscard]] inline std::optional<DehumReferenceComparison>
dehum_reference_pair_receipt(std::size_t ordinal,
    std::span<const std::span<const double>> x,
    std::span<const std::span<const double>> y,
    std::span<const std::span<const double>> estimated_hum,
    double radius,std::size_t sample_cap,
    const DehumReferenceReceiptPremises& premises,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!premises.exact_study_binding||!premises.complete||!premises.current||
       !premises.actual_pair_verified||(x.size()!=1&&x.size()!=2)||
       x.size()!=y.size()||x.size()!=estimated_hum.size()||x.front().empty()||
       x.front().size()>sample_cap/x.size()||!std::isfinite(radius)||radius<0.)return {};
    const auto frames=x.front().size();
    for(std::size_t ch=0;ch<x.size();++ch)
        if(x[ch].size()!=frames||y[ch].size()!=frames||estimated_hum[ch].size()!=frames)return {};
    DehumReferenceComparison result{ordinal,premises.technical,premises.spectral,premises.local,{}};
    if(!premises.independent_bound){
        // No independently justified radius/profile: retain UNKNOWN,
        // never infer a zero radius or certify a nominal result.
        for(std::size_t ch=0;ch<x.size();++ch)
            for(std::size_t i=0;i<frames;++i)
                if(stopped()||!std::isfinite(x[ch][i])||!std::isfinite(y[ch][i])||
                   !std::isfinite(estimated_hum[ch][i]))return {};
        if(stopped())return {};
        return result;
    }
    const auto exact=dehum_reference_strict_benefit_planar(x,y,estimated_hum,radius,
        sample_cap,true,cancellation,true);
    if(!exact||stopped())return {};
    result.certified_upper=exact->finite_upper;
    return result; // conditional mathematical study receipt only
}

// GQ1 complete receipt reconciliation for a single PRIVATE integrated
// study. These booleans are supplied premises, not authentication.
// No best-so-far result, no nominal score promoted to certified upper.
// No worker or this helper may issue an owner publication.
[[nodiscard]] inline std::optional<DehumReferenceSelection>
dehum_reference_reconcile_receipts(
    const DehumReferenceIntegratedSearch& search,
    std::span<const DehumReferenceComparison> receipts,
    bool exact_study_binding,bool complete,bool policy_present,bool current,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!exact_study_binding||!complete||!policy_present||!current)return {};
    auto budget=search.budget;
    if(!budget.charge({})||budget.used[5]!=search.plans.size()||
       budget.used[6]!=search.plans.size()||receipts.size()!=search.plans.size())return {};
    for(std::size_t i=0;i<search.plans.size();++i)
        if(stopped()||search.plans[i].ordinal!=i)return {};
    // Existing S-A/S-B selector checks every receipt exactly once,
    // handles UNKNOWN separately from FAIL, uses strict negative bound,
    // and breaks ties by canonical ordinal, never completion order.
    auto selected=select_dehum_reference(receipts,search.plans.size(),
        exact_study_binding,complete,policy_present,stopped());
    if(!selected||stopped())return {};
    return selected;
}
}
