#pragma once
#include "rp_dehum_gq_coordinator.hpp"

namespace rgsml::app::internal {
// Private AP2 construction only. One owner-admitted asynchronous job,
// existing RP ledger and FP context; no second batch pool or transport.
// Caller still owns exclusive offline admission and external policies.
// All readback is current-owner checked. Discard drains before reuse.
class RpDehumAP2Coordinator final {
    struct OfferLifetime final {};
public:
    using GQ=RpDehumGQCoordinator;
    using Selector=GQ::Selector;
    using Fanout=GQ::Fanout;
    using Ledger=GQ::Ledger;
    using Profile=GQ::Profile;
    using Route=dsp::internal::DehumReferenceReviewRoute;
    using Premises=dsp::internal::DehumReferenceReviewPremises;
    enum class State {idle,running,ready,stale,refused,failed,discarding};
    struct Limits final {std::size_t render,validation,projection;};
    // Private weak offer identity, not a PCM owner, persistent ID or
    // transport grant. Rebuilding the same GQ revision must not revive it.
    class Offer final {
    public:
        Offer(const Offer&)=default;
        Offer& operator=(const Offer&)=default;
    private:
        friend class RpDehumAP2Coordinator;
        explicit Offer(const std::shared_ptr<const OfferLifetime>& token):token_(token){}
        std::weak_ptr<const OfferLifetime> token_;
    };
    RpDehumAP2Coordinator(const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,RpProductRawSession& resources)
        :selector_(selector),source_(source),fanout_(fanout),resources_(resources){}
    RpDehumAP2Coordinator(const RpDehumAP2Coordinator&)=delete;
    RpDehumAP2Coordinator& operator=(const RpDehumAP2Coordinator&)=delete;
    ~RpDehumAP2Coordinator(){
        if(cancel_)cancel_->store(true,std::memory_order_release);
        if(future_.valid())future_.wait();
        future_={};clear();(void)resources_.collect();
    }
    [[nodiscard]] bool busy()const noexcept{return future_.valid();}
    [[nodiscard]] State state()const noexcept{return state_;}
    [[nodiscard]] bool start(const GQ& gq,std::size_t ordinal,std::uint64_t revision,
        Route route,const Premises& premises,std::size_t left,std::size_t right,
        double gain,Limits caps,bool mayStart,bool transportIdle,Profile profile,
        Ledger::Bytes otherScratch,std::optional<Ledger::Sample> sample,Ledger::Clock::time_point now)
    {
        if(!owner()||busy()||state_==State::ready)return false;
        clear();(void)resources_.collect();
        if(!mayStart||!transportIdle||!offline::valid_profile(profile)||
           !sample||!sample->audio_healthy||!std::isfinite(gain)||gain<=0.||gain>1.){
            state_=State::refused;return false;
        }
        try{
            auto request=gq.capture_classified_ap2_request(ordinal,revision,route,premises);
            const auto context=offline::FloatingPointContext::capture();
            if(!request||!context||!request->current_classified_binding(selector_,source_,fanout_,revision)){
                state_=State::refused;return false;
            }
            const auto geometry=request->scratch_geometry(left,right);
            if(!geometry||geometry->frames>caps.render/geometry->channels||
               geometry->frames>caps.validation/(2*geometry->channels)||
               geometry->listening_frames>caps.projection/(2*geometry->channels)){
                state_=State::refused;return false;
            }
            auto scratch=resources_.acquire_dehum_ap2_scratch(geometry->frames,geometry->channels,
                geometry->listening_frames,otherScratch,sample,now);
            if(!scratch){state_=State::refused;return false;}
            request_=std::make_shared<const RpDehumAP2Request>(std::move(*request));
            revision_=revision;cancel_=std::make_shared<std::atomic<bool>>(false);
            future_=std::async(std::launch::async,
                [request=request_,scratch=std::move(*scratch),cancel=cancel_,context,
                 profile,left,right,gain,caps]() mutable -> std::unique_ptr<RpDehumAP2NativePair>{
                    offline::ScopedWorkerPriority priority(profile);
                    offline::ScopedFloatingPointContext fp(*context);
                    if(!fp.active()||cancel->load(std::memory_order_acquire))return {};
                    auto pair=request->build(std::move(scratch),left,right,gain,
                        caps.render,caps.validation,caps.projection,cancel.get());
                    if(!pair||cancel->load(std::memory_order_acquire))return {};
                    return std::make_unique<RpDehumAP2NativePair>(std::move(*pair));
                });
            state_=State::running;return true;
        }catch(...){clear();(void)resources_.collect();state_=State::failed;return false;}
    }
    void discard(){stop(State::idle);}
    void invalidate(){stop(State::stale);}
    bool poll(bool transportIdle){
        if(!owner())return false;
        const auto previous=state_;
        if(busy()&&state_==State::running){
            if(!transportIdle)stop(State::idle);
            else if(!pending_current())stop(State::stale);
        }
        if(busy()&&future_.wait_for(std::chrono::seconds{0})==std::future_status::ready){
            try{
                auto pair=future_.get();
                if(state_==State::discarding){clear();state_=State::idle;}
                else if(state_==State::stale){clear();}
                else if(!pair){clear();state_=State::failed;}
                else if(!pending_current()||!pair->current_monitoring_identity(selector_,source_,fanout_,revision_)){
                    clear();state_=State::stale;
                 }else{
                    offerLifetime_=std::make_shared<const OfferLifetime>();
                    completed_=std::move(pair);request_.reset();cancel_.reset();state_=State::ready;
                }
            }catch(...){
                const auto terminal=state_;clear();
                state_=terminal==State::discarding?State::idle:terminal==State::stale?State::stale:State::failed;
            }
        }else if(!busy()&&state_==State::ready&&!current()){
            clear();state_=State::stale;
        }
        (void)resources_.collect();return previous!=state_;
    }
    [[nodiscard]] const RpDehumAP2NativePair* current()const {
        if(!owner()||state_!=State::ready||!completed_||
           !completed_->current_monitoring_identity(selector_,source_,fanout_,revision_))return nullptr;
        return completed_.get();
    }
    [[nodiscard]] std::optional<Offer> current_offer()const {
        if(!current()||!offerLifetime_)return {};
        return Offer{offerLifetime_};
    }
    // Owner-thread borrowed readback only, valid until the next mutation.
    [[nodiscard]] const RpDehumAP2NativePair* current_for_offer(const Offer& offer)const {
        const auto* pair=current();
        if(!pair||!offerLifetime_||offer.token_.lock()!=offerLifetime_)return nullptr;
        return pair;
    }
private:
    const Selector& selector_;
    const SourceSelectionViewModel& source_;
    const Fanout& fanout_;
    RpProductRawSession& resources_;
    const QThread* owner_=QThread::currentThread();
    std::uint64_t revision_{};
    State state_{State::idle};
    std::shared_ptr<const RpDehumAP2Request> request_;
    std::shared_ptr<std::atomic<bool>> cancel_;
    std::future<std::unique_ptr<RpDehumAP2NativePair>> future_;
    std::unique_ptr<RpDehumAP2NativePair> completed_;
    std::shared_ptr<const OfferLifetime> offerLifetime_;
    [[nodiscard]] bool owner()const noexcept{
        return QThread::currentThread()==owner_&&selector_.thread()==owner_&&source_.thread()==owner_;
    }
    [[nodiscard]] bool pending_current()const {
        return request_&&request_->current_classified_binding(selector_,source_,fanout_,revision_);
    }
    void clear()noexcept{offerLifetime_.reset();completed_.reset();request_.reset();cancel_.reset();}
    void stop(State terminal){
        if(!owner())return;
        if(busy()){
            cancel_->store(true,std::memory_order_release);
            if(state_!=State::stale)state_=terminal==State::stale?State::stale:State::discarding;
        }else{clear();state_=terminal;(void)resources_.collect();}
    }
};
}
