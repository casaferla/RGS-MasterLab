#pragma once
#include "internal/rp_private_native_authority_handoff.hpp"

namespace rgsml::app::internal::handoff_witness {
using Handoff=RpPrivateNativeAuthorityHandoff;
using Observation=Handoff::Observation;
using Review=Handoff::Review;
using Weak=Handoff::Weak;

// Synthetic decisions exercise preparation only. Never install a pair.
inline bool explicit_sequence(const Observation& exact,const Weak& protection,const Weak& audition){
    unsigned pCalls=0,aCalls=0;
    Handoff h(exact,protection,[&](const auto&){++pCalls;return true;},
        audition,[&](const auto&){++aCalls;return true;});
    if(h.approve_audition(exact,true)||h.take_sources(exact,true)||
        h.approve_protection(exact,false)||pCalls||aCalls||
        h.phase()!=Handoff::Phase::fresh)return false;
    if(!h.approve_protection(exact,true)||pCalls!=1||aCalls||
        h.phase()!=Handoff::Phase::protection_approved||
        h.approve_audition(exact,false)||h.take_sources(exact,true))return false;
    if(!h.approve_audition(exact,true)||pCalls!=3||aCalls!=1||
        h.phase()!=Handoff::Phase::both_approved||h.take_sources(exact,false))return false;
    const auto sources=h.take_sources(exact,true);
    if(!sources||pCalls!=4||aCalls!=2||h.phase()!=Handoff::Phase::handed_off||
        h.take_sources(exact,true))return false;
    const auto compose=Review::compose_native_admission(sources->protection,sources->audition);
    const auto pair=compose(exact);
    if(!pair||!pair->native_eligible_for(exact))return false;
    return h.revoke()&&!pair->native_eligible_for(exact)&&!compose(exact)&&
        h.phase()==Handoff::Phase::terminal;
}

inline bool refusal(const Observation& exact,const Observation& other,const Weak& protection,const Weak& audition){
    unsigned pCalls=0,aCalls=0;
    bool allow=true;
    const auto p=[&](const auto&){++pCalls;return allow;};
    const auto a=[&](const auto&){++aCalls;return true;};
    Handoff wrong(exact,protection,p,audition,a);
    if(wrong.approve_protection(other,true)||pCalls||aCalls||
        wrong.phase()!=Handoff::Phase::terminal||wrong.approve_protection(exact,true))return false;
    Handoff alias(exact,protection,p,protection,a);
    if(alias.approve_protection(exact,true)||pCalls||aCalls)return false;
    Handoff withdrawn(exact,protection,p,audition,a);
    if(!withdrawn.approve_protection(exact,true))return false;
    allow=false;
    if(withdrawn.approve_audition(exact,true)||pCalls!=2||aCalls||
        withdrawn.phase()!=Handoff::Phase::terminal)return false;
    allow=true;
    return !withdrawn.approve_audition(exact,true)&&!withdrawn.take_sources(exact,true);
}

inline bool reentry(const Observation& exact,const Weak& protection,const Weak& audition){
    Handoff* pointer=nullptr;
    unsigned aCalls=0;
    bool nested=false;
    Handoff h(exact,protection,[&](const auto& observed){
        nested=!pointer->approve_audition(observed,true);
        return true;
    },audition,[&](const auto&){++aCalls;return true;});
    pointer=&h;
    if(h.approve_protection(exact,true)||!nested||aCalls||
        h.phase()!=Handoff::Phase::terminal||h.take_sources(exact,true))return false;
    Handoff* second=nullptr;
    Handoff duringAudition(exact,protection,[](const auto&){return true;},
        audition,[&](const auto&){++aCalls;return second->revoke();});
    second=&duringAudition;
    return duringAudition.approve_protection(exact,true)&&
        !duringAudition.approve_audition(exact,true)&&aCalls==1&&
        duringAudition.phase()==Handoff::Phase::terminal&&!duringAudition.take_sources(exact,true);
}

inline bool owner_lifetime(const Observation& exact,const Weak& protection,const Weak& audition){
    auto h=std::make_unique<Handoff>(exact,protection,[](const auto&){return true;},
        audition,[](const auto&){return true;});
    if(!h->approve_protection(exact,true)||!h->approve_audition(exact,true))return false;
    const auto sources=h->take_sources(exact,true);
    if(!sources)return false;
    const auto composed=Review::compose_native_admission(sources->protection,sources->audition);
    const auto pair=composed(exact);
    if(!pair||!pair->native_eligible_for(exact))return false;
    const auto held=pair->physical_protection.lifetime.lock();
    if(!held)return false;
    h.reset();
    return !pair->physical_protection.lifetime.expired()&&!pair->native_eligible_for(exact)&&!composed(exact);
}
}
