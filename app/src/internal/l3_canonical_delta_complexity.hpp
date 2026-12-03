#pragma once
#include "l3_canonical_draft_delta.hpp"
#include "l3_m10_frozen_total_cost.hpp"
namespace rgsml::app::l3_automatch::canonical {
struct DeltaComplexity final {std::uint32_t modules{},bands{};};
// Provisional ownership hypothesis: charge active changed modules and
// active bands that were changed/added/activated by the candidate, not
// unchanged user bands. This is diagnostic, not approved M09 ownership.
[[nodiscard]] inline std::optional<DeltaComplexity> delta_complexity(
    const Baseline& baseline,const CandidateDraft& candidate) {
    const auto changes=draft_delta(baseline,candidate);
    if(!changes)return {};
    DeltaComplexity out;
    for(const auto& item:*changes) {
        const auto nodes=candidate.chain.instances();
        const auto found=std::find_if(nodes.begin(),nodes.end(),[&](const auto& node){
            return node.instance_id()==item.instance;
        });
        if(found==nodes.end()||slot_for_type(found->module_type_id())!=item.slot)return {};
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
    if(!m10_frozen::complexity_cost(out.modules,out.bands))return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
