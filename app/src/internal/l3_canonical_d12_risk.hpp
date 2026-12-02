#pragma once
#include "l3_m11_shadow_protection_ledger.hpp"
#include <algorithm>
#include <cmath>

namespace rgsml::app::l3_automatch::canonical {
// Diagnostic proposal signal, never an Achieved rescale or permission
// to ignore another binding. A missing D12 population is not zero risk.
struct D12Risk final {
    std::size_t measured{},protected_count{},strict_vetoes{},zero_margin_excess{};
    double maximum_margin_ratio{},weighted_square{},max_absolute_raw_rho_delta{};
    [[nodiscard]] constexpr bool authorizes_product_publication()const noexcept{return false;}
};
[[nodiscard]] inline std::optional<D12Risk> measured_d12_risk(
    const m11_frozen::ProtectionShadow& shadow) {
    D12Risk out;
    std::size_t binding_index=m07_frozen::kBindings.size();
    for(std::size_t i=0;i<m07_frozen::kBindings.size();++i)
        if(m07_frozen::kBindings[i].binding_id=="rgsml.reference-match.binding.dynamics.d12")binding_index=i;
    if(binding_index==m07_frozen::kBindings.size())return {};
    for(const auto& row:shadow.rows) {
        if(row.binding_index!=binding_index)continue;
        if(!row.delta_rho_gold||!std::isfinite(*row.delta_rho_gold)||std::abs(*row.delta_rho_gold)>2.0||
           !std::isfinite(row.mass)||row.mass<=0.0)return {};
        ++out.measured;
        out.max_absolute_raw_rho_delta=std::max(out.max_absolute_raw_rho_delta,std::abs(*row.delta_rho_gold));
        if(!row.guard.protected_by_m11_mask)continue;
        ++out.protected_count;
        const auto e=row.v1_excess;
        const auto margin=row.guard.artistic_soft_margin;
        if(!e||!std::isfinite(*e)||*e<0.0||!std::isfinite(margin)||margin<0.0)return {};
        if(margin==0.0) {
            if(*e>0.0)++out.zero_margin_excess;
        }else {
            const double u=*e/margin;
            out.maximum_margin_ratio=std::max(out.maximum_margin_ratio,u);
            out.weighted_square+=row.mass*u*u;
        }
        const auto decision=m11_frozen::verify_frozen_protected_no_regression(
            std::span<const m11_frozen::ProtectedComponent>{&row.guard,1},true,true);
        if(decision.reason==m11_frozen::NoRegressionReason::protected_component_regressed)
            ++out.strict_vetoes;
        else if(!decision.is_admissible())return {};
    }
    if(!out.measured||!std::isfinite(out.maximum_margin_ratio)||!std::isfinite(out.weighted_square)||
       out.strict_vetoes!=shadow.strict_vetoes[binding_index])return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
