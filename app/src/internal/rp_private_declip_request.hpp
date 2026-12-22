#pragma once
#include "rp_private_declip_render.hpp"
#include "rp_private_impulse_request.hpp"
#include "offline_fp_context.hpp"
#include "offline_worker_priority.hpp"
#include <functional>
#include <thread>

namespace rgsml::app::internal {
class RpPrivateSerialClosure;
class RpPrivateDeclipRequest;
// Callbacks run on the owner only. A weak generation does not substitute
// for independently established causal/dependency/write authority.
using RpPrivateDeclipInputAuthority=std::function<std::weak_ptr<const void>(const RpPrivateDeclipInput&)>;
class RpPrivateDeclipResult final {
public:
    RpPrivateDeclipResult(const RpPrivateDeclipResult&)=delete;
    RpPrivateDeclipResult& operator=(const RpPrivateDeclipResult&)=delete;
    [[nodiscard]] const RpPrivateDeclipInput& input()const noexcept{return *input_;}
    [[nodiscard]] std::shared_ptr<const render::RenderResult> candidate()const noexcept{return candidate_;}
    [[nodiscard]] const RpNativePcmDigest& digest()const noexcept{return digest_;}
    [[nodiscard]] std::span<const double> full_amount()const noexcept{return fullAmount_;}
    [[nodiscard]] const dsp::internal::DeclipPostfitResult& postfit()const noexcept{return postfit_;}
    [[nodiscard]] dsp::internal::DeclipPrivateRoute route()const noexcept{return route_;}
    [[nodiscard]] dsp::internal::DeclipBurgLocalFailure failure()const noexcept{return failure_;}
private:
    friend class RpPrivateDeclipRequest;
    friend class RpPrivateSerialClosure;
    RpPrivateDeclipResult(std::shared_ptr<const RpPrivateDeclipInput> input,
        RpPrivateDeclipRendered rendered)
        :input_(std::move(input)),candidate_(std::move(rendered.carrier)),digest_(rendered.digest),
         fullAmount_(std::move(rendered.full_amount)),postfit_(std::move(rendered.postfit)),route_(rendered.route),failure_(rendered.failure){}
    const std::shared_ptr<const RpPrivateDeclipInput> input_;
    const std::shared_ptr<const render::RenderResult> candidate_;
    const RpNativePcmDigest digest_;
    const std::vector<double> fullAmount_;
    const dsp::internal::DeclipPostfitResult postfit_;
    const dsp::internal::DeclipPrivateRoute route_;
    const dsp::internal::DeclipBurgLocalFailure failure_;
};
class RpPrivateDeclipRequest final {
public:
    RpPrivateDeclipRequest(const RpPrivateDeclipRequest&)=delete;
    RpPrivateDeclipRequest& operator=(const RpPrivateDeclipRequest&)=delete;
    [[nodiscard]] const RpPrivateDeclipInput& input()const noexcept{return *input_;}
    [[nodiscard]] std::shared_ptr<const RpPrivateDeclipResult> build(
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
            auto candidate=rp_private_declip_render(*input_,scratch,sampleCap_,recordCap_,cancel);
            if(!candidate||stopped())return {};
            const auto digest=rp_native_view_digest(candidate->carrier->view(),cancel);
            if(!digest||*digest!=candidate->digest||*digest==input_->digest||stopped())return {};
            return std::shared_ptr<const RpPrivateDeclipResult>(
                new RpPrivateDeclipResult(input_,std::move(*candidate)));
        }catch(...){return {};}
    }
private:
    friend class RpPrivateSerialClosure;
    RpPrivateDeclipRequest(std::shared_ptr<const RpPrivateDeclipInput> input,
        RpProductRawSession::StageScratch scratch,std::size_t sampleCap,std::size_t recordCap,
        std::weak_ptr<const void> grant,
        offline::FloatingPointContext fp,offline::ProcessingProfile profile)
        :input_(std::move(input)),scratch_(std::move(scratch)),sampleCap_(sampleCap),recordCap_(recordCap),
         grant_(std::move(grant)),fp_(fp),profile_(profile){}
    [[nodiscard]] bool grant_current(const RpPrivateDeclipInputAuthority& authority)const {
        return std::this_thread::get_id()==owner_&&authority&&!grant_.expired()&&
            !input_->prefix_generation.expired()&&
            rp_private_impulse_same_grant(grant_,authority(*input_));
    }
    const std::shared_ptr<const RpPrivateDeclipInput> input_;
    std::optional<RpProductRawSession::StageScratch> scratch_;
    const std::size_t sampleCap_,recordCap_;
    const std::weak_ptr<const void> grant_;
    const offline::FloatingPointContext fp_;
    const offline::ProcessingProfile profile_;
    const std::thread::id owner_=std::this_thread::get_id();
    std::atomic<bool> consumed_{false};
};
}
