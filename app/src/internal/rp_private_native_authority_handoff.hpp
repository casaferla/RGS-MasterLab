#pragma once
#include "rp_private_native_issuer_session.hpp"

namespace rgsml::app::internal {
// Private, one-observation preparation for separately supplied authorities.
// No registration, permission inference, installation, PLAY or repair API.
class RpPrivateNativeAuthorityHandoff final {
public:
    using Session=RpPrivateNativeIssuerSession;
    using Review=Session::Review;
    using Observation=Session::Observation;
    using Decision=Session::Decision;
    using Weak=std::weak_ptr<const void>;
    enum class Phase { fresh, protection_approved, both_approved, handed_off, terminal };
    RpPrivateNativeAuthorityHandoff(Observation exact,Weak protection,Decision protectionDecision,
        Weak audition,Decision auditionDecision)
        :state_(std::make_shared<State>(std::move(exact),std::move(protection),
            std::move(protectionDecision),std::move(audition),std::move(auditionDecision))){}
    RpPrivateNativeAuthorityHandoff(const RpPrivateNativeAuthorityHandoff&)=delete;
    RpPrivateNativeAuthorityHandoff& operator=(const RpPrivateNativeAuthorityHandoff&)=delete;
    ~RpPrivateNativeAuthorityHandoff(){if(owner(*state_))terminate(*state_);}
    [[nodiscard]] Phase phase()const noexcept{
        return owner(*state_)?state_->phase:Phase::terminal;
    }
    // Separate explicit decisions; no combined consent button or implicit approval.
    [[nodiscard]] bool approve_protection(Observation exact,bool explicitChoice){
        const auto s=state_;
        if(!owner(*s))return false;
        if(s->busy){terminate(*s);return false;}
        if(!explicitChoice||s->phase!=Phase::fresh)return false;
        Guard guard{s->busy};
        try{
            if(!current(*s,exact)||!s->protection.approve(exact,true)||
                s->phase!=Phase::fresh||!current(*s,exact)){
                terminate(*s);return false;
            }
            s->phase=Phase::protection_approved;return true;
        }catch(...){terminate(*s);return false;}
    }
    [[nodiscard]] bool approve_audition(Observation exact,bool explicitChoice){
        const auto s=state_;
        if(!owner(*s))return false;
        if(s->busy){terminate(*s);return false;}
        if(!explicitChoice||s->phase!=Phase::protection_approved)return false;
        Guard guard{s->busy};
        try{
            if(!current(*s,exact)||!s->protection.source().query(exact)||
                s->phase!=Phase::protection_approved||!s->audition.approve(exact,true)||
                s->phase!=Phase::protection_approved||!current(*s,exact)||
                !s->protection.source().query(exact)||s->phase!=Phase::protection_approved||
                !current(*s,exact)){
                terminate(*s);return false;
            }
            s->phase=Phase::both_approved;return true;
        }catch(...){terminate(*s);return false;}
    }
    struct Sources final {Review::NativeIssuer protection,audition;};
    // One-shot transfer of queries only. The caller must retain this owner
    // and still pass the Product's independent native admission gates.
    [[nodiscard]] std::optional<Sources> take_sources(Observation exact,bool explicitChoice){
        const auto s=state_;
        if(!owner(*s))return {};
        if(s->busy){terminate(*s);return {};}
        if(!explicitChoice||s->phase!=Phase::both_approved)return {};
        Guard guard{s->busy};
        try{
            auto p=s->protection.source(),a=s->audition.source();
            if(!current(*s,exact)||!p.query(exact)||s->phase!=Phase::both_approved||
                !a.query(exact)||s->phase!=Phase::both_approved||!current(*s,exact)){
                terminate(*s);return {};
            }
            s->phase=Phase::handed_off;
            return Sources{std::move(p),std::move(a)};
        }catch(...){terminate(*s);return {};}
    }
    [[nodiscard]] bool revoke()noexcept{
        if(!owner(*state_))return false;
        terminate(*state_);return true;
    }
private:
    struct State final {
        State(Observation e,Weak p,Decision pd,Weak a,Decision ad)
            :exact(std::move(e)),protectionIdentity(std::move(p)),auditionIdentity(std::move(a)),
             protection(Session::Purpose::physical_protection,protectionIdentity,std::move(pd)),
             audition(Session::Purpose::audition_permission,auditionIdentity,std::move(ad)){}
        const Observation exact;
        const Weak protectionIdentity,auditionIdentity;
        Session protection,audition;
        const std::thread::id thread=std::this_thread::get_id();
        Phase phase=Phase::fresh;
        bool busy=false;
    };
    struct Guard final{bool& flag;explicit Guard(bool& f):flag(f){flag=true;}~Guard(){flag=false;}};
    const std::shared_ptr<State> state_;
    [[nodiscard]] static bool owner(const State& s)noexcept{return s.thread==std::this_thread::get_id();}
    static void terminate(State& s)noexcept{
        s.phase=Phase::terminal;
        (void)s.protection.revoke();(void)s.audition.revoke();
    }
    [[nodiscard]] static bool current(const State& s,const Observation& exact){
        return Review::NativePermit::independent(s.protectionIdentity,s.auditionIdentity)&&
            Review::Probe::exact_native_observation(s.exact,exact);
    }
};
}
