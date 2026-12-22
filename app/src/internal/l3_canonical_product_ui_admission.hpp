#pragma once
#include "l3_canonical_clean_product_action.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Canonical Product admission. No silent REF_LINKED fallback.
[[nodiscard]] inline bool clean_ui_admitted(const NativeQtProductSession& session,bool legacy_recovery=false) {
    if(session.expected.exact_existing_linked_snapshot||
       session.baseline.document().referenceMatch!=project::OpaqueJsonValue::empty_object()||
       session.policy.amount.global<=0.0)return false;
    bool positive=false;
    for(std::size_t d=0;d<4;++d)
        positive=positive||(session.policy.requested[d]&&
            m08_frozen::effective_amount(session.policy.amount,d).rounded>0.0);
    if(!positive)return false;
    const auto owners=legacy_recovery?capture_legacy_ordinary_scope(session):
        capture_canonical_live_registry_scope(session.capture);
    if(!owners)return false;
    const auto baseline=legacy_recovery?capture_legacy_ordinary_baseline(session,*owners):
        capture(owners->frozen_registry,owners->frozen_manual,owners->frozen_manual_bindings);
    return baseline&&baseline->inventory.usable();
}
[[nodiscard]] inline SeedPermissions clean_ui_permissions(bool ordinary_additive=false) {
    SeedPermissions permission;
    permission.allow_payload_change.fill(true);
    permission.allow_activation.fill(true);
    permission.allow_ordinary_additions=ordinary_additive;
    if(!ordinary_additive){
        permission.allow_payload_change[6]=false;
        permission.allow_activation[6]=false;
    }
    return permission;
}
// Match the already isolated live-owner research profile; do not promote
// unqualified alternative gain or IDIR hypotheses through UI wiring.
[[nodiscard]] inline ScheduledSearchPolicy clean_ui_search_policy(const NativeQtSearchPolicy& policy) {
    ScheduledSearchPolicy research;
    research.budget.total_attempts=16U;
    research.budget.seed_attempts=8U;
    research.budget.refinement.max_attempts=7U;
    research.budget.refinement.max_passes=2U;
    research.budget.refinement.coordinate_pair_blocks=true;
    research.budget.refinement.balanced_residual_priority=true;
    research.allow_combined_stereo_hypothesis=true;
    research.diversified_joint_hypotheses=true;
    research.allow_mixed_direction_proposal=policy.allow_mixed_direction_proposal;
    research.allow_crest_probe=policy.allow_crest_probe;
    return research;
}
// Isolated existing-instance qualification uses the same bounded Product
// search budget and already validated legacy P2 drive rule. The actual
// installed limiter's ceiling and margin remain immutable.
[[nodiscard]] inline std::optional<ScheduledSearchPolicy>
clean_ui_existing_instance_policy(const NativeQtSearchPolicy& policy,bool mixed=false) {
    auto research=clean_ui_search_policy(policy);
    research.allow_combined_stereo_hypothesis=false;
    research.diversified_joint_hypotheses=false;
    research.allow_mixed_direction_proposal=false;
    research.allow_crest_probe=false;
    const auto p2=policy.owned_p2?policy.owned_p2:
        m09_frozen::default_native_owned_p2_seed(policy.independent_ceiling_db_tp);
    if(!p2||!m09_frozen::valid_native_owned_p2_seed(*p2))return {};
    research.p2_coordinates=p2->policy;
    research.existing_instance_ordinary=true;
    research.mixed_ordinary_search=mixed;
    return research;
}
} // namespace rgsml::app::l3_automatch::canonical
