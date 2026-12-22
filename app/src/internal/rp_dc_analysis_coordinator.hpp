#pragma once
#include "rp_raw_dc_snapshot_job.hpp"
#include "rp_restoration_record.hpp"
#include "offline_fp_context.hpp"
#include "offline_worker_priority.hpp"
#include <chrono>
#include <future>
#include <limits>
#include <optional>

namespace rgsml::app::internal {
// One explicit full-RAW O1 diagnostic at a time. No automatic retry,
// correction, QObject access in worker, or fallback computation on GUI.
// Only the Qt owner calls these methods. Future joins on destruction;
// cancellation is cooperative inside the native scan; results are still
// discarded on the owner after the worker drains.
class RpDcAnalysisCoordinator final {
public:
    using Job=RpRawDcSnapshotJob;
    using Fanout=platform::windows::internal::M18OwnerMutationFanout;
    enum class State {idle,running,measured,stale,refused,failed,discarding};
    RpDcAnalysisCoordinator(const AuditionSourceSelector& selector,
        const SourceSelectionViewModel& source,const Fanout& fanout)
        :selector_(selector),source_(source),fanout_(fanout){}
    ~RpDcAnalysisCoordinator(){
        if(cancellation_)cancellation_->store(true,std::memory_order_release);
        if(future_.valid())future_.wait();
    }
    [[nodiscard]] bool busy()const noexcept{return future_.valid();}
    [[nodiscard]] State state()const noexcept{return state_;}
    [[nodiscard]] bool current_analysis_pending()const {
        return owner()&&state_==State::running&&busy()&&job_&&
            job_->owner_current(selector_,source_,fanout_,revision_);
    }
    [[nodiscard]] bool available()const noexcept {
        return owner()&&selector_.raw_available()&&source_.has_source();
    }
    [[nodiscard]] bool start(bool mayStart,bool includeShape=false) {
        if(!owner()||busy())return false;
        clear_result();
        if(!mayStart||revision_==(std::numeric_limits<std::uint64_t>::max)()){
            state_=State::refused;return false;
        }
        try {
            auto captured=Job::capture_product(selector_,source_,fanout_,++revision_);
            const auto context=offline::FloatingPointContext::capture();
            if(!captured||!context){state_=State::refused;return false;}
            job_=std::move(*captured.value());
            auto copy=*job_;
            cancellation_=std::make_shared<std::atomic<bool>>(false);
            future_=std::async(std::launch::async,[copy=std::move(copy),context,cancellation=cancellation_,includeShape]{
                offline::ScopedWorkerPriority priority(offline::ProcessingProfile::background);
                offline::ScopedFloatingPointContext fp(*context);
                if(!fp.active())return std::optional<Job::Measurement>{};
                auto value=copy.measure(cancellation.get(),includeShape);
                return value?std::optional<Job::Measurement>{std::move(*value.value())}:
                    std::optional<Job::Measurement>{};
            });
            state_=State::running;return true;
        }catch(...){clear_result();state_=State::failed;return false;}
    }
    void discard() {
        if(!owner())return;
        if(busy()){
            cancellation_->store(true,std::memory_order_release);
            state_=State::discarding;return;
        }
        clear_result();state_=State::idle;
    }
    // Returns true only for a state change. Reauthenticates already
    // published diagnostics on every readback/tick; never relabels stale
    // results as current. Release stale retained PCM on the owner.
    bool poll() {
        if(!owner())return false;
        const auto previous=state_;
        if(busy()&&future_.wait_for(std::chrono::seconds{0})==std::future_status::ready){
            try {
                auto value=future_.get();
                if(state_==State::discarding){clear_result();state_=State::idle;}
                else if(!value){clear_result();state_=State::failed;}
                else if(!job_||!job_->current_product(selector_,source_,fanout_,revision_,*value)){
                    clear_result();state_=State::stale;
                }else{measurement_=std::move(value);state_=State::measured;}
            }catch(...){clear_result();state_=State::failed;}
        }else if(!busy()&&state_==State::measured&&!current_measurement()){
            clear_result();state_=State::stale;
        }
        return previous!=state_;
    }
    [[nodiscard]] const dsp::DcMeanObservation* current_measurement()const {
        if(!owner()||state_!=State::measured||!job_||!measurement_||
           !job_->current_product(selector_,source_,fanout_,revision_,*measurement_))return nullptr;
        return &measurement_->observation().measurement();
    }
    // Read-only captured request for pending presentation. No PCM access,
    // no measurement or correction assertion.
    [[nodiscard]] std::optional<dsp::RawDcObservationRequest> current_request()const {
        if(!owner()||revision_==0||!job_)return {};
        if(state_==State::running&&current_analysis_pending())return job_->request();
        if(state_==State::measured&&current_measurement())return job_->request();
        return {};
    }
    [[nodiscard]] const RpRawShapeObservation* current_shape()const {
        if(!current_measurement()||!measurement_->shape())return nullptr;
        return &*measurement_->shape();
    }
    [[nodiscard]] QString current_digest()const {
        return current_shape()?measurement_->digest():QString{};
    }
    // Each projection is reauthenticated against the live owner; cached
    // presentation records alone are never authority to repair or publish.
    [[nodiscard]] std::optional<RpRestorationObservation> current_record()const {
        if(!current_measurement())return {};
        return RpRestorationObservation::from_dc(measurement_->observation());
    }
private:
    const AuditionSourceSelector& selector_;
    const SourceSelectionViewModel& source_;
    const Fanout& fanout_;
    const QThread* owner_=QThread::currentThread();
    std::uint64_t revision_{};
    State state_{State::idle};
    std::optional<Job> job_;
    std::optional<Job::Measurement> measurement_;
    std::shared_ptr<std::atomic<bool>> cancellation_;
    std::future<std::optional<Job::Measurement>> future_;
    [[nodiscard]] bool owner()const noexcept {
        return QThread::currentThread()==owner_&&selector_.thread()==owner_&&source_.thread()==owner_;
    }
    void clear_result() noexcept {measurement_.reset();job_.reset();cancellation_.reset();}
};
} // namespace rgsml::app::internal
