#pragma once
#include "../l3_native_binding_residual_audit.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Read-only view of the existing measured M07/M08/M10/M11 authority.
// Values are canonical transformed coordinates, not reconstructed raw units.
// No analytic prediction is admissible as input to this view.
struct BindingResidualRow final {
    std::string binding_id,source_feature_id,exact_feature_dependency;
    std::size_t component{};
    m07_frozen::Domain domain{};
    m07_frozen::Transform transform{};
    bool requested{},corrective{},valid_current{},required_in_k{},protected_component{};
    double support{},configured_mass{},scale{};
    m08_frozen::CanonicalCoordinate prepared,reference;
    std::optional<double> fixed_z,candidate_z,desired_z;
    m08_frozen::CandidateNativeObservation native;
    std::optional<double> reference_minus_fixed,reference_minus_candidate,
        desired_minus_candidate,standardized_target_residual,protected_excess;
};
struct NativeBindingLedger final {
    std::vector<BindingResidualRow> rows;
    m10_frozen::TargetCost authoritative_cost;
    std::optional<BindingResiduals> binding_loss;
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
[[nodiscard]] inline std::optional<NativeBindingLedger> build_native_binding_ledger(
    const m11_frozen::NativeFixedPopulation& fixed,
    const std::vector<m08_frozen::AuthenticatedPairSlot>& measured_candidate,
    const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,const std::array<bool,4>& corrective) {
    if(!amount.independent_amount_revision||!std::isfinite(amount.global)||
       amount.global<0.0||amount.global>1.0)return {};
    for(std::size_t d=0;d<4U;++d)
        if((corrective[d]&&!requested[d])||!std::isfinite(amount.domains[d])||
           amount.domains[d]<0.0||amount.domains[d]>1.0)return {};
    auto pop=m08_frozen::build_targeted_population(amount,measured_candidate,corrective);
    const auto guards=m11_frozen::bind_native_fixed_to_candidate(fixed,measured_candidate,amount);
    if(!pop.value||!guards)return {};
    NativeBindingLedger ledger;
    std::array<std::size_t,4> offsets{};
    std::size_t k=0;
    for(std::size_t i=0;i<measured_candidate.size();++i){
        const auto& b=m07_frozen::kBindings[i];
        const auto& slot=measured_candidate[i];
        const auto d=static_cast<std::size_t>(b.domain);
        auto& domain=pop.value->objective_input[d];
        for(std::size_t j=0;j<slot.configured.size();++j){
            if(k>=guards->size()||offsets[d]>=domain.configured.size())return {};
            auto& c=domain.configured[offsets[d]++];
            const auto& g=(*guards)[k++];
            const auto& x=slot.configured[j];
            const auto& f=fixed.measured_fixed[i].configured[j];
            if(g.required_in_frozen_k)c.protected_from_correction=g.protected_by_m11_mask;
            BindingResidualRow row;
            row.binding_id=slot.binding_id;row.source_feature_id=slot.source_feature_id;
            row.exact_feature_dependency=slot.exact_feature_dependency;row.component=j;
            row.domain=b.domain;row.transform=b.transform;row.requested=requested[d];
            row.corrective=corrective[d];row.valid_current=x.current_valid;
            row.required_in_k=g.required_in_frozen_k;row.protected_component=c.protected_from_correction;
            row.support=c.pair_support;row.configured_mass=c.configured_mass;
            row.scale=c.comparison_scale;row.prepared=x.prepared;row.reference=x.reference;
            row.native=x.candidate_native;
            if(x.current_valid&&c.pair_support>0.0){
                row.fixed_z=f.current_candidate_z;row.candidate_z=c.candidate_z;
                row.desired_z=c.optimization_target_z;
                if(!row.reference.z||!row.fixed_z||!row.candidate_z||!row.desired_z)return {};
                row.reference_minus_fixed=*row.reference.z-*row.fixed_z;
                row.reference_minus_candidate=*row.reference.z-*row.candidate_z;
                row.desired_minus_candidate=*row.desired_z-*row.candidate_z;
                // Sign matches the existing M10 loss convention.
                row.standardized_target_residual=-*row.desired_minus_candidate/row.scale;
                if(!std::isfinite(*row.reference_minus_fixed)||
                   !std::isfinite(*row.reference_minus_candidate)||
                   !std::isfinite(*row.standardized_target_residual))return {};
                if(row.protected_component){
                    row.protected_excess=m11_frozen::protected_v1_excess(g);
                    if(!row.protected_excess)return {};
                }
            }
            ledger.rows.push_back(std::move(row));
        }
    }
    if(k!=guards->size())return {};
    for(std::size_t d=0;d<4U;++d)
        if(offsets[d]!=pop.value->objective_input[d].configured.size())return {};
    ledger.authoritative_cost=m10_frozen::compute_frozen_target_cost(pop.value->objective_input);
    ledger.binding_loss=native_binding_residuals(fixed,measured_candidate,amount,corrective);
    return ledger;
}
} // namespace rgsml::app::l3_automatch::engine_v3
