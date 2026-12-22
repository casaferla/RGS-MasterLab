#pragma once
#include "l3_native_binding_residual_audit.hpp"
namespace rgsml::app::l3_automatch {
[[nodiscard]] inline bool reconcile_binding_residuals(const BindingResiduals& residuals,
    const m10_frozen::TargetCost& target,double tolerance=1e-9) noexcept {
    if(!target.valid_measured()||!std::isfinite(tolerance)||tolerance<0.0)return false;
    std::array<double,4> mass{},loss{};
    for(std::size_t i=0;i<residuals.size();++i){
        const auto& v=residuals[i];
        if(!std::isfinite(v.residual_mass)||v.residual_mass<0.0||
           !std::isfinite(v.weighted_loss)||v.weighted_loss<0.0)return false;
        const auto d=static_cast<std::size_t>(m07_frozen::kBindings[i].domain);
        mass[d]+=v.residual_mass;loss[d]+=v.weighted_loss;
    }
    for(std::size_t d=0;d<mass.size();++d){
        if(!std::isfinite(mass[d])||!std::isfinite(loss[d]))return false;
        if(!target.domain_loss[d]){
            if(mass[d]!=0.0||loss[d]!=0.0)return false;
            continue;
        }
        if(mass[d]<=0.0||!std::isfinite(*target.domain_loss[d]))return false;
        const volatile double denom=mass[d];
        const auto value=loss[d]/denom;
        if(!std::isfinite(value)||std::abs(value-*target.domain_loss[d])>
           tolerance*(std::max)(1.0,std::abs(*target.domain_loss[d])))return false;
    }
    return true;
}
} // namespace rgsml::app::l3_automatch
