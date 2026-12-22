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
    [[nodiscard]] const dsp::ProcessingChain& linked_graph()const noexcept {
        return transaction_.typed().graphs().preview().legacy().proposed;
    }
    // Presentation only, based on the exact accepted before/after
    // transaction and the live typed payload. Ordinary module ownership
    // and persisted MANUAL graph provenance are intentionally untouched.
    enum class ModuleOrigin { none, automatch, subsequently_edited };
    [[nodiscard]] ModuleOrigin module_origin(const MasteringChainState& live,
        const dsp::ModuleInstanceId& id)const {
        if(!applied_||live.chain_id()!=ordinary_.chain_id()||
           live.registry_snapshot()!=ordinary_.registry_snapshot())return ModuleOrigin::none;
        const auto& preview=transaction_.typed().graphs().preview();
        const auto& before=preview.rollback_ordinary();
        const auto& after=preview.ordinary();
        const auto current=live.chain().instances();
        const auto prior=before.chain.instances();
        const auto accepted=after.chain.instances();
        const auto lookup=[&](auto nodes){
            return std::find_if(nodes.begin(),nodes.end(),[&](const auto& n){return n.instance_id()==id;});
        };
        const auto a=lookup(accepted),b=lookup(prior),c=lookup(current);
        if(a==accepted.end()||c==current.end()||a->module_type_id()!=c->module_type_id())
            return ModuleOrigin::none;
        const auto ai=static_cast<std::size_t>(a-accepted.begin());
        const auto ci=static_cast<std::size_t>(c-current.begin());
        const auto bindings=live.execution_bindings();
        if(ai>=after.bindings.size()||ci>=bindings.size())return ModuleOrigin::none;
        if(b!=prior.end()){
            const auto bi=static_cast<std::size_t>(b-prior.begin());
            if(bi>=before.bindings.size()||(*b==*a&&before.bindings[bi]==after.bindings[ai]))
                return ModuleOrigin::none;
        }
        return *c==*a&&bindings[ci]==after.bindings[ai]?
            ModuleOrigin::automatch:ModuleOrigin::subsequently_edited;
    }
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
[[nodiscard]] inline std::optional<CleanHistoryCursor> CleanHistoryCursor::step(bool redo,
    const project::ProjectSnapshot& project,const MasteringChainState& live,
    const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> bindings)const {
    if(redo==applied_||!matches(project,live,linked,bindings)||
       live.chain().revision()==(std::numeric_limits<std::uint64_t>::max)())return {};
    const auto& target=redo?transaction_.project().proposed():transaction_.project().prior();
    const auto location=locate_project_graphs(target.document(),live.chain_id(),transaction_.project().linked_id());
    if(!location)return {};
    auto document=target.document();
    auto& carrier=document.chains[location->ordinary];
    carrier.revision=live.chain().revision()+1U;
    if(transaction_.typed().graphs().preview().uses_instance_graph()){
        const auto decoded=decode_ordinary_instance_graph_carrier(carrier,live.registry_snapshot());
        if(!decoded)return {};
        auto identity=ordinary_primary_identity_of(transaction_.typed().staged_ordinary());
        // Undo of an addition must restore the prior absence of P2, not
        // ask the old graph to contain the newly allocated ID.
        if(!redo&&!transaction_.typed().graphs().preview().rollback_ordinary().inventory.has_p2())
            identity.ids.p2.reset();
        const auto stored=read_ordinary_primary_identity(document.extensions);
        if(!stored||(stored.value()->has_value()&&
           !ordinary_primary_identity_equal(stored.value()->value(),identity)))return {};
        const auto ordinaryCount=3U+(identity.ids.dynamic_eq?2U:0U)+(identity.ids.stereo?1U:0U)+(identity.ids.p2?1U:0U);
        if(decoded->chain.instances().size()>ordinaryCount&&!stored.value()->has_value())return {};
        const auto reserved=ordinary_external_project_ids(document);
        auto state=MasteringChainState::restore_ordinary_instance_graph(live.registry_snapshot(),
            identity.chain_id,decoded->chain,decoded->bindings,identity.ids,reserved);
        if(!state||state.value()->execution_bindings()!=decoded->bindings)return {};
        auto snapshot=project::ProjectSnapshot::create(std::move(document),target.optional_entries());
        if(!snapshot)return {};
        return CleanHistoryCursor{transaction_,std::move(*snapshot.value()),std::move(*state.value()),redo};
    }
    const auto decoded=decode_ordinary_project_chain(carrier,live.registry_snapshot());
    if(!decoded)return {};
    auto staged=live.prepare_explicit_manual_preset_state(decoded->chain,decoded->bindings);
    if(!staged||staged.value()->chain_id()!=live.chain_id()||
       staged.value()->registry_snapshot()!=live.registry_snapshot()||
       !decoded->matches(staged.value()->chain(),staged.value()->execution_bindings()))return {};
    auto snapshot=project::ProjectSnapshot::create(std::move(document),target.optional_entries());
    if(!snapshot)return {};
    return CleanHistoryCursor{transaction_,std::move(*snapshot.value()),std::move(*staged.value()),redo};
}
} // namespace rgsml::app::l3_automatch::canonical
