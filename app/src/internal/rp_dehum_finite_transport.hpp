#pragma once
#include "rp_dehum_ap2_coordinator.hpp"
#include "ah_audition_selector_projection.hpp"
#include "rp_paired_source_crop.hpp"
#include "../playback_transport_view_model.hpp"
#include <rgsml/platform/windows/windows_audio_playback_service.hpp>
#include <QPointer>

namespace rgsml::app::internal {
// Private finite/protected-loop A/B transaction over the EXISTING paired service.
// Service template permits deterministic native fixtures; the Product
// specialization uses the actual Windows service owned by the selector.
// Explicit private GUI binding only; no Product registration, automatic parking, SRC admission or consent.
template<class Service>
class RpDehumFiniteTransport final : private PairedAuditionTransportPort {
public:
    using AP2=RpDehumAP2Coordinator;
    using Binding=AP2::TransportBinding;
    using Request=platform::windows::InterventionTransportRequest;
    using Action=platform::windows::InterventionTransportAction;
    using Snapshot=platform::windows::InterventionTransportSnapshot;
    using Device=platform::windows::InterventionDeviceBinding;
    using Arm=core::AlternatingLoopClock::Arm;
    using Admission=std::function<bool(const Binding&)>;
    using Protection=std::function<bool(const Binding&,const Device&)>;
    using Port=PairedAuditionTransportPort;
    explicit RpDehumFiniteTransport(AP2& ap):ap_(&ap),apLifetime_(ap.transportOwnerLifetime_){}
    RpDehumFiniteTransport(const RpDehumFiniteTransport&)=delete;
    RpDehumFiniteTransport& operator=(const RpDehumFiniteTransport&)=delete;
    ~RpDehumFiniteTransport(){if(owner()&&token_)(void)retire_locked();}
    [[nodiscard]] bool active()const noexcept{return token_!=0;}
    // An observed loss is sticky for this installation, even if a provider
    // returns true later. Explicit retirement may retry a failed clear.
    [[nodiscard]] bool revoked()const noexcept{return revoked_;}
    [[nodiscard]] core::Status begin(const AP2::Offer& offer,bool explicitChoice,
        Admission admission,Protection protection){
        return begin_mode(offer,explicitChoice,std::move(admission),std::move(protection),false);
    }
    // Full zero-local AP2 listening crop, starting A then alternating.
    // The existing engine owns the consumed-frame policy and wrap clock.
    [[nodiscard]] core::Status begin_loop(const AP2::Offer& offer,bool explicitChoice,
        Admission admission,Protection protection){
        return begin_mode(offer,explicitChoice,std::move(admission),std::move(protection),true);
    }
private:
    [[nodiscard]] core::Status begin_mode(const AP2::Offer& offer,bool explicitChoice,
        Admission admission,Protection protection,bool protectedLoop){
        if(!owner()||checking_||active()||!explicitChoice||!admission||!protection||apLifetime_.expired())
            return fail("AH_DEHUM_FINITE_ADMISSION_REFUSED");
        Scope scope{checking_};
        reset();revoked_=false;loopMode_=protectedLoop;
        try{
            const auto pinned=ap_->pin_transport_input(offer);
            if(!pinned)return fail("AH_DEHUM_FINITE_OFFER_STALE");
            playback_=ap_->selector_.playback_;
            if(!playback_)return reject("AH_DEHUM_FINITE_NO_OWNER");
            service_=dynamic_cast<Service*>(playback_->service_.get());
            input_.emplace(*pinned);
            admission_=std::move(admission);protection_=std::move(protection);
            const auto& binding=input_->binding();
            if(!context_current()||!admission_(binding)||!context_current())
                return reject("AH_DEHUM_FINITE_POLICY_REFUSED");
            const auto empty=service_->snapshot();
            if(!empty||empty.value()->state!=core::PlaybackState::NO_SOURCE||
               empty.value()->duration||empty.value()->audibleRealization.realizationId)
                return reject("AH_DEHUM_FINITE_NOT_PARKED");
            const auto epoch=ap_->fanout_.current_owner_snapshot();
            if(!epoch||epoch->epoch!=binding.source.owner_epoch||
               epoch->identity.source_generation!=binding.source.source_generation)
                return reject("AH_DEHUM_FINITE_SOURCE_STALE");
            const auto exclusion=ap_->fanout_.hold_private_audition(*epoch);
            if(!exclusion||!context_current())return reject("AH_DEHUM_FINITE_EXCLUSION_REFUSED");
            struct Held final {std::shared_ptr<const void> pcm,exclusion;};
            auto held=std::make_shared<const Held>(Held{input_->lifetime(),*exclusion.value()});
            exclusion_=*exclusion.value();
            if(loopMode_)loop_=input_->without_intervention().absolute_range();
            const auto installed=service_->prepare_intervention_pair(
                input_->with_intervention(),input_->without_intervention(),held,held,
                loop_,Arm::without_intervention,loopMode_,input_->transport_gain(),loopMode_);
            if(!installed||!*installed.value())return reject("AH_DEHUM_FINITE_INSTALL_REFUSED");
            token_=*installed.value();
            const auto first=readback();
            if(!first||first->transport.state!=core::PlaybackState::STOPPED||
               first->transport.position.value()!=0||first->automatic!=loopMode_||(!loopMode_&&first->selected_finite_arm!=Arm::without_intervention))
                return reject("AH_DEHUM_FINITE_STOPPED_READBACK_REFUSED");
            device_=loopMode_?first->protected_loop_device:first->finite_device;
            const auto exact=revalidate();
            if(!exact||exact->transport.state!=core::PlaybackState::STOPPED||
               exact->transport.position.value()!=0||exact->automatic!=loopMode_||(!loopMode_&&exact->selected_finite_arm!=Arm::without_intervention))
                return reject("AH_DEHUM_FINITE_DEVICE_PROTECTION_REFUSED");
            return core::Status::success(); // installed STOPPED; not heard
        }catch(...){return reject("AH_DEHUM_FINITE_EXCEPTION");}
    }
public:
    // Explicit attachment after an admitted stopped loop. No GUI can
    // manufacture this session or select a PCM pair by opaque keys.
    [[nodiscard]] core::Status bind_loop_controls(){
        if(!owner()||checking_||binding_||sessionLease_||!loopMode_)
            return fail("AH_DEHUM_GUI_BIND_REFUSED");
        const auto initial=poll();
        if(!initial||initial->transport.state!=core::PlaybackState::STOPPED||
           initial->transport.position.value()!=0)
            return fail("AH_DEHUM_GUI_BIND_REQUIRES_STOPPED_ORIGIN");
        Scope scope{binding_};
        try{
            sessionLease_=std::make_shared<const int>(0);
            const auto result=playback_->bind_private_paired_controls(*this);
            if(!result||revoked_||workerRetired_){
                if(playback_&&playback_->pairGate_!=this)sessionLease_.reset();
                return reject("AH_DEHUM_GUI_BIND_FAILED");
            }
            return core::Status::success();
        }catch(...){return reject("AH_DEHUM_GUI_BIND_EXCEPTION");}
    }
    // Pure SOURCE display projection; raw device snapshot remains local.
    // The full source starts at zero; crop is half-open and immutable.
    [[nodiscard]] static std::optional<core::PlaybackSnapshot> project_source(
        core::PlaybackSnapshot local,core::FrameRange crop,core::FrameRange source){
        const auto mapping=RpPairedSourceCrop::make(crop,source);
        return mapping?mapping->project(std::move(local)):std::nullopt;
    }
    // Owner must drive this readback/poll for any future live registration.
    // No implicit replay, and no fabricated consumed-frame evidence.
    [[nodiscard]] std::optional<Snapshot> poll(){
        if(!owner()||checking_||!active()||revoked_)return {};
        Scope scope{checking_};
        try{if(auto exact=revalidate())return exact;}catch(...){}
        (void)reject("AH_DEHUM_FINITE_REVOKED");return {};
    }
    [[nodiscard]] core::Status command(Request request){
        if(!owner()||checking_||binding_||!active()||revoked_)return fail("AH_DEHUM_FINITE_COMMAND_REFUSED");
        Scope scope{checking_};
        try{
            const auto before=revalidate();
            if(!before)return reject("AH_DEHUM_FINITE_COMMAND_STALE");
            switch(request.action){
            case Action::PLAY:case Action::PAUSE:case Action::STOP:break;
            case Action::SEEK:
                if(!loopMode_||!loop_||request.frame<loop_->begin()||request.frame>=loop_->end())
                    return fail("AH_DEHUM_LOOP_SEEK_OUTSIDE_CROP");
                break;
            case Action::SET_AUTOMATIC:
                if(!loopMode_||!before->consumed_arm||before->policy_pending||
                   (before->transport.state!=core::PlaybackState::PLAYING&&
                    before->transport.state!=core::PlaybackState::PAUSED))
                    return fail("AH_DEHUM_LOOP_MODE_REQUIRES_CONSUMED_ARM");
                break;
            case Action::TOGGLE_ARM:
                if(request.arm!=Arm::with_intervention&&request.arm!=Arm::without_intervention)
                    return fail("AH_DEHUM_PAIR_INVALID_ARM");
                if(loopMode_){
                    if(!before->consumed_arm||before->policy_pending||before->automatic||
                       (before->transport.state!=core::PlaybackState::PLAYING&&
                        before->transport.state!=core::PlaybackState::PAUSED)||
                       request.arm==*before->consumed_arm)
                        return fail("AH_DEHUM_LOOP_TOGGLE_REQUIRES_MANUAL_CONSUMED_ARM");
                }else if(before->transport.state!=core::PlaybackState::STOPPED||
                         request.arm==before->selected_finite_arm)
                    return fail("AH_DEHUM_FINITE_TOGGLE_REQUIRES_STOPPED");
                break;
            default:return fail("AH_DEHUM_FINITE_COMMAND_NOT_ADMITTED");
            }
            const auto result=service_->control_intervention_if_owned(token_,request);
            if(!result||!revalidate())return reject("AH_DEHUM_FINITE_COMMAND_FAILED");
            return core::Status::success();
        }catch(...){return reject("AH_DEHUM_FINITE_COMMAND_EXCEPTION");}
    }
    [[nodiscard]] core::Status retire(){
        if(!owner())return fail("AH_DEHUM_FINITE_WRONG_OWNER");
        if(checking_||binding_){revoked_=true;return fail("AH_DEHUM_FINITE_REENTRANT_REVOCATION");}
        Scope scope{checking_};
        return retire_locked();
    }
private:
    struct Scope final{bool& flag;explicit Scope(bool& f):flag(f){flag=true;}~Scope(){flag=false;}};
    AP2* ap_;
    std::weak_ptr<const void> apLifetime_;
    const QThread* owner_=QThread::currentThread();
    QPointer<PlaybackTransportViewModel> playback_;
    Service* service_{nullptr};
    std::optional<AP2::TransportInput> input_;
    std::optional<Device> device_;
    std::shared_ptr<const void> exclusion_,sessionLease_;
    bool binding_{false},workerRetired_{false};
    std::optional<core::FrameRange> loop_;
    bool loopMode_{false};
    Admission admission_;
    Protection protection_;
    std::uint64_t token_{0};
    bool checking_{false},revoked_{false};
    [[nodiscard]] bool owner()const noexcept{return QThread::currentThread()==owner_;}
    [[nodiscard]] static core::Status fail(const char* why){
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,why});
    }
    [[nodiscard]] bool service_current()const noexcept{
        return owner()&&playback_&&playback_->thread()==owner_&&service_&&
            playback_->service_.get()==service_;
    }
    [[nodiscard]] bool route_current()const{
        return !revoked_&&service_current()&&!apLifetime_.expired()&&input_&&ap_->owner()&&
            ap_->selector_.playback_==playback_.data()&&!ap_->selector_.active_target()&&
            !ap_->selector_.private_transfer_audition_active()&&!playback_->terminalGate_&&
            (!playback_->pairGate_||(sessionLease_&&playback_->pairGate_==this))&&
            !playback_->sourceDerivedActive_&&!workerRetired_;
    }
    [[nodiscard]] bool context_current()const{
        if(!route_current()||!ap_->transport_input_current(*input_)||!route_current())return false;
        const auto now=ap_->fanout_.current_owner_snapshot();
        return now&&now->epoch==input_->binding().source.owner_epoch&&
            now->identity.source_generation==input_->binding().source.source_generation;
    }
    [[nodiscard]] std::optional<Snapshot> readback()const{
        if(!active()||!service_current()||!input_)return {};
        const auto read=service_->intervention_snapshot_if_owned(token_);
        if(!read)return {};
        const auto& s=*read.value();
        const auto& d=loopMode_?s.protected_loop_device:s.finite_device;
        const auto& id=*input_->binding().review.monitoring;
        const auto length=input_->without_intervention().frame_count();
        if(!d||!d->well_formed()||d->installation!=token_||
           d->common_gain!=input_->transport_gain()||d->channels!=static_cast<int>(id.channels)||
           d->device_rate_hz!=static_cast<int>(id.native_rate)||
           (device_&&*device_!=*d)||s.transport.loop!=loop_||
           (loopMode_?(s.finite_device.has_value()||s.selected_finite_arm.has_value()||
                s.with_consumed||s.without_consumed):
                (s.protected_loop_device.has_value()||s.automatic||!s.selected_finite_arm))||
           s.transport.state==core::PlaybackState::NO_SOURCE||
           !s.transport.duration||*s.transport.duration!=length||
           s.transport.position.value()<0||s.transport.position.value()>length.value()||
           s.transport.audibleRealization.phase!=core::AudibleHandoffPhase::UNAVAILABLE||
           s.transport.audibleRealization.realizationId||
           (s.consumed_arm&&*s.consumed_arm!=Arm::with_intervention&&
            *s.consumed_arm!=Arm::without_intervention))return {};
        return s;
    }
    [[nodiscard]] std::optional<Snapshot> revalidate()const{
        if(!device_||!context_current()||!readback()||
           !admission_(input_->binding())||!context_current()||!readback()||
           !protection_(input_->binding(),*device_)||!context_current())return {};
        return readback();
    }
    // The const GUI readback is an owner-thread observation which may
    // synchronously revoke and stop an invalid installation. No worker
    // calls into this object; its concrete owner always has mutable storage.
    [[nodiscard]] std::optional<Snapshot> gui_readback()const{
        if(!owner()||!sessionLease_)return {};
        return const_cast<RpDehumFiniteTransport*>(this)->poll();
    }
    [[nodiscard]] bool owns_playback(const core::IAudioPlaybackService& service)const noexcept override{
        return active()&&service_current()&&service_==&service;
    }
    [[nodiscard]] std::weak_ptr<const void> session_liveness()const noexcept override{return sessionLease_;}
    [[nodiscard]] core::Result<core::SampleRate> source_rate()const override{
        using R=core::Result<core::SampleRate>;
        if(!owner()||!input_||!sessionLease_||revoked_)
            return R::failure(core::Error{core::ErrorCode::InvalidState,"AH_DEHUM_GUI_RATE_STALE"});
        return R::success(input_->without_intervention().format().sample_rate());
    }
    [[nodiscard]] core::Result<core::PlaybackSnapshot> installation_snapshot()const override{
        using R=core::Result<core::PlaybackSnapshot>;
        const auto raw=gui_readback();
        if(!raw)return R::failure(core::Error{core::ErrorCode::InvalidState,"AH_DEHUM_GUI_INSTALL_STALE"});
        return R::success(raw->transport);
    }
    [[nodiscard]] core::Result<core::PlaybackSnapshot> snapshot()const override{
        using R=core::Result<core::PlaybackSnapshot>;
        const auto raw=gui_readback();
        const auto mapped=raw&&input_?project_source(raw->transport,input_->native_crop(),
            input_->binding().source.source_range):std::nullopt;
        if(!mapped)return R::failure(core::Error{core::ErrorCode::InvalidState,"AH_DEHUM_GUI_SOURCE_STALE"});
        return R::success(*mapped);
    }
    [[nodiscard]] bool navigation_allowed()const override{return bool(gui_readback());}
    [[nodiscard]] ah_insight::AuditionSelectorIdentity gui_identity()const{
        if(!input_||!token_)return {};
        const auto& b=input_->binding();
        return {{b.source.source_generation,b.review.revision},
            static_cast<std::uint64_t>(b.review.ordinal)+1U,b.source.owner_epoch,token_};
    }
    [[nodiscard]] QString gui_owner_key()const{
        return QStringLiteral("dehum/")+gui_identity().owner_key();
    }
    [[nodiscard]] bool gui_matches(const QString& ownerKey,const QString& sessionKey)const{
        return owner()&&!binding_&&sessionLease_&&gui_identity().valid()&&
            ownerKey==gui_owner_key()&&sessionKey==gui_identity().session_key();
    }
    [[nodiscard]] core::Result<Port::Presentation> presentation_snapshot()const override{
        using R=core::Result<Port::Presentation>;
        const auto raw=gui_readback();
        const auto mapped=raw&&input_?project_source(raw->transport,input_->native_crop(),
            input_->binding().source.source_range):std::nullopt;
        if(!mapped)return R::failure(core::Error{core::ErrorCode::InvalidState,"AH_DEHUM_GUI_PRESENTATION_STALE"});
        auto selector=ah_insight::project_audition_selector(gui_identity(),raw->transport.state,
            raw->consumed_arm,raw->automatic,raw->policy_pending,true);
        selector.insert(QStringLiteral("ownerKey"),gui_owner_key());
        return R::success(Port::Presentation{*mapped,std::move(selector),true});
    }
    [[nodiscard]] core::Status command(Port::Request request)override{
        if(request.action==Port::Action::stop)return retire();
        if(!owner()||!sessionLease_||!input_)return fail("AH_DEHUM_GUI_COMMAND_STALE");
        Request native;
        switch(request.action){
        case Port::Action::play:native.action=Action::PLAY;break;
        case Port::Action::pause:native.action=Action::PAUSE;break;
        case Port::Action::seek:{
            const auto mapping=RpPairedSourceCrop::make(input_->native_crop(),input_->binding().source.source_range);
            const auto local=mapping?mapping->local_seek(request.frame):std::nullopt;
            if(!local)return fail("AH_DEHUM_GUI_SEEK_OUTSIDE_CROP");
            native.action=Action::SEEK;native.frame=*local;break;
        }
        case Port::Action::set_loop:return fail("AH_DEHUM_GUI_CROP_IMMUTABLE");
        case Port::Action::stop:return fail("AH_DEHUM_GUI_STOP_UNREACHABLE");
        }
        return command(native);
    }
    [[nodiscard]] core::Status request_toggle(const QString& ownerKey,const QString& sessionKey,const QString& arm)override{
        if(!gui_matches(ownerKey,sessionKey))return fail("AH_DEHUM_GUI_KEYS_STALE");
        Request native;native.action=Action::TOGGLE_ARM;
        if(arm==QStringLiteral("with"))native.arm=Arm::with_intervention;
        else if(arm==QStringLiteral("without"))native.arm=Arm::without_intervention;
        else return fail("AH_DEHUM_GUI_ARM_INVALID");
        return command(native);
    }
    [[nodiscard]] core::Status request_automatic(const QString& ownerKey,const QString& sessionKey,bool automatic)override{
        if(!gui_matches(ownerKey,sessionKey))return fail("AH_DEHUM_GUI_KEYS_STALE");
        Request native;native.action=Action::SET_AUTOMATIC;native.automatic=automatic;
        return command(native);
    }
    void reset()noexcept{
        input_.reset();device_.reset();loop_.reset();loopMode_=false;admission_={};protection_={};
        exclusion_.reset();sessionLease_.reset();workerRetired_=false;
        service_=nullptr;playback_.clear();token_=0;
    }
    [[nodiscard]] core::Status retire_locked(){
        revoked_=true;
        if(!active()){reset();return core::Status::success();}
        if(!service_current())return fail("AH_DEHUM_FINITE_RETIRE_OWNER_LOST");
        try{
            if(!workerRetired_){
                Request request;request.action=Action::RETIRE;
                const auto result=service_->control_intervention_if_owned(token_,request);
                if(!result)return result; // retain exact worker owners until real retirement
                workerRetired_=true;
            }
            // Refresh cannot detach its own port. Keep token, gate and
            // exclusion until the explicit Stop/retry detaches the retired sink.
            if(playback_->pairGate_==this){
                const auto detached=playback_->detach_private_paired_controls(*this);
                if(!detached)return detached;
            }
            reset();return core::Status::success();
        }catch(...){return fail("AH_DEHUM_FINITE_RETIRE_EXCEPTION");}
    }
    [[nodiscard]] core::Status reject(const char* why){
        (void)retire_locked();return fail(why);
    }
};
using RpDehumWindowsFiniteTransport=RpDehumFiniteTransport<platform::windows::WindowsAudioPlaybackService>;
} // namespace rgsml::app::internal
