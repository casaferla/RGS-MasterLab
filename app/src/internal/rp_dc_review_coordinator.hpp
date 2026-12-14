#pragma once
#include "rp_ordinary_project_commit.hpp"
#include "ah_audition_selector_projection.hpp"
#include "rp_dc_o2_review_readback.hpp"
#include <chrono>
#include <future>
#include <thread>
#include "../playback_transport_view_model.hpp"
#include "../audition_region_view_model.hpp"
#include <rgsml/platform/windows/windows_audio_playback_service.hpp>

namespace rgsml::app::internal {

// Owner-thread coordinator for the qualified single-DC review path.
// No QML or automatic repair authority. Product must reserve exclusive
// offline admission and provide live transport/terminal/analysis consent.
class RpDcReviewCoordinator final : private PairedAuditionTransportPort {
public:
    using Candidate=RpDcReviewCandidate;
    using History=ah_insight::ReviewHistory;
    using Projection=ah_insight::Projection;
    using Ledger=offline::ResourceLedger;
    enum class State { idle,running,ready,applied,stale,refused,failed,discarding };
    enum class ReturnState { none,draining,restored,retired,refused };
    RpDcReviewCoordinator(ProjectSessionViewModel& project,Candidate::Selector& selector,
        const SourceSelectionViewModel& source,const Candidate::Fanout& fanout,
        RpProductRawSession& resources,Projection& projection,History& history,
        Candidate::ContinuationPtr continuation={})
        :project_(project),selector_(selector),source_(source),fanout_(fanout),
         resources_(resources),projection_(&projection),history_(&history),
         continuation_(std::move(continuation)) {}
    // Private O2 qualification: no applied receipt, projection or history.
    // Reuse the same native parking, exclusion, transport and retirement.
    RpDcReviewCoordinator(ProjectSessionViewModel& project,Candidate::Selector& selector,
        const SourceSelectionViewModel& source,const Candidate::Fanout& fanout,
        RpProductRawSession& resources)
        :project_(project),selector_(selector),source_(source),fanout_(fanout),resources_(resources){}
    RpDcReviewCoordinator(const RpDcReviewCoordinator&)=delete;
    RpDcReviewCoordinator& operator=(const RpDcReviewCoordinator&)=delete;
    ~RpDcReviewCoordinator(){
        // If retirement fails, the worker's immutable lifetime owners
        // still hold the physical exclusion until the sink really retires.
        // Teardown must not reattach a normal sink during owner destruction.
        if(auditionToken_&&owner())(void)retire_audition_only();
        // An unsuccessful teardown leaves the transport fail-closed;
        // never call a destroyed controller through its weak lease.
        transportLease_.reset();
        if(control_)control_->store(true,std::memory_order_release);
        if(future_.valid())future_.wait();
    }
    [[nodiscard]] State state()const noexcept{return state_;}
    [[nodiscard]] bool busy()const noexcept{return future_.valid()||committing_||bindingTransport_||precommitChecking_||auditionToken_!=0||returnState_==ReturnState::draining;}
    [[nodiscard]] bool has_continuation()const noexcept{return bool(continuation_);}
    [[nodiscard]] ReturnState return_state()const noexcept{return returnState_;}
    [[nodiscard]] bool start(const History::Plan& plan,const Candidate::Receipt* initial,
        core::FrameCount block,bool explicitChoice,bool mayStart,bool transportIdle,
        offline::ProcessingProfile profile,std::optional<Ledger::Sample> sample,
        Ledger::Clock::time_point now)
    {
        if(!owner()||!projection_||!history_||busy()||state_==State::ready)return false;
        if(previousAudition_&&!previous_route_current(*previousAudition_))return false;
        returnState_=ReturnState::none;
        clear();
        if(!explicitChoice||!mayStart||!transportIdle||!offline::valid_profile(profile)||
           !sample||!sample->audio_healthy||!history_->owns_projection(*projection_)||
           !history_->current()||(continuation_&&initial)||(!continuation_&&!initial)){
            state_=State::refused;return false;
        }
        try {
            // Validate the entire decision before allocating PCM. The
            // actual commit independently revalidates and prepares history.
            if(plan.changes.size()!=1 ||
               plan.sequence==(std::numeric_limits<ah_insight::Id>::max)()){
                state_=State::refused;return false;
            }
            const auto entry=projection_->review_entry(plan.owner,plan.changes.front().instance);
            if(!entry){state_=State::refused;return false;}
            auto event=entry->event;
            event.sequence=plan.sequence+1;
            event.stage=plan.changes.front().retained_after
                ?ah_insight::Stage::review_restore_committed:ah_insight::Stage::review_veto_committed;
            if(!history_->prepare_acknowledgement(plan,{event})){
                state_=State::refused;return false;
            }
            auto captured=continuation_
                ?Candidate::capture_next(*continuation_,selector_,source_,fanout_,*projection_,*history_,plan,true)
                :Candidate::capture(*initial,selector_,source_,fanout_,*projection_,plan,true);
            const auto context=offline::FloatingPointContext::capture();
            if(!captured||!context){state_=State::refused;return false;}
            auto lease=resources_.acquire_dc_repair(captured->allocation_request(),false,sample,now);
            if(!lease){state_=State::refused;return false;}
            candidate_=std::move(captured);
            control_=std::make_shared<std::atomic<bool>>(false);
            future_=std::async(std::launch::async,
                [copy=*candidate_,lease=std::move(lease),control=control_,context,block,profile]() mutable
                ->std::optional<Candidate::Materialization>{
                    offline::ScopedWorkerPriority priority(profile);
                    offline::ScopedFloatingPointContext fp(*context);
                    if(!fp.active()||control->load(std::memory_order_acquire))return {};
                    auto result=copy.materialize(lease,block,control.get());
                    if(!result||control->load(std::memory_order_acquire))return {};
                    return std::move(*result.value());
                });
            state_=State::running;return true;
        }catch(...){clear();(void)resources_.collect();state_=State::failed;return false;}
    }
    void discard(){
        if(!owner()||committing_||auditionToken_)return;
        if(future_.valid()){
            control_->store(true,std::memory_order_release);
            state_=State::discarding;return;
        }
        clear();(void)resources_.collect();state_=State::idle;
    }
    bool poll(bool ownerAllows,bool transportIdle){
        if(!owner()||committing_||bindingTransport_||precommitChecking_)return false;
        if(auditionToken_){
            // The paired sink is intentionally not an idle transport.
            // Live owner revocation is sticky; make one protective
            // retirement attempt, then require explicit Stop to retry.
            if(audition_context_current(ownerAllows))return false;
            auditionPermissionLost_=true;
            if(returnState_==ReturnState::refused)return false;
            (void)end_audition(false);
            return true;
        }
        const auto previous=state_;
        if(future_.valid()&&(!ownerAllows||!transportIdle)){
            // Once lost, the permission for a pending return cannot be
            // resurrected by a later healthy poll.
            if(returnState_==ReturnState::draining)returnPermission_=false;
            control_->store(true,std::memory_order_release);state_=State::discarding;
        }
        if(future_.valid()&&future_.wait_for(std::chrono::seconds{0})==std::future_status::ready){
            try{
                auto result=future_.get();
                if(state_==State::discarding){clear();state_=State::idle;}
                else if(!result){clear();state_=State::failed;}
                else if(!candidate_||!candidate_->current(selector_,source_,fanout_,*projection_,*result,
                    ownerAllows&&transportIdle)){clear();state_=State::stale;}
                else{completed_=std::move(result);state_=State::ready;}
            }catch(...){clear();state_=State::failed;}
        }else if(state_==State::ready&&!current(ownerAllows,transportIdle)){
            clear();state_=State::stale;
        }
        (void)resources_.collect();
        if(returnState_==ReturnState::draining&&!future_.valid()){
            // A cancellation is not a successful return until the worker
            // has released its candidate and the owner readback agrees.
            returnState_=ReturnState::none;
            (void)finish_cancel_return(returnPermission_&&ownerAllows&&transportIdle);
            return true;
        }
        return previous!=state_;
    }
    [[nodiscard]] bool current(bool ownerAllows,bool transportIdle)const{
        return owner()&&!committing_&&!auditionToken_&&ownerAllows&&transportIdle&&
            state_==State::ready&&projection_&&history_&&candidate_&&completed_&&history_->current()&&
            candidate_->current(selector_,source_,fanout_,*projection_,*completed_,true);
    }
    [[nodiscard]] std::optional<Candidate::AuditionPair> audition_pair(
        bool explicitChoice,bool ownerAllows,bool transportIdle)const{
        if(!explicitChoice||!current(ownerAllows,transportIdle))return {};
        return candidate_->audition_pair(selector_,source_,fanout_,*projection_,*history_,
            *completed_,true,true);
    }
    [[nodiscard]] bool audition_pair_current(const Candidate::AuditionPair& pair,
        bool ownerAllows,bool transportIdle)const{
        return current(ownerAllows,transportIdle)&&candidate_->audition_pair_current(
            selector_,source_,fanout_,*projection_,*history_,*completed_,pair,true);
    }
    using WindowsPlayback=platform::windows::WindowsAudioPlaybackService;
    using AuditionRequest=platform::windows::InterventionTransportRequest;
    using AuditionAction=platform::windows::InterventionTransportAction;
    using AuditionSnapshot=platform::windows::InterventionTransportSnapshot;
    using DeviceBinding=platform::windows::InterventionDeviceBinding;
    using DeviceProtection=std::function<bool(const DeviceBinding&,const RpDcO2ReviewReadback&)>;
    [[nodiscard]] bool audition_active()const noexcept{return auditionToken_!=0;}
    [[nodiscard]] bool has_previous_audition()const noexcept{return previousAudition_.has_value();}
    // Stop/Cancel before the paired sink is installed, or while the
    // worker is preparing. Success while DRAINING means accepted only.
    [[nodiscard]] core::Status cancel_and_return(bool ownerAllows){
        if(!owner()||committing_||bindingTransport_||precommitChecking_)return audition_failure("AH_PAIR_CANCEL_WRONG_OR_BUSY_OWNER");
        if(auditionToken_){
            const auto ended=end_audition(ownerAllows);
            if(!ended||projection_)return ended;
            return finish_cancel_return(ownerAllows);
        }
        if(returnState_==ReturnState::draining){
            returnPermission_=returnPermission_&&ownerAllows;
            return core::Status::success();
        }
        // A repeated Stop after a completed return is idempotent; it
        // cannot overwrite RESTORED or turn an earlier refusal into success.
        if(!future_.valid()&&!previousAudition_&&!candidate_&&!completed_){
            if(returnState_==ReturnState::restored||returnState_==ReturnState::retired)
                return core::Status::success();
            if(returnState_==ReturnState::refused)
                return audition_failure("AH_PAIR_RETURN_ALREADY_REFUSED");
        }
        if(future_.valid()){
            returnPermission_=ownerAllows;
            returnState_=ReturnState::draining;
            control_->store(true,std::memory_order_release);
            state_=State::discarding;
            return core::Status::success();
        }
        return finish_cancel_return(ownerAllows);
    }
    // Capture the ordinary STOPPED RAW/PREPARED route before preparing a
    // review candidate. Keep the existing selector and region as owners.
    // The receipt is private, single-use, and never an export consent.
    [[nodiscard]] core::Status park_previous_audition(bool explicitChoice,bool ownerAllows)
    {
        if(!owner()||busy()||state_==State::ready||previousAudition_||
           !explicitChoice||!ownerAllows||!fanout_.can_install_full_product_guards()||
           project_.source_!=&source_||project_.playback_!=selector_.playback_||
           !project_.region_||project_.region_->thread()!=owner_||
           !selector_.playback_||selector_.playback_->terminalGate_||
           selector_.private_transfer_audition_active()||!selector_.sourceLoopProvider_)
            return audition_failure("AH_PAIR_ROUTE_CAPTURE_REFUSED");
        const auto target=selector_.active_target();
        const auto raw=selector_.raw_source_snapshot();
        const auto prepared=selector_.prepared_realization_snapshot();
        const auto before=fanout_.current_owner_snapshot();
        const auto sink=selector_.playback_->playback_snapshot();
        const auto region=project_.region_->region();
        const auto loopEnabled=project_.region_->loop_enabled();
        const auto loop=loopEnabled?region:std::nullopt;
        if(!target||(*target!=AuditionTarget::RAW&&*target!=AuditionTarget::PREPARED)||
           !raw||!raw->pcm||!prepared||!before||!sink||
           before->epoch>=(std::numeric_limits<std::uint64_t>::max)()-1U||
           sink.value()->state!=core::PlaybackState::STOPPED||
           sink.value()->audibleRealization.realizationId||
           !sink.value()->duration||selector_.sourceLoopProvider_()!=loop||
           sink.value()->loop!=loop||(loopEnabled&&!region))
            return audition_failure("AH_PAIR_ROUTE_NOT_STOPPED_NATIVE");
        const auto extent=prepared->render_window();
        const auto cue=sink.value()->position;
        if(cue<extent.begin()||cue>=extent.end()||
           (loop&&(cue<loop->begin()||cue>=loop->end())))
            return audition_failure("AH_PAIR_ROUTE_CUE_UNRESTORABLE");
        struct Scope final{bool& flag;explicit Scope(bool& f):flag(f){flag=true;}~Scope(){flag=false;}}
            scope{committing_};
        const auto parked=selector_.park_stopped_restore_audition();
        if(!parked)return parked;
        const auto after=fanout_.current_owner_snapshot();
        if(!after||after->epoch!=before->epoch+1U||
           !fanout_.only_audition_switches_since(before->epoch))
            return audition_failure("AH_PAIR_ROUTE_PARK_EPOCH");
        PreviousAudition receipt{*target,cue,region,loopEnabled,raw->pcm,prepared,
            raw->selector_source_epoch,*after};
        if(!previous_route_current(receipt))
            return audition_failure("AH_PAIR_ROUTE_PARK_READBACK");
        previousAudition_=std::move(receipt);
        clear();(void)resources_.collect();state_=State::idle;
        returnState_=ReturnState::none;
        return core::Status::success();
    }
    // Explicit return seam shared by the normal Stop and cancellation
    // paths. No restoration while the private device is still owned.
    [[nodiscard]] core::Status restore_previous_audition(bool ownerAllows)
    {
        if(!owner()||busy()||!previousAudition_||!ownerAllows)
            return audition_failure("AH_PAIR_ROUTE_RESTORE_REFUSED");
        if(!previous_route_current(*previousAudition_)){
            invalidate_precommit();
            previousAudition_.reset();
            returnState_=ReturnState::refused;
            return audition_failure("AH_PAIR_ROUTE_RESTORE_STALE");
        }
        struct Scope final{bool& flag;explicit Scope(bool& f):flag(f){flag=true;}~Scope(){flag=false;}}
            scope{committing_};
        const auto receipt=*previousAudition_;
        invalidate_precommit();
        previousAudition_.reset(); // no replay after any attempted handoff
        returnState_=ReturnState::refused; // promote only on exact readback
        const auto restored=selector_.switch_to(receipt.target);
        // Any actual route switch invalidates an exact-epoch worker offer.
        if(state_==State::ready){clear();(void)resources_.collect();state_=State::stale;}
        if(!restored)return restored;
        const auto sink=selector_.playback_->playback_snapshot();
        const auto after=fanout_.current_owner_snapshot();
        const auto loop=receipt.loopEnabled?receipt.region:std::nullopt;
        if(!sink||!after||after->epoch!=receipt.owner.epoch+1U||
           !fanout_.only_audition_switches_since(receipt.owner.epoch)||
           selector_.active_target()!=receipt.target||
           sink.value()->state!=core::PlaybackState::STOPPED||
           sink.value()->position!=receipt.cue||sink.value()->loop!=loop||
           sink.value()->audibleRealization.realizationId||
           project_.region_->region()!=receipt.region||
           project_.region_->loop_enabled()!=receipt.loopEnabled)
            return audition_failure("AH_PAIR_ROUTE_RESTORE_READBACK");
        returnState_=ReturnState::restored;
        return core::Status::success();
    }
    // First integration intentionally requires an already parked native
    // route. No automatic parking, unrelated sink retirement or GUI action.
    [[nodiscard]] core::Status begin_audition(core::FrameRange loop,
        core::AlternatingLoopClock::Arm initial,bool explicitChoice,bool ownerAllows,bool transportIdle)
    {
        if(!explicitChoice||!current(ownerAllows,transportIdle)||
           (previousAudition_&&!previous_route_current(*previousAudition_))||
           project_.source_!=&source_||project_.playback_!=selector_.playback_||
           !selector_.playback_||selector_.active_target()||
           selector_.private_transfer_audition_active()||
           !project_.private_rp_replacement_preflight(selector_.prepared_realization_snapshot(),true))
            return audition_failure("AH_PAIR_PROJECT_OR_CONSENT");
        auto* playback=dynamic_cast<WindowsPlayback*>(selector_.playback_->service_.get());
        if(!playback||selector_.playback_->terminalGate_)
            return audition_failure("AH_PAIR_WINDOWS_OWNER_REQUIRED");
        const auto pair=audition_pair(true,true,true);
        const auto epoch=fanout_.current_owner_snapshot();
        if(!pair||!epoch)return audition_failure("AH_PAIR_STALE");
        const auto full=pair->with_intervention()->render_window();
        if(loop.begin()<full.begin()||loop.end()>full.end()||loop.begin()>=loop.end())
            return audition_failure("AH_PAIR_LOOP_RANGE");
        return install_pair(*playback,*epoch,pair->with_intervention()->view(),
            pair->without_intervention()->view(),pair->with_intervention(),pair->without_intervention(),
            loop,initial,true,1.0,pair->owner(),pair->instance());
    }
    // Private O2-P1 transport entry. Park the ordinary route BEFORE the
    // repair is captured; no implicit epoch rebasing or postcommit history.
    // Policy and protection are distinct live qualification ports. The
    // protection provider receives the actual installed device and exact
    // candidate binding, never an unbound QML boolean.
    [[nodiscard]] core::Status begin_precommit_audition(
        const RpDcRepairCoordinator& repair,const RpDcO2ReviewReadback& readback,
        bool explicitChoice,std::function<bool()> qualifiedCurrent,DeviceProtection deviceProtection)
    {
        if(!owner()||projection_||history_||busy()||!previousAudition_||
           !explicitChoice||!qualifiedCurrent||!deviceProtection||!previous_route_current(*previousAudition_)||
           !readback.current(repair)||!readback.pair().numeric_change()||!readback.p1_monitor_gain()||
           !project_.private_rp_replacement_preflight(selector_.prepared_realization_snapshot(),false))
            return audition_failure("AH_O2_PRECOMMIT_CONTEXT_REFUSED");
        auto* playback=dynamic_cast<WindowsPlayback*>(selector_.playback_->service_.get());
        if(!playback||selector_.playback_->terminalGate_)
            return audition_failure("AH_O2_PRECOMMIT_WINDOWS_OWNER_REQUIRED");
        const auto raw=selector_.raw_source_snapshot();
        const auto* material=repair.current();
        const auto epoch=fanout_.current_owner_snapshot();
        if(!raw||!raw->pcm||!material||!epoch||epoch->epoch!=readback.owner_epoch()||
           raw->pcm->view().absolute_range()!=readback.scope())
            return audition_failure("AH_O2_PRECOMMIT_STALE");
        try{
            invalidate_precommit();
            if(!qualifiedCurrent()||!readback.current(repair))
                return audition_failure("AH_O2_PRECOMMIT_POLICY_UNKNOWN");
            // A live provider may synchronously invalidate an owner.
            // Reacquire the material and native route AFTER its callback.
            const auto* exact=repair.current();
            const auto exactRaw=selector_.raw_source_snapshot();
            const auto exactEpoch=fanout_.current_owner_snapshot();
            if(!exact||!exactRaw||!exactRaw->pcm||exactRaw->pcm!=raw->pcm||!exactEpoch||
               exactEpoch->epoch!=epoch->epoch||exactEpoch->identity!=epoch->identity||
               !previousAudition_||!previous_route_current(*previousAudition_)||
               dynamic_cast<WindowsPlayback*>(selector_.playback_->service_.get())!=playback){
                invalidate_precommit();return audition_failure("AH_O2_PRECOMMIT_PROVIDER_CHANGED_OWNER");
            }
            const auto result=install_pair(*playback,*exactEpoch,exact->prepared_candidate()->view(),
                exactRaw->pcm->view(),exact->prepared_candidate(),exactRaw->pcm,std::nullopt,
                core::AlternatingLoopClock::Arm::without_intervention,false,readback.common_gain(),
                {readback.source_generation(),readback.owner_epoch()},readback.revision());
            if(!result){invalidate_precommit();return result;}
            // Installation only prepares a STOPPED sink. No controls
            // are bound and no Play occurs until exact protection passes.
            const auto observed=audition_snapshot();
            if(!observed||!observed.value()->finite_device||
               !observed.value()->finite_device->well_formed()||
               observed.value()->finite_device->installation!=auditionToken_||
               observed.value()->finite_device->common_gain!=readback.common_gain()||
               observed.value()->transport.state!=core::PlaybackState::STOPPED){
                invalidate_precommit();(void)retire_audition_only();
                return audition_failure("AH_O2_PRECOMMIT_DEVICE_ID_UNAVAILABLE");
            }
            const auto binding=*observed.value()->finite_device;
            precommitReadback_=readback;
            precommitCurrent_=[this,&repair,readback,binding,playback,qualified=std::move(qualifiedCurrent),
                protection=std::move(deviceProtection)]{
                const auto deviceCurrent=[&]{
                    if(!selector_.playback_||project_.playback_!=selector_.playback_||
                       selector_.playback_->service_.get()!=playback)return false;
                    if(auditionToken_){
                        const auto live=audition_snapshot();
                        return live&&live.value()->finite_device&&*live.value()->finite_device==binding;
                    }
                    return static_cast<bool>(playback->revalidate_retired_intervention_device(binding));
                };
                return deviceCurrent()&&qualified()&&readback.current(repair)&&
                    protection(binding,readback)&&readback.current(repair)&&deviceCurrent();
            };
            const bool admitted=precommit_current();
            const auto rechecked=audition_snapshot();
            if(!admitted||!rechecked||rechecked.value()->finite_device!=observed.value()->finite_device||
               rechecked.value()->transport.state!=core::PlaybackState::STOPPED){
                invalidate_precommit();(void)retire_audition_only();
                return audition_failure("AH_O2_PRECOMMIT_DEVICE_PROTECTION_REFUSED");
            }
            return result;
        }catch(...){
            invalidate_precommit();(void)retire_audition_only();
            return audition_failure("AH_O2_PRECOMMIT_INSTALL_FAILED");
        }
    }
    // Acknowledgement is a private witness only, not a stage permit.
    // Both arms must have actual consumed-frame evidence on this exact
    // installation and the separate live policy/device binding must hold.
    [[nodiscard]] bool acknowledge_precommit(const RpDcO2ReviewReadback& readback,
        const RpDcRepairCoordinator& repair,bool explicitChoice){
        if(!explicitChoice||!owner()||projection_||busy()||!precommitCompared_||
           precommitAccepted_||!precommitReadback_||!previousAudition_||
           !previous_route_current(*previousAudition_)||!precommit_current()||
           !precommitReadback_->same_binding(readback)||!readback.current(repair))return false;
        precommitAccepted_=true;
        return true;
    }
    [[nodiscard]] bool precommit_parked_current()const{
        return owner()&&!projection_&&!history_&&!busy()&&previousAudition_&&
            previous_route_current(*previousAudition_)&&
            project_.private_rp_replacement_preflight(selector_.prepared_realization_snapshot(),false);
    }
    [[nodiscard]] bool precommit_binding_revoked()const{
        return owner()&&!projection_&&precommitReadback_&&!precommit_current();
    }
    [[nodiscard]] bool precommit_accepted()const{
        return owner()&&!projection_&&!busy()&&precommitAccepted_&&precommitCompared_&&
            previousAudition_&&previous_route_current(*previousAudition_)&&precommit_current();
    }
    [[nodiscard]] core::Result<AuditionSnapshot> audition_snapshot()const{
        if(!owner()||committing_||!auditionToken_||workerRetired_||!audition_service_current())
            return core::Result<AuditionSnapshot>::failure(core::Error{
                core::ErrorCode::InvalidState,"AH_PAIR_NO_CURRENT_SESSION"});
        return auditionPlayback_->intervention_snapshot_if_owned(auditionToken_);
    }
    // Explicit binding for the existing Play/Pause/Stop and SOURCE
    // waveform. Admission must be a live predicate, never the boolean
    // that happened to be true at installation time.
    [[nodiscard]] core::Status bind_existing_transport(std::function<bool()> liveAdmission){
        if(!owner()||committing_||bindingTransport_||!auditionToken_||workerRetired_||transportLease_||
           !liveAdmission||!audition_service_current())
            return audition_failure("AH_PAIR_TRANSPORT_BIND_CONTEXT");
        bindingTransport_=true;
        struct Reset final {bool& flag;~Reset(){flag=false;}} reset{bindingTransport_};
        try{
            liveAdmission_=std::move(liveAdmission);
            if(!live_admission()||(!projection_&&!precommit_current())) {liveAdmission_={};return audition_failure("AH_PAIR_TRANSPORT_ADMISSION");}
            transportLease_=std::make_shared<const int>(0);
            const auto result=selector_.playback_->bind_private_paired_controls(*this);
            if(!result){transportLease_.reset();liveAdmission_={};}
            return result;
        }catch(...){
            transportLease_.reset();liveAdmission_={};
            return audition_failure("AH_PAIR_TRANSPORT_BIND_FAILED");
        }
    }
    // Presentation adapter only. No Main/QML activation in this lot.
    [[nodiscard]] QVariantMap audition_selector_snapshot(bool ownerAllows)const{
        const auto value=make_presentation(ownerAllows);
        return value?value.value()->selector:QVariantMap{};
    }
    [[nodiscard]] core::Status control_audition_for_keys(
        const QString& ownerKey,const QString& sessionKey,AuditionRequest request,bool ownerAllows)
    {
        if(!owner()||committing_||!auditionIdentity_||
           !auditionIdentity_->matches(ownerKey,sessionKey)||!auditionToken_)
            return audition_failure("AH_PAIR_COMMAND_STALE_SESSION");
        // A presentation request may not bypass the worker's semantic
        // consumed-policy checks with an arbitrary SET_POLICY command.
        if(request.action==AuditionAction::SET_POLICY)
            return audition_failure("AH_PAIR_COMMAND_REQUIRES_SEMANTIC_ACTION");
        return control_audition(request,ownerAllows);
    }
    [[nodiscard]] core::Status request_audition_toggle(
        const QString& ownerKey,const QString& sessionKey,const QString& arm,bool ownerAllows)
    {
        using Arm=core::AlternatingLoopClock::Arm;
        AuditionRequest request;
        request.action=AuditionAction::TOGGLE_ARM;
        if(arm==QStringLiteral("with"))request.arm=Arm::with_intervention;
        else if(arm==QStringLiteral("without"))request.arm=Arm::without_intervention;
        else return audition_failure("AH_PAIR_COMMAND_INVALID_ARM");
        return control_audition_for_keys(ownerKey,sessionKey,request,ownerAllows);
    }
    [[nodiscard]] core::Status request_audition_automatic(
        const QString& ownerKey,const QString& sessionKey,bool automatic,bool ownerAllows)
    {
        AuditionRequest request;
        request.action=AuditionAction::SET_AUTOMATIC;
        request.automatic=automatic;
        return control_audition_for_keys(ownerKey,sessionKey,request,ownerAllows);
    }
    [[nodiscard]] core::Status control_audition(AuditionRequest request,bool ownerAllows){
        if(!owner()||committing_||bindingTransport_||precommitChecking_||!auditionToken_||!audition_service_current())
            return audition_failure("AH_PAIR_NO_CURRENT_SESSION");
        if(request.action==AuditionAction::STOP||request.action==AuditionAction::RETIRE)
            return end_audition(ownerAllows);
        if(returnState_==ReturnState::refused||workerRetired_)
            return audition_failure("AH_PAIR_RETIRE_RETRY_REQUIRED");
        if(!audition_context_current(ownerAllows)){
            const auto closed=end_audition(false);
            return closed?audition_failure("AH_PAIR_OWNER_STALE"):closed;
        }
        return auditionPlayback_->control_intervention_if_owned(auditionToken_,request);
    }
    [[nodiscard]] core::Status end_audition(bool ownerAllows=true){
        if(!owner()||committing_||bindingTransport_||precommitChecking_)return audition_failure("AH_PAIR_WRONG_OR_BUSY_OWNER");
        if(!auditionToken_)return core::Status::success();
        // Retirement is always permitted for the exact sink, even when
        // live admission was revoked. Return to the ordinary device is not.
        const bool mayReturn=audition_context_current(ownerAllows);
        if(!mayReturn)auditionPermissionLost_=true;
        bool compared=false;
        if(!projection_&&mayReturn){
            const auto heard=audition_snapshot();
            compared=heard&&heard.value()->with_consumed&&heard.value()->without_consumed;
        }
        const auto retired=retire_audition_only();
        if(!retired){returnState_=ReturnState::refused;return retired;} // keep exact sink
        if(!mayReturn){
            invalidate_precommit();
            previousAudition_.reset();
            clear();(void)resources_.collect();state_=State::stale;
            returnState_=ReturnState::refused;
            return audition_failure("AH_PAIR_RETIRED_WITHOUT_RETURN_OWNER_STALE");
        }
        // O2 Stop retires only the paired sink. Keep the parked epoch
        // until separate acceptance or explicit cancellation/return.
        if(projection_&&previousAudition_)return restore_previous_audition(true);
        if(!projection_){
            // The worker has retired the exact installation. Reobserve its
            // endpoint before preserving a private comparison witness.
            if(compared&&!precommit_current()){
                invalidate_precommit();previousAudition_.reset();clear();
                (void)resources_.collect();state_=State::stale;returnState_=ReturnState::refused;
                return audition_failure("AH_O2_RETIRED_DEVICE_BINDING_REVOKED");
            }
            precommitCompared_=compared;precommitAccepted_=false;if(!compared)invalidate_precommit();
        }
        returnState_=ReturnState::retired;
        return core::Status::success();
    }
    [[nodiscard]] core::Status commit(bool explicitChoice,bool ownerAllows,bool transportIdle){
        const auto fail=[](const char* reason){return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,reason});};
        // Readback may remain valid during a private same-epoch audition exclusion.
        // A commit must not consume the ready candidate while mutation admission is unavailable.
        if(!explicitChoice||previousAudition_||!current(ownerAllows,transportIdle)||
           !fanout_.can_install_full_product_guards())
            return fail("AH_DC_COORDINATOR_COMMIT_REFUSED");
        struct Scope final{bool& flag;explicit Scope(bool& f):flag(f){flag=true;}~Scope(){flag=false;}}
            scope{committing_};
        try{
            const auto result=RpOrdinaryProjectCommit::commit_dc_review(project_,selector_,source_,fanout_,
                *candidate_,*completed_,*projection_,*history_,true,&continuation_);
            clear();(void)resources_.collect();
            state_=result?State::applied:State::failed;
            return result;
        }catch(...){clear();(void)resources_.collect();state_=State::failed;
            return fail("AH_DC_COORDINATOR_COMMIT_FAILED");}
    }
