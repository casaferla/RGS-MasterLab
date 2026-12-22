#pragma once
#include "rp_private_declip_request.hpp"

namespace rgsml::app::internal {
// Private read-only projection of the exact native pair. No device,
// offer, playback, consent or stage authorization. No additional PCM.
struct RpPrivateDeclipReviewSpec final {
    std::size_t left_context,right_context,projection_cap;
    double common_gain;
};
using RpPrivateDeclipReviewAuthority=std::function<std::weak_ptr<const void>(
    const std::shared_ptr<const RpPrivateDeclipResult>&,const RpPrivateDeclipReviewSpec&)>;
class RpPrivateDeclipReviewRequest;
class RpPrivateDeclipReviewPair final {
public:
    [[nodiscard]] std::size_t begin()const noexcept{return begin_;}
    [[nodiscard]] std::size_t end()const noexcept{return end_;}
    [[nodiscard]] double common_gain()const noexcept{return spec_.common_gain;}
    [[nodiscard]] std::uint64_t native_rate()const noexcept{
        return static_cast<std::uint64_t>(result_->candidate()->view().format().sample_rate().value());
    }
    [[nodiscard]] bool structurally_live()const noexcept{
        return !generation_.expired()&&!reviewGrant_.expired()&&!renderGrant_.expired()&&
            !result_->input().prefix_generation.expired();
    }
    // A caller must retain this pair while using a borrowed span and
    // revalidate owner currentness before use. Revocation cannot retract
    // a span already borrowed. No transport capability is granted.
    [[nodiscard]] std::optional<std::span<const double>> channel(bool corrected,std::size_t ch)const noexcept{
        if(!structurally_live())return {};
        const auto carrier=corrected?result_->candidate():result_->input().predecessor;
        const auto plane=carrier->view().channel(ch);
        if(!plane||end_>plane.value()->size())return {};
        return plane.value()->subspan(begin_,end_-begin_);
    }
private:
    friend class RpPrivateSerialClosure;
    friend class RpPrivateDeclipReviewRequest;
    RpPrivateDeclipReviewPair(std::shared_ptr<const RpPrivateDeclipResult> result,
        RpPrivateDeclipReviewSpec spec,std::size_t begin,std::size_t end,
        std::weak_ptr<const void> generation,std::weak_ptr<const void> reviewGrant,
        std::weak_ptr<const void> renderGrant)
        :result_(std::move(result)),spec_(spec),begin_(begin),end_(end),
         generation_(std::move(generation)),reviewGrant_(std::move(reviewGrant)),renderGrant_(std::move(renderGrant)){}
    const std::shared_ptr<const RpPrivateDeclipResult> result_;
    const RpPrivateDeclipReviewSpec spec_;
    const std::size_t begin_,end_;
    const std::weak_ptr<const void> generation_,reviewGrant_,renderGrant_;
};
class RpPrivateDeclipReviewRequest final {
public:
    RpPrivateDeclipReviewRequest(const RpPrivateDeclipReviewRequest&)=delete;
    RpPrivateDeclipReviewRequest& operator=(const RpPrivateDeclipReviewRequest&)=delete;
    [[nodiscard]] std::shared_ptr<const RpPrivateDeclipReviewPair> build(
        const std::atomic<bool>* cancel=nullptr){
        using namespace dsp::internal;
        if(std::this_thread::get_id()==owner_||consumed_.exchange(true,std::memory_order_acq_rel))return {};
        const auto stopped=[&]{return generation_.expired()||reviewGrant_.expired()||renderGrant_.expired()||
            result_->input().prefix_generation.expired()||declip_evidence_detail::stopped(cancel);};
        if(stopped())return {};
        offline::ScopedWorkerPriority priority(profile_);
        offline::ScopedFloatingPointContext context(fp_);
        if(!context.active()||stopped())return {};
        try{
            const auto& input=result_->input();
            if(!rp_private_declip_receipt_valid(input,*result_->candidate(),result_->full_amount(),
                result_->postfit(),result_->digest(),sampleCap_,recordCap_,cancel))return {};
            // Exact shared gain overload check. No independent normalization
            // and no materialization of new audio buffers.
            for(const auto& carrier:{input.predecessor,result_->candidate()}){
                const auto view=carrier->view();
                for(std::size_t ch=0;ch<view.format().channel_count();++ch){
                    const auto plane=view.channel(ch);
                    if(!plane||end_>plane.value()->size())return {};
                    for(const auto v:plane.value()->subspan(begin_,end_-begin_))
                        if(stopped()||!dehum_audition_detail::project_sample(v,spec_.common_gain))return {};
                }
            }
            if(stopped())return {};
            return std::shared_ptr<const RpPrivateDeclipReviewPair>(new RpPrivateDeclipReviewPair(
                result_,spec_,begin_,end_,generation_,reviewGrant_,renderGrant_));
        }catch(...){return {};}
    }
private:
    friend class RpPrivateSerialClosure;
    RpPrivateDeclipReviewRequest(std::shared_ptr<const RpPrivateDeclipResult> result,
        RpPrivateDeclipReviewSpec spec,std::size_t begin,std::size_t end,
        std::size_t sampleCap,std::size_t recordCap,std::weak_ptr<const void> generation,
        std::weak_ptr<const void> reviewGrant,std::weak_ptr<const void> renderGrant,
        offline::FloatingPointContext fp,offline::ProcessingProfile profile)
        :result_(std::move(result)),spec_(spec),begin_(begin),end_(end),sampleCap_(sampleCap),
         recordCap_(recordCap),generation_(std::move(generation)),reviewGrant_(std::move(reviewGrant)),
         renderGrant_(std::move(renderGrant)),fp_(fp),profile_(profile){}
    const std::shared_ptr<const RpPrivateDeclipResult> result_;
    const RpPrivateDeclipReviewSpec spec_;
    const std::size_t begin_,end_,sampleCap_,recordCap_;
    const std::weak_ptr<const void> generation_,reviewGrant_,renderGrant_;
    const offline::FloatingPointContext fp_;
    const offline::ProcessingProfile profile_;
    const std::thread::id owner_=std::this_thread::get_id();
    std::atomic<bool> consumed_{false};
};
}
