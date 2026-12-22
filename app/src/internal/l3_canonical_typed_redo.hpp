#pragma once
#include "l3_canonical_typed_rollback.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct TypedRedo final {
    MasteringChainState ordinary;
    RollbackGraphs graphs;
    [[nodiscard]] constexpr bool authorizes_redo()const noexcept{return false;}
};
// Reconstruct the expected undo from the immutable transaction. Never
// accept a caller-provided history record as proof of the current graph.
[[nodiscard]] inline std::optional<TypedRedo> prepare_typed_redo(
    const TypedTransition& transaction,const MasteringChainState& live,
    const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> bindings) {
    const auto& preview=transaction.graphs().preview();
    const auto& candidate=preview.ordinary();
    const auto& legacy=preview.legacy();
    auto expected=prepare_typed_rollback(transaction,transaction.staged_ordinary(),legacy.proposed,{});
    if(!expected||live.chain_id()!=expected->ordinary.chain_id()||
       live.registry_snapshot()!=expected->graphs.registry)return {};
    const auto& registry=*expected->graphs.registry;
    const auto equal=[&](const dsp::ProcessingChain& a,std::span<const dsp::ModuleExecutionBinding> ab,
        const dsp::ProcessingChain& b,std::span<const dsp::ModuleExecutionBinding> bb) {
        const auto x=m10_frozen::exact_native_graph_content(a,ab,registry);
        const auto y=m10_frozen::exact_native_graph_content(b,bb,registry);
        return x&&y&&*x==*y;
    };
    if(!equal(live.chain(),live.execution_bindings(),expected->graphs.ordinary,expected->graphs.ordinary_bindings)||
       !equal(linked,bindings,expected->graphs.linked,expected->graphs.linked_bindings))return {};
    const auto maximum=(std::numeric_limits<std::uint64_t>::max)();
    const bool retire=!linked.instances().empty();
    if(live.chain().revision()==maximum||(retire&&linked.revision()==maximum))return {};
    const auto nodes=candidate.chain.instances();
    auto ordinary=dsp::ProcessingChain::restore(registry,live.chain().context(),live.chain().revision()+1U,
        {nodes.begin(),nodes.end()});
    auto empty=dsp::ProcessingChain::restore(registry,linked.context(),linked.revision()+(retire?1U:0U),{});
    if(!ordinary||!empty)return {};
    auto staged=live.prepare_explicit_manual_preset_state(*ordinary.value(),candidate.bindings);
    if(!staged||staged.value()->chain_id()!=live.chain_id()||
       staged.value()->registry_snapshot()!=expected->graphs.registry||
       !equal(staged.value()->chain(),staged.value()->execution_bindings(),*ordinary.value(),candidate.bindings))return {};
    return TypedRedo{std::move(*staged.value()),RollbackGraphs{expected->graphs.registry,
        std::move(*ordinary.value()),std::move(*empty.value()),candidate.bindings,{}}};
}
} // namespace rgsml::app::l3_automatch::canonical
