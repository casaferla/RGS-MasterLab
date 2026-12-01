#pragma once
#include "l3_canonical_clean_project_rollback.hpp"
#include "l3_canonical_typed_redo.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct CleanProjectRedo final {
    TypedRedo typed;
    project::ProjectSnapshot proposed;
    [[nodiscard]] constexpr bool authorizes_redo()const noexcept{return false;}
};
// The original transaction and its immutable project history define the
// one expected undo state. Preserve optional entries and all unrelated
// fields. This is staging, not authorization or an actual save.
[[nodiscard]] inline std::optional<CleanProjectRedo> prepare_clean_project_redo(
    const CleanProjectDraft& original,const project::ProjectSnapshot& live,
    const TypedTransition& transaction,const MasteringChainState& typed_live,
    const dsp::ProcessingChain& linked_live,std::span<const dsp::ModuleExecutionBinding> linked_bindings,
    core::Uuid linked_id) {
    if(original.linked_id()!=linked_id)return {};
    const auto& legacy=transaction.graphs().preview().legacy();
    const auto undo=prepare_clean_project_rollback(original,original.proposed(),transaction,
        transaction.staged_ordinary(),legacy.proposed,{},linked_id);
    if(!undo||!m12_frozen::m12_exact_project_snapshot_equal(undo->proposed,live))return {};
    auto typed=prepare_typed_redo(transaction,typed_live,linked_live,linked_bindings);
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
    return CleanProjectRedo{std::move(*typed),std::move(*snapshot.value())};
}
} // namespace rgsml::app::l3_automatch::canonical
