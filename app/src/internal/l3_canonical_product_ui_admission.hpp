#pragma once
#include "l3_canonical_clean_product_action.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Qualification-only admission. No silent fall back to REF_LINKED after
// a rejected canonical request. Preserve historical projects and P2.
[[nodiscard]] inline bool clean_ui_admitted(const NativeQtProductSession& session) {
    if(session.expected.exact_existing_linked_snapshot||
       session.baseline.document().referenceMatch!=project::OpaqueJsonValue::empty_object()||
       session.policy.amount.global<=0.0)return false;
    bool positive=false;
    for(std::size_t d=0;d<4;++d)
        positive=positive||(session.policy.requested[d]&&
            m08_frozen::effective_amount(session.policy.amount,d).rounded>0.0);
    if(!positive)return false;
    const auto owners=capture_canonical_live_registry_scope(session.capture);
    if(!owners)return false;
    const auto baseline=capture(owners->frozen_registry,owners->frozen_manual,owners->frozen_manual_bindings);
    return baseline&&baseline->inventory.usable()&&!baseline->inventory.has_p2();
}
[[nodiscard]] inline SeedPermissions clean_ui_permissions() {
    SeedPermissions permission;
    permission.allow_payload_change.fill(true);
    permission.allow_activation.fill(true);
    permission.allow_payload_change[6]=false;
    permission.allow_activation[6]=false;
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
} // namespace rgsml::app::l3_automatch::canonical
