#pragma once
#include "rp_dehum_h1_snapshot_job.hpp"
#include "rp_product_raw_session.hpp"
#include <future>
#include <limits>

namespace rgsml::app::internal {
// Development owner-only H1 diagnostic. The caller still establishes
// exclusive Product offline admission. No correction or automatic requests.
class RpDehumH1Coordinator final {
public:
    using Job=RpDehumH1SnapshotJob;
    using Selector=Job::Selector;
    using Fanout=Job::Fanout;
    using Ledger=offline::ResourceLedger;
    using Profile=offline::ProcessingProfile;
    enum class State {idle,running,measured,stale,refused,failed,discarding};

    RpDehumH1Coordinator(const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,RpProductRawSession& resources)
        :selector_(selector),source_(source),fanout_(fanout),resources_(resources){}
    RpDehumH1Coordinator(const RpDehumH1Coordinator&)=delete;
    RpDehumH1Coordinator& operator=(const RpDehumH1Coordinator&)=delete;
    ~RpDehumH1Coordinator(){
        if(control_)control_->cancelled.store(true,std::memory_order_release);
        if(future_.valid())future_.wait();
        active_->store(false,std::memory_order_release);
    }
    [[nodiscard]] bool busy()const noexcept{return future_.valid();}
    [[nodiscard]] State state()const noexcept{return state_;}
    [[nodiscard]] unsigned stale_reason()const noexcept{return stale_reason_;}
    [[nodiscard]] bool current_analysis_pending()const {
        return owner()&&state_==State::running&&busy()&&job_&&
            job_->owner_current(selector_,source_,fanout_,revision_);
    }
    // Owner-side diagnostic snapshot; progress is descriptive, not PASS.
    struct WorkerProgress final {unsigned stage,started,finished;};
    [[nodiscard]] WorkerProgress worker_progress()const noexcept{
        if(!owner()||!control_)return {};
        const auto& t=control_->trace;
        return {t.stage.load(std::memory_order_acquire),t.started.load(std::memory_order_relaxed),
            t.finished.load(std::memory_order_relaxed)};
    }
    // Lifetime-safe read-only signal for other owner-thread Product endpoints.
    [[nodiscard]] std::shared_ptr<const std::atomic<bool>> activity_signal()const noexcept{return active_;}
    [[nodiscard]] bool start(core::FrameRange scope,std::size_t fftSize,
        std::span<const double> frequencies,bool mayStart,bool transportIdle,
        Profile profile,bool requestCompanion,std::optional<Ledger::Sample> sample,
        Ledger::Clock::time_point now)
    {
        if(!owner()||busy())return false;
        clear();stale_reason_=0;
        (void)resources_.collect();
        if(!mayStart||!transportIdle||!offline::valid_profile(profile)||
           !sample||!sample->audio_healthy||revision_==(std::numeric_limits<std::uint64_t>::max)()){
            state_=State::refused;return false;
        }
        try{
            auto captured=Job::capture(selector_,source_,fanout_,++revision_,scope);
            const auto context=offline::FloatingPointContext::capture();
            if(!captured||!context){state_=State::refused;return false;}
            const auto support=captured->support_frames();
            if(!support){state_=State::refused;return false;}
            const bool companion=requestCompanion&&captured->channel_count()>1&&
                offline::profile_allows_companion(profile);
            auto lease=resources_.acquire_dehum_h1_scratch(*support,fftSize,frequencies.size(),
                captured->channel_count(),companion,sample,now);
            if(!lease){state_=State::refused;return false;}
            job_=std::move(captured);
            control_=std::make_shared<Control>();
            control_->playback.publish(transportIdle);
            auto copy=*job_;
            std::vector<double> requested(frequencies.begin(),frequencies.end());
            active_->store(true,std::memory_order_release);
            future_=std::async(std::launch::async,
                [copy=std::move(copy),lease=std::move(lease),control=control_,context,
                 fftSize,requested=std::move(requested),profile,companion]() mutable -> std::optional<Completed>{
                    control->trace.stage.store(1,std::memory_order_release);
                    offline::ScopedWorkerPriority priority(profile);
                    offline::ScopedFloatingPointContext fp(*context);
                    if(!fp.active())return {};
                    offline::BatchControls controls{&control->cancelled,&control->playback,true,profile};
                    offline::BatchReceipt receipt;
                    offline::OfflineBatchExecutor executor;
                    control->trace.stage.store(2,std::memory_order_release);
                    auto result=copy.measure(fftSize,requested,companion?&executor:nullptr,controls,&receipt,&control->trace);
                    control->trace.stage.store(5,std::memory_order_release);
                    if(!result||controls.cancelled())return {};
                    return Completed{std::move(lease),std::move(*result),receipt,companion};
                });
            state_=State::running;return true;
        }catch(...){active_->store(false,std::memory_order_release);clear();(void)resources_.collect();state_=State::failed;return false;}
    }
    void discard(){
        if(!owner())return;
        if(busy()){
            control_->cancelled.store(true,std::memory_order_release);
            state_=State::discarding;return;
        }
        clear();(void)resources_.collect();state_=State::idle;
    }
    bool poll(bool transportIdle){
        if(!owner())return false;
        const auto previous=state_;
        if(control_)control_->playback.publish(transportIdle);
        if(busy()&&state_==State::running&&!transportIdle){
            control_->cancelled.store(true,std::memory_order_release);
            state_=State::discarding;
        }
        if(busy()&&state_==State::running){
            const auto mismatch=job_?job_->owner_mismatch(selector_,source_,fanout_,revision_):1U;
            if(mismatch){
                stale_reason_=mismatch;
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
                else if(!job_||!job_->current(selector_,source_,fanout_,revision_,result->value)){
                    stale_reason_=job_?job_->owner_mismatch(selector_,source_,fanout_,revision_):1U;
                    if(!stale_reason_)stale_reason_=256U;
                    clear();state_=State::stale;
                }else{completed_=std::move(result);state_=State::measured;}
            }catch(...){
                const auto terminal=state_;
                clear();
                state_=terminal==State::discarding?State::idle:
                    terminal==State::stale?State::stale:State::failed;
            }
            active_->store(false,std::memory_order_release);
        }else if(!busy()&&state_==State::measured&&!current()){
            stale_reason_=job_?job_->owner_mismatch(selector_,source_,fanout_,revision_):1U;
            if(!stale_reason_)stale_reason_=256U;
            clear();state_=State::stale;
        }
        (void)resources_.collect();
        return previous!=state_;
    }
    [[nodiscard]] const Job::Measurement* current()const {
        if(!owner()||state_!=State::measured||!job_||!completed_||
           !job_->current(selector_,source_,fanout_,revision_,completed_->value))return nullptr;
        return &completed_->value;
    }
    // Read-only captured request for pending presentation. No measured
    // frequency or PSD value is fabricated while running.
    [[nodiscard]] std::optional<Job::Request> current_request()const {
        if(!owner()||revision_==0||!job_)return {};
        if(state_==State::running&&current_analysis_pending())return job_->stamp();
        if(state_==State::measured&&current())return job_->stamp();
        return {};
    }
    [[nodiscard]] std::optional<offline::BatchReceipt> current_batch_receipt()const {
        if(!current()||!completed_->companion)return {};
        return completed_->receipt;
    }
private:
    struct Control final {
        std::atomic<bool> cancelled{false};
        offline::PlaybackAdmission playback;
        Job::WorkerTrace trace;
    };
    struct Completed final {
        // Retained result buffers die before their conservative full
        // scratch charge. A smaller result-only lease is future work.
        RpPcmLease lease;
        Job::Measurement value;
        offline::BatchReceipt receipt;
        bool companion;
    };
    const Selector& selector_;
    const SourceSelectionViewModel& source_;
    const Fanout& fanout_;
    RpProductRawSession& resources_;
    const QThread* owner_=QThread::currentThread();
    const std::shared_ptr<std::atomic<bool>> active_=std::make_shared<std::atomic<bool>>(false);
    std::uint64_t revision_{};
    State state_{State::idle};
    unsigned stale_reason_{};
    std::optional<Job> job_;
    std::shared_ptr<Control> control_;
    std::optional<Completed> completed_;
    std::future<std::optional<Completed>> future_;
    [[nodiscard]] bool owner()const noexcept{
        return QThread::currentThread()==owner_&&selector_.thread()==owner_&&source_.thread()==owner_;
    }
    void clear()noexcept{completed_.reset();job_.reset();control_.reset();}
};
} // namespace rgsml::app::internal
