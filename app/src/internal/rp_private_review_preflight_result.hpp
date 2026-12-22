#pragma once
#include "rp_private_review_pin.hpp"
#include "rp_private_review_preflight_receipt.hpp"

namespace rgsml::app::internal {
class RpPrivateReviewPreflightRequest;
class RpPrivateSerialClosure;
// Evidence only. A receipt is not a device, play, consent or stage grant.
class RpPrivateReviewPreflightResult final {
public:
    [[nodiscard]] const RpPrivateReviewPreflightReceipt& receipt()const noexcept{return receipt_;}
    [[nodiscard]] const RpPrivateReviewPin& pin()const noexcept{return *pin_;}
    [[nodiscard]] bool structurally_live()const noexcept{
        return pin_->structurally_live()&&!generation_.expired();
    }
private:
    friend class RpPrivateReviewPreflightRequest;
    friend class RpPrivateSerialClosure;
    RpPrivateReviewPreflightResult(std::shared_ptr<const RpPrivateReviewPin> pin,
        RpPrivateReviewPreflightReceipt receipt,std::weak_ptr<const void> generation)
        :pin_(std::move(pin)),receipt_(std::move(receipt)),generation_(std::move(generation)){}
    const std::shared_ptr<const RpPrivateReviewPin> pin_;
    const RpPrivateReviewPreflightReceipt receipt_;
    const std::weak_ptr<const void> generation_;
};
}
