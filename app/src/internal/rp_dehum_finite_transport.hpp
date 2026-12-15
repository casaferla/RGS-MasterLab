#pragma once
#include "rp_dehum_ap2_coordinator.hpp"
#include "../playback_transport_view_model.hpp"
#include <rgsml/platform/windows/windows_audio_playback_service.hpp>
#include <QPointer>

namespace rgsml::app::internal {
// Private finite/protected-loop A/B transaction over the EXISTING paired service.
// Service template permits deterministic native fixtures; the Product
// specialization uses the actual Windows service owned by the selector.
// No GUI registration, automatic parking, SRC admission or consent.
template<class Service>
class RpDehumFiniteTransport final {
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
    // Owner must drive this readback/poll for any future live registration.
    // No implicit replay, and no fabricated consumed-frame evidence.
    [[nodiscard]] std::optional<Snapshot> poll(){
        if(!owner()||checking_||!active()||revoked_)return {};
        Scope scope{checking_};
        try{if(auto exact=revalidate())return exact;}catch(...){}
        (void)reject("AH_DEHUM_FINITE_REVOKED");return {};
    }
    [[nodiscard]] core::Status command(Request request){
        if(!owner()||checking_||!active()||revoked_)return fail("AH_DEHUM_FINITE_COMMAND_REFUSED");
        Scope scope{checking_};
        try{
            const auto before=revalidate();
            if(!before)return reject("AH_DEHUM_FINITE_COMMAND_STALE");
            switch(request.action){
            case Action::PLAY:case Action::PAUSE:case Action::STOP:break;
            case Action::SET_AUTOMATIC:
                if(!loopMode_||!before->consumed_arm||before->policy_pending)
                    return fail("AH_DEHUM_LOOP_MODE_REQUIRES_CONSUMED_ARM");
                break;
            case Action::TOGGLE_ARM:
                if(request.arm!=Arm::with_intervention&&request.arm!=Arm::without_intervention)
                    return fail("AH_DEHUM_PAIR_INVALID_ARM");
                if(loopMode_){
                    if(!before->consumed_arm||before->policy_pending||before->automatic||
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
        if(checking_){revoked_=true;return fail("AH_DEHUM_FINITE_REENTRANT_REVOCATION");}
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
            !playback_->pairGate_&&!playback_->sourceDerivedActive_;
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
           s.transport.audibleRealization.realizationId)return {};
        return s;
    }
    [[nodiscard]] std::optional<Snapshot> revalidate()const{
        if(!device_||!context_current()||!readback()||
           !admission_(input_->binding())||!context_current()||!readback()||
           !protection_(input_->binding(),*device_)||!context_current())return {};
        return readback();
    }
    void reset()noexcept{
        input_.reset();device_.reset();loop_.reset();loopMode_=false;admission_={};protection_={};
        service_=nullptr;playback_.clear();token_=0;
    }
    [[nodiscard]] core::Status retire_locked(){
        revoked_=true;
        if(!active()){reset();return core::Status::success();}
        if(!service_current())return fail("AH_DEHUM_FINITE_RETIRE_OWNER_LOST");
        try{
            Request request;request.action=Action::RETIRE;
            const auto result=service_->control_intervention_if_owned(token_,request);
            if(!result)return result; // keep token, PCM and exclusion until real retirement
            reset();return core::Status::success();
        }catch(...){return fail("AH_DEHUM_FINITE_RETIRE_EXCEPTION");}
    }
    [[nodiscard]] core::Status reject(const char* why){
        (void)retire_locked();return fail(why);
    }
};
using RpDehumWindowsFiniteTransport=RpDehumFiniteTransport<platform::windows::WindowsAudioPlaybackService>;
} // namespace rgsml::app::internal
