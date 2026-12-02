#pragma once
#include "l3_m11_native_fixed_population.hpp"
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <vector>
#include <utility>

namespace rgsml::app::l3_automatch::m11_frozen {
// Diagnostic only. The actual Product predicate, target mask, M10 cost
// and M13 are not replaced. Shadow policies cannot authorize Apply.
struct ProtectionLedgerRow final {
    std::size_t binding_index{},component_index{};
    std::string selector;
    ProtectedComponent guard;
    double support{},mass{},scale{};
    std::optional<double> v1_excess{},delta_rho_gold{};
};
struct ProtectionShadow final {
    std::vector<ProtectionLedgerRow> rows;
    bool strict{},moderate{},flexible{},d12_only_3x{};
    std::array<std::size_t,27> strict_vetoes{};
    std::array<double,4> max_ratio{},weighted_square{};
    [[nodiscard]] constexpr bool authorizes_product_publication()const noexcept{return false;}
};
// All required rows, including unprotected rows, must be valid before
// calculating alternatives. Never treat a late invalid row as a soft veto.
[[nodiscard]] inline std::optional<ProtectionShadow> evaluate_protection_shadow(
    std::vector<ProtectionLedgerRow> rows,bool exact_current,bool endpoint_attested) {
    if(!exact_current||!endpoint_attested||rows.empty())return {};
    ProtectionShadow out;
    std::vector<ProtectedComponent> strict,moderate,flexible,d12;
    std::optional<std::pair<std::size_t,std::size_t>> previous;
    for(auto& row:rows) {
        const auto key=std::pair{row.binding_index,row.component_index};
        if(row.binding_index>=m07_frozen::kBindings.size()||(previous&&key<=*previous)||
           !std::isfinite(row.support)||row.support<=0.0||row.support>1.0||
           !std::isfinite(row.mass)||row.mass<=0.0||
           !std::isfinite(row.scale)||row.scale<=0.0||row.selector.empty())return {};
        previous=key;
        const auto& binding=m07_frozen::kBindings[row.binding_index];
        const auto domain=static_cast<std::size_t>(binding.domain);
        const auto& c=row.guard;
        auto neutral=c;neutral.protected_by_m11_mask=false;
        if(!verify_frozen_protected_no_regression(std::span<const ProtectedComponent>{&neutral,1},
                true,true).is_admissible())return {};
        // Reject nonfinite arithmetic even for an unprotected row.
        if(!std::isfinite(c.gold_z-c.prepared_z)||!std::isfinite(c.candidate_z-c.gold_z)||
           !std::isfinite(c.fixed_z-c.gold_z))return {};
        row.v1_excess.reset();row.delta_rho_gold.reset();
        if(binding.transform==m07_frozen::Transform::fisher_z)
            row.delta_rho_gold=std::tanh(c.candidate_z)-std::tanh(c.gold_z);
        if(c.protected_by_m11_mask) {
            const auto excess=protected_v1_excess(c);
            if(!excess)return {};
            row.v1_excess=*excess;
            const auto checked=verify_frozen_protected_no_regression(
                std::span<const ProtectedComponent>{&c,1},true,true);
            if(checked.reason==NoRegressionReason::protected_component_regressed)
                ++out.strict_vetoes[row.binding_index];
            else if(!checked.is_admissible())return {};
            // Zero artistic margins remain zero in all cap arms. A
            // reporting-only ratio uses the frozen scale for those rows.
            const double denom=c.artistic_soft_margin>0.0?c.artistic_soft_margin:row.scale;
            const double u=*excess/denom;
            const double weighted=row.mass*u*u;
            if(!std::isfinite(u)||!std::isfinite(weighted))return {};
            out.max_ratio[domain]=std::max(out.max_ratio[domain],u);
            out.weighted_square[domain]+=weighted;
            if(!std::isfinite(out.weighted_square[domain]))return {};
        }
        strict.push_back(c);
        auto m=c;m.artistic_soft_margin*=2.0;moderate.push_back(m);
        auto f=c;f.artistic_soft_margin*=4.0;flexible.push_back(f);
        auto d=c;
        if(binding.binding_id=="rgsml.reference-match.binding.dynamics.d12"&&row.support>=0.80)
            d.artistic_soft_margin*=3.0;
        d12.push_back(d);
    }
    const auto passes=[](const auto& k){return verify_frozen_protected_no_regression(k,true,true).is_admissible();};
    out.strict=passes(strict);out.moderate=passes(moderate);
    out.flexible=passes(flexible);out.d12_only_3x=passes(d12);
    if((out.strict&&!out.moderate)||(out.moderate&&!out.flexible)||
       (out.strict&&!out.d12_only_3x)||(out.d12_only_3x&&!out.flexible))return {};
    out.rows=std::move(rows);
    return out;
}
[[nodiscard]] inline std::optional<ProtectionShadow> native_protection_shadow(
    const NativeFixedPopulation& fixed,const std::vector<m08_frozen::AuthenticatedPairSlot>& candidate,
    const m08_frozen::AmountConfig& amount) {
    const auto bound=bind_native_fixed_to_candidate(fixed,candidate,amount);
    if(!bound||candidate.size()!=m07_frozen::kBindings.size())return {};
    std::vector<ProtectionLedgerRow> rows;
    std::size_t index=0U;
    for(std::size_t i=0;i<candidate.size();++i) {
        const auto& binding=m07_frozen::kBindings[i];
        const auto& slot=candidate[i];
        const double mass=static_cast<double>(binding.domain_mass.numerator)/
            static_cast<double>(binding.domain_mass.denominator)/
            static_cast<double>(slot.configured.size());
        for(std::size_t j=0;j<slot.configured.size();++j) {
            if(index>=bound->size())return {};
            const auto& guard=(*bound)[index++];
            if(!guard.required_in_frozen_k)continue;
            const auto& c=slot.configured[j];
            rows.push_back({i,j,c.candidate_native.selector,guard,c.paired_native_support,
                mass*c.paired_native_support,binding.scale});
        }
    }
    if(index!=bound->size())return {};
    return evaluate_protection_shadow(std::move(rows),true,fixed.exact_independent_fixed_and_endpoint_safety_attested);
}
} // namespace rgsml::app::l3_automatch::m11_frozen
