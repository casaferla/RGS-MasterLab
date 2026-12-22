#pragma once
#include "rp_private_impulse_render.hpp"
#include "offline_fp_context.hpp"
#include "offline_worker_priority.hpp"
#include <functional>
#include <thread>

namespace rgsml::app::internal {
class RpPrivateSerialClosure;
class RpPrivateImpulseRequest;
// Callbacks run on the owner only. A weak generation does not substitute
// for independently established causal/dependency/write authority.
using RpPrivateImpulseInputAuthority=std::function<std::weak_ptr<const void>(const RpPrivateImpulseInput&)>;
[[nodiscard]] inline bool rp_private_impulse_same_grant(const std::weak_ptr<const void>& a,
    const std::weak_ptr<const void>& b) noexcept
{
    return !a.expired()&&!b.expired()&&!a.owner_before(b)&&!b.owner_before(a);
}
class RpPrivateImpulseResult final {
public:
    RpPrivateImpulseResult(const RpPrivateImpulseResult&)=delete;
    RpPrivateImpulseResult& operator=(const RpPrivateImpulseResult&)=delete;
    [[nodiscard]] const RpPrivateImpulseInput& input()const noexcept{return *input_;}
    [[nodiscard]] std::shared_ptr<const render::RenderResult> candidate()const noexcept{return candidate_;}
    [[nodiscard]] const RpNativePcmDigest& digest()const noexcept{return digest_;}
private:
    friend class RpPrivateImpulseRequest;
    friend class RpPrivateSerialClosure;
    RpPrivateImpulseResult(std::shared_ptr<const RpPrivateImpulseInput> input,
        std::shared_ptr<const render::RenderResult> candidate,RpNativePcmDigest digest)
        :input_(std::move(input)),candidate_(std::move(candidate)),digest_(digest){}
    const std::shared_ptr<const RpPrivateImpulseInput> input_;
    const std::shared_ptr<const render::RenderResult> candidate_;
    const RpNativePcmDigest digest_;
};
class RpPrivateImpulseRequest final {
public:
    RpPrivateImpulseRequest(const RpPrivateImpulseRequest&)=delete;
    RpPrivateImpulseRequest& operator=(const RpPrivateImpulseRequest&)=delete;
    [[nodiscard]] const RpPrivateImpulseInput& input()const noexcept{return *input_;}
    [[nodiscard]] std::shared_ptr<const RpPrivateImpulseResult> build(
        const std::atomic<bool>* cancel=nullptr)
    {
        if(std::this_thread::get_id()==owner_||consumed_.exchange(true,std::memory_order_acq_rel))return {};
        if(!scratch_)return {};
        auto scratch=std::move(*scratch_);
        scratch_.reset();
        const auto stopped=[&]{return grant_.expired()||input_->prefix_generation.expired()||
            (cancel&&cancel->load(std::memory_order_acquire));};
        if(stopped())return {};
        offline::ScopedWorkerPriority priority(profile_);
        offline::ScopedFloatingPointContext context(fp_);
        if(!context.active()||stopped())return {};
        try{
            auto candidate=rp_private_impulse_render(*input_,scratch,sampleCap_,recordCap_,cancel);
            if(!candidate||stopped())return {};
            const auto digest=rp_native_view_digest(candidate->view(),cancel);
            if(!digest||*digest==input_->digest||stopped())return {};
            return std::shared_ptr<const RpPrivateImpulseResult>(
                new RpPrivateImpulseResult(input_,std::move(candidate),*digest));
        }catch(...){return {};}
    }
private:
    friend class RpPrivateSerialClosure;
    RpPrivateImpulseRequest(std::shared_ptr<const RpPrivateImpulseInput> input,
        RpProductRawSession::StageScratch scratch,std::size_t sampleCap,std::size_t recordCap,
        std::weak_ptr<const void> grant,
        offline::FloatingPointContext fp,offline::ProcessingProfile profile)
        :input_(std::move(input)),scratch_(std::move(scratch)),sampleCap_(sampleCap),recordCap_(recordCap),
         grant_(std::move(grant)),fp_(fp),profile_(profile){}
    [[nodiscard]] bool grant_current(const RpPrivateImpulseInputAuthority& authority)const {
        return std::this_thread::get_id()==owner_&&authority&&!grant_.expired()&&
            !input_->prefix_generation.expired()&&
            rp_private_impulse_same_grant(grant_,authority(*input_));
    }
    const std::shared_ptr<const RpPrivateImpulseInput> input_;
    std::optional<RpProductRawSession::StageScratch> scratch_;
    const std::size_t sampleCap_,recordCap_;
    const std::weak_ptr<const void> grant_;
    const offline::FloatingPointContext fp_;
    const offline::ProcessingProfile profile_;
    const std::thread::id owner_=std::this_thread::get_id();
    std::atomic<bool> consumed_{false};
};
}
