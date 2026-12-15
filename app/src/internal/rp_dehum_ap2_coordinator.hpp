#pragma once
#include "rp_dehum_gq_coordinator.hpp"
#include <functional>

namespace rgsml::app::internal {
template<class Service> class RpDehumFiniteTransport;
class RpDehumReviewDecision;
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
    // Private revalidation seam only. Caller must independently establish
    // external authority for this exact study/route, context and gain.
    // Once materialized, bind the actual monitoring PCM hashes as well.
    struct LiveBinding final {
        std::uint64_t revision;
        std::size_t ordinal;
        Route route;
        std::size_t left_context,right_context;
        double common_gain;
        std::optional<RpDehumAP2NativePair::MonitoringIdentity> monitoring;
        std::optional<DehumAP2ImpactPolicy> impact_policy{};
        std::optional<RpDehumAP2NativePair::FullIdentity> full{};
    };
    using LiveAuthority=std::function<bool(const LiveBinding&)>;
    struct TransportBinding final {
        LiveBinding review;
        dsp::RawDcObservationRequest source;
        core::FrameRange native_crop;
    };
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
    // A strong pin owns the existing leased PCM, not permission to play.
    // Revocation invalidates the offer immediately; the sink may retain
    // this lifetime until physical retirement, without dangling views.
    class TransportInput final {
    public:
        [[nodiscard]] audio::AudioBufferView without_intervention()const noexcept{return views_.without_intervention;}
        [[nodiscard]] audio::AudioBufferView with_intervention()const noexcept{return views_.with_intervention;}
        [[nodiscard]] core::FrameRange native_crop()const noexcept{return views_.native_crop;}
        [[nodiscard]] std::shared_ptr<const void> lifetime()const noexcept{return pair_;}
        // AP2 already projected the common gain exactly once.
        [[nodiscard]] double transport_gain()const noexcept{return 1.;}
        [[nodiscard]] const TransportBinding& binding()const noexcept{return binding_;}
    private:
        friend class RpDehumAP2Coordinator;
        TransportInput(Offer offer,std::shared_ptr<const RpDehumAP2NativePair> pair,
            RpDehumAP2NativePair::TransportViews views,TransportBinding binding)
            :offer_(std::move(offer)),pair_(std::move(pair)),views_(std::move(views)),binding_(std::move(binding)){}
        Offer offer_;
        std::shared_ptr<const RpDehumAP2NativePair> pair_;
        RpDehumAP2NativePair::TransportViews views_;
        TransportBinding binding_;
    };
    RpDehumAP2Coordinator(const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,RpProductRawSession& resources)
        :selector_(selector),source_(source),fanout_(fanout),resources_(resources){}
    RpDehumAP2Coordinator(const RpDehumAP2Coordinator&)=delete;
    RpDehumAP2Coordinator& operator=(const RpDehumAP2Coordinator&)=delete;
    ~RpDehumAP2Coordinator(){
        transportOwnerLifetime_.reset();
        if(cancel_)cancel_->store(true,std::memory_order_release);
        if(future_.valid())future_.wait();
        future_={};clear();(void)resources_.collect();
    }
    [[nodiscard]] bool busy()const noexcept{return future_.valid();}
    [[nodiscard]] State state()const noexcept{return state_;}
    [[nodiscard]] bool start(const GQ& gq,std::size_t ordinal,std::uint64_t revision,
        Route route,const Premises& premises,std::size_t left,std::size_t right,
        double gain,Limits caps,bool mayStart,bool transportIdle,Profile profile,
        Ledger::Bytes otherScratch,std::optional<Ledger::Sample> sample,Ledger::Clock::time_point now,
        LiveAuthority liveAuthority,const DehumAP2ImpactPolicy* impactPolicy=nullptr)
    {
        if(!owner()||checking_||busy()||state_==State::ready)return false;
        clear();(void)resources_.collect();
        if(!mayStart||!transportIdle||!liveAuthority||!offline::valid_profile(profile)||
           !sample||!sample->audio_healthy||!std::isfinite(gain)||gain<=0.||gain>1.){
            state_=State::refused;return false;
        }
        try{
            auto request=gq.capture_classified_ap2_request(ordinal,revision,route,premises,nullptr,impactPolicy);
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
            if(impactPolicy){
                const auto bytes=impactPolicy->scratch_bytes(geometry->frames,geometry->channels);
                if(!bytes||otherScratch>(std::numeric_limits<Ledger::Bytes>::max)()-*bytes){
                    state_=State::refused;return false;
                }
                otherScratch+=*bytes;
            }
            request_=std::make_shared<const RpDehumAP2Request>(std::move(*request));
            revision_=revision;
            liveBinding_=LiveBinding{revision,ordinal,route,left,right,gain,{},
                impactPolicy?std::optional<DehumAP2ImpactPolicy>{*impactPolicy}:std::nullopt};
            liveAuthority_=std::move(liveAuthority);
            if(!pending_current()){clear();state_=State::refused;return false;}
            auto scratch=resources_.acquire_dehum_ap2_scratch(geometry->frames,geometry->channels,
                geometry->listening_frames,otherScratch,sample,now);
            if(!scratch){clear();state_=State::refused;return false;}
            cancel_=std::make_shared<std::atomic<bool>>(false);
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
        if(!owner()||checking_)return false;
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
                else if(!pending_current()||!pair_current(*pair)){
                    clear();state_=State::stale;
                 }else{
                    offerLifetime_=std::make_shared<const OfferLifetime>();
                    // Retain the exact already-leased GQ request for a future
                    // separately admitted private stage, never regenerate a plan.
                    completed_=std::move(pair);cancel_.reset();state_=State::ready;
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
        if(!owner()||checking_||state_!=State::ready||!completed_||!pair_current(*completed_))return nullptr;
        return completed_.get();
    }
    [[nodiscard]] std::optional<Offer> current_offer()const {
        if(!current()||!offerLifetime_)return {};
        return Offer{offerLifetime_};
    }
    // Owner-thread borrowed readback only, valid until the next mutation.
    [[nodiscard]] const RpDehumAP2NativePair* current_for_offer(const Offer& offer)const {
        // Reject unrelated tokens before invoking external authority.
        if(!owner()||checking_||!offerLifetime_||offer.token_.lock()!=offerLifetime_)return nullptr;
        const auto* pair=current();
        if(!pair||!offerLifetime_||offer.token_.lock()!=offerLifetime_)return nullptr;
        return pair;
    }
    // Development-only input to a future separately admitted owner
    // installation. Neither possession nor currentness is consent.
    [[nodiscard]] std::optional<TransportInput> pin_transport_input(const Offer& offer)const {
        const auto* pair=current_for_offer(offer);
        if(!pair)return {};
        const auto views=pair->transport_views();
        if(!views||!liveBinding_||!pair->identity_||!pair->full_)return {};
        auto review=*liveBinding_;review.monitoring=pair->identity_;review.full=pair->full_;
        return TransportInput{offer,completed_,*views,
            TransportBinding{std::move(review),pair->tap_.stamp(),views->native_crop}};
    }
    [[nodiscard]] bool transport_input_current(const TransportInput& input)const {
        const auto* pair=current_for_offer(input.offer_);
        return pair&&pair==input.pair_.get();
    }
private:
    template<class Service> friend class RpDehumFiniteTransport;
    friend class RpDehumReviewDecision;
    std::shared_ptr<const void> transportOwnerLifetime_=std::make_shared<const int>(0);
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
    std::shared_ptr<const RpDehumAP2NativePair> completed_;
    std::shared_ptr<const OfferLifetime> offerLifetime_;
    std::optional<LiveBinding> liveBinding_;
    LiveAuthority liveAuthority_;
    mutable bool checking_{false},revoked_{false};
    [[nodiscard]] bool owner()const noexcept{
        return QThread::currentThread()==owner_&&selector_.thread()==owner_&&source_.thread()==owner_;
    }
    [[nodiscard]] bool check_authority(
        std::optional<RpDehumAP2NativePair::MonitoringIdentity> monitoring={},
        std::optional<RpDehumAP2NativePair::FullIdentity> full={})const{
        if(checking_||revoked_||!liveBinding_||!liveAuthority_)return false;
        checking_=true;
        struct Reset final {bool& flag;~Reset(){flag=false;}} reset{checking_};
        try{
            auto binding=*liveBinding_;binding.monitoring=std::move(monitoring);binding.full=std::move(full);
            if(liveAuthority_(binding)&&!revoked_)return true;
        }catch(...){}
        revoked_=true;return false;
    }
    [[nodiscard]] bool pending_current()const {
        const auto nativeCurrent=[&]{
            return request_&&request_->current_classified_binding(selector_,source_,fanout_,revision_);
        };
        if(nativeCurrent()&&check_authority()&&nativeCurrent())return true;
        revoked_=true;return false;
    }
    [[nodiscard]] bool pair_current(const RpDehumAP2NativePair& pair)const{
        const auto nativeCurrent=[&]{
            return pair.current_monitoring_identity(selector_,source_,fanout_,revision_);
        };
        const auto identity=nativeCurrent();
        if(identity&&pair.full_&&check_authority(identity,pair.full_)&&nativeCurrent())return true;
        revoked_=true;return false;
    }
    void clear()noexcept{
        offerLifetime_.reset();completed_.reset();request_.reset();cancel_.reset();
        liveAuthority_={};liveBinding_.reset();revoked_=false;
    }
    void stop(State terminal){
        if(!owner())return;
        // A callback may explicitly revoke its own offer. Defer destruction
        // until it returns, but never let that revocation be lost.
        if(checking_){revoked_=true;return;}
        if(busy()){
            cancel_->store(true,std::memory_order_release);
            if(state_!=State::stale)state_=terminal==State::stale?State::stale:State::discarding;
        }else{clear();state_=terminal;(void)resources_.collect();}
    }
};
}
