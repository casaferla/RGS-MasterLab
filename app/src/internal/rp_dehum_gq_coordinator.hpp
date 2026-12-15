#pragma once
#include "rp_dehum_gq_native_study.hpp"
#include "rp_dehum_ap2_native_request.hpp"
#include "rp_dehum_gq_review_receipt.hpp"
#include <future>
#include <functional>
#include <limits>
#include <memory>

namespace rgsml::app::internal {
// Private explicit study coordinator. The caller must independently own
// exclusive offline admission and bind the supplied profile, plans, gate
// policy and their provenance to the exact tap. No production permission,
// H1 trigger, owner mutation, preview playback or automatic application.
class RpDehumGQCoordinator final {
public:
    using Tap=RpDehumGQNativeTap;
    using Selector=Tap::Selector;
    using Fanout=Tap::Fanout;
    using Ledger=offline::ResourceLedger;
    using Profile=offline::ProcessingProfile;
    using Search=dsp::internal::DehumReferenceIntegratedSearch;
    using Plan=dsp::internal::DehumReferenceIntegratedPlan;
    using Planes=std::span<const std::span<const double>>;
    using Hum=std::vector<std::vector<double>>;
    using Gate=std::function<std::optional<DehumGQStudyGates>(const Plan&,Planes,Planes)>;
    enum class State {idle,running,ready,stale,refused,failed,discarding};
    RpDehumGQCoordinator(const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,RpProductRawSession& resources)
        :selector_(selector),source_(source),fanout_(fanout),resources_(resources){}
    RpDehumGQCoordinator(const RpDehumGQCoordinator&)=delete;
    RpDehumGQCoordinator& operator=(const RpDehumGQCoordinator&)=delete;
    ~RpDehumGQCoordinator(){
        if(control_)control_->cancelled.store(true,std::memory_order_release);
        if(future_.valid())future_.wait();
        // Destroy any unconsumed completed result before clearing activity.
        future_={};
        clear();
        active_->store(false,std::memory_order_release);
        (void)resources_.collect();
    }
    [[nodiscard]] bool busy()const noexcept{return future_.valid();}
    [[nodiscard]] State state()const noexcept{return state_;}
    [[nodiscard]] std::uint64_t revision()const noexcept{return revision_;}
    [[nodiscard]] std::shared_ptr<const std::atomic<bool>> activity_signal()const noexcept{return active_;}
    // Existing immutable plan/profile owners are retained, not copied.
    // The supplied gate must own its captures and be reentrant. Caller
    // budgets gate scratch and retained result bytes before dispatch.
    [[nodiscard]] bool start(std::shared_ptr<const Search> search,
        std::shared_ptr<const Hum> hum,
        double radius,std::size_t sampleCap,const DehumGQStudyPremises& premises,
        Gate gate,bool parallelSafe,bool mayStart,bool transportIdle,Profile profile,
        std::size_t lanes,Ledger::Bytes gateScratch,Ledger::Bytes retained,
        std::optional<Ledger::Sample> sample,Ledger::Clock::time_point now)
    {
        if(!owner()||busy()||state_==State::ready)return false;
        clear();(void)resources_.collect();
        if(!mayStart||!transportIdle||!parallelSafe||!gate||!search||!hum||
           !premises.exact_study_binding||!premises.complete||!premises.current||!premises.policy_present||
           !offline::valid_profile(profile)||lanes==0||lanes>offline::profile_lane_cap(profile)||
           !sample||!sample->audio_healthy||revision_==(std::numeric_limits<std::uint64_t>::max)()){
            state_=State::refused;return false;
        }
        try{
            auto captured=Tap::capture(selector_,source_,fanout_,++revision_);
            const auto context=offline::FloatingPointContext::capture();
            if(!captured||!context){state_=State::refused;return false;}
            const auto view=captured->native_view();
            const auto channels=view.format().channel_count();
            const auto first=view.channel(0);
            if(!first||channels<1||channels>2||hum->size()!=channels||
               !std::isfinite(radius)||radius<0.||sampleCap==0){
                state_=State::refused;return false;
            }
            const auto frames=first.value()->size();
            for(const auto& plane:*hum)if(plane.size()!=frames){state_=State::refused;return false;}
            if(frames==0||frames>sampleCap/channels||search->plans.empty()||
               search->plans.size()>sampleCap/(frames*channels)){
                state_=State::refused;return false;
            }
            const auto width=std::min(lanes,search->plans.size());
            auto scratch=resources_.acquire_dehum_gq_scratch(frames,channels,
                search->plans.size(),width,gateScratch,retained,sample,now);
            if(!scratch){state_=State::refused;return false;}
            tap_=std::move(captured);
            // Retain the exact already-admitted immutable input owners
            // until the associated result is destroyed. No re-generation
            // of a plan from a score, ordinal or changed policy.
            search_=search;hum_=hum;radius_=radius;
            review_lifetime_=std::make_shared<std::atomic<bool>>(true);
            control_=std::make_shared<Control>();
            control_->playback.publish(transportIdle);
            auto copy=*tap_;
            active_->store(true,std::memory_order_release);
            future_=std::async(std::launch::async,
                [copy=std::move(copy),scratch=std::move(*scratch),search=std::move(search),
                 hum=std::move(hum),gate=std::move(gate),control=control_,context,
                 radius,sampleCap,premises,profile,width,parallelSafe]() mutable
                    ->std::unique_ptr<RpDehumGQNativeStudy>{
                    offline::ScopedWorkerPriority priority(profile);
                    offline::ScopedFloatingPointContext fp(*context);
                    if(!fp.active())return {};
                    offline::BatchControls controls{&control->cancelled,&control->playback,true,profile};
                    offline::OfflineBatchExecutor executor;
                    std::array<std::span<const double>,2> planes{};
                    for(std::size_t ch=0;ch<hum->size();++ch)planes[ch]=(*hum)[ch];
                    auto result=dehum_gq_native_study(std::move(copy),std::move(scratch),*search,
                        Planes(planes).first(hum->size()),radius,sampleCap,premises,
                        gate,executor,controls,width,parallelSafe);
                    if(!result||controls.cancelled())return {};
                    // MSVC future's stored value is move-assigned. Keep
                    // the leased payload nonassignable and transfer only
                    // a unique owner, without copying buffers or leases.
                    return std::make_unique<RpDehumGQNativeStudy>(std::move(*result));
                });
            state_=State::running;return true;
        }catch(...){
            clear();active_->store(false,std::memory_order_release);
            (void)resources_.collect();state_=State::failed;return false;
        }
    }
    void discard(){
        if(!owner())return;
        if(busy()){
            control_->cancelled.store(true,std::memory_order_release);
            state_=State::discarding;return;
        }
        clear();(void)resources_.collect();state_=State::idle;
    }
    // Explicit owner invalidation for externally bound profile/plan/
    // policy changes, even when the PCM itself has not changed. This
    // endpoint does not authenticate those dependencies or issue consent.
    // In-flight work must drain before admission can be granted again.
    void invalidate(){
        if(!owner())return;
        if(busy()){
            control_->cancelled.store(true,std::memory_order_release);
            if(state_!=State::discarding)state_=State::stale;
            return;
        }
        clear();(void)resources_.collect();state_=State::stale;
    }
    bool poll(bool transportIdle){
        if(!owner())return false;
        const auto previous=state_;
        if(control_)control_->playback.publish(transportIdle);
        if(busy()&&state_==State::running){
            if(!transportIdle){
                control_->cancelled.store(true,std::memory_order_release);
                state_=State::discarding;
            }else if(!tap_||!tap_->current(selector_,source_,fanout_,revision_)){
                control_->cancelled.store(true,std::memory_order_release);
                state_=State::stale;
            }
        }
        if(busy()&&future_.wait_for(std::chrono::seconds{0})==std::future_status::ready){
            try{
                auto result=future_.get();
                if(state_==State::discarding){clear();state_=State::idle;}
                else if(state_==State::stale){clear();}
                else if(!result){clear();state_=State::failed;}
                else if(!result->current(selector_,source_,fanout_,revision_)){
                    clear();state_=State::stale;
                }else{completed_=std::move(result);state_=State::ready;}
            }catch(...){
                const auto terminal=state_;clear();
                state_=terminal==State::discarding?State::idle:
                    terminal==State::stale?State::stale:State::failed;
            }
            active_->store(false,std::memory_order_release);
        }else if(!busy()&&state_==State::ready&&!current()){
            clear();state_=State::stale;
        }
        (void)resources_.collect();
        return previous!=state_;
    }
    [[nodiscard]] const DehumGQConditionalStudy* current()const {
        if(!owner()||state_!=State::ready||!completed_||!search_||!hum_||!radius_)return nullptr;
        return completed_->current(selector_,source_,fanout_,revision_);
    }
    // Borrowed, owner-thread study provenance only. Every accessor
    // rechecks the native owner and revision. Not independent evidence,
    // a candidate offer, review authorization or a persistent handle.
    [[nodiscard]] const Search* current_search()const {
        return current()?search_.get():nullptr;
    }
    [[nodiscard]] const Hum* current_profile()const {
        return current()?hum_.get():nullptr;
    }
    [[nodiscard]] std::optional<double> current_radius()const {
        return current()?radius_:std::nullopt;
    }
    [[nodiscard]] const Plan* current_plan(std::size_t ordinal)const {
        const auto* result=current();
        if(!result||ordinal>=search_->plans.size()||ordinal>=result->receipts.size()||
           search_->plans[ordinal].ordinal!=ordinal||result->receipts[ordinal].ordinal!=ordinal)return nullptr;
        return &search_->plans[ordinal];
    }
    // Owner-thread prospective classification only. External premises
    // must independently bind the current revision and ordinal; the
    // coordinator supplies no risk, impact, render or human authority.
    [[nodiscard]] dsp::internal::DehumReferenceReviewState classify_current_review(
        std::size_t ordinal,std::uint64_t expectedRevision,
        dsp::internal::DehumReferenceReviewRoute route,
        const dsp::internal::DehumReferenceReviewPremises& premises,
        const std::atomic<bool>* cancellation=nullptr)const
    {
        using State=dsp::internal::DehumReferenceReviewState;
        if(!owner()||expectedRevision!=revision_||!review_lifetime_||
           !review_lifetime_->load(std::memory_order_acquire))return State::withhold;
        const auto* result=current();
        if(!result||!current_plan(ordinal))return State::withhold;
        const auto state=dehum_gq_reference_review_receipt(*search_,*result,ordinal,
            route,premises,cancellation);
        if(current()!=result||!review_lifetime_->load(std::memory_order_acquire)||
           (cancellation&&cancellation->load(std::memory_order_acquire)))return State::withhold;
        return state;
    }
    // The classified review path is deliberately separate from the
    // low-level private scratch request. No fallback to a different
    // route or ordinal, and no implication of playback or consent.
    [[nodiscard]] std::optional<RpDehumAP2Request> capture_classified_ap2_request(
        std::size_t ordinal,std::uint64_t expectedRevision,
        dsp::internal::DehumReferenceReviewRoute route,
        const dsp::internal::DehumReferenceReviewPremises& premises,
        const std::atomic<bool>* cancellation=nullptr,
        const DehumAP2ImpactPolicy* impactPolicy=nullptr)const
    {
        using ReviewState=dsp::internal::DehumReferenceReviewState;
        if(classify_current_review(ordinal,expectedRevision,route,premises,cancellation)
           !=ReviewState::review_required)return {};
        if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
        auto request=capture_ap2_request(ordinal,expectedRevision,premises.exact_binding,
            premises.private_render_verified,premises.review_authorized);
        if(!request)return {};
        if(route==dsp::internal::DehumReferenceReviewRoute::explicit_intent){
            const auto* study=current();
            if(!impactPolicy||!study||!impactPolicy->scratch_bytes(study->frames,study->channels))return {};
            request->impact_policy_=*impactPolicy;
        }else if(impactPolicy)return {}; // no new CERTIFIED gate or route fallback
        request->route_=route;
        return request;
    }
    // Low-level private diagnostic scratch only: a constructed pair
    // does not establish a classified review route or transport authority.
    // The explicit external premises must be bound to this exact
    // study revision and ordinal; the coordinator never issues them.
    [[nodiscard]] std::optional<RpDehumAP2Request> capture_ap2_request(
        std::size_t ordinal,std::uint64_t expectedRevision,bool exactReviewBinding,
        bool privateRenderAuthorized,bool privateReviewAuthorized)const
    {
        if(!owner()||expectedRevision!=revision_||!exactReviewBinding||
           !privateRenderAuthorized||!privateReviewAuthorized||
           !current_plan(ordinal)||!tap_||!review_lifetime_||
           !review_lifetime_->load(std::memory_order_acquire))return {};
        return RpDehumAP2Request{*tap_,completed_,search_,review_lifetime_,ordinal};
    }
private:
    struct Control final {
        std::atomic<bool> cancelled{false};
        offline::PlaybackAdmission playback;
    };
    const Selector& selector_;
    const SourceSelectionViewModel& source_;
    const Fanout& fanout_;
    RpProductRawSession& resources_;
    const QThread* owner_=QThread::currentThread();
    const std::shared_ptr<std::atomic<bool>> active_=std::make_shared<std::atomic<bool>>(false);
    std::uint64_t revision_{};
    State state_{State::idle};
    std::optional<Tap> tap_;
    std::shared_ptr<const Search> search_;
    std::shared_ptr<const Hum> hum_;
    std::optional<double> radius_;
    std::shared_ptr<Control> control_;
    std::shared_ptr<const RpDehumGQNativeStudy> completed_;
    std::shared_ptr<std::atomic<bool>> review_lifetime_;
    std::future<std::unique_ptr<RpDehumGQNativeStudy>> future_;
    [[nodiscard]] bool owner()const noexcept{
        return QThread::currentThread()==owner_&&selector_.thread()==owner_&&source_.thread()==owner_;
    }
    void clear()noexcept{
        if(review_lifetime_)review_lifetime_->store(false,std::memory_order_release);
        review_lifetime_.reset();completed_.reset();tap_.reset();search_.reset();hum_.reset();radius_.reset();control_.reset();
    }
};
}
