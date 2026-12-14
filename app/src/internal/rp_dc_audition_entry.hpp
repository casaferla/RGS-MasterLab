#pragma once
#include "rp_dc_applied_review_projection.hpp"
#include "rp_dc_review_coordinator.hpp"
#include "rp_dc_o2_known_addition_evidence.hpp"
#include "offline_playback_admission.hpp"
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
    // Independent native identity for the owner-facing presentation port.
    [[nodiscard]] QString owner_key()const{return owner()?projection_.owner_key():QString{};}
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

/** Single receipt-backed lifetime owner for the Product bridge.
 * No QML-provided receipt, implicit repair, or automatic audition.
 * The composition root supplies the live shared admission and owner poll.
 */
class RpDcProductReviewOwner final {
public:
    using Entry=RpDcAuditionEntry;
    using Receipt=Entry::Receipt;
    using Ledger=Entry::Ledger;
    using State=Entry::State;
    RpDcProductReviewOwner(ProjectSessionViewModel& project,Entry::Selector& selector,
        const SourceSelectionViewModel& source,const Entry::Fanout& fanout,
        RpProductRawSession& resources,PlaybackTransportViewModel& transport,
        std::function<bool()> liveAdmission)
        :project_(project),selector_(selector),source_(source),fanout_(fanout),
         resources_(resources),transport_(transport),liveAdmission_(std::move(liveAdmission)){}
    RpDcProductReviewOwner(const RpDcProductReviewOwner&)=delete;
    RpDcProductReviewOwner& operator=(const RpDcProductReviewOwner&)=delete;
    [[nodiscard]] bool busy()const noexcept{return entry_&&entry_->busy();}
    [[nodiscard]] bool adopt(const Receipt& receipt){
        // Never replace a live worker, including a stale draining worker.
        if(!owner()||busy()||!liveAdmission_)return false;
        auto next=Entry::create(receipt,project_,selector_,source_,fanout_,resources_,transport_,
            RpDcAppliedReviewProjection::stored_dc_mapping(),liveAdmission_);
        if(!next)return false;
        // The same committed epoch already has an owner; do not reset its
        // refusal/return state merely because a notification is repeated.
        if(entry_&&entry_->owner_key()==next->owner_key())return false;
        entry_=std::move(next);
        return true;
    }
    [[nodiscard]] QVariantMap snapshot()const{
        return owner()&&entry_?entry_->snapshot():QVariantMap{};
    }
    [[nodiscard]] QString owner_key()const{
        return owner()&&entry_&&!entry_->snapshot().isEmpty()?entry_->owner_key():QString{};
    }
    [[nodiscard]] std::optional<State> state()const{
        return owner()&&entry_?std::optional<State>{entry_->state()}:std::nullopt;
    }
    [[nodiscard]] bool start(const QString& ownerKey,const QString& revisionKey,
        const QString& instanceKey,bool explicitChoice,ah_insight::Id marginBefore,
        ah_insight::Id marginAfter,core::FrameCount block,
        offline::ProcessingProfile profile,std::optional<Ledger::Sample> sample,
        Ledger::Clock::time_point now){
        return owner()&&entry_&&entry_->start(ownerKey,revisionKey,instanceKey,
            explicitChoice,marginBefore,marginAfter,block,profile,sample,now);
    }
    [[nodiscard]] bool cancel(const QString& ownerKey,const QString& revisionKey,
        const QString& instanceKey){
        return owner()&&entry_&&entry_->cancel(ownerKey,revisionKey,instanceKey);
    }
    bool poll(){
        if(!owner()||!entry_)return false;
        const bool changed=entry_->poll();
        // Keep exact Cancel routable through retirement. Never dispose of
        // a busy entry just because its artwork has been withdrawn.
        if(!entry_->busy()&&entry_->snapshot().isEmpty()){
            entry_.reset();
            return true;
        }
        return changed;
    }
private:
    [[nodiscard]] bool owner()const noexcept{
        return QThread::currentThread()==project_.thread()&&QThread::currentThread()==transport_.thread();
    }
    ProjectSessionViewModel& project_;
    Entry::Selector& selector_;
    const SourceSelectionViewModel& source_;
    const Entry::Fanout& fanout_;
    RpProductRawSession& resources_;
    PlaybackTransportViewModel& transport_;
    std::function<bool()> liveAdmission_;
    std::unique_ptr<Entry> entry_;
};

