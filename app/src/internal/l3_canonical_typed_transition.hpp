#pragma once
#include "l3_canonical_transition_graphs.hpp"
#include "../mastering_chain_state.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Stage through the existing typed owner state, not through individual
// GUI setters. The live state and its runtime guard are never changed.
class TypedTransition final {
public:
    [[nodiscard]] static std::optional<TypedTransition> prepare(
        const TransitionGraphs& graphs,const MasteringChainState& live,
        const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> linked_bindings) {
        const auto& candidate=graphs.preview().ordinary();
        if(live.chain_id().is_nil()||live.registry_snapshot()!=candidate.registry||
           live.native_mbeq_instance_id()!=graphs.preview().rollback_ordinary().native_mbeq||
           !graphs.before_matches(live.chain(),live.execution_bindings(),linked,linked_bindings))return {};
        auto staged=graphs.preview().expanded()?
            live.prepare_ordinary_additions_state(candidate.chain,candidate.bindings):
            live.prepare_explicit_manual_preset_state(candidate.chain,candidate.bindings);
        if(!staged||staged.value()->chain_id()!=live.chain_id()||
           staged.value()->registry_snapshot()!=candidate.registry||
           staged.value()->native_mbeq_instance_id()!=live.native_mbeq_instance_id()||
           !graphs.after_matches(staged.value()->chain(),staged.value()->execution_bindings(),
               graphs.preview().legacy().proposed,{}))return {};
        return TypedTransition{graphs,*staged.value(),live.chain_id()};
    }
    [[nodiscard]] bool before_matches(const MasteringChainState& live,
        const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> bindings)const {
        return live.chain_id()==chain_id_&&live.registry_snapshot()==graphs_.preview().ordinary().registry&&
            live.native_mbeq_instance_id()==after_.native_mbeq_instance_id()&&
            graphs_.before_matches(live.chain(),live.execution_bindings(),linked,bindings);
    }
    [[nodiscard]] bool after_matches(const MasteringChainState& live,
        const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> bindings)const {
        return live.chain_id()==chain_id_&&live.registry_snapshot()==graphs_.preview().ordinary().registry&&
            live.native_mbeq_instance_id()==after_.native_mbeq_instance_id()&&
            graphs_.after_matches(live.chain(),live.execution_bindings(),linked,bindings);
    }
    [[nodiscard]] const MasteringChainState& staged_ordinary()const noexcept{return after_;}
    [[nodiscard]] const TransitionGraphs& graphs()const noexcept{return graphs_;}
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
private:
    TypedTransition(TransitionGraphs graphs,MasteringChainState after,core::Uuid chain_id):
        graphs_(std::move(graphs)),after_(std::move(after)),chain_id_(chain_id){}
    TransitionGraphs graphs_;
    MasteringChainState after_;
    core::Uuid chain_id_;
};
} // namespace rgsml::app::l3_automatch::canonical
