#pragma once
#include "l3_m11_native_fixed_assessment.hpp"
#include <array>
#include <cmath>
#include <optional>
namespace rgsml::app::l3_automatch {
struct BindingResidualAudit final {
    std::size_t configured{},eligible{},protected_components{},unsupported{};
    double residual_mass{},weighted_loss{};
    std::optional<double> mean_loss;
};
using BindingResiduals=std::array<BindingResidualAudit,m07_frozen::kBindings.size()>;
// Diagnostic decomposition of the existing frozen target cost, not a
// new objective. No reweighting, no fabricated support, no safety change.
[[nodiscard]] inline std::optional<BindingResiduals> native_binding_residuals(
    const m11_frozen::NativeFixedPopulation& fixed,
    const std::vector<m08_frozen::AuthenticatedPairSlot>& candidate,
    const m08_frozen::AmountConfig& amount,const std::array<bool,4>& corrective) {
    auto pop=m08_frozen::build_targeted_population(amount,candidate,corrective);
    const auto guards=m11_frozen::bind_native_fixed_to_candidate(fixed,candidate,amount);
    if(!pop.value||!guards||candidate.size()!=m07_frozen::kBindings.size())return {};
    BindingResiduals out;
    std::array<std::size_t,4> offsets{};
    std::size_t k=0;
    for(std::size_t i=0;i<candidate.size();++i){
        auto& dst=out[i];
        const auto d=static_cast<std::size_t>(m07_frozen::kBindings[i].domain);
        auto& domain=pop.value->objective_input[d];
        for(std::size_t j=0;j<candidate[i].configured.size();++j){
            if(k>=guards->size()||offsets[d]>=domain.configured.size())return {};
            auto& c=domain.configured[offsets[d]++];
            const auto& guard=(*guards)[k++];
            ++dst.configured;
            if(guard.required_in_frozen_k)c.protected_from_correction=guard.protected_by_m11_mask;
            if(!domain.requested_corrective||!c.eligible_for_correction)continue;
            ++dst.eligible;
            if(c.protected_from_correction)++dst.protected_components;
            if(c.pair_support==0.0){++dst.unsupported;continue;}
            if(c.protected_from_correction)continue;
            if(!c.candidate_z||!c.optimization_target_z||
               !std::isfinite(c.comparison_scale)||c.comparison_scale<=0.0)return {};
            const double mass=c.configured_mass*c.pair_support;
            const double residual=(*c.candidate_z-*c.optimization_target_z)/c.comparison_scale;
            const double loss=m10_frozen::robust_residual_loss(residual);
            if(!std::isfinite(mass)||mass<=0.0||!std::isfinite(loss))return {};
            dst.residual_mass+=mass;
            dst.weighted_loss+=mass*loss;
            if(!std::isfinite(dst.residual_mass)||!std::isfinite(dst.weighted_loss))return {};
        }
        if(dst.residual_mass>0.0){
            const volatile double denom=dst.residual_mass;
            dst.mean_loss=dst.weighted_loss/denom;
            if(!std::isfinite(*dst.mean_loss))return {};
        }
    }
    if(k!=guards->size())return {};
    for(std::size_t d=0;d<offsets.size();++d)
        if(offsets[d]!=pop.value->objective_input[d].configured.size())return {};
    // Reuse the authoritative population's coverage/dropout validation.
    if(!m10_frozen::compute_frozen_target_cost(pop.value->objective_input).valid_measured())return {};
    return out;
}
} // namespace rgsml::app::l3_automatch