private:
    [[nodiscard]] core::Status install_pair(WindowsPlayback& playback,
        const Candidate::Fanout::OwnerSnapshot& epoch,
        audio::AudioBufferView with,audio::AudioBufferView without,
        std::shared_ptr<const void> withLifetime,std::shared_ptr<const void> withoutLifetime,
        std::optional<core::FrameRange> loop,core::AlternatingLoopClock::Arm initial,
        bool automatic,double commonGain,ah_insight::RunKey run,ah_insight::Id instance){
        struct Scope final{bool& flag;explicit Scope(bool& f):flag(f){flag=true;}~Scope(){flag=false;}}
            scope{committing_};
        auto exclusion=fanout_.hold_private_audition(epoch);
        if(!exclusion)return core::Status::failure(*exclusion.error());
        try{
            struct Held final{
                std::shared_ptr<const void> with,without,exclusion;
            };
            auto held=std::make_shared<const Held>(Held{std::move(withLifetime),std::move(withoutLifetime),
                *exclusion.value()});
            auto installed=playback.prepare_intervention_pair(with,without,held,held,loop,initial,
                automatic,commonGain);
            if(!installed)return core::Status::failure(*installed.error());
            auditionPlayback_=&playback;
            auditionToken_=*installed.value();
            auditionIdentity_=ah_insight::AuditionSelectorIdentity{run,instance,epoch.epoch,auditionToken_};
            auditionPermissionLost_=false;
            returnState_=ReturnState::none;
            return core::Status::success();
        }catch(...){return audition_failure("AH_PAIR_INSTALL_FAILED");}
    }
    void invalidate_precommit()noexcept{
        precommitReadback_.reset();precommitCurrent_={};
        precommitRevoked_=false;
        precommitCompared_=precommitAccepted_=false;
    }
    [[nodiscard]] bool precommit_current()const noexcept{
        if(precommitRevoked_||precommitChecking_||!precommitCurrent_)return false;
        precommitChecking_=true;
        struct Reset final {bool& flag;~Reset(){flag=false;}} reset{precommitChecking_};
        try{if(precommitCurrent_())return true;}catch(...){}
        // A transient observed loss cannot be healed by a later provider
        // PASS on the same comparison witness.
        precommitRevoked_=true;return false;
    }
    [[nodiscard]] core::Status finish_cancel_return(bool ownerAllows){
        invalidate_precommit();
        clear();(void)resources_.collect();state_=State::idle;
        if(!ownerAllows){
            previousAudition_.reset();
            state_=State::stale;returnState_=ReturnState::refused;
            return audition_failure("AH_PAIR_CANCEL_RETURN_OWNER_STALE");
        }
        if(previousAudition_)return restore_previous_audition(true);
        returnState_=ReturnState::retired;
        return core::Status::success();
    }
    [[nodiscard]] bool live_admission()const noexcept{
        try{return liveAdmission_&&liveAdmission_();}catch(...){return false;}
    }
    [[nodiscard]] bool owns_playback(const core::IAudioPlaybackService& service)const noexcept override{
        // During detach the token is still retained, but the worker has
        // already acknowledged retirement. Never accept another service.
        return audition_service_current()&&auditionPlayback_==&service;
    }
    [[nodiscard]] std::weak_ptr<const void> session_liveness()const noexcept override{return transportLease_;}
    [[nodiscard]] core::Result<core::SampleRate> source_rate()const override{
        if(!owner()||!auditionToken_||(projection_&&(!candidate_||!completed_)))
            return core::Result<core::SampleRate>::failure(core::Error{
                core::ErrorCode::InvalidState,"AH_PAIR_SOURCE_RATE_STALE"});
        const auto prepared=selector_.prepared_realization_snapshot();
        if(!prepared)return core::Result<core::SampleRate>::failure(core::Error{
            core::ErrorCode::InvalidState,"AH_PAIR_SOURCE_RATE_MISSING"});
        return core::Result<core::SampleRate>::success(prepared->view().format().sample_rate());
    }
    [[nodiscard]] core::Result<core::PlaybackSnapshot> snapshot()const override{
        const auto native=audition_snapshot();
        if(!native)return core::Result<core::PlaybackSnapshot>::failure(*native.error());
        return core::Result<core::PlaybackSnapshot>::success(native.value()->transport);
    }
    [[nodiscard]] bool navigation_allowed()const override{
        return owner()&&!committing_&&auditionToken_&&!workerRetired_&&returnState_!=ReturnState::refused&&
            audition_context_current(live_admission());
    }
    [[nodiscard]] core::Status command(PairedAuditionTransportPort::Request command)override{
        AuditionRequest request;
        using Action=PairedAuditionTransportPort::Action;
        switch(command.action){
        case Action::play:request.action=AuditionAction::PLAY;break;
        case Action::pause:request.action=AuditionAction::PAUSE;break;
        case Action::stop:request.action=AuditionAction::STOP;break;
        case Action::seek:request.action=AuditionAction::SEEK;request.frame=command.frame;break;
        case Action::set_loop:
            if(!command.loop)return audition_failure("AH_PAIR_LOOP_REQUIRED");
            request.action=AuditionAction::SET_LOOP;request.loop=command.loop;break;
        }
        return control_audition(request,live_admission());
    }
    [[nodiscard]] core::Result<PairedAuditionTransportPort::Presentation>
    make_presentation(bool ownerAllows)const{
        using Result=core::Result<PairedAuditionTransportPort::Presentation>;
        if(!owner()||committing_||!auditionIdentity_||!auditionToken_)
            return Result::failure(core::Error{core::ErrorCode::InvalidState,"AH_PAIR_NO_PRESENTATION_OWNER"});
        const auto snapshot=audition_snapshot();
        if(!snapshot)return Result::failure(*snapshot.error());
        const auto& value=*snapshot.value();
        const bool allowed=returnState_!=ReturnState::refused&&audition_context_current(ownerAllows);
        auto presentation=ah_insight::project_audition_selector(*auditionIdentity_,
            value.transport.state,value.consumed_arm,value.automatic,value.policy_pending,allowed);
        if(!projection_){
            using Arm=core::AlternatingLoopClock::Arm;
            presentation.insert(QStringLiteral("finitePrecommit"),true);
            presentation.insert(QStringLiteral("canMode"),false);
            presentation.insert(QStringLiteral("withConsumed"),value.with_consumed);
            presentation.insert(QStringLiteral("withoutConsumed"),value.without_consumed);
            if(value.selected_finite_arm){
                presentation.insert(QStringLiteral("selectedArm"),*value.selected_finite_arm==Arm::with_intervention?
                    QStringLiteral("with"):QStringLiteral("without"));
                if(value.transport.state==core::PlaybackState::STOPPED)
                    presentation.insert(QStringLiteral("canToggle"),allowed);
            }
        }
        return Result::success(PairedAuditionTransportPort::Presentation{value.transport,std::move(presentation),allowed});
    }
    [[nodiscard]] core::Result<PairedAuditionTransportPort::Presentation> presentation_snapshot()const override{
        return make_presentation(live_admission());
    }
    [[nodiscard]] core::Status request_toggle(const QString& owner,const QString& session,const QString& arm)override{
        return request_audition_toggle(owner,session,arm,live_admission());
    }
    [[nodiscard]] core::Status request_automatic(const QString& owner,const QString& session,bool automatic)override{
        return request_audition_automatic(owner,session,automatic,live_admission());
    }
    [[nodiscard]] bool audition_service_current()const noexcept{
        return auditionPlayback_&&selector_.playback_&&
            project_.playback_==selector_.playback_&&
            selector_.playback_->service_.get()==auditionPlayback_;
    }
    [[nodiscard]] bool audition_context_current(bool ownerAllows)const{
        if(!ownerAllows||auditionPermissionLost_||!audition_service_current())return false;
        if(!projection_){
            // A live policy/protection receipt alone does not establish a
            // healthy installed pair. A DEVICE/decoder failure revokes this
            // qualification installation; Stop/RETIRE remains routable.
            if(!precommit_current()||workerRetired_)return false;
            return static_cast<bool>(audition_snapshot());
        }
        return candidate_&&completed_&&history_&&history_->current()&&
            candidate_->current(selector_,source_,fanout_,*projection_,*completed_,true);
    }
    [[nodiscard]] core::Status retire_audition_only(){
        if(!auditionToken_)return core::Status::success();
        if(!owner()||!audition_service_current())
            return audition_failure("AH_PAIR_RETIRE_SERVICE_OWNER_STALE");
        struct Scope final{bool& flag;explicit Scope(bool& f):flag(f){flag=true;}~Scope(){flag=false;}}
            scope{committing_};
        AuditionRequest request;
        request.action=AuditionAction::RETIRE;
        if(!workerRetired_){
            const auto retired=auditionPlayback_->control_intervention_if_owned(auditionToken_,request);
            if(!retired)return retired; // worker still owns both leases and exclusion
            workerRetired_=true;
        }
        if(transportLease_){
            const auto detached=selector_.playback_->detach_private_paired_controls(*this);
            if(!detached)return detached; // retry detach, never issue stale worker command
        }
        transportLease_.reset();liveAdmission_={};
        workerRetired_=false;
        auditionToken_=0;
        auditionPlayback_=nullptr;
        auditionIdentity_.reset();
        (void)resources_.collect();
        return core::Status::success();
    }
    struct PreviousAudition final {
        AuditionTarget target;
        core::FrameIndex cue;
        std::optional<core::FrameRange> region;
        bool loopEnabled;
        std::weak_ptr<const audio::AudioBuffer> raw;
        std::weak_ptr<const render::RenderResult> prepared;
        std::uint64_t selectorEpoch;
        Candidate::Fanout::OwnerSnapshot owner;
    };
    [[nodiscard]] bool previous_route_current(const PreviousAudition& saved)const
    {
        if(!owner()||!fanout_.can_install_full_product_guards()||
           project_.source_!=&source_||project_.playback_!=selector_.playback_||
           !project_.region_||project_.region_->thread()!=owner_||
           !selector_.playback_||selector_.playback_->terminalGate_||
           selector_.active_target()||selector_.private_transfer_audition_active()||
           !selector_.sourceLoopProvider_||
           project_.region_->region()!=saved.region||
           project_.region_->loop_enabled()!=saved.loopEnabled||
           selector_.sourceLoopProvider_()!=(saved.loopEnabled?saved.region:std::nullopt)||
           selector_.source_derived_cue()!=saved.cue)
            return false;
        const auto epoch=fanout_.current_owner_snapshot();
        const auto raw=selector_.raw_source_snapshot();
        const auto retainedRaw=saved.raw.lock();
        const auto retainedPrepared=saved.prepared.lock();
        const auto sink=selector_.playback_->playback_snapshot();
        return epoch&&epoch->epoch==saved.owner.epoch&&epoch->identity==saved.owner.identity&&
            raw&&retainedRaw&&raw->pcm==retainedRaw&&raw->selector_source_epoch==saved.selectorEpoch&&
            retainedPrepared&&selector_.prepared_realization_snapshot()==retainedPrepared&&
            sink&&sink.value()->state==core::PlaybackState::NO_SOURCE&&
            sink.value()->audibleRealization.phase==core::AudibleHandoffPhase::UNAVAILABLE&&
            !sink.value()->audibleRealization.realizationId;
    }
    static core::Status audition_failure(const char* reason){
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,reason});
    }
    [[nodiscard]] bool owner()const noexcept{
        return QThread::currentThread()==owner_&&project_.thread()==owner_&&
            selector_.thread()==owner_&&source_.thread()==owner_;
    }
    void clear()noexcept{completed_.reset();candidate_.reset();control_.reset();}
    ProjectSessionViewModel& project_;
    Candidate::Selector& selector_;
    const SourceSelectionViewModel& source_;
    const Candidate::Fanout& fanout_;
    RpProductRawSession& resources_;
    Projection* projection_{nullptr};
    History* history_{nullptr};
    Candidate::ContinuationPtr continuation_;
    const QThread* owner_=QThread::currentThread();
    State state_{State::idle};
    bool committing_{};
    bool bindingTransport_{false};
    ReturnState returnState_{ReturnState::none};
    bool returnPermission_{false};
    WindowsPlayback* auditionPlayback_{nullptr};
    std::uint64_t auditionToken_{0};
    bool auditionPermissionLost_{false};
    bool workerRetired_{false};
    std::shared_ptr<const void> transportLease_;
    std::function<bool()> liveAdmission_;
    std::function<bool()> precommitCurrent_;
    std::optional<RpDcO2ReviewReadback> precommitReadback_;
    bool precommitCompared_{false},precommitAccepted_{false};
    mutable bool precommitRevoked_{false},precommitChecking_{false};
    std::optional<ah_insight::AuditionSelectorIdentity> auditionIdentity_;
    std::optional<PreviousAudition> previousAudition_;
    std::optional<Candidate> candidate_;
    std::optional<Candidate::Materialization> completed_;
    std::shared_ptr<std::atomic<bool>> control_;
    std::future<std::optional<Candidate::Materialization>> future_;
};

} // namespace rgsml::app::internal
