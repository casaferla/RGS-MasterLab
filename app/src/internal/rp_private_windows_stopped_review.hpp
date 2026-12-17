#pragma once
#include "rp_private_windows_review_preflight.hpp"
#include "rp_private_review_stopped_readback.hpp"
#include "rp_private_review_presentation.hpp"
#include <functional>
#include <thread>

namespace rgsml::app::internal {
// Private Qt-owned STOPPED, isolated laboratory or separately admitted
// native active installation. No GUI registration, authority issuer,
// repair-consent or promotion API. Caller retains this owner until exact
// worker retirement succeeds. Actual native audition remains externally gated.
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
    using NativePermit=platform::windows::internal::NativePairAuthority;
    using ExternalIdentities=platform::windows::internal::NativeExternalIdentities;
    enum class NativeGrantPurpose { physical_protection, audition_permission };
    // External attestation envelope. This type does not issue a grant:
    // lifetime and exact observation must be supplied by each authority.
    struct NativeGrant final {
        NativeGrantPurpose purpose;
        Probe::NativeEndpointReceipt observation;
        std::weak_ptr<const void> lifetime;
        std::weak_ptr<const void> issuer;
        ExternalIdentities::Latch validity{};
    };
    struct NativeGrants final {
        NativeGrant physical_protection;
        NativeGrant audition_permission;
        ExternalIdentities::Latch composition_validity{};
        [[nodiscard]] ExternalIdentities identities()const noexcept{
            return {physical_protection.lifetime,audition_permission.lifetime,
                physical_protection.issuer,audition_permission.issuer,
                physical_protection.validity,audition_permission.validity,composition_validity};
        }
        [[nodiscard]] bool scoped_for(const Probe::NativeEndpointReceipt& exact)const{
            return physical_protection.purpose==NativeGrantPurpose::physical_protection&&
                audition_permission.purpose==NativeGrantPurpose::audition_permission&&
                (exact.parked.mode==Mode::finite||exact.parked.mode==Mode::protected_loop)&&
                !exact.endpoint.qualification_only&&exact.endpoint.well_formed()&&
                exact.endpoint.parked==exact.parked.worker&&
                identities().independent()&&
                Probe::exact_native_observation(physical_protection.observation,exact)&&
                Probe::exact_native_observation(audition_permission.observation,exact);
        }
        [[nodiscard]] bool native_eligible_for(const Probe::NativeEndpointReceipt& exact)const{
            return scoped_for(exact)&&identities().native_eligible();
        }
    };
    using NativeAdmission=std::function<std::optional<NativeGrants>(const Probe::NativeEndpointReceipt&)>;
    // Two separately supplied external query channels. The collector does
    // not create a lease, grant permission or attest physical protection.
    struct NativeIssuer final {
        std::weak_ptr<const void> identity;
        std::function<std::optional<NativeGrant>(const Probe::NativeEndpointReceipt&)> query;
    };
    [[nodiscard]] static NativeAdmission compose_native_admission(NativeIssuer protection,NativeIssuer audition,
        std::function<bool()> boundary={}){
        const auto ownerThread=std::this_thread::get_id();
        struct CompositionState final {
            bool busy=false;
            std::optional<NativeGrants> sealed;
            const std::shared_ptr<platform::windows::internal::NativeRevocationLatch> validity=
                std::make_shared<platform::windows::internal::NativeRevocationLatch>();
            ~CompositionState(){validity->revoke();}
        };
        const auto state=std::make_shared<CompositionState>();
        return [protection=std::move(protection),audition=std::move(audition),boundary=std::move(boundary),ownerThread,state]
            (Probe::NativeEndpointReceipt exact)->std::optional<NativeGrants>{
            if(std::this_thread::get_id()!=ownerThread||!state->validity->live())return {};
            if(state->busy){state->validity->revoke();return {};}
            Scope guard{state->busy};
            const auto refuse=[&]()->std::optional<NativeGrants>{
                state->validity->revoke();
                return {};
            };
            const auto eligible=[&]{
                const std::weak_ptr<const void> inputIdentity=exact.input_identity;
                return state->validity->live()&&protection.query&&audition.query&&
                    NativePermit::independent(protection.identity,audition.identity)&&
                    NativePermit::independent(protection.identity,exact.owner_identity)&&
                    NativePermit::independent(audition.identity,exact.owner_identity)&&
                    NativePermit::independent(protection.identity,inputIdentity)&&
                    NativePermit::independent(audition.identity,inputIdentity)&&
                    (exact.parked.mode==Mode::finite||exact.parked.mode==Mode::protected_loop)&&
                    !exact.endpoint.qualification_only&&exact.endpoint.well_formed()&&
                    exact.endpoint.parked==exact.parked.worker&&Probe::exact_native_observation(exact,exact);
            };
            const auto current=[&]{
                // No external policy callback on malformed, aliased or stale
                // input. Recheck all software prerequisites after the callback.
                return eligible()&&(!boundary||boundary())&&eligible();
            };
            const auto matches=[&](const NativeGrant& g,const NativeIssuer& issuer,NativeGrantPurpose purpose){
                return g.purpose==purpose&&(!g.validity||g.validity->live())&&NativePermit::independent(g.lifetime,issuer.identity)&&
                    !g.issuer.expired()&&!g.issuer.owner_before(issuer.identity)&&!issuer.identity.owner_before(g.issuer)&&
                    Probe::exact_native_observation(g.observation,exact);
            };
            try{
                if((state->sealed&&!state->sealed->scoped_for(exact))||!current())return refuse();
                const auto p=protection.query(exact);
                if(!current()||!p||!matches(*p,protection,NativeGrantPurpose::physical_protection)||
                    !NativePermit::independent(p->lifetime,audition.identity))return refuse();
                const auto a=audition.query(exact);
                if(!current()||!a||!matches(*a,audition,NativeGrantPurpose::audition_permission)||
                    !matches(*p,protection,NativeGrantPurpose::physical_protection))return refuse();
                NativeGrants combined{*p,*a,state->validity};
                if(!combined.scoped_for(exact)||(state->sealed&&!state->sealed->identities().matches(combined.identities())))
                    return refuse();
                if(!state->sealed)state->sealed=combined;
                return combined;
            }catch(...){return refuse();}
        };
    }
    using Command=platform::windows::InterventionTransportRequest;
    using CommandAdmission=std::function<bool(const Input::Binding&,const Device&,const Command&)>;
    explicit RpPrivateWindowsStoppedReview(Chain& chain)
        :chain_(&chain),chainLifetime_(chain.review_transport_owner_lifetime()){}
    RpPrivateWindowsStoppedReview(const RpPrivateWindowsStoppedReview&)=delete;
    RpPrivateWindowsStoppedReview& operator=(const RpPrivateWindowsStoppedReview&)=delete;
    ~RpPrivateWindowsStoppedReview(){
        // If exact retirement cannot be attempted on this thread, the
        // native worker still sees sticky revocation on its next watchdog.
        guiOwnerLifetime_.reset();
        if(nativePermit_)nativePermit_->revoke();
        if(owner()&&active())(void)retire();
    }
    [[nodiscard]] bool active()const noexcept{return token_!=0;}
    [[nodiscard]] bool revoked()const noexcept{return revoked_;}
    // Owner-thread only, weak observer lifetime (never playback authority).
    [[nodiscard]] std::weak_ptr<const void> gui_owner_lifetime()const noexcept{
        return owner()?std::weak_ptr<const void>{guiOwnerLifetime_}:std::weak_ptr<const void>{};
    }
    [[nodiscard]] bool gui_binding_current(const std::shared_ptr<const void>& lease)const noexcept{
        return owner()&&lease&&!guiBindingLease_.expired()&&
            !guiBindingLease_.owner_before(lease)&&!lease.owner_before(guiBindingLease_);
    }
    // A view attachment cannot start/install a pair or issue authority.
    // Require a fresh stopped origin, one exact private GUI observer.
    [[nodiscard]] std::optional<RpPrivateReviewPresentation> claim_gui_binding(
        const std::shared_ptr<const void>& lease,bool explicitChoice){
        if(!owner()||checking_||!explicitChoice||!lease||!guiBindingLease_.expired())return {};
        const auto shown=presentation();
        if(!shown||shown->state!=core::PlaybackState::STOPPED||
           shown->source_position!=shown->crop.begin()||shown->consumed_arm||
           shown->with_consumed||shown->without_consumed)return {};
        if(!guiBindingLease_.expired())return {};
        guiBindingLease_=lease;
        return shown;
    }
    [[nodiscard]] core::Status retire_gui_binding(const std::shared_ptr<const void>& lease){
        if(!gui_binding_current(lease))return fail("AH_WINDOWS_GUI_BINDING_STALE");
        return retire();
    }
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
    // Fresh native installation only. A read-only observation is not an
    // authority: independently issued external grants and explicit
    // command policy are required. No Product caller or issuer exists.
    [[nodiscard]] core::Status begin_native_active_review(const Chain::DownstreamTap& tap,
        std::shared_ptr<const Input> input,Mode mode,bool explicitChoice,
        const Probe::NativeEndpointReceipt& observed,Admission admission,Protection protection,
        EndpointAdmission endpointAdmission,NativeAdmission nativeAdmission,
        CommandAdmission commandAdmission,const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||chainLifetime_.expired()||!explicitChoice||
           !nativeAdmission||!commandAdmission||!endpointAdmission||
           !observed.current_for(*chain_,input)||
           !observed.endpoint.well_formed()||observed.endpoint.qualification_only||
           observed.parked.mode!=mode||observed.endpoint.parked!=observed.parked.worker)
            return fail("AH_WINDOWS_NATIVE_ACTIVE_AUTHORITY_MISSING");
        return begin_impl(tap,std::move(input),mode,explicitChoice,std::move(admission),
            std::move(protection),cancel,std::move(endpointAdmission),{},{},
            std::move(commandAdmission),observed,std::move(nativeAdmission));
    }
