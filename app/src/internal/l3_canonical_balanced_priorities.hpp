#pragma once
#include "l3_native_balanced_residual_attribution.hpp"
#include "l3_canonical_residual_routes.hpp"
#include "l3_canonical_idir_priority.hpp"

namespace rgsml::app::l3_automatch::canonical {
[[nodiscard]] inline std::optional<std::vector<IDIRPriority>> balanced_idir_priorities(
    const BindingResiduals& residuals,const m10_frozen::TargetCost& fixed,
    const m10_frozen::TargetCost& current,const InteractionMask& eligible) {
    const auto attribution=balanced_residual_attribution(residuals,fixed,current);
    if(!attribution)return {};
    std::array<double,7> weights{};
    for(std::size_t i=0;i<attribution->contributions.size();++i) {
        const auto routes=residual_routes(m07_frozen::kBindings[i].binding_id);
        std::size_t available=0;
        for(std::size_t k=0;k<routes.size();++k)if(routes[k]&&eligible[k])++available;
        if(!available)continue;
        // Split shared hypotheses rather than double-counting their loss.
        const double share=attribution->contributions[i]/static_cast<double>(available);
        for(std::size_t k=0;k<routes.size();++k)if(routes[k]&&eligible[k])weights[k]+=share;
    }
    std::vector<IDIRPriority> result;
    for(std::size_t i=0;i<weights.size();++i) {
        if(!std::isfinite(weights[i]))return {};
        if(weights[i]>0.0)result.push_back({static_cast<Slot>(i),weights[i]});
    }
    std::stable_sort(result.begin(),result.end(),[](const auto& a,const auto& b){
        return a.evidence_weight>b.evidence_weight;
    });
    return result;
}
// Give the weakest measured corrective domain one scheduling opportunity
// per pass. The ordinary balanced order and strict acceptance are unchanged.
// Missing measurements never turn into fabricated zero proximity.
[[nodiscard]] inline std::optional<std::size_t> weakest_corrective_domain(
    const m10_frozen::TargetCost& fixed,const std::array<std::optional<double>,4>& proximity) {
    std::optional<std::size_t> weakest;
    for(std::size_t d=0;d<proximity.size();++d){
        if(!fixed.domain_loss[d])continue;
        if(!proximity[d]||!std::isfinite(*proximity[d]))return {};
        if(!weakest||*proximity[d]<*proximity[*weakest])weakest=d;
    }
    return weakest;
}
[[nodiscard]] inline std::optional<Slot> domain_idir_slot(
    const BindingResiduals& residuals,const m10_frozen::TargetCost& fixed,
    const m10_frozen::TargetCost& current,const InteractionMask& eligible,
    std::size_t domain) {
    if(domain>=fixed.domain_loss.size()||!fixed.domain_loss[domain])return {};
    const auto attribution=balanced_residual_attribution(residuals,fixed,current);
    if(!attribution)return {};
    std::array<double,7> weights{};
    for(std::size_t i=0;i<attribution->contributions.size();++i){
        if(static_cast<std::size_t>(m07_frozen::kBindings[i].domain)!=domain)continue;
        const auto routes=residual_routes(m07_frozen::kBindings[i].binding_id);
        std::size_t available=0U;
        for(std::size_t k=0;k<routes.size();++k)if(routes[k]&&eligible[k])++available;
        if(!available)continue;
        const auto share=attribution->contributions[i]/static_cast<double>(available);
        for(std::size_t k=0;k<routes.size();++k)if(routes[k]&&eligible[k])weights[k]+=share;
    }
    std::optional<Slot> selected;
    double best=0.0;
    for(std::size_t k=0;k<weights.size();++k){
        if(!std::isfinite(weights[k]))return {};
        if(weights[k]>best){best=weights[k];selected=static_cast<Slot>(k);}
    }
    return selected;
}
[[nodiscard]] inline std::optional<Slot> weakest_domain_idir_slot(
    const BindingResiduals& residuals,const m10_frozen::TargetCost& fixed,
    const m10_frozen::TargetCost& current,const InteractionMask& eligible,
    const std::array<std::optional<double>,4>& proximity) {
    const auto weakest=weakest_corrective_domain(fixed,proximity);
    return weakest?domain_idir_slot(residuals,fixed,current,eligible,*weakest):std::nullopt;
}
struct ReachableDomainPriority final {std::size_t domain;Slot slot;};
// Scheduling only: when the globally weakest domain has no available
// residual route, inspect the next weakest *measured* corrective domain.
// Do not substitute a score or grant an unavailable coordinate.
[[nodiscard]] inline std::optional<ReachableDomainPriority> weakest_reachable_idir_domain(
    const BindingResiduals& residuals,const m10_frozen::TargetCost& fixed,
    const m10_frozen::TargetCost& current,const InteractionMask& eligible,
    const std::array<std::optional<double>,4>& proximity) {
    if(!weakest_corrective_domain(fixed,proximity))return {};
    std::vector<std::size_t> order;
    for(std::size_t d=0;d<proximity.size();++d)if(fixed.domain_loss[d])order.push_back(d);
    std::stable_sort(order.begin(),order.end(),[&](auto a,auto b){return *proximity[a]<*proximity[b];});
    for(const auto domain:order){
        const auto slot=domain_idir_slot(residuals,fixed,current,eligible,domain);
        if(slot)return ReachableDomainPriority{domain,*slot};
    }
    return {};
}
} // namespace rgsml::app::l3_automatch::canonical
