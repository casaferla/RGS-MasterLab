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
}
