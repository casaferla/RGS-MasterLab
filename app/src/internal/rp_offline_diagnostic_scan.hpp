#pragma once
#include "rp_offline_scan_policy.hpp"
#include "rp_offline_observation_review.hpp"
#include <limits>
#include "rp_dc_analysis_coordinator.hpp"
#include "rp_dehum_h1_coordinator.hpp"
#include <functional>
#include <utility>
#include <vector>

namespace rgsml::app::internal {
// Owner-side launch boundary. No correction, implicit decision, transport
// command, serial append, productive PREPARED or grant issuance.
class RpOfflineDiagnosticScan final {
public:
    using H1=RpDehumH1Coordinator;
    using DC=RpDcAnalysisCoordinator;
    using Ledger=H1::Ledger;
    using Job=H1::Job;
    using Check=std::function<bool()>;
    using Sample=std::function<std::optional<Ledger::Sample>()>;
    using Clock=std::function<Ledger::Clock::time_point()>;
    enum class State {idle,dc_running,hum_running,observed,cancelling,cancelled,stale,refused,failed};
    RpOfflineDiagnosticScan(const Job::Selector& selector,const SourceSelectionViewModel& source,
        const Job::Fanout& fanout,DC& dc,H1& hum,Check admitted,Sample sample,
        Clock clock=[] {return Ledger::Clock::now();},
        std::shared_ptr<std::atomic<bool>> activity={})
        :selector_(selector),source_(source),fanout_(fanout),dc_(dc),hum_(hum),
         admitted_(std::move(admitted)),sample_(std::move(sample)),clock_(std::move(clock)),
         activity_(std::move(activity)){}
    ~RpOfflineDiagnosticScan(){
        if(owner()&&owns_){dc_.discard();hum_.discard();}
        publish_activity(false);
    }
    RpOfflineDiagnosticScan(const RpOfflineDiagnosticScan&)=delete;
    RpOfflineDiagnosticScan& operator=(const RpOfflineDiagnosticScan&)=delete;
    [[nodiscard]] State state()const noexcept{return state_;}
    [[nodiscard]] bool busy()const noexcept {
        return state_==State::dc_running||state_==State::hum_running||state_==State::cancelling;
    }
    [[nodiscard]] bool holds_diagnostics()const noexcept{return owns_;}
    [[nodiscard]] const RpRawShapeObservation* current_shape()const {
        return owner()&&state_==State::observed&&current_owner()&&hum_.current()?dc_.current_shape():nullptr;
    }
    [[nodiscard]] QString current_digest()const {
        return current_review()?dc_.current_digest():QString{};
    }
    [[nodiscard]] std::uint64_t review_revision()const noexcept{return reviewRevision_;}
    [[nodiscard]] const RpOfflineObservationReview* current_review()const {
        return current_shape()&&may_run()&&review_?&*review_:nullptr;
    }
    // Read-only captured RAW observation identity for presentation adapters.
    // Only available for the complete observed review; never for a cancelling
    // or stale owner and never an intervention authority.
    [[nodiscard]] std::optional<Job::Request> observation_request()const {
        if(!owner()||state_!=State::observed||!current_owner()||
           !dc_.current_measurement()||!dc_.current_shape())return {};
        return dc_.current_request();
    }
    [[nodiscard]] const RpOfflineObservationReview* presentation_review()const {
        if(const auto* completed=current_review())return completed;
        return owner()&&state_==State::hum_running&&current_owner()&&may_run()&&
            dc_.current_measurement()&&dc_.current_shape()&&rawPresentation_?&*rawPresentation_:nullptr;
    }
    template<class Action> [[nodiscard]] bool edit_review(std::uint64_t revision,Action action){
        if(!current_review()||revision!=reviewRevision_||
           reviewRevision_==(std::numeric_limits<std::uint64_t>::max)())return false;
        try{
            if(!action(*review_))return false;
            ++reviewRevision_;return true;
        }catch(...){return false;}
    }
    [[nodiscard]] bool can_start()const {
        return owner()&&reviewRevision_<(std::numeric_limits<std::uint64_t>::max)()-1U&&!owns_&&!dc_.busy()&&!hum_.busy()&&dc_.available()&&
            selector_.prepared_realization_snapshot()&&may_run();
    }
    [[nodiscard]] bool start(bool explicitChoice){
        if(!owner()||!explicitChoice||!can_start())return false;
        try{
            const auto prepared=selector_.prepared_realization_snapshot();
            if(!prepared){state_=State::refused;return false;}
            const auto view=prepared->view();
            const auto policy=RpOfflineScanH1Policy::make(
                view.format().sample_rate().value(),view.frame_count().value());
            if(!policy||view.absolute_range().begin().value()!=0){
                state_=State::refused;return false;
            }
            const auto range=core::FrameRange::create(core::FrameIndex{0},
                core::FrameIndex{static_cast<std::int64_t>(policy->support)});
            if(!range){state_=State::refused;return false;}
            auto captured=Job::capture(selector_,source_,fanout_,identity_probe,*range.value());
            if(!captured||!may_run()){state_=State::refused;return false;}
            stamp_=std::move(captured);scope_=*range.value();
            plan_=*policy;window_=0;priorHum_.clear();
            hum_.discard();
            if(!dc_.start(true,true)){stamp_.reset();scope_.reset();plan_.reset();state_=State::refused;return false;}
            owns_=true;state_=State::dc_running;publish_activity(true);return true;
        }catch(...){stamp_.reset();scope_.reset();plan_.reset();state_=State::failed;return false;}
    }
    // Only the owning GUI thread polls; native coordinators retain
    // cancellation, worker draining, scratch leases and exact readback.
    void tick(){
        if(!owner()||!owns_)return;
        if(state_==State::cancelling){
            (void)dc_.poll();(void)hum_.poll(false);
            if(!dc_.busy()&&!hum_.busy())finish_retirement();
            return;
        }
        try{
            if(!current_owner()||!may_run()){begin_retirement(State::stale);return;}
            if(state_==State::dc_running){
                (void)dc_.poll();
                if(dc_.busy())return;
                if(!dc_.current_measurement()||!dc_.current_shape()){begin_retirement(State::failed);return;}
                const auto dcRecord=dc_.current_record();
                if(!dcRecord){begin_retirement(State::failed);return;}
                rawPresentation_=RpOfflineObservationReview::build_raw(*dcRecord,*dc_.current_shape());
                if(!rawPresentation_){begin_retirement(State::failed);return;}
                if(!start_hum_window()){
                    begin_retirement(State::refused);return;
                }
                state_=State::hum_running;return;
            }
            if(state_==State::hum_running){
                (void)hum_.poll(true);
                if(hum_.busy())return;
                if(!current_owner()||!dc_.current_measurement()||!dc_.current_shape()||!hum_.current()){
                    begin_retirement(State::failed);return;
                }
                if(!plan_||window_>=plan_->count){begin_retirement(State::failed);return;}
                const auto& measured=hum_.current()->channels();
                if(measured.size()!=hum_.current()->stamp().native_format.channel_count()){
                    begin_retirement(State::failed);return;
                }
                for(const auto& ch:measured){
                    if(ch.absolute_begin!=plan_->starts[window_]||ch.frame_count!=plan_->support){
                        begin_retirement(State::failed);return;
                    }
                }
                if(window_+1U<plan_->count){
                    // Retain compact H1 metadata, not PCM or a duplicate worker lease.
                    priorHum_.push_back(measured);
                    // Publish the first completed H1 observation immediately.
                    // Additional windows are retained as compact metadata and
                    // the terminal review still uses the initial-window rows.
                    if(priorHum_.size()==1U){
                        const auto dcRecord=dc_.current_record();
                        if(!dcRecord){begin_retirement(State::failed);return;}
                        rawPresentation_=RpOfflineObservationReview::build_raw(
                            *dcRecord,*dc_.current_shape(),&priorHum_.front());
                        if(!rawPresentation_){begin_retirement(State::failed);return;}
                    }
                    ++window_;
                    if(!start_hum_window()){begin_retirement(State::refused);return;}
                    return;
                }
                const auto dcRecord=dc_.current_record();
                if(!dcRecord){begin_retirement(State::failed);return;}
                // Policy executes middle/last first and the initial window
                // last to preserve the original H1 readback contract.
                review_=RpOfflineObservationReview::build(*dcRecord,hum_.current()->channels(),*dc_.current_shape(),std::move(priorHum_));
                rawPresentation_.reset();
                if(!review_){begin_retirement(State::failed);return;}
                ++reviewRevision_;
                state_=State::observed;publish_activity(false);return;
            }
            if(state_==State::observed&&(!dc_.current_measurement()||!dc_.current_shape()||!hum_.current()))
                begin_retirement(State::stale);
        }catch(...){begin_retirement(State::failed);}
    }
    [[nodiscard]] bool cancel(bool explicitChoice){
        if(!owner()||!explicitChoice||!owns_||state_==State::cancelling)return false;
        begin_retirement(State::cancelled);return true;
    }
private:
    // The probe is only a freshness witness, not a native request issuer.
    static constexpr std::uint64_t identity_probe=1U;
    const Job::Selector& selector_;
    const SourceSelectionViewModel& source_;
    const Job::Fanout& fanout_;
    DC& dc_;H1& hum_;
    Check admitted_;Sample sample_;Clock clock_;
    std::shared_ptr<std::atomic<bool>> activity_;
    void publish_activity(bool active)noexcept{
        if(activity_)activity_->store(active,std::memory_order_release);
    }
    const QThread* thread_=QThread::currentThread();
    std::optional<RpOfflineObservationReview> review_,rawPresentation_;
    std::uint64_t reviewRevision_{};
    std::optional<Job> stamp_;
    std::optional<core::FrameRange> scope_;
    std::optional<RpOfflineScanH1Policy> plan_;
    std::size_t window_{};
    std::vector<std::vector<analysis::DehumH1Observation>> priorHum_;
    [[nodiscard]] bool start_hum_window(){
        if(!plan_||window_>=plan_->count||!clock_||!current_owner()||!may_run())return false;
        const auto begin=plan_->starts[window_];
        const auto end=begin+plan_->support;
        const auto range=core::FrameRange::create(core::FrameIndex{static_cast<std::int64_t>(begin)},
            core::FrameIndex{static_cast<std::int64_t>(end)});
        if(!range)return false;
        const auto observation=sample_?sample_():std::nullopt;
        return hum_.start(*range.value(),RpOfflineScanH1Policy::fft_size,
            RpOfflineScanH1Policy::frequencies,true,true,H1::Profile::balanced,
            false,observation,clock_());
    }
    State state_=State::idle,retirement_=State::cancelled;
    [[nodiscard]] bool current_owner()const {
        return stamp_&&scope_&&stamp_->owner_current(selector_,source_,fanout_,identity_probe);
    }
    void begin_retirement(State terminal){
        review_.reset();rawPresentation_.reset();priorHum_.clear();
        retirement_=terminal;state_=State::cancelling;
        dc_.discard();hum_.discard();
        if(!dc_.busy()&&!hum_.busy())finish_retirement();
    }
    void finish_retirement(){
        dc_.discard();hum_.discard();
        stamp_.reset();scope_.reset();plan_.reset();priorHum_.clear();owns_=false;state_=retirement_;publish_activity(false);
    }
    bool owns_=false;
    [[nodiscard]] bool owner()const noexcept {
        return QThread::currentThread()==thread_&&selector_.thread()==thread_&&source_.thread()==thread_;
    }
    [[nodiscard]] bool may_run()const {
        try{return admitted_&&admitted_();}catch(...){return false;}
    }
};
}
