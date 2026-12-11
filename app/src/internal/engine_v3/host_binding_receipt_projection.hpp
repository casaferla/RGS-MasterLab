#pragma once
#include "native_binding_ledger.hpp"
#include "../l3_canonical_host_receipt_store.hpp"
#include "../l3_canonical_native_qualification.hpp"
#include "../l3_native_residual_reconcile.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Host-side projection from a unique immutable native candidate receipt.
// Caller must be the host owning the receipt store and current invocation;
// a strategy-owned evidence copy or arbitrary ticket is not authority.
// This adapter never renders, remeasures PCM, changes ranking, or publishes.
struct ReceiptBindingLedger final {
    std::string ticket;
    m10_frozen::ExactCacheBytes candidate_identity;
    NativeBindingLedger ledger;
    std::vector<NativeComponentResidual> active_components;
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
[[nodiscard]] inline std::optional<ReceiptBindingLedger> project_host_binding_ledger(
    const canonical::HostReceiptStore<canonical::NativeDraftQualification>& receipts,
    const canonical::QualificationContext& context,
    const m11_frozen::NativeFixedPopulation& fixed,
    const m10_frozen::ExactCacheBytes& candidate_identity,const std::string& ticket) {
    if(ticket.empty()||candidate_identity.empty()||
       fixed.exact_fixed_ticket!=context.fixed_ticket||
       fixed.exact_m07_generation!=context.generation||
       fixed.exact_fixed_graph_content!=context.fixed_graph||
       fixed.exact_definition_authority_content!=context.definition_authority)return {};
    const auto receipt=receipts.find_unique([&](const auto& observed){
        return observed.ticket==ticket&&observed.candidate_identity==candidate_identity&&
            observed.context&&observed.context->matches(context)&&
            observed.pass==canonical::QualificationPass::candidate&&observed.admissible_diagnostic();
    });
    if(!receipt)return {};
    const auto assessment=m11_frozen::assess_native_fixed_targets(fixed,context.amount,context.requested);
    if(!assessment.valid_current||assessment.all_requested_targets_met)return {};
    auto ledger=build_native_binding_ledger(fixed,receipt->native_population,context.amount,
        context.requested,assessment.corrective);
    if(!ledger||!ledger->binding_loss||!ledger->authoritative_cost.valid_measured()||
       ledger->authoritative_cost.status!=receipt->target.status||
       ledger->authoritative_cost.j_target!=receipt->target.j_target||
       ledger->authoritative_cost.domain_loss!=receipt->target.domain_loss||
       ledger->authoritative_cost.effective_coverage!=receipt->target.effective_coverage||
       !reconcile_binding_residuals(receipt->residuals,receipt->target))return {};
    for(std::size_t i=0;i<receipt->residuals.size();++i){
        const auto& a=(*ledger->binding_loss)[i];const auto& b=receipt->residuals[i];
        if(a.configured!=b.configured||a.eligible!=b.eligible||
           a.protected_components!=b.protected_components||a.unsupported!=b.unsupported||
           a.residual_mass!=b.residual_mass||a.weighted_loss!=b.weighted_loss||
           a.mean_loss!=b.mean_loss)return {};
    }
    // Reuse the native active component rows; verify that each one maps
    // to the same complete ordered diagnostic population, including selector.
    const auto components=native_component_residuals(fixed,receipt->native_population,
        context.amount,assessment.corrective,receipt->residuals);
    if(!components||components->size()!=receipt->components.size())return {};
    for(std::size_t i=0;i<components->size();++i){
        const auto& a=(*components)[i];const auto& b=receipt->components[i];
        if(a.binding_index!=b.binding_index||a.component_index!=b.component_index||
           a.selector!=b.selector||a.target_minus_current!=b.target_minus_current||
           a.mass!=b.mass||a.weighted_loss!=b.weighted_loss)return {};
    }
    return ReceiptBindingLedger{receipt->ticket,receipt->candidate_identity,
        std::move(*ledger),receipt->components};
}
} // namespace rgsml::app::l3_automatch::engine_v3
