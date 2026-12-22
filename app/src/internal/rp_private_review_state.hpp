#pragma once
#include "rp_private_review_request.hpp"

namespace rgsml::app::internal {
// Owner-only state. Replacing/retiring the generation invalidates all
// existing pair capabilities for that family; no PCM or stage authority.
template<class Result> struct RpPrivateReviewState final {
    std::shared_ptr<const void> generation;
    std::weak_ptr<const void> grant;
    RpPrivateReviewAuthority<Result> authority;
    void reset() noexcept {generation.reset();grant.reset();authority={};}
};
}
