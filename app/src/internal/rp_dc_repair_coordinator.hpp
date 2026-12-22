#pragma once
#include "rp_dc_correction_candidate.hpp"
#include "rp_product_raw_session.hpp"
#include <future>
#include <limits>

namespace rgsml::app::internal {
class RpOrdinaryProjectCommit;
// Owner-only asynchronous candidate preparation. No GUI mutation, no
// automatic repair or final publication. Existing Product coordinator
// must establish a mutually exclusive offline admission before start.
class RpDcRepairCoordinator final {
public:
    using Candidate=RpDcCorrectionCandidate;
    using Selector=Candidate::Selector;
    using Fanout=Candidate::Fanout;
    using Ledger=offline::ResourceLedger;
    using Profile=offline::ProcessingProfile;
    enum class State {idle,running,ready,applied,stale,refused,failed,discarding};
    RpDcRepairCoordinator(Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,RpProductRawSession& resources)
        :selector_(selector),source_(source),fanout_(fanout),resources_(resources){}
    RpDcRepairCoordinator(const RpDcRepairCoordinator&)=delete;
    RpDcRepairCoordinator& operator=(const RpDcRepairCoordinator&)=delete;
    ~RpDcRepairCoordinator(){
        if(control_)control_->cancelled.store(true,std::memory_order_release);
        if(future_.valid())future_.wait();
    }
    [[nodiscard]] bool busy()const noexcept{return future_.valid();}
    [[nodiscard]] State state()const noexcept{return state_;}
    [[nodiscard]] std::uint64_t revision()const noexcept{return revision_;}
    // Private O2-P1 input capture. Extent derives from the current source
    // owner after ordinary transport parking, never from a GUI region.
    [[nodiscard]] bool start_full_tap(const dsp::DcCorrectionParameters& parameters,
        core::FrameCount block,bool explicitChoice,bool transportIdle,Profile profile,
        bool requestCompanion,std::optional<Ledger::Sample> sample,Ledger::Clock::time_point now){
        if(!owner()||!explicitChoice||revision_==(std::numeric_limits<std::uint64_t>::max)())return false;
        const auto request=capture_raw_dc_product_request(source_,fanout_,revision_+1U);
        if(!request)return false;
        return start(parameters,request.value()->source_range,block,true,transportIdle,
            profile,requestCompanion,sample,now);
    }
    [[nodiscard]] bool start(const dsp::DcCorrectionParameters& parameters,
        core::FrameRange scope,core::FrameCount block,bool mayStart,bool transportIdle,
        Profile profile,bool requestCompanion,std::optional<Ledger::Sample> sample,
        Ledger::Clock::time_point now)
    {
        if(!owner()||commitActive_||busy()||state_==State::ready)return false;
        clear_candidate();
        applied_.reset();
        if(!mayStart||!transportIdle||!offline::valid_profile(profile)||
           !sample||!sample->audio_healthy||revision_==(std::numeric_limits<std::uint64_t>::max)()){
            state_=State::refused;return false;
        }
        try {
            auto captured=Candidate::capture(selector_,source_,fanout_,++revision_,parameters,scope);
            const auto context=offline::FloatingPointContext::capture();
            if(!captured||!context){state_=State::refused;return false;}
            const bool companion=requestCompanion&&offline::profile_allows_companion(profile);
            auto lease=resources_.acquire_dc_repair(captured.value()->allocation_request(),
                companion,sample,now);
            if(!lease){state_=State::refused;return false;}
            candidate_=std::move(*captured.value());
            control_=std::make_shared<Control>();
            control_->playback.publish(transportIdle);
            auto copy=*candidate_;
            future_=std::async(std::launch::async,
                [copy=std::move(copy),lease=std::move(lease),control=control_,
                 context,block,profile,companion]() mutable -> std::optional<Completed> {
                    offline::ScopedWorkerPriority priority(profile);
                    offline::ScopedFloatingPointContext fp(*context);
                    if(!fp.active())return {};
                    offline::BatchControls controls{&control->cancelled,&control->playback,true,profile};
                    offline::BatchReceipt receipt;
                    // The lane-zero owner is this offline thread, never Qt.
                    // Companions are drained on exit. No cross-request pool
                    // persistence yet; no nested or speculative dispatch.
                    offline::OfflineBatchExecutor executor;
                    auto result=copy.materialize(lease,block,companion?&executor:nullptr,controls,&receipt);
                    if(!result||controls.cancelled())return {};
                    return Completed{std::move(*result.value()),receipt,companion};
                });
            state_=State::running;return true;
        }catch(...){clear_candidate();(void)resources_.collect();state_=State::failed;return false;}
    }
    void discard() {
        if(!owner()||commitActive_)return;
        applied_.reset();
        if(busy()){
            control_->cancelled.store(true,std::memory_order_release);
            state_=State::discarding;return;
        }
        clear_candidate();(void)resources_.collect();state_=State::idle;
    }
    bool poll(bool transportIdle) {
        if(!owner()||commitActive_)return false;
        const auto previous=state_;
        if(control_)control_->playback.publish(transportIdle);
        if(busy()&&!transportIdle){
            control_->cancelled.store(true,std::memory_order_release);
            state_=State::discarding;
        }
        if(busy()&&future_.wait_for(std::chrono::seconds{0})==std::future_status::ready){
            try{
                auto result=future_.get();
                if(state_==State::discarding){clear_candidate();state_=State::idle;}
                else if(!result){clear_candidate();state_=State::failed;}
                else if(!candidate_||!candidate_->current(selector_,source_,fanout_,result->value)){
                    clear_candidate();state_=State::stale;
                }else{completed_=std::move(result);state_=State::ready;}
            }catch(...){clear_candidate();state_=State::failed;}
        }else if(!busy()&&state_==State::ready&&!current()){
            clear_candidate();state_=State::stale;
        }else if(state_==State::applied&&!current_applied()){
            applied_.reset();state_=State::stale;
        }
        (void)resources_.collect();
        return previous!=state_;
    }
    [[nodiscard]] const Candidate::Materialization* current()const {
        if(!owner()||commitActive_||state_!=State::ready||!completed_||!candidate_||
           !candidate_->current(selector_,source_,fanout_,completed_->value))return nullptr;
        return &completed_->value;
    }
    // A confirmation must name the exact offered PCM and monotonically
    // assigned request. This weak handle is not an allocation owner or
    // permission to publish; Product must still establish its own consent
    // and complete owner transaction under the appropriate M18 lease.
    class OfferIdentity final {
    public:
        [[nodiscard]] std::uint64_t revision()const noexcept{return revision_;}
    private:
        friend class RpDcRepairCoordinator;
        OfferIdentity(std::uint64_t revision,const std::shared_ptr<const render::RenderResult>& pcm)
            :revision_(revision),pcm_(pcm){}
        std::uint64_t revision_;
        std::weak_ptr<const render::RenderResult> pcm_;
    };
    [[nodiscard]] std::optional<OfferIdentity> current_offer()const {
        const auto* value=current();
        if(!value)return {};
        return OfferIdentity{revision_,value->prepared_candidate()};
    }
    [[nodiscard]] bool matches_offer(const OfferIdentity& offer)const {
        const auto* value=current();
        const auto offered=offer.pcm_.lock();
        return value&&offered&&offer.revision_==revision_&&offered==value->prepared_candidate();
    }
    // Experimental selector transaction only. External owner must first
    // authorize this exact offer and coordinate all Product consumers.
    // No Main/QML call site until the complete ProjectSession gate exists.
    [[nodiscard]] core::Status commit_ready_inactive(const OfferIdentity& offer,bool ownerAuthorized) {
        return commit_ready_impl(offer,ownerAuthorized,false);
    }
    // Exclusive M18 variant for the future Product owner. The prior
    // selector-only seam is retained for isolated native qualification.
    [[nodiscard]] core::Status commit_ready_exclusive_inactive(
        const OfferIdentity& offer,bool ownerAuthorized) {
        return commit_ready_impl(offer,ownerAuthorized,true);
    }
private:
    friend class RpOrdinaryProjectCommit;
    [[nodiscard]] core::Status commit_ready_impl(const OfferIdentity& offer,bool ownerAuthorized,
        bool exclusive,const std::function<void()>& reconcile={}) {
        const auto fail=[](const char* reason){return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,reason});};
        if(!owner()||commitActive_||!ownerAuthorized||!matches_offer(offer))
            return fail("RP_DC_WORKER_COMMIT_NOT_AUTHORIZED_OR_STALE");
        struct Scope final {
            bool& active;
            explicit Scope(bool& flag):active(flag){active=true;}
            ~Scope(){active=false;}
        } scope{commitActive_};
        std::optional<Candidate::AppliedReceipt> evidence;
        auto installed=exclusive?
            candidate_->commit_exclusive_inactive_for_owner(selector_,source_,fanout_,
                completed_->value,offer.revision(),&evidence,reconcile):
            candidate_->commit_inactive_for_owner(selector_,source_,fanout_,
                completed_->value,offer.revision(),&evidence);
        if(!installed)return installed;
        // The successful selector now owns the carrier. Release the
        // worker result and predecessor; presentation keeps weak evidence.
        applied_=std::move(evidence);
        clear_candidate();
        state_=State::applied;
        (void)resources_.collect();
        return core::Status::success();
    }
