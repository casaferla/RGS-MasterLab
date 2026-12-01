#pragma once
#include "l3_native_component_residuals.hpp"
#include "l3_native_balanced_residual_attribution.hpp"
namespace rgsml::app::l3_automatch {
struct NativeComponentPriority final {
    std::size_t binding_index{},component_index{};
    std::string selector;
    double target_minus_current{},contribution{};
};
[[nodiscard]] inline std::optional<std::vector<NativeComponentPriority>>
rank_native_component_residuals(const std::vector<NativeComponentResidual>& cells,
    const BindingResiduals& residuals,const m10_frozen::TargetCost& fixed,const m10_frozen::TargetCost& current) {
    const auto attribution=balanced_residual_attribution(residuals,fixed,current);
    if(!attribution)return {};
    BindingResiduals sums{};
    std::vector<NativeComponentPriority> out;
    std::array<std::optional<std::size_t>,m07_frozen::kBindings.size()> last{};
    for(const auto& c:cells) {
        if(c.binding_index>=residuals.size()||!std::isfinite(c.target_minus_current)||
           !std::isfinite(c.mass)||c.mass<=0.0||!std::isfinite(c.weighted_loss)||c.weighted_loss<0.0)return {};
        const auto i=c.binding_index;
        if(last[i]&&*last[i]>=c.component_index)return {};
        last[i]=c.component_index;
        sums[i].residual_mass+=c.mass;sums[i].weighted_loss+=c.weighted_loss;
        if(c.weighted_loss==0.0)continue;
        if(residuals[i].weighted_loss<=0.0)return {};
        const double contribution=attribution->contributions[i]*(c.weighted_loss/residuals[i].weighted_loss);
        if(!std::isfinite(contribution)||contribution<0.0)return {};
        out.push_back({i,c.component_index,c.selector,c.target_minus_current,contribution});
    }
    for(std::size_t i=0;i<residuals.size();++i) {
        const auto within_reconciliation_tolerance=[](double a,double b){
            return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=1e-9*std::max(1.0,std::abs(b));};
        if(!within_reconciliation_tolerance(sums[i].residual_mass,residuals[i].residual_mass)||
           !within_reconciliation_tolerance(sums[i].weighted_loss,residuals[i].weighted_loss))return {};
    }
    std::stable_sort(out.begin(),out.end(),[](const auto& a,const auto& b){return a.contribution>b.contribution;});
    return out;
}
} // namespace rgsml::app::l3_automatch
