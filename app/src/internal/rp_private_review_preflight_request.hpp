#pragma once
#include "rp_private_review_preflight_result.hpp"
#include <thread>

namespace rgsml::app::internal {
class RpPrivateReviewPreflightRequest final {
public:
    RpPrivateReviewPreflightRequest(const RpPrivateReviewPreflightRequest&)=delete;
    RpPrivateReviewPreflightRequest& operator=(const RpPrivateReviewPreflightRequest&)=delete;
    [[nodiscard]] std::shared_ptr<const RpPrivateReviewPreflightResult> build(
        const std::atomic<bool>* cancel=nullptr)
    {
        if(std::this_thread::get_id()==owner_||consumed_.exchange(true,std::memory_order_acq_rel))return {};
        const auto stopped=[&]{return generation_.expired()||!pin_->structurally_live()||
            (cancel&&cancel->load(std::memory_order_acquire));};
        if(stopped())return {};
        try{
            const auto views=pin_->views();
            if(!views||stopped())return {};
            const auto receipt=rp_private_review_preflight_receipt(*views,sampleCap_,stopped,cancel);
            if(!receipt||stopped())return {};
            return std::shared_ptr<const RpPrivateReviewPreflightResult>(
                new RpPrivateReviewPreflightResult(pin_,*receipt,generation_));
        }catch(...){return {};}
    }
private:
    friend class RpPrivateSerialClosure;
    RpPrivateReviewPreflightRequest(std::shared_ptr<const RpPrivateReviewPin> pin,
        std::size_t sampleCap,std::weak_ptr<const void> generation)
        :pin_(std::move(pin)),sampleCap_(sampleCap),generation_(std::move(generation)){}
    const std::shared_ptr<const RpPrivateReviewPin> pin_;
    const std::size_t sampleCap_;
    const std::weak_ptr<const void> generation_;
    const std::thread::id owner_=std::this_thread::get_id();
    std::atomic<bool> consumed_{false};
};
}
