#pragma once
#include "l3_canonical_clean_apply_transaction.hpp"
#include "l3_canonical_project_chain_decode.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Immutable cursor for repeated clean-project history transitions.
// The owner must replace the cursor only after actual publication and
// readback. This is not a Product history stack or a mutation permit.
class CleanHistoryCursor final {
public:
    [[nodiscard]] static std::optional<CleanHistoryCursor> begin(const CleanApplyTransaction& transaction) {
        const auto& typed=transaction.typed().staged_ordinary();
        const auto& snapshot=transaction.project().proposed();
        const auto& linked=transaction.typed().graphs().preview().legacy().proposed;
        if(!transaction.staged_after_matches(snapshot,typed,linked,{}))return {};
        return CleanHistoryCursor{transaction,snapshot,typed,true};
    }
    [[nodiscard]] bool matches(const project::ProjectSnapshot& project,const MasteringChainState& live,
        const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> linked_bindings)const {
        if(!m12_frozen::m12_exact_project_snapshot_equal(expected_,project)||
           live.chain_id()!=ordinary_.chain_id()||live.registry_snapshot()!=ordinary_.registry_snapshot())return false;
        const auto registry=ordinary_.registry_snapshot();
        const auto a=m10_frozen::exact_native_graph_content(live.chain(),live.execution_bindings(),*registry);
        const auto b=m10_frozen::exact_native_graph_content(ordinary_.chain(),ordinary_.execution_bindings(),*registry);
        const auto c=m10_frozen::exact_native_graph_content(linked,linked_bindings,*registry);
        return a&&b&&c&&*a==*b&&*c==transaction_.typed().graphs().preview().legacy().proposed_identity;
    }
    [[nodiscard]] std::optional<CleanHistoryCursor> step(bool redo,
        const project::ProjectSnapshot& project,const MasteringChainState& live,
        const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> bindings)const;
    [[nodiscard]] const project::ProjectSnapshot& snapshot()const noexcept{return expected_;}
    [[nodiscard]] const MasteringChainState& ordinary()const noexcept{return ordinary_;}
    [[nodiscard]] bool applied()const noexcept{return applied_;}
    [[nodiscard]] constexpr bool authorizes_history_mutation()const noexcept{return false;}
private:
    CleanHistoryCursor(CleanApplyTransaction transaction,project::ProjectSnapshot expected,
        MasteringChainState ordinary,bool applied):
        transaction_(std::move(transaction)),expected_(std::move(expected)),
        ordinary_(std::move(ordinary)),applied_(applied){}
    CleanApplyTransaction transaction_;
    project::ProjectSnapshot expected_;
    MasteringChainState ordinary_;
    bool applied_{};
};
} // namespace rgsml::app::l3_automatch::canonical
