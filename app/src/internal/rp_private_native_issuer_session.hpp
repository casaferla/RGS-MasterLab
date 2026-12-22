#pragma once
#include "rp_private_windows_stopped_review.hpp"

namespace rgsml::app::internal {
// Software lifetime adapter for a separately supplied external issuer.
// A decision callback must come from the actual authority. This class
// neither establishes physical protection nor obtains audition consent.
// No Product registration or QML interface.
class RpPrivateNativeIssuerSession final {
public:
    using Review=RpPrivateWindowsStoppedReview;
    using Observation=Review::Probe::NativeEndpointReceipt;
    using Purpose=Review::NativeGrantPurpose;
    using Decision=std::function<bool(const Observation&)>;
    enum class Phase { fresh, approved, terminal };
    RpPrivateNativeIssuerSession(Purpose purpose,std::weak_ptr<const void> issuer,Decision decision)
        :state_(std::make_shared<State>(purpose,std::move(issuer),std::move(decision))){}
    RpPrivateNativeIssuerSession(const RpPrivateNativeIssuerSession&)=delete;
    RpPrivateNativeIssuerSession& operator=(const RpPrivateNativeIssuerSession&)=delete;
    ~RpPrivateNativeIssuerSession(){
        state_->validity->revoke();
        if(owner(*state_))terminate(*state_);
    }
    [[nodiscard]] Phase phase()const noexcept{
        return owner(*state_)?state_->phase:Phase::terminal;
    }
    // Explicit, one-shot admission for a single immutable observation.
    // An implicit request does not invoke the external authority.
    [[nodiscard]] bool approve(Observation exact,bool explicitChoice){
        const auto s=state_;
        if(!owner(*s))return false;
        if(s->checking){terminate(*s);return false;}
        if(s->phase!=Phase::fresh||!explicitChoice)return false;
        Guard guard{s->checking};
        try{
            if(!eligible(*s,exact)||!s->decision(exact)||s->phase!=Phase::fresh||
               !eligible(*s,exact)){terminate(*s);return false;}
            s->observation=std::move(exact);
            s->grant=std::make_shared<const int>(0);
            s->phase=Phase::approved;
            return true;
        }catch(...){terminate(*s);return false;}
    }
    [[nodiscard]] Review::NativeIssuer source()const{
        if(!owner(*state_))return {};
        const std::weak_ptr<State> weak=state_;
        return {state_->issuer,[weak](Observation exact)->std::optional<Review::NativeGrant>{
            const auto s=weak.lock();
            if(!s||!owner(*s))return {};
            if(s->checking){terminate(*s);return {};}
            if(s->phase!=Phase::approved)return {};
            Guard guard{s->checking};
            try{
                // A stale original observation or issuer must revoke even when
                // the incoming query is out of scope. An unrelated query alone
                // does not invalidate a still-live original observation.
                if(!s->observation||!eligible(*s,*s->observation)||!s->grant){
                    terminate(*s);return {};
                }
                if(!Review::Probe::exact_native_observation(*s->observation,exact))return {};
                if(!eligible(*s,exact)||!s->grant||!s->decision(exact)||
                   s->phase!=Phase::approved||!eligible(*s,exact)||!s->grant){
                    terminate(*s);return {};
                }
                return Review::NativeGrant{s->purpose,*s->observation,s->grant,s->issuer,s->validity};
            }catch(...){terminate(*s);return {};}
        }};
    }
    // Sticky, owner-thread revocation. No caller receives a strong grant
    // reference, so the existing worker weak-lifetime gate sees expiry.
    [[nodiscard]] bool revoke()noexcept{
        if(!owner(*state_))return false;
        terminate(*state_);return true;
    }
private:
    struct State final {
        State(Purpose p,std::weak_ptr<const void> i,Decision d)
            :purpose(p),issuer(std::move(i)),decision(std::move(d)){}
        const Purpose purpose;
        const std::weak_ptr<const void> issuer;
        const Decision decision;
        const std::thread::id thread=std::this_thread::get_id();
        Phase phase=Phase::fresh;
        bool checking=false;
        std::optional<Observation> observation;
        std::shared_ptr<const void> grant;
        const std::shared_ptr<platform::windows::internal::NativeRevocationLatch> validity=
            std::make_shared<platform::windows::internal::NativeRevocationLatch>();
    };
    struct Guard final{bool& flag;explicit Guard(bool& f):flag(f){flag=true;}~Guard(){flag=false;}};
    const std::shared_ptr<State> state_;
    [[nodiscard]] static bool owner(const State& s)noexcept{return s.thread==std::this_thread::get_id();}
    static void terminate(State& s)noexcept{
        s.validity->revoke();
        s.phase=Phase::terminal;s.grant.reset();s.observation.reset();
    }
    [[nodiscard]] static bool eligible(const State& s,const Observation& exact){
        const auto input=exact.input_identity.lock();
        return s.validity->live()&&input&&Review::Probe::exact_receipt(exact.parked,
                Review::Probe::Receipt{input->binding(),exact.parked.mode,exact.parked.worker})&&
            s.decision&&Review::NativePermit::independent(s.issuer,exact.owner_identity)&&
            Review::NativePermit::independent(s.issuer,std::weak_ptr<const void>{exact.input_identity})&&
            (s.purpose==Purpose::physical_protection||s.purpose==Purpose::audition_permission)&&
            (exact.parked.mode==Review::Mode::finite||exact.parked.mode==Review::Mode::protected_loop)&&
            exact.endpoint.well_formed()&&!exact.endpoint.qualification_only&&
            exact.endpoint.parked==exact.parked.worker&&Review::Probe::exact_native_observation(exact,exact);
    }
};
}
