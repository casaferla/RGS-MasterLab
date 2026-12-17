#pragma once
#include "internal/rp_private_offline_transaction_preflight.hpp"
#include <future>
#include <QDebug>

namespace rgsml::app::internal::offline_transaction_witness {
using P=RpPrivateOfflineTransactionPreflight;
using Roster=P::Roster;
using Chain=P::Chain;
using Tap=P::Tap;
using Evidence=P::Evidence;
using O=P::Outcome;
using Choice=P::Choice;
inline bool fail(const char* reason){qWarning("AH_OFFLINE_TRANSACTION_FAIL stage=%s",reason);return false;}
inline std::optional<P::Token> token(Roster& r,Chain& c){
    const auto v=r.snapshot(c);
    if(!v)return {};
    return P::Token{v->revision,v->identity};
}
inline bool sequence(Chain& chain,const Tap& tap,const std::shared_ptr<const Evidence>& e){
    auto r=Roster::capture(chain,2,8,true);
    if(!r)return fail("capture-roster");
    const auto start=token(*r,chain);
    if(!start)return fail("initial-token");
    const auto key=r->observe(chain,tap,e,start->revision,true);
    const auto pending=token(*r,chain);
    if(!key||!pending)return fail("pending-token");
    std::atomic<bool> cancel{true};
    if(P::inspect(*r,chain,tap,e,*pending,*key,true)!=O::pending||
       P::inspect(*r,chain,tap,e,*pending,*key,false)!=O::explicit_choice_missing||
       P::inspect(*r,chain,tap,e,*pending,*key,true,&cancel)!=O::cancelled||
       P::inspect(*r,chain,tap,e,*start,*key,true)!=O::revision_mismatch||
       P::inspect(*r,chain,tap,e,*pending,0,true)!=O::candidate_not_current||
       P::inspect(*r,chain,tap,{},*pending,*key,true)!=O::candidate_not_current||
       P::capture(*r,chain,tap,e,*pending,*key,true))return fail("pending-refusals");
    return true;
}
}
