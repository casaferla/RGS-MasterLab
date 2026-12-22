#pragma once
#include "l3_canonical_clean_project_draft.hpp"
#include "l3_canonical_typed_rollback.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct CleanProjectRollback final {
    TypedRollback typed;
    project::ProjectSnapshot proposed;
    [[nodiscard]] constexpr bool authorizes_rollback()const noexcept{return false;}
};
// Undo after a visible publication cannot just re-install the historical
// snapshot: revisions must advance, and unrelated edits must not be lost.
[[nodiscard]] inline std::optional<CleanProjectRollback> prepare_clean_project_rollback(
    const CleanProjectDraft& original,const project::ProjectSnapshot& live,
    const TypedTransition& transaction,const MasteringChainState& typed_live,
    const dsp::ProcessingChain& linked_live,std::span<const dsp::ModuleExecutionBinding> linked_bindings,
    core::Uuid linked_id) {
    if(original.linked_id()!=linked_id||!original.after_matches(live))return {};
    const auto rebuilt=CleanProjectDraft::prepare(original.prior(),transaction,linked_id);
    if(!rebuilt||!rebuilt->after_matches(live))return {};
    auto typed=prepare_typed_rollback(transaction,typed_live,linked_live,linked_bindings);
    if(!typed)return {};
    const auto location=locate_project_graphs(live.document(),typed_live.chain_id(),linked_id);
    if(!location)return {};
    const auto& g=typed->graphs;
    auto ordinary=encode_project_chain(typed_live.chain_id(),g.ordinary,g.ordinary_bindings,*g.registry);
    auto linked=encode_project_chain(linked_id,g.linked,g.linked_bindings,*g.registry);
    if(!ordinary||!linked||!linked->modules.empty())return {};
    auto proposed=live.document();
    proposed.chains[location->ordinary]=std::move(*ordinary);
    if(location->linked)proposed.chains[*location->linked]=std::move(*linked);
    auto snapshot=project::ProjectSnapshot::create(std::move(proposed),live.optional_entries());
    if(!snapshot)return {};
    return CleanProjectRollback{std::move(*typed),std::move(*snapshot.value())};
}
} // namespace rgsml::app::l3_automatch::canonical
