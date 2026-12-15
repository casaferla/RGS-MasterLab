#pragma once
#include "rp_private_review_pair.hpp"
#include "rp_private_review_verify.hpp"
#include "offline_fp_context.hpp"
#include "offline_worker_priority.hpp"
#include <thread>
#include <functional>

namespace rgsml::app::internal {
template<class Result> using RpPrivateReviewAuthority=std::function<std::weak_ptr<const void>(
    const std::shared_ptr<const Result>&,const RpPrivateReviewSpec&)>;
template<class Result> class RpPrivateReviewRequest final {
public:
    RpPrivateReviewRequest(const RpPrivateReviewRequest&)=delete;
    RpPrivateReviewRequest& operator=(const RpPrivateReviewRequest&)=delete;
    [[nodiscard]] std::shared_ptr<const RpPrivateReviewPair<Result>> build(const std::atomic<bool>* cancel=nullptr){
        if(std::this_thread::get_id()==owner_||consumed_.exchange(true,std::memory_order_acq_rel))return {};
        const auto stopped=[&]{return generation_.expired()||reviewGrant_.expired()||renderGrant_.expired()||
            result_->input().prefix_generation.expired()||(cancel&&cancel->load(std::memory_order_acquire));};
        if(stopped())return {};
        offline::ScopedWorkerPriority priority(profile_);
        offline::ScopedFloatingPointContext context(fp_);
        if(!context.active()||stopped())return {};
        try{
            if(!rp_private_review_verify(*result_,spec_,sampleCap_,stopped,cancel)||stopped())return {};
            return std::shared_ptr<const RpPrivateReviewPair<Result>>(new RpPrivateReviewPair<Result>(
                result_,spec_,generation_,reviewGrant_,renderGrant_));
        }catch(...){return {};}
    }
private:
    friend class RpPrivateSerialClosure;
    RpPrivateReviewRequest(std::shared_ptr<const Result> result,RpPrivateReviewSpec spec,
        std::size_t sampleCap,std::weak_ptr<const void> generation,
        std::weak_ptr<const void> reviewGrant,std::weak_ptr<const void> renderGrant,
        offline::FloatingPointContext fp,offline::ProcessingProfile profile)
        :result_(std::move(result)),spec_(spec),sampleCap_(sampleCap),generation_(std::move(generation)),
         reviewGrant_(std::move(reviewGrant)),renderGrant_(std::move(renderGrant)),fp_(fp),profile_(profile){}
    const std::shared_ptr<const Result> result_;
    const RpPrivateReviewSpec spec_;
    const std::size_t sampleCap_;
    const std::weak_ptr<const void> generation_,reviewGrant_,renderGrant_;
    const offline::FloatingPointContext fp_;
    const offline::ProcessingProfile profile_;
    const std::thread::id owner_=std::this_thread::get_id();
    std::atomic<bool> consumed_{false};
};
}
