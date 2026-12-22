#pragma once
#include "rp_dehum_stage_request.hpp"
#include <chrono>
#include <future>
#include <limits>

namespace rgsml::app::internal {
// CA3 private single-stage qualification. Existing owner ledger, one
// asynchronous job, no nested worker pool and no publication interface.
// The external authority independently binds stage permission to the
// exact AP2 offer and must be current at every owner handoff.
class RpPrivateSerialClosure;
class RpDehumStageCoordinator final {
public:
    using Ledger=RpProductRawSession::Ledger;
    using Profile=RpDehumAP2Coordinator::Profile;
    using Binding=RpDehumStageRequest::Binding;
    enum class State {idle,running,ready,stale,refused,failed,discarding};
    // Private exact stage observation. PCM may survive withdrawal; the
    // weak generation is not a publication receipt or authority.
    class StagePin final {
    public:
        [[nodiscard]] const Binding& binding()const noexcept{return binding_;}
        [[nodiscard]] std::shared_ptr<const audio::AudioBuffer> pcm()const noexcept{
            if(!carrier_)return {};
            return {carrier_,&carrier_->buffer()};
        }
        [[nodiscard]] std::shared_ptr<const render::RenderResult> carrier()const noexcept{return carrier_;}
        [[nodiscard]] std::shared_ptr<const render::RenderResult> predecessor()const noexcept{return predecessor_;}
    private:
        friend class RpDehumStageCoordinator;
        StagePin(Binding binding,std::shared_ptr<const render::RenderResult> carrier,
            std::shared_ptr<const render::RenderResult> predecessor,
            const std::shared_ptr<const void>& generation)
            :binding_(std::move(binding)),carrier_(std::move(carrier)),
             predecessor_(std::move(predecessor)),generation_(generation){}
        Binding binding_;
        std::shared_ptr<const render::RenderResult> carrier_,predecessor_;
        std::weak_ptr<const void> generation_;
    };
    explicit RpDehumStageCoordinator(RpDehumReviewDecision& decision,RpProductRawSession& resources)
        :decision_(&decision),decisionLifetime_(decision.decisionLifetime_),resources_(resources){}
    RpDehumStageCoordinator(const RpDehumStageCoordinator&)=delete;
    RpDehumStageCoordinator& operator=(const RpDehumStageCoordinator&)=delete;
    ~RpDehumStageCoordinator(){
        ownerLifetime_.reset();
        if(cancel_)cancel_->store(true,std::memory_order_release);
        if(future_.valid())future_.wait();
        future_={};active_->store(false,std::memory_order_release);clear();(void)resources_.collect();
    }
    [[nodiscard]] State state()const noexcept{return state_;}
    [[nodiscard]] bool busy()const noexcept{return future_.valid();}
    [[nodiscard]] std::shared_ptr<const std::atomic<bool>> activity_signal()const noexcept{return active_;}
    [[nodiscard]] bool start(bool explicitStageAdmission,bool transportIdle,Profile profile,
        std::size_t sampleCap,Ledger::Bytes otherScratch,
        std::optional<Ledger::Sample> sample,Ledger::Clock::time_point now,
        DehumStageAuthority stageAuthority)
    {
        if(!owner()||checking_||busy()||state_==State::ready)return false;
        clear();(void)resources_.collect();
        if(!explicitStageAdmission||!transportIdle||!offline::valid_profile(profile)||
           !sample||!sample->audio_healthy||!stageAuthority||!decision_current_owner()){
            state_=State::refused;return false;
        }
        Scope guard{checking_};
        try{
            const auto origin=decision_->stage_origin();
            if(!origin||revoked_||!decision_current_owner()){
                clear();state_=State::refused;return false;
            }
            claim_=decision_->claim_stage();
            if(!claim_){clear();state_=State::refused;return false;}
            request_=std::shared_ptr<const RpDehumStageRequest>(
                new RpDehumStageRequest(origin->pin,origin->request));
            authority_=std::move(stageAuthority);
            const auto& binding=request_->binding();
            const auto frames=binding.source.source_range.end().value();
            const auto channels=binding.source.native_format.channel_count();
            const auto fp=offline::FloatingPointContext::capture();
            if(frames<=0||binding.source.source_range.begin().value()!=0||
               (channels!=1&&channels!=2)||
               static_cast<std::uint64_t>(frames)>sampleCap/channels||!fp||
               !revalidate()){
                clear();state_=State::refused;return false;
            }
            auto scratch=resources_.acquire_stage_scratch(static_cast<std::size_t>(frames),
                channels,otherScratch,sample,now);
            if(!scratch||!revalidate()){
                scratch.reset();clear();(void)resources_.collect();state_=State::refused;return false;
            }
            cancel_=std::make_shared<std::atomic<bool>>(false);
            active_->store(true,std::memory_order_release);
            future_=std::async(std::launch::async,
                [request=request_,scratch=std::move(*scratch),cancel=cancel_,fp,profile,sampleCap]() mutable
                    ->std::shared_ptr<const render::RenderResult>{
                    offline::ScopedWorkerPriority priority(profile);
                    offline::ScopedFloatingPointContext context(*fp);
                    if(!context.active()||cancel->load(std::memory_order_acquire))return {};
                    return request->build(std::move(scratch),sampleCap,cancel.get());
                });
            state_=State::running;return true;
        }catch(...){active_->store(false,std::memory_order_release);clear();(void)resources_.collect();state_=State::failed;return false;}
    }
    void discard(){stop(State::idle);}
    void invalidate(){stop(State::stale);}
    bool poll(bool transportIdle){
        if(!owner()||checking_)return false;
        Scope guard{checking_};
        const auto previous=state_;
        if(state_==State::running||state_==State::ready){
            if(!transportIdle||!revalidate())mark_stale();
        }
        if(busy()&&future_.wait_for(std::chrono::seconds{0})==std::future_status::ready){
            try{
                auto pcm=future_.get();
                if(state_==State::discarding){clear();state_=State::idle;}
                else if(state_==State::stale){clear();}
                else if(!pcm){clear();state_=State::failed;}
                else if(!revalidate()){clear();state_=State::stale;}
                else if(!dehum_stage_pcm_matches(request_->binding(),pcm->view(),cancel_.get())){
                    clear();state_=State::failed;
                }else if(!revalidate()){clear();state_=State::stale;}
                else{
                    generation_=std::make_shared<const int>(0);
                    completed_=std::move(pcm);cancel_.reset();state_=State::ready;
                }
            }catch(...){
                const auto terminal=state_;clear();
                state_=terminal==State::discarding?State::idle:terminal==State::stale?State::stale:State::failed;
            }
        }
        if(!busy())active_->store(false,std::memory_order_release);
        (void)resources_.collect();return previous!=state_;
    }
    // A strong immutable PCM pin can outlive cancellation, but is no
    // longer a current stage. Never returns a publication ticket.
    [[nodiscard]] std::shared_ptr<const render::RenderResult> current_carrier(){
        if(!owner()||checking_||state_!=State::ready||!completed_)return {};
        Scope guard{checking_};
        if(!revalidate()){mark_stale();return {};}
        return completed_;
    }
    [[nodiscard]] std::shared_ptr<const audio::AudioBuffer> current_pcm(){
        const auto carrier=current_carrier();
        if(!carrier)return {};
        return {carrier,&carrier->buffer()};
    }
    [[nodiscard]] std::optional<StagePin> pin_current_stage(){
        if(!owner()||checking_||state_!=State::ready||!generation_)return {};
        const auto carrier=current_carrier();
        if(!carrier||!request_||!generation_)return {};
        const auto predecessor=request_->predecessor();
        if(!predecessor)return {};
        return StagePin{request_->binding(),carrier,predecessor,generation_};
    }
    [[nodiscard]] bool stage_pin_current(const StagePin& pin){
        if(!owner()||checking_||!generation_||pin.generation_.lock()!=generation_)return false;
        const auto carrier=current_carrier();
        return carrier&&carrier==pin.carrier_&&request_&&request_->predecessor()==pin.predecessor_&&
            generation_&&pin.generation_.lock()==generation_;
    }
private:
    friend class RpPrivateSerialClosure;
    // Only the serial owner can verify a previously pinned, ready stage
    // under its exact downstream audition exclusion. Never start a stage.
    [[nodiscard]] bool stage_pin_current_for_downstream(const StagePin& pin,
        const std::shared_ptr<const void>& exclusion){
        if(!exclusion||!stage_pin_structurally_live(pin))return false;
        Scope guard{checking_};
        if(!revalidate(exclusion)){mark_stale();return false;}
        return !revoked_&&generation_&&pin.generation_.lock()==generation_&&
            completed_==pin.carrier_&&request_&&request_->predecessor()==pin.predecessor_;
    }
    // Non-callback structural check for the final pass after an external
    // policy callback. It is not a replacement for live revalidation.
    [[nodiscard]] bool stage_pin_structurally_live(const StagePin& pin)const noexcept{
        return owner()&&!checking_&&!revoked_&&state_==State::ready&&generation_&&
            pin.generation_.lock()==generation_&&completed_==pin.carrier_&&request_&&
            request_->predecessor()==pin.predecessor_;
    }
    std::shared_ptr<const void> ownerLifetime_=std::make_shared<const int>(0);
    struct Scope final{bool& flag;explicit Scope(bool& f):flag(f){flag=true;}~Scope(){flag=false;}};
    RpDehumReviewDecision* decision_;
    std::weak_ptr<const void> decisionLifetime_;
    RpProductRawSession& resources_;
    const QThread* owner_=QThread::currentThread();
    State state_{State::idle};
    std::shared_ptr<const void> claim_,generation_;
    std::shared_ptr<const RpDehumStageRequest> request_;
    DehumStageAuthority authority_;
    const std::shared_ptr<std::atomic<bool>> active_=std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<std::atomic<bool>> cancel_;
    std::future<std::shared_ptr<const render::RenderResult>> future_;
    std::shared_ptr<const render::RenderResult> completed_;
    bool checking_{false},revoked_{false};
    [[nodiscard]] bool owner()const noexcept{return QThread::currentThread()==owner_;}
    [[nodiscard]] bool decision_current_owner()const noexcept{
        return owner()&&!decisionLifetime_.expired()&&decision_->stage_resources()==&resources_;
    }
    [[nodiscard]] bool revalidate(const std::shared_ptr<const void>& exclusion={}){
        if(revoked_||!decision_current_owner()||!claim_||!request_||!authority_)return false;
        try{
            const auto before=decision_->stage_origin(exclusion);
            if(!before||revoked_||!request_->same_origin(before->pin,before->request)||
               !authority_(request_->binding())||revoked_||!decision_current_owner())return false;
            const auto after=decision_->stage_origin(exclusion);
            return after&&!revoked_&&request_->same_origin(after->pin,after->request);
        }catch(...){return false;}
    }
    void clear()noexcept{
        generation_.reset();completed_.reset();request_.reset();authority_={};cancel_.reset();claim_.reset();revoked_=false;
    }
    void mark_stale(){
        revoked_=true;
        if(cancel_)cancel_->store(true,std::memory_order_release);
        state_=State::stale;
        if(!busy()){clear();(void)resources_.collect();}
    }
    void stop(State terminal){
        if(!owner())return;
        if(checking_){
            revoked_=true;
            if(cancel_)cancel_->store(true,std::memory_order_release);
            return;
        }
        if(busy()){
            cancel_->store(true,std::memory_order_release);
            if(state_!=State::stale)state_=terminal==State::stale?State::stale:State::discarding;
        }else{clear();state_=terminal;(void)resources_.collect();}
    }
};
}
