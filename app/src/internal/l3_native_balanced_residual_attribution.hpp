#pragma once
#include "l3_native_residual_priority.hpp"

namespace rgsml::app::l3_automatch {
struct BalancedResidualAttribution final {
    std::array<double,m07_frozen::kBindings.size()> contributions{};
    double balanced_target{};
};
// This decomposition reproduces the Product balanced target arithmetic.
// It is a proposal priority only, never a new candidate acceptance rule.
[[nodiscard]] inline std::optional<BalancedResidualAttribution>
balanced_residual_attribution(const BindingResiduals& residuals,
    const m10_frozen::TargetCost& fixed,const m10_frozen::TargetCost& current) {
    const auto balanced=m10_frozen::balanced_native_target_loss(fixed,current);
    const auto ranked=rank_native_residual_contributions(residuals,current);
    if(!balanced||!ranked)return {};
    double scale_sum=0.0;std::size_t count=0;
    for(const auto& f:fixed.domain_loss)if(f) {
        scale_sum+=std::max(1.0,*f);++count;
    }
    if(!count||!std::isfinite(scale_sum))return {};
    const double n=static_cast<double>(count);
    const double factor=scale_sum/(n*n);
    BalancedResidualAttribution out;out.balanced_target=*balanced;
    double sum=0.0;
    for(const auto& item:*ranked) {
        const auto i=item.binding_index;
        const auto d=static_cast<std::size_t>(m07_frozen::kBindings[i].domain);
        if(!fixed.domain_loss[d])return {};
        const double contribution=factor*item.domain_loss_contribution/std::max(1.0,*fixed.domain_loss[d]);
        if(!std::isfinite(contribution)||contribution<0.0)return {};
        out.contributions[i]=contribution;sum+=contribution;
    }
    if(!std::isfinite(sum)||std::abs(sum-*balanced)>1e-9*std::max(1.0,*balanced))return {};
    return out;
}
} // namespace rgsml::app::l3_automatch
