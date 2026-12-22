#pragma once
#include "l3_canonical_project_chain_codec.hpp"
#include "l3_canonical_typed_transition.hpp"
#include "l3_m12_project_transaction_draft.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct ProjectTransitionCarriers final {
    project::Chain ordinary_before,ordinary_after,linked_before,linked_after;
    [[nodiscard]] bool before_matches(const project::Chain& ordinary,const project::Chain& linked)const {
        return m12_frozen::exact_project_chain_equal(ordinary_before,ordinary)&&
            m12_frozen::exact_project_chain_equal(linked_before,linked);
    }
    [[nodiscard]] bool after_matches(const project::Chain& ordinary,const project::Chain& linked)const {
        return m12_frozen::exact_project_chain_equal(ordinary_after,ordinary)&&
            m12_frozen::exact_project_chain_equal(linked_after,linked);
    }
    [[nodiscard]] constexpr bool authorizes_project_commit()const noexcept{return false;}
};
// Retain ordinary and linked identities for a future project transaction.
// No claim that an empty REF_LINKED carrier is already admitted on reopen.
[[nodiscard]] inline std::optional<ProjectTransitionCarriers> encode_transition_carriers(
    const TypedTransition& typed,core::Uuid linked_id) {
    const auto& p=typed.graphs().preview();
    const auto& base=p.rollback_ordinary();const auto& next=p.ordinary();const auto& legacy=p.legacy();
    const auto manual_id=typed.staged_ordinary().chain_id();
    if(linked_id==manual_id||!base.registry)return {};
    const auto a=p.uses_instance_graph()?encode_instance_graph_carrier(manual_id,base.chain,base.bindings,*base.registry):
        encode_project_chain(manual_id,base.chain,base.bindings,*base.registry);
    const auto b=p.uses_instance_graph()?encode_instance_graph_carrier(manual_id,next.chain,next.bindings,*base.registry):
        encode_project_chain(manual_id,next.chain,next.bindings,*base.registry);
    const auto c=encode_project_chain(linked_id,legacy.previous,legacy.previous_bindings,*base.registry);
    const auto d=encode_project_chain(linked_id,legacy.proposed,{},*base.registry);
    if(!a||!b||!c||!d)return {};
    for(const auto& ordinary:a->modules)
        for(const auto& linked:c->modules)
            if(ordinary.instanceId==linked.instanceId)return {};
    return ProjectTransitionCarriers{*a,*b,*c,*d};
}
} // namespace rgsml::app::l3_automatch::canonical
