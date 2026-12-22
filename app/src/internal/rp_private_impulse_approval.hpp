#pragma once
#include "rp_private_impulse_request.hpp"
#include "../../../dsp/src/internal/impulse_reference_review.hpp"

namespace rgsml::app::internal {
// The review premises are provided by independently admitted callers;
// fixture assertions are not authentication, listening or Product policy.
struct RpPrivateImpulseApproval final {
    std::shared_ptr<const RpPrivateImpulseResult> result;
    std::weak_ptr<const void> grant;
    dsp::internal::ImpulseReviewRoute route;
    dsp::internal::ImpulseReviewPremises review;
    dsp::internal::ImpulseReviewStagePremises stage;
};
using RpPrivateImpulseStageAuthority=std::function<std::optional<RpPrivateImpulseApproval>(
    const std::shared_ptr<const RpPrivateImpulseResult>&)>;
[[nodiscard]] inline bool rp_private_impulse_approval_valid(
    const RpPrivateImpulseApproval& approval,
    const std::shared_ptr<const RpPrivateImpulseResult>& result,
    const std::atomic<bool>* cancel=nullptr)
{
    return result&&approval.result==result&&!approval.grant.expired()&&
        // This adapter qualifies one explicit IK candidate, not an IS2
        // bank or a certified winner. No inferred certified route.
        approval.route==dsp::internal::ImpulseReviewRoute::explicit_intent&&
        approval.review.candidate_ordinal==0U&&
        dsp::internal::impulse_ir2_stage(approval.route,approval.review,approval.stage,cancel);
}
}
