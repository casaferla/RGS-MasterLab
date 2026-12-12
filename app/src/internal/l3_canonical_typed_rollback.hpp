#pragma once
#include "l3_canonical_typed_transition.hpp"
#include "l3_canonical_rollback_graphs.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct TypedRollback final {
    MasteringChainState ordinary;
    RollbackGraphs graphs;
    [[nodiscard]] constexpr bool authorizes_rollback()const noexcept{return false;}
};
// An exact after-state is required. Refuse intervening user edits rather
// than treating rollback as an unconditional replacement of current DSPs.
[[nodiscard]] inline std::optional<TypedRollback> prepare_typed_rollback(
    const TypedTransition& transaction,const MasteringChainState& live,
    const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> bindings) {
    if(!transaction.after_matches(live,linked,bindings))return {};
    auto draft=prepare_rollback_graphs(transaction.graphs(),live.chain(),live.execution_bindings(),linked,bindings);
    if(!draft)return {};
    auto staged=live.prepare_explicit_manual_preset_state(draft->ordinary,draft->ordinary_bindings);
    if(!staged||staged.value()->chain_id()!=live.chain_id()||
       staged.value()->registry_snapshot()!=draft->registry||
       staged.value()->native_mbeq_instance_id()!=live.native_mbeq_instance_id())return {};
    const auto expected=m10_frozen::exact_native_graph_content(draft->ordinary,draft->ordinary_bindings,*draft->registry);
    const auto actual=m10_frozen::exact_native_graph_content(staged.value()->chain(),
        staged.value()->execution_bindings(),*draft->registry);
    if(!actual||!expected||*actual!=*expected)return {};
    return TypedRollback{std::move(*staged.value()),std::move(*draft)};
}
} // namespace rgsml::app::l3_automatch::canonical
