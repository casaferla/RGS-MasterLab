#pragma once
#include "rp_private_declip_request.hpp"

namespace rgsml::app::internal {
// Explicit fixture/private stage authority: distinct from render grant.
// No canonical H11b decision enum or automatic review acceptance.
enum class RpPrivateDeclipDecision {accept,reject,defer};
struct RpPrivateDeclipApproval final {
    std::shared_ptr<const RpPrivateDeclipResult> result;
    std::weak_ptr<const void> grant;
    dsp::internal::DeclipPostfitPremises review;
    RpPrivateDeclipDecision decision;
};
using RpPrivateDeclipStageAuthority=std::function<std::optional<RpPrivateDeclipApproval>(
    const std::shared_ptr<const RpPrivateDeclipResult>&)>;
[[nodiscard]] inline bool rp_private_declip_approval_valid(
    const RpPrivateDeclipApproval& approval,const std::shared_ptr<const RpPrivateDeclipResult>& result,
    const std::atomic<bool>* cancel=nullptr)
{
    using namespace dsp::internal;
    return result&&approval.result==result&&!approval.grant.expired()&&
        approval.decision==RpPrivateDeclipDecision::accept&&!declip_evidence_detail::stopped(cancel)&&
        declip_cb2_review_reference(result->postfit(),DeclipPostfitRoute::explicit_intent,
            approval.review)==DeclipPostfitReview::review_required;
}
}