// Composition of the existing repair and receipt-backed review owners.
// A ready offer still owns the offline lane; only exact explicit commit
// can publish it. The shared admission excludes OTHER Product owners;
// transport idleness is checked separately (A/B playback is not idle).
class RpDcProductInterventionOwner final {
public:
    using Repair=RpDcRepairCoordinator;
    using Review=RpDcProductReviewOwner;
    using Receipt=Review::Receipt;
    using Ledger=Review::Ledger;
    using Offer=Repair::OfferIdentity;
    using Evidence=RpDcO2KnownAdditionEvidence;
    using O2=RpDcO2ReviewContract;
    using DeviceProtection=RpDcReviewCoordinator::DeviceProtection;
    RpDcProductInterventionOwner(ProjectSessionViewModel& project,Repair::Selector& selector,
        const SourceSelectionViewModel& source,const Repair::Fanout& fanout,
        RpProductRawSession& resources,PlaybackTransportViewModel& transport,
        std::function<bool()> sharedAdmission,
        std::shared_ptr<std::atomic<bool>> activity=std::make_shared<std::atomic<bool>>(false))
        :project_(project),transport_(transport),sharedAdmission_(std::move(sharedAdmission)),
         activity_(activity?std::move(activity):std::make_shared<std::atomic<bool>>(false)),
         repair_(selector,source,fanout,resources),
         review_(project,selector,source,fanout,resources,transport,
             [this]{return !operation_&&!o2Mode_&&!repair_pending()&&admitted();}),
         precommit_(project,selector,source,fanout,resources){}
    RpDcProductInterventionOwner(const RpDcProductInterventionOwner&)=delete;
    RpDcProductInterventionOwner& operator=(const RpDcProductInterventionOwner&)=delete;
    // Consumers retain only the read-only activity signal, never this owner.
    [[nodiscard]] std::shared_ptr<const std::atomic<bool>> activity_signal()const noexcept{return activity_;}
    [[nodiscard]] bool repair_pending()const noexcept{
        return repair_.busy()||repair_.state()==Repair::State::ready;
    }
    [[nodiscard]] bool worker_busy()const noexcept{return repair_.busy();}
    [[nodiscard]] bool busy()const noexcept{return dispatching_||operation_||o2Mode_||repair_pending()||review_.busy();}
    [[nodiscard]] const Repair& repair_status()const noexcept{return repair_;}
    [[nodiscard]] const Review& review_status()const noexcept{return review_;}
    [[nodiscard]] bool prepare(const dsp::DcCorrectionParameters& parameters,
        core::FrameRange scope,core::FrameCount block,bool explicitChoice,
        Repair::Profile profile,bool companion,std::optional<Ledger::Sample> sample,
        Ledger::Clock::time_point now){
        if(!owner()||busy()||!explicitChoice||!admitted()||!transport_idle())return false;
        Dispatch dispatch{*this};
        Scope active{operation_};
        return repair_.start(parameters,scope,block,true,true,profile,companion,sample,now);
    }
    [[nodiscard]] core::Status confirm(const Offer& offer,bool explicitChoice,
        std::optional<Receipt>* receipt=nullptr){
        if(receipt)receipt->reset();
        if(!owner()||dispatching_||operation_||o2Mode_||review_.busy()||!explicitChoice||!admitted()||
           !transport_idle()||!repair_.matches_offer(offer))
            return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
                "AH_DC_PRODUCT_CONFIRM_NOT_ADMITTED"});
        Dispatch dispatch{*this};
        Scope active{operation_};
        std::optional<Receipt> issued;
        const auto result=RpOrdinaryProjectCommit::commit(project_,repair_,offer,true,&issued);
        if(result&&issued){
            // A successful physical commit can lose its presentation
            // receipt during notification. Never claim a rollback.
            if(review_.adopt(*issued)&&receipt)*receipt=std::move(issued);
        }
        return result;
    }
    [[nodiscard]] bool discard_offer(){
        if(!owner()||dispatching_||operation_||o2Mode_||review_.busy()||!repair_pending())return false;
        Dispatch dispatch{*this};
        Scope active{operation_};repair_.discard();return true;
    }
    [[nodiscard]] bool listen(const QString& ownerKey,const QString& revisionKey,
        const QString& instanceKey,bool explicitChoice,ah_insight::Id marginBefore,
        ah_insight::Id marginAfter,core::FrameCount block,
        offline::ProcessingProfile profile,std::optional<Ledger::Sample> sample,
        Ledger::Clock::time_point now){
        if(!owner()||dispatching_||operation_||o2Mode_||repair_pending()||review_.busy())return false;
        Dispatch dispatch{*this};
        return review_.start(ownerKey,revisionKey,instanceKey,explicitChoice,
            marginBefore,marginAfter,block,profile,sample,now);
    }
    [[nodiscard]] bool cancel_listen(const QString& ownerKey,const QString& revisionKey,
        const QString& instanceKey){
        if(!owner()||dispatching_||operation_||!review_.busy())return false;
        Dispatch dispatch{*this};
        return review_.cancel(ownerKey,revisionKey,instanceKey);
    }
    // Qualification-only O2-P1 lifecycle. No Main/QML entry point and
    // no confirmation/stage route: the existing legacy confirm is blocked
    // throughout this mode, even after private acknowledgement.
    [[nodiscard]] bool prepare_p1(const dsp::DcCorrectionParameters& parameters,
        core::FrameCount block,bool explicitChoice,const O2::Authority& authority,
        Repair::Profile profile,bool companion,std::optional<Ledger::Sample> sample,
        Ledger::Clock::time_point now){
        if(!owner()||busy()||!explicitChoice||!admitted()||!transport_idle()||
           authority.route!=O2::Gate::pass||authority.render!=O2::Gate::pass)return false;
        Dispatch dispatch{*this};
        Scope active{operation_};
        if(!precommit_.park_previous_audition(true,true))return false;
        o2Mode_=true;o2Cancelling_=false;
        if(!admitted()||!transport_idle()||!precommit_.precommit_parked_current()||
           !repair_.start_full_tap(parameters,block,true,true,profile,companion,sample,now)){
            (void)precommit_.cancel_and_return(admitted());
            o2Mode_=false;return false;
        }
        return true;
    }
    [[nodiscard]] bool begin_p1(const Offer& offer,double commonGain,bool explicitChoice,
        const O2::Authority& authority,const Evidence& evidence,
        Evidence::Authenticator authenticate,DeviceProtection deviceProtectionCurrent){
        if(!owner()||dispatching_||operation_||!o2Mode_||o2Cancelling_||precommit_.busy()||
           !explicitChoice||!admitted()||!transport_idle()||!authenticate||!deviceProtectionCurrent)
            return false;
        Dispatch dispatch{*this};
        const auto readback=RpDcO2ReviewReadback::capture(repair_,offer,commonGain);
        if(!readback)return false;
        // Real policy math and independent receipt checked each time.
        // Device protection is separately authenticated against the actual
        // negotiated route by the coordinator before controls are bound.
        auto qualified=[this,readback=*readback,authority,evidence,authenticate=std::move(authenticate)]{
            if(!o2Mode_||o2Cancelling_||!admitted())return false;
            const auto premises=evidence.premises(readback,repair_,authenticate,Evidence::Clock::now());
            using G=O2::Gate;
            const O2::HardGates gates{G::pass,G::pass,G::pass,G::pass,G::pass,G::pass};
            return readback.assess_p1(repair_,true,authority,gates,premises)==
                O2::Disposition::prospective_review_required;
        };
        if(!precommit_.begin_precommit_audition(repair_,*readback,true,std::move(qualified),
            std::move(deviceProtectionCurrent)))return false;
        if(!precommit_.bind_existing_transport([this]{return o2Mode_&&!o2Cancelling_&&admitted();})){
            (void)precommit_.end_audition(false);
            return false;
        }
        return true; // explicitly STOPPED, no Play command
    }
    [[nodiscard]] bool acknowledge_p1(const Offer& offer,double commonGain,bool explicitChoice){
        if(!owner()||dispatching_||operation_||!o2Mode_||o2Cancelling_||!admitted()||!transport_idle())
            return false;
        Dispatch dispatch{*this};
        const auto readback=RpDcO2ReviewReadback::capture(repair_,offer,commonGain);
        return readback&&precommit_.acknowledge_precommit(*readback,repair_,explicitChoice);
    }
    [[nodiscard]] bool p1_acknowledged()const{return o2Mode_&&!o2Cancelling_&&precommit_.precommit_accepted();}
    [[nodiscard]] bool cancel_p1(){
        if(!owner()||dispatching_||operation_||!o2Mode_)return false;
        Dispatch dispatch{*this};
        return cancel_p1_impl();
    }
    bool poll(){
        if(!owner()||dispatching_||operation_)return false;
        Dispatch dispatch{*this};
        if(o2Mode_){
            if(precommit_.audition_active()){
                const bool changed=precommit_.poll(admitted(),false);
                if(!precommit_.audition_active()&&!precommit_.has_previous_audition()){
                    repair_.discard();o2Mode_=false;o2Cancelling_=false;
                }
                return changed;
            }
            if(!admitted()||!transport_idle()||o2Cancelling_||precommit_.precommit_binding_revoked())return cancel_p1_impl();
            const bool changed=repair_.poll(true);
            if(!repair_pending()||!precommit_.has_previous_audition()){
                (void)cancel_p1_impl();return true;
            }
            return changed;
        }
        bool changed=false;
        if(repair_pending()&&(!admitted()||!transport_idle())){
            repair_.discard();
            changed=true;
        }
        changed=repair_.poll(transport_idle())||changed;
        return review_.poll()||changed;
    }
