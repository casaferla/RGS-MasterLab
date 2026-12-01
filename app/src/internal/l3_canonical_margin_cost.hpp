#pragma once
#include "l3_m11_native_fixed_population.hpp"
namespace rgsml::app::l3_automatch::canonical {
[[nodiscard]] inline std::optional<std::array<double,4>> canonical_margin_penalties(
    const m11_frozen::NativeFixedPopulation& fixed,
    const std::vector<m08_frozen::AuthenticatedPairSlot>& population,const m08_frozen::AmountConfig& amount) {
    const auto bound=m11_frozen::bind_native_fixed_to_candidate(fixed,population,amount);
    if(!bound||population.size()!=m07_frozen::kBindings.size())return {};
    std::array<double,4> out{};
    std::vector<m11_frozen::ProtectedComponent> required;
    std::size_t index=0;
    for(std::size_t i=0;i<population.size();++i) {
        const auto domain=static_cast<std::size_t>(m07_frozen::kBindings[i].domain);
        for(std::size_t j=0;j<population[i].configured.size();++j) {
            if(index>=bound->size())return {};
            const auto& guard=(*bound)[index++];
            if(!guard.required_in_frozen_k)continue;
            required.push_back(guard);
            if(!guard.protected_by_m11_mask||guard.artistic_soft_margin<=0.0)continue;
            const auto excess=m11_frozen::protected_v1_excess(guard);
            if(!excess)return {};
            const double ratio=std::min(1.0,*excess/guard.artistic_soft_margin);
            if(!std::isfinite(ratio))return {};
            out[domain]=std::max(out[domain],0.25*ratio*ratio);
        }
    }
    if(index!=bound->size()||!m11_frozen::verify_frozen_protected_no_regression(
        required,true,fixed.exact_independent_fixed_and_endpoint_safety_attested).is_admissible())return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
