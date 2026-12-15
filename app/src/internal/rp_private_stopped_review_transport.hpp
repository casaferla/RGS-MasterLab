#pragma once
#include "rp_private_serial_closure.hpp"
#include "rp_private_review_active_postcondition.hpp"
#include <type_traits>

namespace rgsml::app::internal {
// Development-only stopped-installation protocol, qualified against an
// isolated fixture implementing the existing paired service contract.
// No Product registration or real Windows endpoint admission in this
// increment. Explicit isolated command qualification only; no GUI or consent port.
template<class Service>
class RpPrivateStoppedReviewTransport final {
    static_assert(!std::is_same_v<Service,platform::windows::WindowsAudioPlaybackService>,
        "Actual Windows endpoint admission is a separate qualification");
public:
    using Chain=RpPrivateSerialClosure;
    using Input=RpPrivateReviewTransportInput;
    using Binding=Input::Binding;
    using Device=platform::windows::InterventionDeviceBinding;
    using Snapshot=platform::windows::InterventionTransportSnapshot;
    using Request=platform::windows::InterventionTransportRequest;
    using Action=platform::windows::InterventionTransportAction;
    using Protection=std::function<bool(const Binding&,const Device&)>;
    using CommandAuthority=std::function<bool(const Binding&,const Device&)>;
    RpPrivateStoppedReviewTransport(Chain& chain,std::shared_ptr<Service> isolatedService)
        :chain_(&chain),chainLifetime_(chain.review_transport_owner_lifetime()),service_(std::move(isolatedService)){}
    RpPrivateStoppedReviewTransport(const RpPrivateStoppedReviewTransport&)=delete;
    RpPrivateStoppedReviewTransport& operator=(const RpPrivateStoppedReviewTransport&)=delete;
    ~RpPrivateStoppedReviewTransport(){if(owner()&&active())(void)retire();}
    [[nodiscard]] bool active()const noexcept{return token_!=0;}
    [[nodiscard]] bool revoked()const noexcept{return revoked_;}
    [[nodiscard]] core::Status begin(const Chain::DownstreamTap& tap,
        std::shared_ptr<const Input> input,bool explicitChoice,bool loopMode,Protection protection)
    {
        if(!owner()||checking_||active()||!service_||chainLifetime_.expired()||
           !explicitChoice||!input||!protection)return fail("AH_PRIVATE_STOPPED_ADMISSION_REFUSED");
        Scope guard{checking_};
        revoked_=false;
        try{
            if(!chain_->review_transport_current(tap,input))return fail("AH_PRIVATE_STOPPED_INPUT_STALE");
            const auto before=service_->snapshot();
            if(!before||before.value()->state!=core::PlaybackState::NO_SOURCE||
               before.value()->duration||before.value()->loop||before.value()->audibleRealization.realizationId||
               before.value()->audibleRealization.phase!=core::AudibleHandoffPhase::UNAVAILABLE)
                return fail("AH_PRIVATE_STOPPED_NOT_PARKED");
            tap_.emplace(tap);input_=std::move(input);protection_=std::move(protection);loopMode_=loopMode;
            const auto views=input_->views();
            if(!views||!context_current())return reject("AH_PRIVATE_STOPPED_VIEWS_STALE");
            const auto exclusion=chain_->hold_review_transport_exclusion(*tap_,input_);
            if(!exclusion||!context_current())return reject("AH_PRIVATE_STOPPED_EXCLUSION_REFUSED");
            held_=std::make_shared<const Held>(Held{input_,exclusion});
            const auto loop=loopMode_?std::optional<core::FrameRange>{input_->binding().receipt.geometry.local}:std::nullopt;
            const auto installed=service_->prepare_intervention_pair(views->with_intervention,
                views->without_intervention,held_,held_,loop,core::AlternatingLoopClock::Arm::without_intervention,
                loopMode_,views->common_gain,loopMode_);
            if(!installed||!*installed.value())return reject("AH_PRIVATE_STOPPED_INSTALL_REFUSED");
            token_=*installed.value();
            const auto first=readback();
            if(!first)return reject("AH_PRIVATE_STOPPED_READBACK_REFUSED");
            device_=loopMode_?first->protected_loop_device:first->finite_device;
            if(!revalidate())return reject("AH_PRIVATE_STOPPED_PROTECTION_REFUSED");
            return core::Status::success();
        }catch(...){return reject("AH_PRIVATE_STOPPED_EXCEPTION");}
    }
    // A stopped install alone cannot issue commands. The independently
    // supplied simulation authority is bound to the exact installation.
    [[nodiscard]] core::Status admit_simulated_commands(bool explicitChoice,CommandAuthority authority){
        if(!owner()||checking_||!active()||revoked_||commandAuthority_||!explicitChoice||!authority)
            return fail("AH_PRIVATE_COMMAND_ADMISSION_REFUSED");
        Scope guard{checking_};
        try{
            if(!revalidate())return reject("AH_PRIVATE_COMMAND_STALE");
            if(!authority(input_->binding(),*device_)){
                if(revoked_)return reject("AH_PRIVATE_COMMAND_REVOKED");
                return fail("AH_PRIVATE_COMMAND_AUTHORITY_REFUSED");
            }
            if(!revalidate())return reject("AH_PRIVATE_COMMAND_STALE");
            commandAuthority_=std::move(authority);
            if(!revalidate())return reject("AH_PRIVATE_COMMAND_AUTHORITY_LOST");
            return core::Status::success();
        }catch(...){return reject("AH_PRIVATE_COMMAND_ADMISSION_EXCEPTION");}
    }
    [[nodiscard]] std::optional<Snapshot> poll(){
        if(!owner()||checking_||!active()||revoked_)return {};
        Scope guard{checking_};
        try{if(auto value=revalidate())return value;}catch(...){}
        (void)reject("AH_PRIVATE_STOPPED_REVOKED");return {};
    }
    [[nodiscard]] core::Status command(Request request){
        if(!owner()||checking_||!active()||revoked_||!commandAuthority_)
            return fail("AH_PRIVATE_COMMAND_NOT_ADMITTED");
        Scope guard{checking_};
        try{
            const auto before=revalidate();
            if(!before)return reject("AH_PRIVATE_COMMAND_STALE");
            if(!rp_private_review_command_allowed(*before,request,loopMode_))
                return fail("AH_PRIVATE_COMMAND_OUTSIDE_POLICY");
            const auto sent=service_->control_intervention_if_owned(token_,request);
            if(!sent)return reject("AH_PRIVATE_COMMAND_SERVICE_REFUSED");
            const auto after=revalidate();
            if(!after||!rp_private_review_command_postcondition(*before,*after,request,loopMode_))
                return reject("AH_PRIVATE_COMMAND_READBACK_REFUSED");
            return core::Status::success();
        }catch(...){return reject("AH_PRIVATE_COMMAND_EXCEPTION");}
    }
    [[nodiscard]] core::Status retire(){
        if(!owner())return fail("AH_PRIVATE_STOPPED_WRONG_OWNER");
        if(checking_){revoked_=true;return fail("AH_PRIVATE_STOPPED_REENTRANT_RETIRE");}
        Scope guard{checking_};return retire_locked();
    }
private:
    struct Scope final{bool& flag;explicit Scope(bool& f):flag(f){flag=true;}~Scope(){flag=false;}};
    struct Held final{std::shared_ptr<const Input> input;std::shared_ptr<const void> exclusion;};
    Chain* const chain_;
    const std::weak_ptr<const void> chainLifetime_;
    const std::shared_ptr<Service> service_;
    const std::thread::id owner_=std::this_thread::get_id();
    std::optional<Chain::DownstreamTap> tap_;
    std::shared_ptr<const Input> input_;
    std::shared_ptr<const Held> held_;
    std::optional<Device> device_;
    Protection protection_;
    CommandAuthority commandAuthority_;
    std::uint64_t token_{0};
    bool loopMode_{false},checking_{false},revoked_{false};
    [[nodiscard]] bool owner()const noexcept{return std::this_thread::get_id()==owner_;}
    [[nodiscard]] static core::Status fail(const char* why){
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,why});
    }
    [[nodiscard]] bool context_current()const{
        return owner()&&!revoked_&&!chainLifetime_.expired()&&input_&&tap_&&
            chain_->review_transport_current(*tap_,input_)&&!revoked_;
    }
    [[nodiscard]] std::optional<Snapshot> readback()const{
        if(!active()||!input_)return {};
        const auto snapshot=service_->intervention_snapshot_if_owned(token_);
        if(!snapshot||!(commandAuthority_?
            rp_private_review_active_readback(input_->binding(),token_,*snapshot.value(),loopMode_):
            rp_private_review_stopped_readback(input_->binding(),token_,*snapshot.value(),loopMode_)))
            return {};
        const auto& d=loopMode_?snapshot.value()->protected_loop_device:snapshot.value()->finite_device;
        if(device_&&d!=device_)return {};
        return *snapshot.value();
    }
    [[nodiscard]] std::optional<Snapshot> revalidate()const{
        if(!device_||!context_current()||!readback()||
           !protection_(input_->binding(),*device_)||!context_current()||
           (commandAuthority_&&!commandAuthority_(input_->binding(),*device_))||!context_current())return {};
        return readback();
    }
    [[nodiscard]] core::Status retire_locked(){
        revoked_=true;
        try{
            if(active()){
                Request request;request.action=Action::RETIRE;
                const auto result=service_->control_intervention_if_owned(token_,request);
                if(!result)return result; // keep exact token, PCM and exclusion for retry
            }
            if(!chainLifetime_.expired()&&input_)chain_->retire_review_transport_if_current(input_);
            token_=0;device_.reset();held_.reset();input_.reset();tap_.reset();protection_={};commandAuthority_={};loopMode_=false;
            return core::Status::success();
        }catch(...){return fail("AH_PRIVATE_STOPPED_RETIRE_EXCEPTION");}
    }
    [[nodiscard]] core::Status reject(const char* why){
        (void)retire_locked();return fail(why);
    }
};
}
