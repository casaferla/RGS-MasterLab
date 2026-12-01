#pragma once
#include "l3_native_balanced_residual_attribution.hpp"
#include "l3_canonical_residual_routes.hpp"
#include "l3_canonical_idir_priority.hpp"

namespace rgsml::app::l3_automatch::canonical {
[[nodiscard]] inline std::optional<std::vector<IDIRPriority>> balanced_idir_priorities(
    const BindingResiduals& residuals,const m10_frozen::TargetCost& fixed,
    const m10_frozen::TargetCost& current,const InteractionMask& eligible) {
    const auto attribution=balanced_residual_attribution(residuals,fixed,current);
    if(!attribution)return {};
    std::array<double,7> weights{};
    for(std::size_t i=0;i<attribution->contributions.size();++i) {
        const auto routes=residual_routes(m07_frozen::kBindings[i].binding_id);
        std::size_t available=0;
        for(std::size_t k=0;k<routes.size();++k)if(routes[k]&&eligible[k])++available;
        if(!available)continue;
        // Split shared hypotheses rather than double-counting their loss.
        const double share=attribution->contributions[i]/static_cast<double>(available);
        for(std::size_t k=0;k<routes.size();++k)if(routes[k]&&eligible[k])weights[k]+=share;
    }
    std::vector<IDIRPriority> result;
    for(std::size_t i=0;i<weights.size();++i) {
        if(!std::isfinite(weights[i]))return {};
        if(weights[i]>0.0)result.push_back({static_cast<Slot>(i),weights[i]});
    }
    std::stable_sort(result.begin(),result.end(),[](const auto& a,const auto& b){
        return a.evidence_weight>b.evidence_weight;
    });
    return result;
}
} // namespace rgsml::app::l3_automatch::canonical