private:
    [[nodiscard]] core::Status begin_impl(const Chain::DownstreamTap& tap,
        std::shared_ptr<const Input> input,Mode mode,bool explicitChoice,
        Admission admission,Protection protection,const std::atomic<bool>* cancel,
        EndpointAdmission endpointAdmission,std::shared_ptr<QualificationPermit> permit,
        Protection activeAuthority,CommandAdmission commandAdmission,
        std::optional<Probe::NativeEndpointReceipt> nativeObserved={},NativeAdmission nativeAdmission={})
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
            if(nativeObserved&&!Probe::exact_receipt(receipt,nativeObserved->parked))
                return reject("AH_WINDOWS_NATIVE_ACTIVE_OBSERVATION_STALE");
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
               (nativeObserved&&(planned.value()->qualification_only||*planned.value()!=nativeObserved->endpoint))||
               !endpointAdmission(input_->binding(),*planned.value())||!parked_current(cancel))
                return reject("AH_WINDOWS_STOPPED_ENDPOINT_POLICY_REFUSED");
            if(nativeObserved){
                const Probe::NativeEndpointReceipt exactObservation{
                    receipt,*planned.value(),input_,chainLifetime_};
                const auto grants=nativeAdmission(exactObservation);
                if(!grants||!grants->native_eligible_for(exactObservation)||
                   !independent_native_grants(*grants)||!parked_current(cancel))
                    return reject("AH_WINDOWS_NATIVE_ACTIVE_EXTERNAL_GRANT_REFUSED");
                const auto prerequisites=chain_->native_review_prerequisites(*input_);
                nativePermit_=std::shared_ptr<NativePermit>(new NativePermit(*planned.value(),
                    grants->identities(),prerequisites,
                    mode_==Mode::protected_loop?
                        std::optional<core::FrameRange>{input_->binding().receipt.geometry.local}:std::nullopt));
                if(!nativePermit_->live())return reject("AH_WINDOWS_NATIVE_ACTIVE_EXTERNAL_GRANT_REVOKED");
                nativeObservation_=exactObservation;
                nativeAdmission_=std::move(nativeAdmission);
                // Recheck identity, never replace a revoked grant with a
                // newly issued one for the same installation.
                if(!native_policy_current()||!parked_current(cancel))
                    return reject("AH_WINDOWS_NATIVE_ACTIVE_EXTERNAL_GRANT_CHANGED");
            }
            const auto exact=Probe::probe(*route_,*views,input_,mode_);
            if(!exact||*exact.value()!=*final.value()||!structural_current()||cancelled(cancel)||
               (nativePermit_&&!nativePermit_->live()))
                return reject("AH_WINDOWS_STOPPED_ENDPOINT_OWNER_CHANGED");
            // No callbacks between this final exact readback and worker
            // compare/install. The worker refuses raw audible commands;
            // the private capability starts STOPPED even when native.
            endpoint_=*planned.value();
            held_=std::make_shared<const Held>(Held{input_,exclusion_});
            const bool loop=mode_==Mode::protected_loop;
            const auto crop=loop?std::optional<core::FrameRange>{input_->binding().receipt.geometry.local}:std::nullopt;
            const auto installed=nativePermit_?
                route_->service->prepare_native_active_review(nativePermit_,
                    views->with_intervention,views->without_intervention,held_,held_,crop,
                    core::AlternatingLoopClock::Arm::without_intervention,loop,views->common_gain,*endpoint_):
                qualificationPermit_?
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
            if(nativePermit_||qualificationPermit_)presentationEpoch_=std::make_shared<const int>(0);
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
    // Private read model only; STOPPED-only installation never acquires
    // an active presentation epoch. No QML or repair-consent registration.
    [[nodiscard]] std::optional<RpPrivateReviewPresentation> presentation(){
        if(!owner()||checking_||!presentationEpoch_||(!nativePermit_&&!qualificationPermit_))return {};
        const auto exact=poll();
        if(!exact||!presentationEpoch_||!input_)return {};
        const auto shown=rp_private_review_presentation(input_->binding(),token_,*exact,
            mode_==Mode::protected_loop,bool(qualificationPermit_),presentationEpoch_);
        if(!shown)(void)reject("AH_WINDOWS_PRESENTATION_READBACK_REFUSED");
        return shown;
    }
    [[nodiscard]] core::Status command_presented(const RpPrivateReviewPresentation& shown,
        const RpPrivateReviewPresentationCommand& intent,bool explicitChoice){
        if(!owner()||checking_||!explicitChoice||!presentationEpoch_||
           !rp_private_review_same_epoch(shown.epoch,presentationEpoch_))
            return fail("AH_WINDOWS_PRESENTATION_COMMAND_STALE");
        // STOP skips presentation polling. The native path stops before
        // policy callbacks; the isolated laboratory keeps its old policy.
        if(intent.action==RpPrivateReviewPresentationCommand::Action::stop){
            Command stop;stop.action=platform::windows::InterventionTransportAction::STOP;
            return nativePermit_?command_native_active_review(stop,true):command_active_qualification(stop,true);
        }
        const auto now=presentation();
        if(!now||!rp_private_review_presentation_current(shown,*now))
            return fail("AH_WINDOWS_PRESENTATION_COMMAND_CHANGED");
        const auto request=rp_private_review_presentation_request(*now,intent);
        if(!request)return fail("AH_WINDOWS_PRESENTATION_COMMAND_REFUSED");
        return nativePermit_?command_native_active_review(*request,true,&shown):
            command_active_qualification(*request,true,&shown);
    }
    // Separate active command admission, only for a newly installed
    // isolated laboratory pair. No token, GUI port or consent is exported.
    [[nodiscard]] core::Status command_active_qualification(Command command,bool explicitChoice,
        const RpPrivateReviewPresentation* shown=nullptr){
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
            const auto final=revalidate(nullptr);
            if(!final)return reject("AH_WINDOWS_ACTIVE_COMMAND_STALE");
            if(shown&&!presentation_matches(*shown,*final))
                return fail("AH_WINDOWS_PRESENTATION_COMMAND_CHANGED");
            // No callbacks after the final exact readback.
            const auto result=route_->service->control_active_qualification(qualificationPermit_,token_,command);
            if(!revalidate(nullptr))return reject("AH_WINDOWS_ACTIVE_COMMAND_READBACK_REFUSED");
            return result;
        }catch(...){return reject("AH_WINDOWS_ACTIVE_COMMAND_EXCEPTION");}
    }
    // Native command authority is independent of installation and
    // laboratory qualification. STOP is always permitted for the exact
    // owner after explicit choice; any stale gate triggers revocation
    // and retirement rather than leaving a potentially audible sink.
    [[nodiscard]] core::Status command_native_active_review(Command command,bool explicitChoice,
        const RpPrivateReviewPresentation* shown=nullptr){
        using Action=platform::windows::InterventionTransportAction;
        if(!owner()||checking_||!active()||!nativePermit_||!explicitChoice||
           command.action==Action::RETIRE||command.action==Action::SET_LOOP)
            return fail("AH_WINDOWS_NATIVE_ACTIVE_COMMAND_REFUSED");
        Scope guard{checking_};
        try{
            // STOP must not wait for policy callbacks which may throw,
            // block or revoke their own authority. It is not a new audition.
            if(command.action==Action::STOP){
                if(!route_||!Probe::service_current(*route_))
                    return reject("AH_WINDOWS_NATIVE_ACTIVE_STOP_OWNER_LOST");
                if(revoked_||!nativePermit_->live())
                    return reject("AH_WINDOWS_NATIVE_ACTIVE_STOP_REVOKED");
                const auto stopped=route_->service->control_native_active_review(nativePermit_,token_,command);
                if(!stopped)return reject("AH_WINDOWS_NATIVE_ACTIVE_STOP_REFUSED");
                if(!revalidate(nullptr))return reject("AH_WINDOWS_NATIVE_ACTIVE_STOP_STALE");
                return stopped;
            }
            if(revoked_||!revalidate(nullptr))
                return reject("AH_WINDOWS_NATIVE_ACTIVE_COMMAND_STALE");
            if(!commandAdmission_(input_->binding(),*device_,command)){
                if(!revalidate(nullptr))return reject("AH_WINDOWS_NATIVE_ACTIVE_COMMAND_STALE");
                return fail("AH_WINDOWS_NATIVE_ACTIVE_COMMAND_POLICY_REFUSED");
            }
            const auto final=revalidate(nullptr);
            if(!final)return reject("AH_WINDOWS_NATIVE_ACTIVE_COMMAND_STALE");
            if(shown&&!presentation_matches(*shown,*final))
                return fail("AH_WINDOWS_PRESENTATION_COMMAND_CHANGED");
            // No callbacks after final owner, device and grant readback.
            const auto result=route_->service->control_native_active_review(nativePermit_,token_,command);
            if(!result)return reject("AH_WINDOWS_NATIVE_ACTIVE_WORKER_COMMAND_REFUSED");
            if(!revalidate(nullptr))return reject("AH_WINDOWS_NATIVE_ACTIVE_COMMAND_READBACK_REFUSED");
            return result;
        }catch(...){return reject("AH_WINDOWS_NATIVE_ACTIVE_COMMAND_EXCEPTION");}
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
        if(checking_){
            presentationEpoch_.reset();
            revoked_=true;
            if(nativePermit_)nativePermit_->revoke();
            return fail("AH_WINDOWS_STOPPED_REENTRANT_RETIRE");
        }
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
    std::shared_ptr<NativePermit> nativePermit_;
    std::shared_ptr<const void> presentationEpoch_;
    std::shared_ptr<const void> guiOwnerLifetime_=std::make_shared<const int>(0);
    std::weak_ptr<const void> guiBindingLease_;
    std::optional<Probe::NativeEndpointReceipt> nativeObservation_;
    NativeAdmission nativeAdmission_;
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
    [[nodiscard]] bool independent_native_grants(const NativeGrants& g)const noexcept{
        const auto valid=[&](const std::weak_ptr<const void>& grant){
            const auto distinct=[&](const std::weak_ptr<const void>& other){
                return grant.owner_before(other)||other.owner_before(grant);
            };
            return input_&&input_->independent_native_grant(grant)&&
                chain_->native_review_prerequisites(*input_).independent_external(grant)&&distinct(chainLifetime_)&&
                distinct(std::weak_ptr<const void>{input_})&&distinct(std::weak_ptr<const void>{exclusion_});
        };
        const auto external=g.identities();
        if(!external.independent())return false;
        for(const auto& lease:external.leases())if(!valid(lease))return false;
        for(const auto& latch:{external.protection_validity,external.audition_validity,external.composition_validity})
            if(!latch||!valid(std::weak_ptr<const void>{latch}))return false;
        return true;
    }
    [[nodiscard]] bool bind_upstream_readback(){
        if(nativePermit_){
            const auto route=*route_;const auto token=token_;
            const std::weak_ptr<NativePermit> permit=nativePermit_;
            return Probe::bind_private_readback(route,exclusion_,token,[route,token,permit]{
                const auto exact=permit.lock();
                return exact&&Probe::service_current(route)&&
                    bool(route.service->verify_native_active_review_owner(exact,token));
            });
        }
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
        if(nativePermit_?
            !rp_private_review_active_readback(input_->binding(),token_,*result.value(),loop,false):
            qualificationPermit_?
            !rp_private_review_active_qualification_readback(input_->binding(),token_,*result.value(),loop):
            !rp_private_review_stopped_readback(input_->binding(),token_,*result.value(),loop))return {};
        const auto& d=loop?result.value()->protected_loop_device:result.value()->finite_device;
        if(!d||!endpoint_||!endpoint_->matches(*d)||(device_&&d!=device_))return {};
        return *result.value();
    }
    [[nodiscard]] bool presentation_matches(const RpPrivateReviewPresentation& shown,
        const Snapshot& snap)const noexcept{
        if(!input_||!presentationEpoch_)return false;
        const auto now=rp_private_review_presentation(input_->binding(),token_,snap,
            mode_==Mode::protected_loop,bool(qualificationPermit_),presentationEpoch_);
        return now&&rp_private_review_presentation_current(shown,*now);
    }
    [[nodiscard]] bool native_policy_current()const{
        if(!nativePermit_||!nativeObservation_||!nativeAdmission_||
           !structural_current()||!nativePermit_->live()||
           !nativeObservation_->current_for(*chain_,input_))return false;
        const auto grants=nativeAdmission_(*nativeObservation_);
        return grants&&grants->native_eligible_for(*nativeObservation_)&&
            nativePermit_->matches_external(grants->identities())&&
            structural_current();
    }
    [[nodiscard]] std::optional<Snapshot> revalidate(const std::atomic<bool>* cancel)const{
        // Endpoint loss revokes the downstream transport, not the
        // previously accepted upstream stage. Check it before invoking
        // stage authority; the separate liveness bridge is not a device
        // protection witness.
        if(!device_||(nativePermit_&&!nativePermit_->live())||!readback()||!installed_current(cancel)||!readback()||
           !protection_(input_->binding(),*device_)||!readback()||!installed_current(cancel))return {};
        if(qualificationPermit_&&(!activeAuthority_||!activeAuthority_(input_->binding(),*device_)||
            !readback()||!installed_current(cancel)))return {};
        if(nativePermit_&&(!native_policy_current()||!readback()||!installed_current(cancel)))return {};
        return readback();
    }
    [[nodiscard]] core::Status retire_locked(){
        presentationEpoch_.reset();
        revoked_=true;
        if(nativePermit_)nativePermit_->revoke();
        try{
            if(active()){
                if(!route_||!Probe::service_current(*route_))return fail("AH_WINDOWS_STOPPED_RETIRE_OWNER_LOST");
                // Permanently revoke active commands even if the subsequent
                // exact retirement fails and the worker retains the leases.
                if(nativePermit_)
                    (void)route_->service->revoke_native_active_review(nativePermit_,token_);
                if(qualificationPermit_)
                    (void)route_->service->revoke_active_qualification(qualificationPermit_,token_);
                platform::windows::InterventionTransportRequest request;
                request.action=platform::windows::InterventionTransportAction::RETIRE;
                const auto result=route_->service->control_intervention_if_owned(token_,request);
                if(!result)return result;
                Probe::unbind_stopped_readback(*route_,token_);
                if(!chainLifetime_.expired()&&input_)chain_->retire_review_transport_if_current(input_);
            }
            guiBindingLease_.reset();
            token_=0;device_.reset();endpoint_.reset();held_.reset();exclusion_.reset();input_.reset();tap_.reset();
            route_.reset();protection_={};activeAuthority_={};commandAdmission_={};
            qualificationPermit_.reset();nativePermit_.reset();nativeObservation_.reset();nativeAdmission_={};
            mode_=Mode::finite;
            return core::Status::success();
        }catch(...){return fail("AH_WINDOWS_STOPPED_RETIRE_EXCEPTION");}
    }
    [[nodiscard]] core::Status reject(const char* why){
        (void)retire_locked();return fail(why);
    }
};
}
