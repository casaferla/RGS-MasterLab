#pragma once
#include "rp_private_noise_request.hpp"
#include "../../../dsp/src/internal/noise_reference_review.hpp"

namespace rgsml::app::internal {
// The review premises are provided by independently admitted callers;
// fixture assertions are not authentication, listening or Product policy.
struct RpPrivateNoiseApproval final {
    std::shared_ptr<const RpPrivateNoiseResult> result;
    std::weak_ptr<const void> grant;
    dsp::internal::NoiseReviewRoute route;
    dsp::internal::NoiseReviewPremises review;
    dsp::internal::NoiseReviewStagePremises stage;
};
using RpPrivateNoiseStageAuthority=std::function<std::optional<RpPrivateNoiseApproval>(
    const std::shared_ptr<const RpPrivateNoiseResult>&)>;
[[nodiscard]] inline bool rp_private_noise_approval_valid(
    const RpPrivateNoiseApproval& approval,
    const std::shared_ptr<const RpPrivateNoiseResult>& result,
    const std::atomic<bool>* cancel=nullptr)
{
    return result&&approval.result==result&&!approval.grant.expired()&&
        // This adapter qualifies one explicit NK candidate, not an NS2
        // bank or a certified winner. No inferred certified route.
        approval.route==dsp::internal::NoiseReviewRoute::explicit_intent&&
        approval.review.candidate_ordinal==0U&&
        dsp::internal::noise_nr2_stage(approval.route,approval.review,approval.stage,cancel);
}
}
