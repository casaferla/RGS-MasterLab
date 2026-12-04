#pragma once
#include "l3_canonical_clean_project_draft.hpp"
#include "l3_canonical_project_owner_locators.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Single immutable clean-project staging envelope. The actual Qt owner
// must hold its mutation epoch and check transport before publication.
// This class neither takes the gate nor changes the session or history.
class CleanApplyTransaction final {
public:
    [[nodiscard]] static std::optional<CleanApplyTransaction> prepare(
        const ApplyPreview& preview,const project::ProjectSnapshot& project,
        const MasteringChainState& live,const dsp::ProcessingChain& linked,
        std::span<const dsp::ModuleExecutionBinding> linked_bindings,core::Uuid linked_id,
        const m10_frozen::P2NativeProductWorkerScope& owners,
        const m11_frozen::NativeFixedPopulation& fixed,const std::string& generation,
        const m08_frozen::AmountConfig& amount,const std::array<bool,4>& requested,double ceiling,
        const SeedPermissions& permissions,std::string* failure_detail=nullptr) {
        if(failure_detail)failure_detail->clear();
        const auto refuse=[&](const char* reason)->std::optional<CleanApplyTransaction>{
            if(failure_detail)*failure_detail=reason;
            return {};
        };
        if(!product_delta_permitted(preview.rollback_ordinary(),preview.ordinary(),permissions))
            return refuse("L3_CANONICAL_TRANSACTION_DELTA_REJECTED");
        if(!project_owner_locators_match(project.document(),owners.current_owner))
            return refuse("L3_CANONICAL_TRANSACTION_LOCATOR_MISMATCH");
        if(!preview.transaction_preflight_current(owners,fixed,generation,amount,requested,ceiling,
            linked,linked_bindings,permissions,false))
            return refuse("L3_CANONICAL_TRANSACTION_PREFLIGHT_REJECTED");
        const auto graphs=TransitionGraphs::capture(preview);
        if(!graphs)return refuse("L3_CANONICAL_TRANSACTION_GRAPH_REJECTED");
        auto typed=TypedTransition::prepare(*graphs,live,linked,linked_bindings);
        if(!typed)return refuse("L3_CANONICAL_TRANSACTION_TYPED_STATE_REJECTED");
        auto draft=CleanProjectDraft::prepare(project,*typed,linked_id);
        if(!draft)return refuse("L3_CANONICAL_TRANSACTION_PROJECT_DRAFT_REJECTED");
        return CleanApplyTransaction{std::move(*typed),std::move(*draft),permissions};
    }
    [[nodiscard]] bool still_current(
        const project::ProjectSnapshot& project,const MasteringChainState& live,
        const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> linked_bindings,
        const m10_frozen::P2NativeProductWorkerScope& owners,
        const m11_frozen::NativeFixedPopulation& fixed,const std::string& generation,
        const m08_frozen::AmountConfig& amount,const std::array<bool,4>& requested,double ceiling,
        const SeedPermissions& permissions)const {
        return product_delta_permitted(typed_.graphs().preview().rollback_ordinary(),typed_.graphs().preview().ordinary(),permissions)&&
            project_owner_locators_match(project.document(),owners.current_owner)&&
            project_.before_matches(project)&&typed_.before_matches(live,linked,linked_bindings)&&
            typed_.graphs().preview().transaction_preflight_current(owners,fixed,generation,
                amount,requested,ceiling,linked,linked_bindings,permissions,false);
    }
    [[nodiscard]] bool staged_after_matches(
        const project::ProjectSnapshot& project,const MasteringChainState& state,
        const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> bindings)const {
        return project_.after_matches(project)&&typed_.after_matches(state,linked,bindings);
    }
    [[nodiscard]] const SeedPermissions& permissions()const noexcept{return permissions_;}
    [[nodiscard]] const TypedTransition& typed()const noexcept{return typed_;}
    [[nodiscard]] const CleanProjectDraft& project()const noexcept{return project_;}
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
private:
    CleanApplyTransaction(TypedTransition typed,CleanProjectDraft draft,SeedPermissions permissions):
        typed_(std::move(typed)),project_(std::move(draft)),permissions_(permissions){}
    TypedTransition typed_;
    CleanProjectDraft project_;
    SeedPermissions permissions_;
};
} // namespace rgsml::app::l3_automatch::canonical
