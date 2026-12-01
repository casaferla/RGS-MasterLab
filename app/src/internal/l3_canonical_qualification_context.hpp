#pragma once
#include "l3_canonical_trial_identity.hpp"
#include "l3_m11_native_fixed_population.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct QualificationContext final {
    OfflineProductOwnerStamp owner;
    std::shared_ptr<const render::RenderResult> prepared;
    std::shared_ptr<const dsp::ModuleRegistry> registry;
    core::FrameCount maximum_block_frames;
    std::string generation,fixed_ticket;
    m10_frozen::ExactCacheBytes fixed_graph,definition_authority;
    m08_frozen::AmountConfig amount;
    std::array<bool,4> requested{};
    double ceiling{};
    [[nodiscard]] bool matches(const QualificationContext& other)const noexcept {
        return owner==other.owner&&prepared==other.prepared&&registry==other.registry&&
            maximum_block_frames==other.maximum_block_frames&&generation==other.generation&&fixed_ticket==other.fixed_ticket&&
            fixed_graph==other.fixed_graph&&definition_authority==other.definition_authority&&
            amount.global==other.amount.global&&amount.domains==other.amount.domains&&
            amount.independent_amount_revision==other.amount.independent_amount_revision&&
            requested==other.requested&&ceiling==other.ceiling;
    }
};
// No solver/release authority. Exact dependency snapshot for diagnostics.
[[nodiscard]] inline std::optional<QualificationContext> qualification_context(
    const m10_frozen::P2NativeProductWorkerScope& owners,const m11_frozen::NativeFixedPopulation& fixed,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double ceiling) {
    if(!owners.current_qt_product_epoch_and_m09_m11_attested||!owners.current_owner.populated()||
       !owners.current_prepared||!owners.frozen_registry||owners.maximum_block_frames.value()<=0||generation.empty()||
       !fixed.exact_independent_fixed_and_endpoint_safety_attested||fixed.exact_m07_generation!=generation||
       fixed.exact_fixed_ticket.empty()||fixed.exact_fixed_graph_content.empty()||
       fixed.exact_definition_authority_content.empty()||
       !authentic_product_candidate_identity(
           {fixed.exact_fixed_resource_identity,fixed.exact_fixed_source_generation,true},
           owners.current_owner,fixed.exact_fixed_ticket)||
       !std::isfinite(ceiling)||ceiling>0.0||
       !std::isfinite(amount.global)||amount.global<0.0||amount.global>1.0||
       amount.independent_amount_revision==0U||
       std::none_of(requested.begin(),requested.end(),[](bool v){return v;}))return {};
    for(double d:amount.domains)if(!std::isfinite(d)||d<0.0||d>1.0)return {};
    return QualificationContext{owners.current_owner,owners.current_prepared,owners.frozen_registry,
        owners.maximum_block_frames,generation,fixed.exact_fixed_ticket,
        fixed.exact_fixed_graph_content,fixed.exact_definition_authority_content,amount,requested,ceiling};
}
} // namespace rgsml::app::l3_automatch::canonical