private:
    bool cancel_p1_impl(){
        // Drain exact paired owner BEFORE dropping its repair/evidence.
        // Revocation may retire the pair without reattaching a stale route.
        if(precommit_.audition_active()){
            const auto retired=precommit_.cancel_and_return(admitted());
            if(!retired&&precommit_.audition_active())return false;
        }
        repair_.discard();
        (void)repair_.poll(transport_idle());
        if(repair_.busy()){o2Cancelling_=true;return true;}
        if(precommit_.has_previous_audition())
            (void)precommit_.cancel_and_return(admitted()&&transport_idle());
        o2Mode_=precommit_.busy()||precommit_.has_previous_audition();
        o2Cancelling_=o2Mode_;
        return !o2Mode_;
    }
    // Publish before any synchronous Qt callback can reenter a competing
    // endpoint. Release only after the actual ready/worker/review state
    // has been read back. This flag is NOT the owner's own live admission.
    struct Dispatch final{
        RpDcProductInterventionOwner& self;
        explicit Dispatch(RpDcProductInterventionOwner& s):self(s){
            self.dispatching_=true;self.activity_->store(true,std::memory_order_release);
        }
        ~Dispatch(){
            self.dispatching_=false;
            self.activity_->store(self.busy(),std::memory_order_release);
        }
    };
    struct Scope final{bool& flag;explicit Scope(bool& f):flag(f){flag=true;}~Scope(){flag=false;}};
    [[nodiscard]] bool owner()const noexcept{
        return QThread::currentThread()==project_.thread()&&QThread::currentThread()==transport_.thread();
    }
    [[nodiscard]] bool admitted()const noexcept{
        try{return sharedAdmission_&&sharedAdmission_();}catch(...){return false;}
    }
    [[nodiscard]] bool transport_idle()const{
        return offline::transport_idle_for_concurrency(transport_.playback_snapshot());
    }
    ProjectSessionViewModel& project_;
    PlaybackTransportViewModel& transport_;
    std::function<bool()> sharedAdmission_;
    std::shared_ptr<std::atomic<bool>> activity_;
    bool dispatching_{false};
    bool operation_{false};
    bool o2Mode_{false},o2Cancelling_{false};
    Repair repair_;
    Review review_;
    RpDcReviewCoordinator precommit_;
};

} // namespace rgsml::app::internal
