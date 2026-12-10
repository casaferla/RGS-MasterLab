#pragma once
#include "rp_dehum_snapshot_job.hpp"
#include "offline_fp_context.hpp"
#include "offline_worker_priority.hpp"
#include <future>
#include <limits>

namespace rgsml::app::internal {
// Development H1 coordinator. Actual Product must supply mutually
// exclusive offline admission; no public UI or automatic probing.
class RpDehumAnalysisCoordinator final {
public:
    using Job=RpDehumSnapshotJob;
    using Ledger=offline::ResourceLedger;
    using Profile=offline::ProcessingProfile;
    enum class State {idle,running,measured,stale,refused,failed,discarding};
    RpDehumAnalysisCoordinator(const Job::Selector& selector,const SourceSelectionViewModel& source,
        const Job::Fanout& fanout,RpProductRawSession& resources)
        :selector_(selector),source_(source),fanout_(fanout),resources_(resources){}
    ~RpDehumAnalysisCoordinator(){
        if(control_)control_->cancelled.store(true,std::memory_order_release);
        if(future_.valid())future_.wait();
    }
    [[nodiscard]] bool busy()const noexcept{return future_.valid();}
    [[nodiscard]] State state()const noexcept{return state_;}
    [[nodiscard]] bool start(std::span<const double> frequencies,std::optional<core::FrameRange> selection,
        bool mayStart,bool idle,Profile profile,bool companion,
        std::optional<Ledger::Sample> sample,Ledger::Clock::time_point now)
    {
        if(!owner()||busy())return false;
        clear();
        (void)resources_.collect();
        if(!mayStart||!idle||frequencies.empty()||!offline::valid_profile(profile)||
           revision_==(std::numeric_limits<std::uint64_t>::max)()){
            state_=State::refused;return false;
        }
        try{
            auto captured=Job::capture(selector_,source_,fanout_,++revision_,selection);
            const auto context=offline::FloatingPointContext::capture();
            if(!captured||!context){state_=State::refused;return false;}
            const bool parallel=companion&&captured.value()->channel_count()==2&&offline::profile_allows_companion(profile);
            scratch_=resources_.acquire_diagnostic_scratch(frequencies.size(),parallel?2U:1U,sample,now);
            if(!scratch_){state_=State::refused;return false;}
            job_.emplace(std::move(*captured.value()));
            selection_=selection;
            control_=std::make_shared<Control>();
            control_->playback.publish(idle);
            future_=std::async(std::launch::async,
                [copy=*job_,probes=std::vector<double>(frequencies.begin(),frequencies.end()),
                 lease=scratch_,context,control=control_,profile,parallel]() mutable -> std::optional<RpDehumObservation>{
                    offline::ScopedWorkerPriority priority(profile);
                    offline::ScopedFloatingPointContext fp(*context);
                    if(!fp.active())return {};
                    offline::BatchControls controls{&control->cancelled,&control->playback,true,profile};
                    offline::OfflineBatchExecutor executor;
                    auto result=copy.measure(probes,lease,parallel?&executor:nullptr,controls);
                    if(!result||controls.cancelled())return {};
                    return std::move(*result.value());
                });
            state_=State::running;return true;
        }catch(...){clear();(void)resources_.collect();state_=State::failed;return false;}
    }
    void discard(){
        if(!owner())return;
        if(busy()){control_->cancelled.store(true,std::memory_order_release);state_=State::discarding;return;}
        clear();(void)resources_.collect();state_=State::idle;
    }
    bool poll(bool idle){
        if(!owner())return false;
        const auto previous=state_;
        if(control_)control_->playback.publish(idle);
        const bool current=job_&&job_->current(selector_,source_,fanout_,revision_,selection_);
        if(busy()&&(!current||!idle)){
            stale_=stale_||!current;
            control_->cancelled.store(true,std::memory_order_release);
            state_=State::discarding;
        }
        if(busy()&&future_.wait_for(std::chrono::seconds{0})==std::future_status::ready){
            try{
                auto value=future_.get();
                if(state_==State::discarding){const bool stale=stale_;clear();state_=stale?State::stale:State::idle;}
                else if(!value){clear();state_=State::failed;}
                else if(!current){clear();state_=State::stale;}
                else{measurement_=std::move(value);control_.reset();state_=State::measured;}
            }catch(...){clear();state_=State::failed;}
        }else if(!busy()&&state_==State::measured&&!current){clear();state_=State::stale;}
        (void)resources_.collect();
        return state_!=previous;
    }
    [[nodiscard]] const RpDehumObservation* current_measurement()const {
        if(!owner()||state_!=State::measured||!job_||!measurement_||
           !job_->current(selector_,source_,fanout_,revision_,selection_))return nullptr;
        return &*measurement_;
    }
private:
    struct Control {std::atomic<bool> cancelled{false};offline::PlaybackAdmission playback;};
    const Job::Selector& selector_;
    const SourceSelectionViewModel& source_;
    const Job::Fanout& fanout_;
    RpProductRawSession& resources_;
    const QThread* owner_=QThread::currentThread();
    std::uint64_t revision_{};
    State state_{State::idle};
    bool stale_{};
    RpPcmLease scratch_;
    std::optional<Job> job_;
    std::optional<core::FrameRange> selection_;
    std::optional<RpDehumObservation> measurement_;
    std::shared_ptr<Control> control_;
    std::future<std::optional<RpDehumObservation>> future_;
    [[nodiscard]] bool owner()const noexcept {
        return QThread::currentThread()==owner_&&selector_.thread()==owner_&&source_.thread()==owner_;
    }
    void clear()noexcept{measurement_.reset();job_.reset();scratch_.reset();selection_.reset();control_.reset();stale_=false;}
};
} // namespace rgsml::app::internal