public:
    [[nodiscard]] const Candidate::AppliedReceipt* current_applied()const {
        if(!owner()||commitActive_||state_!=State::applied||!applied_||
           !applied_->current(selector_,source_,fanout_))return nullptr;
        return &*applied_;
    }
    [[nodiscard]] std::optional<offline::BatchReceipt> current_batch_receipt()const {
        if(!current()||!completed_->companion)return {};
        return completed_->receipt;
    }
private:
    struct Control final {
        std::atomic<bool> cancelled{false};
        offline::PlaybackAdmission playback;
    };
    struct Completed final {
        Candidate::Materialization value;
        offline::BatchReceipt receipt;
        bool companion;
    };
    Selector& selector_;
    const SourceSelectionViewModel& source_;
    const Fanout& fanout_;
    RpProductRawSession& resources_;
    const QThread* owner_=QThread::currentThread();
    std::uint64_t revision_{};
    State state_{State::idle};
    bool commitActive_{};
    std::optional<Candidate> candidate_;
    std::shared_ptr<Control> control_;
    std::optional<Completed> completed_;
    std::optional<Candidate::AppliedReceipt> applied_;
    std::future<std::optional<Completed>> future_;
    [[nodiscard]] bool owner()const noexcept {
        return QThread::currentThread()==owner_&&selector_.thread()==owner_&&source_.thread()==owner_;
    }
    void clear_candidate()noexcept{completed_.reset();candidate_.reset();control_.reset();}
};
} // namespace rgsml::app::internal
