#pragma once
#include "dehum_reference_frequency.hpp"
#include "dehum_reference_search_budget.hpp"
#include <rgsml/dsp/dehum_p1_p3_preflight.hpp>
#include <rgsml/dsp/dehum_t1_geometry.hpp>

namespace rgsml::dsp::internal {
// Explicit options only. Not a preset, public schema, or authorization.
struct DehumReferenceShapeOption final {
    EqFilterType shape;
    double q;
    std::optional<double> depth_db;
    bool operator==(const DehumReferenceShapeOption&) const = default;
};
struct DehumReferencePhysicalPlan final {
    DehumReferenceBankOrdinal provenance;
    EqRouting routing;
    DehumT1Geometry region;
    std::vector<DehumSectionPreflight> sections;
};
[[nodiscard]] inline bool dehum_reference_same_scope(
    DehumT1Geometry a,DehumT1Geometry b) noexcept
{
    return a.source_frames==b.source_frames&&a.begin==b.begin&&a.end==b.end&&
        a.left_ramp==b.left_ramp&&a.right_ramp==b.right_ramp;
}
// Validate unused configuration too, including a request with no compatible hypotheses.
[[nodiscard]] inline bool dehum_reference_configuration_valid(
    std::uint64_t fs,audio::ChannelLayout layout,std::int64_t source_frames,
    std::span<const DehumReferenceShapeOption> options,std::span<const EqRouting> routes,
    std::span<const DehumT1Geometry> scopes,std::size_t section_cap,std::size_t plan_cap,
    const std::atomic<bool>* cancellation=nullptr) noexcept
{
    const auto stopped=[cancellation]{
        return cancellation&&cancellation->load(std::memory_order_acquire);
    };
    if(stopped()||!dehum_reference_technical_frequency_band(fs)||source_frames<=0||
       options.empty()||routes.empty()||scopes.empty()||section_cap==0||section_cap>12||
       plan_cap==0)return false;
    const auto rate=static_cast<double>(fs);
    // Validate all explicit options/routes/scopes even for empty bank output.
    for(std::size_t i=0;i<options.size();++i){
        if(stopped())return false;
        const auto& option=options[i];
        const DehumSectionPreflight sample{option.shape,20.,option.q,option.depth_db,true};
        if(!dehum_p1_p3_structurally_valid(EqRouting::STEREO,
                std::span<const DehumSectionPreflight>(&sample,1),rate,layout))return false;
        for(std::size_t j=0;j<i;++j)if(options[j]==option)return false;
    }
    for(std::size_t i=0;i<routes.size();++i){
        if(stopped()||!dehum_p1_p3_structurally_valid(routes[i],{},rate,layout))return false;
        for(std::size_t j=0;j<i;++j)if(routes[j]==routes[i])return false;
    }
    for(std::size_t i=0;i<scopes.size();++i){
        if(stopped()||scopes[i].source_frames!=source_frames||
           !dehum_t1_geometry_valid(scopes[i]))return false;
        for(std::size_t j=0;j<i;++j)
            if(dehum_reference_same_scope(scopes[j],scopes[i]))return false;
    }
    return !stopped();
}
// One already explicitly defined hypothesis/group; materialize ALL plans
// or withhold. No cross-hypothesis dedup or worker/render/publication here.
[[nodiscard]] inline std::optional<std::vector<DehumReferencePhysicalPlan>>
dehum_reference_materialize_group(
    std::span<const std::vector<DehumReferenceFrequency>> lines,std::uint64_t fs,
    audio::ChannelLayout layout,std::int64_t source_frames,
    std::span<const DehumReferenceShapeOption> options,std::span<const EqRouting> routes,
    std::span<const DehumT1Geometry> scopes,std::size_t section_cap,std::size_t plan_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{
        return cancellation&&cancellation->load(std::memory_order_acquire);
    };
    if(!dehum_reference_configuration_valid(fs,layout,source_frames,options,routes,
        scopes,section_cap,plan_cap,cancellation))return {};
    const auto rate=static_cast<double>(fs);
    const auto centres=dehum_reference_binary64_centres(lines,fs,cancellation);
    if(!centres)return {};
    try{
        std::vector<std::size_t> weights;
        weights.reserve(centres->size());
        for(const auto& line:*centres){
            if(stopped()||line.size()>plan_cap/options.size())return {};
            weights.push_back(line.size()*options.size());
        }
        auto ordinals=dehum_reference_bank_ordinals(weights,section_cap,routes.size(),
            scopes.size(),plan_cap,cancellation);
        if(!ordinals)return {};
        std::vector<DehumReferencePhysicalPlan> out;
        out.reserve(ordinals->size());
        for(auto& ordinal:*ordinals){
            if(stopped())return {};
            DehumReferencePhysicalPlan plan{std::move(ordinal),EqRouting::STEREO,{},{}};
            plan.routing=routes[plan.provenance.route_index];
            plan.region=scopes[plan.provenance.scope_index];
            plan.sections.reserve(plan.provenance.choices.size());
            for(const auto& choice:plan.provenance.choices){
                const auto centre=(*centres)[choice.line_index][choice.choice_index/options.size()];
                const auto& option=options[choice.choice_index%options.size()];
                plan.sections.push_back({option.shape,centre,option.q,option.depth_db,true});
            }
            if(!dehum_p1_p3_structurally_valid(plan.routing,plan.sections,rate,layout))return {};
            out.push_back(std::move(plan));
        }
        if(stopped())return {};
        return out;
    }catch(...){return {};}
}

// GH1/GH2 aggregate explicit harmonic search. Global ordinal is assigned
// before any rendering; retain exact assignment/grid/local provenance.
struct DehumReferenceHarmonicPlan final {
    std::size_t ordinal,assignment_ordinal,grid_ordinal;
    std::vector<std::uint64_t> assignment;
    DehumReferenceFrequency fundamental;
    DehumReferencePhysicalPlan plan;
};
struct DehumReferenceHarmonicPlans final {
    std::size_t assignments,grid_nodes;
    std::vector<DehumReferenceHarmonicPlan> plans;
};
[[nodiscard]] inline std::optional<DehumReferenceHarmonicPlans>
dehum_reference_materialize_harmonic(
    std::span<const DehumReferenceFrequencyBand> bands,
    std::span<const std::uint64_t> allowed_indices,DehumReferenceFrequencyBand fundamental,
    std::uint64_t fs,audio::ChannelLayout layout,std::int64_t source_frames,
    std::uint64_t divisions,std::span<const DehumReferenceShapeOption> options,
    std::span<const EqRouting> routes,std::span<const DehumT1Geometry> scopes,
    std::size_t section_cap,std::size_t assignment_cap,std::size_t grid_cap,std::size_t plan_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(!dehum_reference_configuration_valid(fs,layout,source_frames,options,routes,
        scopes,section_cap,plan_cap,cancellation))return {};
    // GH2 grid-work also bounded by max_plans; no truncation.
    const auto search=dehum_reference_harmonic_grids(bands,allowed_indices,fundamental,
        fs,divisions,assignment_cap,std::min(grid_cap,plan_cap),cancellation);
    if(!search||stopped())return {};
    try{
        std::vector<std::size_t> counts;
        counts.reserve(search->nodes.size());
        std::size_t total=0;
        // Count and check representability for ALL groups before plan expansion.
        for(const auto& node:search->nodes){
            if(stopped())return {};
            const auto centres=dehum_reference_binary64_centres(node.lines,fs,cancellation);
            if(!centres)return {};
            std::vector<std::size_t> weights;
            weights.reserve(centres->size());
            for(const auto& line:*centres){
                if(stopped()||line.size()>plan_cap/options.size())return {};
                weights.push_back(line.size()*options.size());
            }
            const auto count=dehum_reference_bank_count(weights,section_cap,routes.size(),
                scopes.size(),plan_cap);
            if(!count||*count>plan_cap-total)return {};
            counts.push_back(*count);
            total+=*count;
        }
        DehumReferenceHarmonicPlans result{search->assignment_count,search->grid_count,{}};
        result.plans.reserve(total);
        for(std::size_t i=0;i<search->nodes.size();++i){
            if(stopped())return {};
            const auto& node=search->nodes[i];
            auto plans=dehum_reference_materialize_group(node.lines,fs,layout,source_frames,
                options,routes,scopes,section_cap,std::max(counts[i],std::size_t{1}),cancellation);
            if(!plans||plans->size()!=counts[i])return {};
            for(auto& plan:*plans){
                if(stopped())return {};
                result.plans.push_back({result.plans.size(),node.assignment_ordinal,
                    node.grid_ordinal,node.assignment,node.fundamental,std::move(plan)});
            }
        }
        if(stopped()||result.plans.size()!=total)return {};
        return result;
    }catch(...){return {};}
}

// Independent GH1/GH2 path. Fundamental and harmonic assignment are
// inapplicable, not synthesized. Local bank ordinals are globally unique
// within this single explicit group. No implicit mode switching.
struct DehumReferenceIndependentPlans final {
    std::size_t grid_work_upper,grid_nodes;
    std::vector<DehumReferencePhysicalPlan> plans;
};
[[nodiscard]] inline std::optional<DehumReferenceIndependentPlans>
dehum_reference_materialize_independent(
    std::span<const DehumReferenceFrequencyBand> bands,
    std::uint64_t fs,audio::ChannelLayout layout,std::int64_t source_frames,
    std::uint64_t divisions,std::span<const DehumReferenceShapeOption> options,
    std::span<const EqRouting> routes,std::span<const DehumT1Geometry> scopes,
    std::size_t section_cap,std::size_t band_cap,std::size_t grid_cap,std::size_t plan_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(!dehum_reference_configuration_valid(fs,layout,source_frames,options,routes,
        scopes,section_cap,plan_cap,cancellation)||bands.empty()||band_cap==0||
        bands.size()>band_cap||divisions==0||grid_cap==0)return {};
    // GH2 permits a conservative grid-work bound from original bands.
    // Charge before clipping to the filter envelope, separately from
    // the actual number of available centre nodes.
    const auto cap=std::min(grid_cap,plan_cap);
    std::size_t upper=0;
    const DehumReferenceFrequency nyquist{fs,2};
    for(std::size_t i=0;i<bands.size();++i){
        if(stopped()||!dehum_frequency_band_valid(bands[i],nyquist)||
           (i!=0&&dehum_frequency_compare(bands[i-1].high,bands[i].low)>=0))return {};
        const bool point=dehum_frequency_compare(bands[i].low,bands[i].high)==0;
        if(!point&&divisions>=cap-upper)return {};
        const auto n=point?std::size_t{1}:static_cast<std::size_t>(divisions)+1;
        if(n>cap-upper)return {};
        upper+=n;
    }
    const auto lines=dehum_reference_independent_grids(bands,fs,divisions,cap,cancellation);
    if(!lines||stopped())return {};
    std::size_t actual=0;
    for(const auto& line:*lines){
        if(stopped()||line.size()>upper-actual)return {};
        actual+=line.size();
    }
    auto plans=dehum_reference_materialize_group(*lines,fs,layout,source_frames,
        options,routes,scopes,section_cap,plan_cap,cancellation);
    if(!plans||stopped())return {};
    return DehumReferenceIndependentPlans{upper,actual,std::move(*plans)};
}
}
