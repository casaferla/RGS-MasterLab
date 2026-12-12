#pragma once
#include "l3_canonical_draft_delta.hpp"
#include "l3_canonical_ordinary_additions.hpp"
#include "l3_m10_frozen_total_cost.hpp"
namespace rgsml::app::l3_automatch::canonical {
struct DeltaComplexity final {std::uint32_t modules{},bands{};bool mbeq{};};
// Preserve the frozen M10 normalization and all legacy rejection rules.
// MBEQ's typed ordinary payload can have 32 bands; extrapolate the same
// positive per-band cost rather than silently rejecting >12 or saturating
// the penalty. This is canonical ordinary diagnostics, not frozen M10.
[[nodiscard]] inline std::optional<double> canonical_delta_complexity_cost(const DeltaComplexity& count) {
    if(!count.mbeq)return m10_frozen::complexity_cost(count.modules,count.bands);
    return 0.5*static_cast<double>(count.modules)/8.0+
           0.5*static_cast<double>(count.bands)/12.0;
}
// Provisional ownership hypothesis: charge active changed modules and
// active bands that were changed/added/activated by the candidate, not
// unchanged user bands. This is diagnostic, not approved M09 ownership.
[[nodiscard]] inline std::optional<DeltaComplexity> delta_complexity(
    const Baseline& baseline,const CandidateDraft& candidate) {
    if(candidate.chain.instances().size()>baseline.chain.instances().size()) {
        if(!baseline.registry||candidate.registry!=baseline.registry||
           candidate.baseline_identity!=baseline.graph_identity||
           !baseline.matches(baseline.chain,baseline.bindings))return {};
        const auto adds=reconstruct_ordinary_additions(baseline.registry,baseline.chain,baseline.bindings,
            candidate.chain,candidate.bindings);
        const auto exact=m10_frozen::exact_native_graph_content(candidate.chain,candidate.bindings,*baseline.registry);
        if(!adds||!exact||*exact!=candidate.candidate_identity)return {};
        DeltaComplexity out;
        for(const auto& add:*adds) {
            ++out.modules;
            if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&add.parameters))
                for(const auto& band:eq->bands())if(band.enabled())++out.bands;
            if(const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&add.parameters)){
                out.mbeq=true;
                for(const auto& band:eq->bands())if(band.enabled())++out.bands;
            }
            if(const auto* deq=std::get_if<dsp::DynamicEqParameters>(&add.parameters))
                for(const auto& band:deq->bands())if(band.spec().enabled)++out.bands;
        }
        if(!canonical_delta_complexity_cost(out))return {};
        return out;
    }
    const auto changes=draft_delta(baseline,candidate);
    if(!changes)return {};
    DeltaComplexity out;
    for(const auto& item:*changes) {
        const auto nodes=candidate.chain.instances();
        const auto found=std::find_if(nodes.begin(),nodes.end(),[&](const auto& node){
            return node.instance_id()==item.instance;
        });
        if(found==nodes.end()||ordinary_edit_slot(found->module_type_id())!=item.slot)return {};
        if(!found->active())continue;
        ++out.modules;
        if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&item.after)) {
            const auto* old=std::get_if<dsp::ParametricEqParameters>(&item.before);
            if(!old)return {};
            for(const auto& band:eq->bands()) {
                if(!band.enabled())continue;
                if(item.prior_bypass||std::none_of(old->bands().begin(),old->bands().end(),[&](const auto& b){return b==band;}))
                    ++out.bands;
            }
        }
        if(const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&item.after)){
            const auto* old=std::get_if<dsp::MultiBandEqParameters>(&item.before);
            if(!old||!valid_mbeq_reuse_delta(item.before,item.after,item.prior_bypass,item.next_bypass,
                baseline.native_mbeq==item.instance))return {};
            out.mbeq=true;
            if(item.prior_bypass){
                for(std::size_t i=0;i<eq->bands().size();++i)
                    if(eq->bands()[i]!=old->bands()[i])++out.bands;
            }else out.bands+=static_cast<std::uint32_t>(eq->bands().size()-old->bands().size());
        }
        if(const auto* deq=std::get_if<dsp::DynamicEqParameters>(&item.after)) {
            const auto* old=std::get_if<dsp::DynamicEqParameters>(&item.before);
            if(!old)return {};
            for(const auto& band:deq->bands()) {
                if(!band.spec().enabled)continue;
                if(item.prior_bypass||std::none_of(old->bands().begin(),old->bands().end(),[&](const auto& b){return b==band;}))
                    ++out.bands;
            }
        }
    }
    if(!canonical_delta_complexity_cost(out))return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
