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
    if(stopped()||!dehum_reference_technical_frequency_band(fs)||source_frames<=0||
       options.empty()||routes.empty()||scopes.empty()||section_cap==0||section_cap>12||
       plan_cap==0)return {};
    const auto rate=static_cast<double>(fs);
    // Validate all explicit options/routes/scopes even for empty bank output.
    for(std::size_t i=0;i<options.size();++i){
        if(stopped())return {};
        const auto& option=options[i];
        const DehumSectionPreflight sample{option.shape,20.,option.q,option.depth_db,true};
        if(!dehum_p1_p3_structurally_valid(EqRouting::STEREO,
                std::span<const DehumSectionPreflight>(&sample,1),rate,layout))return {};
        for(std::size_t j=0;j<i;++j)if(options[j]==option)return {};
    }
    for(std::size_t i=0;i<routes.size();++i){
        if(stopped()||!dehum_p1_p3_structurally_valid(routes[i],{},rate,layout))return {};
        for(std::size_t j=0;j<i;++j)if(routes[j]==routes[i])return {};
    }
    for(std::size_t i=0;i<scopes.size();++i){
        if(stopped()||scopes[i].source_frames!=source_frames||
           !dehum_t1_geometry_valid(scopes[i]))return {};
        for(std::size_t j=0;j<i;++j)
            if(dehum_reference_same_scope(scopes[j],scopes[i]))return {};
    }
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
}
