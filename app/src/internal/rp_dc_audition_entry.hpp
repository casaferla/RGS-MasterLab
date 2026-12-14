#pragma once
#include "rp_dc_applied_review_projection.hpp"
#include "rp_dc_review_coordinator.hpp"
#include <QThread>

namespace rgsml::app::internal {

// Private native entry owner, not a second PCM/transport implementation.
// Product must bind the native registry, the live admission predicate and
// polling before exposing this to a user. No automatic repair authority.
class RpDcAuditionEntry final {
public:
    using Receipt=RpOrdinaryProjectCommit::AppliedDcReceipt;
    using Selector=RpDcCorrectionCandidate::Selector;
    using Fanout=RpDcCorrectionCandidate::Fanout;
    using Ledger=offline::ResourceLedger;
    using Arm=core::AlternatingLoopClock::Arm;
    enum class State { idle,preparing,listening,draining,returned,refused };
    [[nodiscard]] static std::unique_ptr<RpDcAuditionEntry> create(
        const Receipt& receipt,ProjectSessionViewModel& project,Selector& selector,
        const SourceSelectionViewModel& source,const Fanout& fanout,
        RpProductRawSession& resources,PlaybackTransportViewModel& transport,
        const ah_insight::Mapping& admitted,std::function<bool()> liveAdmission)
    {
        if(!liveAdmission||!receipt.owns_transport(project,transport)||
           QThread::currentThread()!=transport.thread())return {};
        auto projection=RpDcAppliedReviewProjection::capture(receipt,project,selector,source,fanout,admitted);
        if(!projection)return {};
        return std::unique_ptr<RpDcAuditionEntry>(new RpDcAuditionEntry(
            receipt,project,selector,source,fanout,resources,transport,
            std::move(*projection),std::move(liveAdmission)));
    }
    RpDcAuditionEntry(const RpDcAuditionEntry&)=delete;
    RpDcAuditionEntry& operator=(const RpDcAuditionEntry&)=delete;
    [[nodiscard]] State state()const noexcept{return state_;}
    [[nodiscard]] bool busy()const noexcept{
        return operation_||review_.busy()||review_.has_previous_audition();
    }
    [[nodiscard]] QVariantMap snapshot()const{
        if(!owner())return {};
        const bool current=receipt_.current(project_,selector_,source_,fanout_);
        // Keep exact Cancel available while a worker/device is retiring
        // even after the underlying owner becomes stale.
        if(!current&&!busy())return {};
        const bool available=current&&!busy()&&admitted()&&stopped()&&
            (state_==State::idle||state_==State::returned||state_==State::refused);
        auto result=projection_.snapshot(available);
        result.insert(QStringLiteral("busy"),busy());
        result.insert(QStringLiteral("canCancel"),busy()&&!operation_);
        result.insert(QStringLiteral("returnRestored"),review_.return_state()==RpDcReviewCoordinator::ReturnState::restored);
        result.insert(QStringLiteral("startRefused"),startRefused_);
        if(!current){
            result.remove(QStringLiteral("first"));result.remove(QStringLiteral("end"));
            // Cancellation identity survives; stale artwork/region does not.
            result.remove(QStringLiteral("visualKey"));
            result.remove(QStringLiteral("stage"));
        }
        return result;
    }
    [[nodiscard]] bool start(const QString& ownerKey,const QString& revisionKey,
        const QString& instanceKey,bool explicitChoice,ah_insight::Id marginBefore,
        ah_insight::Id marginAfter,core::FrameCount block,
        offline::ProcessingProfile profile,std::optional<Ledger::Sample> sample,
        Ledger::Clock::time_point now)
    {
        if(!owner()||busy()||!explicitChoice||!admitted()||!stopped()||
           !projection_.matches(ownerKey,revisionKey,instanceKey)||
           !receipt_.current(project_,selector_,source_,fanout_)||
           !sample||!sample->audio_healthy||!offline::valid_profile(profile))return false;
        const auto loop=projection_.plan(marginBefore,marginAfter);
        // Whole-source intervention remains read-only here: the current
        // paired engine requires a loop; do not silently impose one.
        if(!loop||!loop->install_loop)return false;
        const auto range=core::FrameRange::create(
            core::FrameIndex{static_cast<std::int64_t>(loop->first)},
            core::FrameIndex{static_cast<std::int64_t>(loop->end)});
        const auto selection=projection_.projection.instance_review_selection(projection_.run,projection_.instance);
        if(!range||!selection)return false;
        const auto plan=history_.veto(*selection);
        if(!plan)return false;
        Scope scope{operation_};
        startRefused_=false;
        if(!review_.park_previous_audition(true,true)){startRefused_=true;state_=State::refused;return false;}
        if(!receipt_.current(project_,selector_,source_,fanout_)||!admitted()||!parked()||
           !review_.start(*plan,&receipt_.applied(),block,true,true,true,profile,sample,now)){
            startRefused_=true;
            (void)review_.cancel_and_return(admitted()&&receipt_.current(project_,selector_,source_,fanout_));
            finish();return false;
        }
        loop_=*range.value();
        state_=State::preparing;
        return true;
    }
    // Call from the Product owner poll. Neither a timer nor the ribbon
    // determines the audible arm; the exact paired worker still owns it.
    bool poll(){
        if(!owner()||operation_||(!busy()&&state_!=State::listening))return false;
        Scope scope{operation_};
        const auto before=state_;
        const bool allowed=admitted()&&receipt_.current(project_,selector_,source_,fanout_);
        if(review_.audition_active()){
            (void)review_.poll(allowed,false);
            if(!review_.audition_active())finish();
            return before!=state_;
        }
        if(state_==State::listening){finish();return true;} // main Stop already retired
        if(state_!=State::preparing&&state_!=State::draining&&review_.has_previous_audition()){
            (void)review_.cancel_and_return(allowed&&parked());finish();return true;
        }
        if(state_==State::preparing&&(!allowed||!parked())){
            (void)review_.cancel_and_return(allowed&&parked());
            state_=State::draining;
        }
        (void)review_.poll(allowed,parked());
        if(state_==State::draining){if(!review_.busy())finish();return before!=state_;}
        if(state_!=State::preparing)return false;
        if(review_.state()==RpDcReviewCoordinator::State::ready){
            if(!loop_||!allowed||!parked()||
               !review_.begin_audition(*loop_,Arm::with_intervention,true,true,true)){
                startRefused_=true;
                (void)review_.cancel_and_return(allowed&&parked());
                finish();return true;
            }
            const auto bound=review_.bind_existing_transport([this]{
                return admitted()&&receipt_.current(project_,selector_,source_,fanout_);
            });
            if(!bound){
                startRefused_=true;
                (void)review_.cancel_and_return(allowed);
                finish();return true;
            }
            // Explicit listen request starts the existing exact owner. No
            // automatic playback on selection alone.
            RpDcReviewCoordinator::AuditionRequest command;
            command.action=RpDcReviewCoordinator::AuditionAction::PLAY;
            if(!review_.control_audition(command,allowed)){
                startRefused_=true;
                (void)review_.cancel_and_return(allowed);
                finish();return true;
            }
            state_=State::listening;return true;
        }
        if(!review_.busy()){
            startRefused_=true;
            (void)review_.cancel_and_return(allowed&&parked());
            finish();return true;
        }
        return before!=state_;
    }
    [[nodiscard]] bool cancel(const QString& ownerKey,const QString& revisionKey,
        const QString& instanceKey){
        if(!owner()||operation_||!projection_.matches(ownerKey,revisionKey,instanceKey)||
           (!busy()&&state_!=State::listening))return false;
        Scope scope{operation_};
        const auto result=review_.cancel_and_return(admitted()&&receipt_.current(project_,selector_,source_,fanout_));
        if(review_.busy()&&!review_.audition_active())state_=State::draining;
        else finish();
        return bool(result);
    }
private:
    struct Scope final{bool& flag;explicit Scope(bool& f):flag(f){flag=true;}~Scope(){flag=false;}};
    RpDcAuditionEntry(const Receipt& receipt,ProjectSessionViewModel& project,Selector& selector,
        const SourceSelectionViewModel& source,const Fanout& fanout,RpProductRawSession& resources,
        PlaybackTransportViewModel& transport,RpDcAppliedReviewProjection projection,
        std::function<bool()> liveAdmission)
        :receipt_(receipt),project_(project),selector_(selector),source_(source),fanout_(fanout),
         transport_(transport),projection_(std::move(projection)),
         history_(projection_.projection,projection_.run),liveAdmission_(std::move(liveAdmission)),
         review_(project,selector,source,fanout,resources,projection_.projection,history_){}
    [[nodiscard]] bool owner()const noexcept{
        return QThread::currentThread()==project_.thread()&&QThread::currentThread()==transport_.thread();
    }
    [[nodiscard]] bool admitted()const noexcept{
        try{return liveAdmission_&&liveAdmission_();}catch(...){return false;}
    }
    [[nodiscard]] bool stopped()const{
        const auto snap=transport_.playback_snapshot();
        const auto target=selector_.active_target();
        return snap&&snap.value()->state==core::PlaybackState::STOPPED&&target&&
            (*target==AuditionTarget::RAW||*target==AuditionTarget::PREPARED);
    }
    [[nodiscard]] bool parked()const{
        const auto snap=transport_.playback_snapshot();
        return snap&&snap.value()->state==core::PlaybackState::NO_SOURCE&&!selector_.active_target();
    }
    void finish(){
        if(review_.audition_active()){state_=State::listening;return;}
        if(review_.busy()){state_=State::draining;return;}
        state_=!startRefused_&&review_.return_state()==RpDcReviewCoordinator::ReturnState::restored
            ?State::returned:State::refused;
        loop_.reset();
    }
    Receipt receipt_;
    ProjectSessionViewModel& project_;
    Selector& selector_;
    const SourceSelectionViewModel& source_;
    const Fanout& fanout_;
    PlaybackTransportViewModel& transport_;
    RpDcAppliedReviewProjection projection_;
    ah_insight::ReviewHistory history_;
    std::function<bool()> liveAdmission_;
    RpDcReviewCoordinator review_;
    State state_{State::idle};
    bool operation_{false};
    bool startRefused_{false};
    std::optional<core::FrameRange> loop_;
};

} // namespace rgsml::app::internal
