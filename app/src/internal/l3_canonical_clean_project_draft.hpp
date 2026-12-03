#pragma once
#include "l3_canonical_project_graph_lookup.hpp"
#include "l3_ordinary_expanded_project_draft.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Deliberately limited to a clean referenceMatch record. A real legacy
// accepted controller, provisional transfer or any unknown metadata
// requires separate explicit migration, not silent removal.
class CleanProjectDraft final {
public:
    [[nodiscard]] static std::optional<CleanProjectDraft> prepare(
        const project::ProjectSnapshot& before,const TypedTransition& typed,core::Uuid linked_id) {
        const auto carriers=encode_transition_carriers(typed,linked_id);
        if(!carriers||!carriers->linked_before.modules.empty()||
           !carriers->linked_after.modules.empty())return {};
        const auto& original=before.document();
        if(!original.references.activeReferenceId||
           original.referenceMatch!=project::OpaqueJsonValue::empty_object())return {};
        const auto location=locate_project_graphs(original,carriers->ordinary_before.chainId,linked_id);
        if(!location||!m12_frozen::exact_project_chain_equal(
            original.chains[location->ordinary],carriers->ordinary_before))return {};
        if(location->linked&&!m12_frozen::exact_project_chain_equal(
            original.chains[*location->linked],carriers->linked_before))return {};
        // An absent linked carrier remains absent. No empty DSP chain is
        // materialized just to mark a canonical apply.
        auto proposed=original;
        proposed.chains[location->ordinary]=carriers->ordinary_after;
        if(location->linked)proposed.chains[*location->linked]=carriers->linked_after;
        if(typed.graphs().preview().uses_instance_graph()){
            if(location->linked||!clean_ordinary_project_scope(original))return {};
            const auto priorIdentity=read_ordinary_primary_identity(original.extensions);
            const auto identity=ordinary_primary_identity_of(typed.staged_ordinary());
            if(!priorIdentity||(priorIdentity.value()->has_value()&&
               !ordinary_primary_identity_preserved(priorIdentity.value()->value(),identity)))return {};
            // A P2-only addition is represented by the existing fixed
            // seven-slot codec. Expanded instance metadata is needed only
            // when actual extra instances exist.
            const auto expanded=!typed.staged_ordinary().additional_ordinary_bindings().empty();
            const auto extensions=with_ordinary_primary_identity(proposed.extensions,
                expanded?OrdinaryPrimaryPreference{identity}:OrdinaryPrimaryPreference{});
            if(!extensions)return {};
            proposed.extensions=*extensions.value();
        }
        auto after=project::ProjectSnapshot::create(std::move(proposed),before.optional_entries());
        if(!after)return {};
        if(typed.graphs().preview().uses_instance_graph()&&!typed.staged_ordinary().additional_ordinary_bindings().empty()){
            const auto restored=stage_expanded_ordinary_project_restore(*after.value(),typed.staged_ordinary().registry_snapshot());
            if(!restored||!ordinary_primary_identity_equal(ordinary_primary_identity_of(*restored),
                ordinary_primary_identity_of(typed.staged_ordinary()))||
                restored->execution_bindings()!=typed.staged_ordinary().execution_bindings())return {};
        }
        return CleanProjectDraft{before,std::move(*after.value()),linked_id};
    }
    [[nodiscard]] bool before_matches(const project::ProjectSnapshot& actual)const {
        return m12_frozen::m12_exact_project_snapshot_equal(before_,actual);
    }
    [[nodiscard]] bool after_matches(const project::ProjectSnapshot& actual)const {
        return m12_frozen::m12_exact_project_snapshot_equal(after_,actual);
    }
    [[nodiscard]] core::Uuid linked_id()const noexcept{return linked_id_;}
    [[nodiscard]] const project::ProjectSnapshot& prior()const noexcept{return before_;}
    [[nodiscard]] const project::ProjectSnapshot& proposed()const noexcept{return after_;}
    [[nodiscard]] constexpr bool authorizes_project_commit()const noexcept{return false;}
private:
    CleanProjectDraft(project::ProjectSnapshot before,project::ProjectSnapshot after,core::Uuid linked_id):
        before_(std::move(before)),after_(std::move(after)),linked_id_(linked_id){}
    project::ProjectSnapshot before_,after_;
    core::Uuid linked_id_;
};
} // namespace rgsml::app::l3_automatch::canonical
