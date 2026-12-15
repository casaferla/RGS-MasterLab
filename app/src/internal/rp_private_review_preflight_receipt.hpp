#pragma once
#include "rp_private_review_preflight_geometry.hpp"
#include "rp_private_review_projected_digest.hpp"

namespace rgsml::app::internal {
struct RpPrivateReviewPreflightReceipt final {
    RpPrivateReviewPreflightGeometry geometry;
    RpNativePcmDigest a_native,b_native,a_projected,b_projected;
    bool operator==(const RpPrivateReviewPreflightReceipt&)const=default;
};
template<class Stop>
[[nodiscard]] inline std::optional<RpPrivateReviewPreflightReceipt> rp_private_review_preflight_receipt(
    const RpPrivateReviewViews& views,std::size_t sampleCap,Stop stopped,
    const std::atomic<bool>* cancel=nullptr)
{
    const auto g=RpPrivateReviewPreflightGeometry::make(views,sampleCap);
    if(!g||stopped())return {};
    const auto& a=views.without_intervention;
    const auto& b=views.with_intervention;
    const auto aa=rp_native_view_digest(a,cancel);
    if(!aa||stopped())return {};
    const auto bb=rp_native_view_digest(b,cancel);
    if(!bb||*aa==*bb||stopped())return {};
    const auto ap=rp_private_review_projected_digest(a,g->common_gain,stopped);
    if(!ap||stopped())return {};
    const auto bp=rp_private_review_projected_digest(b,g->common_gain,stopped);
    if(!bp||stopped())return {};
    // Projected arms may round to identical PCM at a very small gain;
    // record that fact, do not claim audibility or choose another gain.
    return RpPrivateReviewPreflightReceipt{*g,*aa,*bb,*ap,*bp};
}
}
