#pragma once
#include "rp_private_review_geometry.hpp"

namespace rgsml::app::internal {
class RpPrivateSerialClosure;
template<class Result> class RpPrivateReviewRequest;
template<class Result> class RpPrivateReviewPair final {
public:
    [[nodiscard]] std::size_t begin()const noexcept{return spec_.begin;}
    [[nodiscard]] std::size_t end()const noexcept{return spec_.end;}
    [[nodiscard]] double common_gain()const noexcept{return spec_.common_gain;}
    [[nodiscard]] bool structurally_live()const noexcept{
        return !generation_.expired()&&!reviewGrant_.expired()&&!renderGrant_.expired()&&
            !result_->input().prefix_generation.expired();
    }
    // Borrowed spans are not retractable; retain the pair and recheck
    // owner currentness before use. No transport authority.
    [[nodiscard]] std::optional<std::span<const double>> channel(bool corrected,std::size_t ch)const noexcept{
        if(!structurally_live())return {};
        const auto carrier=corrected?result_->candidate():result_->input().predecessor;
        const auto plane=carrier->view().channel(ch);
        if(!plane||spec_.end>plane.value()->size())return {};
        return plane.value()->subspan(spec_.begin,spec_.end-spec_.begin);
    }
private:
    friend class RpPrivateSerialClosure;
    friend class RpPrivateReviewRequest<Result>;
    RpPrivateReviewPair(std::shared_ptr<const Result> result,RpPrivateReviewSpec spec,
        std::weak_ptr<const void> generation,std::weak_ptr<const void> reviewGrant,
        std::weak_ptr<const void> renderGrant)
        :result_(std::move(result)),spec_(spec),generation_(std::move(generation)),
         reviewGrant_(std::move(reviewGrant)),renderGrant_(std::move(renderGrant)){}
    const std::shared_ptr<const Result> result_;
    const RpPrivateReviewSpec spec_;
    const std::weak_ptr<const void> generation_,reviewGrant_,renderGrant_;
};
}
