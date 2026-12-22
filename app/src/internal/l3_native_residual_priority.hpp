#pragma once
#include "l3_native_residual_reconcile.hpp"
#include <algorithm>
#include <optional>
#include <vector>

namespace rgsml::app::l3_automatch {
struct NativeResidualContribution {
  std::size_t binding_index{};
  double domain_loss_contribution{};
};

// Diagnostic attribution only. Preserve the existing domain denominator,
// including residual mass with zero loss; never feed this into M10 ranking.
[[nodiscard]] inline std::optional<std::vector<NativeResidualContribution>>
rank_native_residual_contributions(const BindingResiduals& residuals,
    const m10_frozen::TargetCost& target) {
  if(!reconcile_binding_residuals(residuals,target))return std::nullopt;
  std::array<double,4> mass{};
  for(std::size_t i=0;i<residuals.size();++i)
    mass[static_cast<std::size_t>(m07_frozen::kBindings[i].domain)]+=residuals[i].residual_mass;
  std::vector<NativeResidualContribution> result;
  for(std::size_t i=0;i<residuals.size();++i){
    const auto d=static_cast<std::size_t>(m07_frozen::kBindings[i].domain);
    if(residuals[i].weighted_loss==0.0)continue;
    if(mass[d]<=0.0||!std::isfinite(mass[d]))return std::nullopt;
    const auto contribution=residuals[i].weighted_loss/mass[d];
    if(!std::isfinite(contribution)||contribution<0.0)return std::nullopt;
    result.push_back({i,contribution});
  }
  std::stable_sort(result.begin(),result.end(),[](const auto& a,const auto& b){
    return a.domain_loss_contribution>b.domain_loss_contribution;
  });
  return result;
}
} // namespace rgsml::app::l3_automatch
