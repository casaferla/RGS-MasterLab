#pragma once
#include "rp_private_windows_review_preflight.hpp"
#include "rp_private_review_stopped_readback.hpp"
#include <functional>
#include <thread>

namespace rgsml::app::internal {
// Private Qt-owned STOPPED installation or separately admitted active
// laboratory installation. No GUI registration, physical output, consent
// or promotion API. Caller retains this owner
// until exact worker retirement succeeds.
class RpPrivateWindowsStoppedReview final {
public:
    using Probe=RpPrivateWindowsReviewPreflight;
    using Chain=Probe::Chain;
    using Input=Probe::Input;
    using Mode=Probe::Mode;
    using Snapshot=platform::windows::InterventionTransportSnapshot;
    using Device=platform::windows::InterventionDeviceBinding;
    using EndpointPlan=platform::windows::InterventionStoppedEndpointPlan;
    using Admission=std::function<bool(const Probe::Receipt&)>;
    using EndpointAdmission=std::function<bool(const Input::Binding&,const EndpointPlan&)>;
    using Protection=std::function<bool(const Input::Binding&,const Device&)>;
    using QualificationPermit=platform::windows::internal::StoppedPairQualification;
    using Command=platform::windows::InterventionTransportRequest;
    using CommandAdmission=std::function<bool(const Input::Binding&,const Device&,const Command&)>;
    explicit RpPrivateWindowsStoppedReview(Chain& chain)
        :chain_(&chain),chainLifetime_(chain.review_transport_owner_lifetime()){}
    RpPrivateWindowsStoppedReview(const RpPrivateWindowsStoppedReview&)=delete;
    RpPrivateWindowsStoppedReview& operator=(const RpPrivateWindowsStoppedReview&)=delete;
    ~RpPrivateWindowsStoppedReview(){if(owner()&&active())(void)retire();}
    [[nodiscard]] bool active()const noexcept{return token_!=0;}
    [[nodiscard]] bool revoked()const noexcept{return revoked_;}
    [[nodiscard]] core::Status begin(const Chain::DownstreamTap& tap,
        std::shared_ptr<const Input> input,Mode mode,bool explicitChoice,
        Admission admission,Protection protection,const std::atomic<bool>* cancel=nullptr,
        EndpointAdmission endpointAdmission={})
    {
        return begin_impl(tap,std::move(input),mode,explicitChoice,std::move(admission),
            std::move(protection),cancel,std::move(endpointAdmission),{},{},{});
    }
    // Distinct fresh installation only, no promotion of a STOPPED token.
    // The permit is opaque outside the laboratory backend.
    [[nodiscard]] core::Status begin_active_qualification(const Chain::DownstreamTap& tap,
        std::shared_ptr<const Input> input,Mode mode,bool explicitChoice,
        Admission admission,Protection protection,EndpointAdmission endpointAdmission,
        std::shared_ptr<QualificationPermit> permit,Protection activeAuthority,
        CommandAdmission commandAdmission,const std::atomic<bool>* cancel=nullptr)
    {
        if(!permit||!activeAuthority||!commandAdmission)
            return fail("AH_WINDOWS_ACTIVE_AUTHORITY_MISSING");
        return begin_impl(tap,std::move(input),mode,explicitChoice,std::move(admission),
            std::move(protection),cancel,std::move(endpointAdmission),std::move(permit),
            std::move(activeAuthority),std::move(commandAdmission));
    }
private:
    [[nodiscard]] core::Status begin_impl(const Chain::DownstreamTap& tap,
        std::shared_ptr<const Input> input,Mode mode,bool explicitChoice,
        Admission admission,Protection protection,const std::atomic<bool>* cancel,
        EndpointAdmission endpointAdmission,std::shared_ptr<QualificationPermit> permit,
        Protection activeAuthority,CommandAdmission commandAdmission)
    {
        if(!owner()||checking_||active()||chainLifetime_.expired()||!explicitChoice||
           !input||!admission||!protection||cancelled(cancel)||
           (mode!=Mode::finite&&mode!=Mode::protected_loop))
            return fail("AH_WINDOWS_STOPPED_ADMISSION_REFUSED");
        Scope guard{checking_};
        revoked_=false;
        try{
            route_=Probe::capture_route(*chain_);
            if(!route_||!chain_->review_transport_current(tap,input,cancel))
                return reject("AH_WINDOWS_STOPPED_NO_CURRENT_PARKED_OWNER");
            tap_.emplace(tap);input_=std::move(input);mode_=mode;
            protection_=std::move(protection);
            qualificationPermit_=std::move(permit);
            activeAuthority_=std::move(activeAuthority);
            commandAdmission_=std::move(commandAdmission);
            const auto views=input_->views();
            if(!views)return reject("AH_WINDOWS_STOPPED_VIEWS_STALE");
            exclusion_=chain_->hold_review_transport_exclusion(*tap_,input_);
            if(!exclusion_||!parked_current(cancel))
                return reject("AH_WINDOWS_STOPPED_EXCLUSION_REFUSED");
            const auto before=Probe::probe(*route_,*views,input_,mode_);
            if(!before||before.value()->transport!=route_->parked)
                return reject("AH_WINDOWS_STOPPED_PARKED_READBACK_REFUSED");
            const Probe::Receipt receipt{input_->binding(),mode_,*before.value()};
            if(!admission(receipt)||!parked_current(cancel))
                return reject("AH_WINDOWS_STOPPED_POLICY_REFUSED");
            const auto final=Probe::probe(*route_,*views,input_,mode_);
            if(!final||*final.value()!=*before.value()||!structural_current()||cancelled(cancel))
                return reject("AH_WINDOWS_STOPPED_PARKED_READBACK_CHANGED");
            // A native endpoint observation is distinct from the numerical
            // and parked-owner receipt. Require a separate explicit decision.
            if(!endpointAdmission)return reject("AH_WINDOWS_STOPPED_ENDPOINT_AUTHORITY_MISSING");
            const auto planned=route_->service->probe_stopped_intervention_endpoint(
                *final.value(),views->with_intervention.format(),views->common_gain);
            if(!planned||(qualificationPermit_&&!planned.value()->qualification_only)||
               !endpointAdmission(input_->binding(),*planned.value())||!parked_current(cancel))
                return reject("AH_WINDOWS_STOPPED_ENDPOINT_POLICY_REFUSED");
            const auto exact=Probe::probe(*route_,*views,input_,mode_);
            if(!exact||*exact.value()!=*final.value()||!structural_current()||cancelled(cancel))
                return reject("AH_WINDOWS_STOPPED_ENDPOINT_OWNER_CHANGED");
            // No callbacks between this final exact readback and worker
            // compare/install. The worker itself refuses any audible command.
            endpoint_=*planned.value();
            held_=std::make_shared<const Held>(Held{input_,exclusion_});
            const bool loop=mode_==Mode::protected_loop;
            const auto crop=loop?std::optional<core::FrameRange>{input_->binding().receipt.geometry.local}:std::nullopt;
            const auto installed=qualificationPermit_?
                route_->service->prepare_active_qualification(qualificationPermit_,
                    views->with_intervention,views->without_intervention,held_,held_,crop,
                    core::AlternatingLoopClock::Arm::without_intervention,loop,views->common_gain,*endpoint_):
                route_->service->prepare_intervention_pair(
                views->with_intervention,views->without_intervention,held_,held_,crop,
                core::AlternatingLoopClock::Arm::without_intervention,loop,views->common_gain,loop,*exact.value(),endpoint_);
            if(!installed||!*installed.value())return reject("AH_WINDOWS_STOPPED_WORKER_INSTALL_REFUSED");
            token_=*installed.value();
            const auto first=readback();
            if(!first||!rp_private_review_stopped_readback(input_->binding(),token_,*first,loop))
                return reject("AH_WINDOWS_STOPPED_READBACK_REFUSED");
            device_=loop?first->protected_loop_device:first->finite_device;
            if(!device_||!endpoint_->matches(*device_))
                return reject("AH_WINDOWS_STOPPED_ENDPOINT_READBACK_CHANGED");
            if(!bind_upstream_readback())
                return reject("AH_WINDOWS_STOPPED_UPSTREAM_READBACK_REFUSED");
            if(!revalidate(cancel))return reject("AH_WINDOWS_STOPPED_DEVICE_POLICY_REFUSED");
            return core::Status::success();
        }catch(...){return reject("AH_WINDOWS_STOPPED_EXCEPTION");}
    }
public:
    [[nodiscard]] std::optional<Snapshot> poll(){
        if(!owner()||checking_||!active()||revoked_)return {};
        Scope guard{checking_};
        try{if(auto exact=revalidate(nullptr))return exact;}catch(...){}
        (void)reject("AH_WINDOWS_STOPPED_REVOKED");return {};
    }
    // Separate active command admission, only for a newly installed
    // isolated laboratory pair. No token, GUI port or consent is exported.
    [[nodiscard]] core::Status command_active_qualification(Command command,bool explicitChoice){
        using Action=platform::windows::InterventionTransportAction;
        if(!owner()||checking_||!active()||revoked_||!qualificationPermit_||!explicitChoice||
           command.action==Action::RETIRE||command.action==Action::SET_LOOP)
            return fail("AH_WINDOWS_ACTIVE_COMMAND_REFUSED");
        Scope guard{checking_};
        try{
            if(!revalidate(nullptr))return reject("AH_WINDOWS_ACTIVE_COMMAND_STALE");
            if(!commandAdmission_(input_->binding(),*device_,command)){
                if(!revalidate(nullptr))return reject("AH_WINDOWS_ACTIVE_COMMAND_STALE");
                return fail("AH_WINDOWS_ACTIVE_COMMAND_POLICY_REFUSED");
            }
            if(!revalidate(nullptr))return reject("AH_WINDOWS_ACTIVE_COMMAND_STALE");
            // No callbacks after the final exact readback.
            const auto result=route_->service->control_active_qualification(qualificationPermit_,token_,command);
            if(!revalidate(nullptr))return reject("AH_WINDOWS_ACTIVE_COMMAND_READBACK_REFUSED");
            return result;
        }catch(...){return reject("AH_WINDOWS_ACTIVE_COMMAND_EXCEPTION");}
    }
    [[nodiscard]] core::Status advance_active_qualification(std::uint64_t frames){
        if(!owner()||checking_||!active()||revoked_||!qualificationPermit_||!frames)
            return fail("AH_WINDOWS_ACTIVE_CLOCK_REFUSED");
        Scope guard{checking_};
        try{
            if(!revalidate(nullptr))return reject("AH_WINDOWS_ACTIVE_CLOCK_STALE");
            const auto result=route_->service->advance_active_qualification(qualificationPermit_,token_,frames);
            if(!revalidate(nullptr))return reject("AH_WINDOWS_ACTIVE_CLOCK_READBACK_REFUSED");
            return result;
        }catch(...){return reject("AH_WINDOWS_ACTIVE_CLOCK_EXCEPTION");}
    }
    [[nodiscard]] core::Status retire(){
        if(!owner())return fail("AH_WINDOWS_STOPPED_WRONG_OWNER");
        if(checking_){revoked_=true;return fail("AH_WINDOWS_STOPPED_REENTRANT_RETIRE");}
        Scope guard{checking_};return retire_locked();
    }
private:
    struct Scope final{bool& flag;explicit Scope(bool& f):flag(f){flag=true;}~Scope(){flag=false;}};
    struct Held final{std::shared_ptr<const Input> input;std::shared_ptr<const void> exclusion;};
    Chain* const chain_;
    const std::weak_ptr<const void> chainLifetime_;
    const std::thread::id owner_=std::this_thread::get_id();
    std::optional<Probe::Route> route_;
    std::optional<Chain::DownstreamTap> tap_;
    std::shared_ptr<const Input> input_;
    std::shared_ptr<const void> exclusion_;
    std::shared_ptr<const Held> held_;
    std::optional<Device> device_;
    std::optional<EndpointPlan> endpoint_;
    Protection protection_,activeAuthority_;
    CommandAdmission commandAdmission_;
    std::shared_ptr<QualificationPermit> qualificationPermit_;
    Mode mode_{Mode::finite};
    std::uint64_t token_{0};
    bool checking_{false},revoked_{false};
    [[nodiscard]] bool owner()const noexcept{return std::this_thread::get_id()==owner_;}
    [[nodiscard]] static bool cancelled(const std::atomic<bool>* cancel)noexcept{
        return cancel&&cancel->load(std::memory_order_acquire);
    }
    [[nodiscard]] static core::Status fail(const char* why){
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,why});
    }
    [[nodiscard]] bool structural_current()const{
        return owner()&&!revoked_&&!chainLifetime_.expired()&&route_&&input_&&tap_&&
            input_->structurally_live()&&Probe::route_identity(*chain_,*route_)&&
            Probe::exclusion_current(*chain_,exclusion_);
    }
    [[nodiscard]] bool parked_current(const std::atomic<bool>* cancel)const{
        return structural_current()&&!cancelled(cancel)&&
            Probe::current(*chain_,*tap_,input_,*route_,exclusion_,cancel)&&
            structural_current()&&!cancelled(cancel);
    }
    [[nodiscard]] bool installed_current(const std::atomic<bool>* cancel)const{
        return structural_current()&&!cancelled(cancel)&&
            chain_->review_transport_current(*tap_,input_,cancel)&&
            structural_current()&&!cancelled(cancel);
    }
    [[nodiscard]] bool bind_upstream_readback(){
        if(!qualificationPermit_)return Probe::bind_stopped_readback(*route_,exclusion_,token_);
        const auto route=*route_;const auto token=token_;
        const std::weak_ptr<QualificationPermit> permit=qualificationPermit_;
        return Probe::bind_private_readback(route,exclusion_,token,[route,token,permit]{
            const auto exact=permit.lock();
            return exact&&Probe::service_current(route)&&
                bool(route.service->verify_active_qualification_owner(exact,token));
        });
    }
    [[nodiscard]] std::optional<Snapshot> readback()const{
        if(!active()||!structural_current())return {};
        const auto result=route_->service->intervention_snapshot_if_owned(token_);
        const bool loop=mode_==Mode::protected_loop;
        if(!result)return {};
        if(qualificationPermit_?
            !rp_private_review_active_qualification_readback(input_->binding(),token_,*result.value(),loop):
            !rp_private_review_stopped_readback(input_->binding(),token_,*result.value(),loop))return {};
        const auto& d=loop?result.value()->protected_loop_device:result.value()->finite_device;
        if(!d||!endpoint_||!endpoint_->matches(*d)||(device_&&d!=device_))return {};
        return *result.value();
    }
    [[nodiscard]] std::optional<Snapshot> revalidate(const std::atomic<bool>* cancel)const{
        // Endpoint loss revokes the downstream transport, not the
        // previously accepted upstream stage. Check it before invoking
        // stage authority; the separate liveness bridge is not a device
        // protection witness.
        if(!device_||!readback()||!installed_current(cancel)||!readback()||
           !protection_(input_->binding(),*device_)||!readback()||!installed_current(cancel))return {};
        if(qualificationPermit_&&(!activeAuthority_||!activeAuthority_(input_->binding(),*device_)||
            !readback()||!installed_current(cancel)))return {};
        return readback();
    }
    [[nodiscard]] core::Status retire_locked(){
        revoked_=true;
        try{
            if(active()){
                if(!route_||!Probe::service_current(*route_))return fail("AH_WINDOWS_STOPPED_RETIRE_OWNER_LOST");
                // Permanently revoke active commands even if the subsequent
                // exact retirement fails and the worker retains the leases.
                if(qualificationPermit_)
                    (void)route_->service->revoke_active_qualification(qualificationPermit_,token_);
                platform::windows::InterventionTransportRequest request;
                request.action=platform::windows::InterventionTransportAction::RETIRE;
                const auto result=route_->service->control_intervention_if_owned(token_,request);
                if(!result)return result;
                Probe::unbind_stopped_readback(*route_,token_);
                if(!chainLifetime_.expired()&&input_)chain_->retire_review_transport_if_current(input_);
            }
            token_=0;device_.reset();endpoint_.reset();held_.reset();exclusion_.reset();input_.reset();tap_.reset();
            route_.reset();protection_={};activeAuthority_={};commandAdmission_={};
            qualificationPermit_.reset();mode_=Mode::finite;
            return core::Status::success();
        }catch(...){return fail("AH_WINDOWS_STOPPED_RETIRE_EXCEPTION");}
    }
    [[nodiscard]] core::Status reject(const char* why){
        (void)retire_locked();return fail(why);
    }
};
}
