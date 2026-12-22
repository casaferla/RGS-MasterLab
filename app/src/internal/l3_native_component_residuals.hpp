#pragma once
#include "l3_native_binding_residual_audit.hpp"
#include "l3_native_residual_reconcile.hpp"
#include <string>
namespace rgsml::app::l3_automatch {
struct NativeComponentResidual final {
    std::size_t binding_index{},component_index{};
    std::string selector;
    double target_minus_current{},mass{},weighted_loss{};
};
// Exact M07 slot order, same M08 target and M11 mask as diagnostic
// target loss. Only actual positive-support unprotected components.
[[nodiscard]] inline std::optional<std::vector<NativeComponentResidual>>
native_component_residuals(const m11_frozen::NativeFixedPopulation& fixed,
    const std::vector<m08_frozen::AuthenticatedPairSlot>& candidate,
    const m08_frozen::AmountConfig& amount,const std::array<bool,4>& corrective,
    const BindingResiduals& expected) {
    auto pop=m08_frozen::build_targeted_population(amount,candidate,corrective);
    const auto guards=m11_frozen::bind_native_fixed_to_candidate(fixed,candidate,amount);
    if(!pop.value||!guards||candidate.size()!=m07_frozen::kBindings.size())return {};
    std::array<std::size_t,4> offsets{};
    std::size_t k=0;
    std::vector<NativeComponentResidual> out;
    for(std::size_t i=0;i<candidate.size();++i) {
        const auto d=static_cast<std::size_t>(m07_frozen::kBindings[i].domain);
        auto& domain=pop.value->objective_input[d];
        double mass_sum=0.0,loss_sum=0.0;
        for(std::size_t j=0;j<candidate[i].configured.size();++j) {
            if(k>=guards->size()||offsets[d]>=domain.configured.size())return {};
            auto& c=domain.configured[offsets[d]++];
            const auto& guard=(*guards)[k++];
            if(guard.required_in_frozen_k)c.protected_from_correction=guard.protected_by_m11_mask;
            if(!domain.requested_corrective||!c.eligible_for_correction||c.protected_from_correction||c.pair_support==0.0)continue;
            if(!c.candidate_z||!c.optimization_target_z||!std::isfinite(c.comparison_scale)||c.comparison_scale<=0.0)return {};
            const double mass=c.configured_mass*c.pair_support;
            const double delta=*c.optimization_target_z-*c.candidate_z;
            const double loss=mass*robust_residual_loss(delta/c.comparison_scale);
            if(!std::isfinite(delta)||!std::isfinite(mass)||mass<=0.0||!std::isfinite(loss)||loss<0.0)return {};
            out.push_back({i,j,candidate[i].configured[j].candidate_native.selector,delta,mass,loss});
            mass_sum+=mass;loss_sum+=loss;
        }
        const auto within_reconciliation_tolerance=[](double a,double b){
            return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=1e-9*std::max(1.0,std::abs(b));};
        if(!within_reconciliation_tolerance(mass_sum,expected[i].residual_mass)||!within_reconciliation_tolerance(loss_sum,expected[i].weighted_loss))return {};
    }
    if(k!=guards->size())return {};
    for(std::size_t d=0;d<offsets.size();++d)if(offsets[d]!=pop.value->objective_input[d].configured.size())return {};
    if(!m10_frozen::compute_frozen_target_cost(pop.value->objective_input).valid_measured())return {};
    return out;
}
} // namespace rgsml::app::l3_automatch
