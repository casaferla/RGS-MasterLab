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
    if(!r->choose(chain,tap,e,*key,pending->revision,Choice::defer,true))return fail("defer");
    const auto deferred=token(*r,chain);
    if(!deferred||P::inspect(*r,chain,tap,e,*deferred,*key,true)!=O::deferred||
       P::capture(*r,chain,tap,e,*deferred,*key,true))return fail("deferred-refusal");
    if(!r->reject_row(chain,*key,deferred->revision,true))return fail("reject");
    const auto rejected=token(*r,chain);
    if(!rejected||P::inspect(*r,chain,tap,e,*rejected,*key,true)!=O::rejected||
       P::capture(*r,chain,tap,e,*rejected,*key,true))return fail("rejected-refusal");
    if(!r->choose(chain,tap,e,*key,rejected->revision,Choice::accept,true))return fail("accept");
    const auto accepted=token(*r,chain);
    if(!accepted||P::inspect(*r,chain,tap,e,*accepted,*key,true)!=O::accepted_draft)
        return fail("accepted-inspection");
    const auto witness=P::capture(*r,chain,tap,e,*accepted,*key,true);
    if(!witness||witness->key()!=*key||witness->revision()!=accepted->revision||
       P::recheck(*r,chain,tap,e,*witness,true)!=O::accepted_draft||
       P::capture(*r,chain,tap,e,*accepted,*key,false)||
       P::capture(*r,chain,tap,e,*accepted,*key,true,&cancel)||
       P::recheck(*r,chain,tap,e,*witness,false)!=O::explicit_choice_missing||
       P::recheck(*r,chain,tap,e,*witness,true,&cancel)!=O::cancelled)
        return fail("accepted-witness");
    const auto other=Roster::capture(chain,2,8,true);
    if(!other)return fail("foreign-roster");
    const auto foreign=token(*other,chain);
    if(!foreign||P::inspect(*other,chain,tap,e,*accepted,*key,true)!=O::revision_mismatch||
       P::recheck(*other,chain,tap,e,*witness,true)!=O::revision_mismatch||
       P::inspect(*r,chain,tap,e,P::Token{accepted->revision,foreign->identity},*key,true)!=O::revision_mismatch)
        return fail("foreign-identity");
    const auto crossThread=std::async(std::launch::async,[&]{
        return P::inspect(*r,chain,tap,e,*accepted,*key,true)==O::roster_unavailable;
    }).get();
    if(!crossThread)return fail("foreign-thread");
    if(!r->undo(chain,accepted->revision,true))return fail("undo");
    const auto undone=token(*r,chain);
    if(!undone||P::inspect(*r,chain,tap,e,*undone,*key,true)!=O::rejected||
       P::recheck(*r,chain,tap,e,*witness,true)!=O::revision_mismatch||
       !r->redo(chain,undone->revision,true))return fail("undo-invalidates");
    const auto redone=token(*r,chain);
    if(!redone||P::recheck(*r,chain,tap,e,*witness,true)!=O::revision_mismatch||
       P::inspect(*r,chain,tap,e,*redone,*key,true)!=O::accepted_draft)
        return fail("redo-does-not-revive");
    const auto fresh=P::capture(*r,chain,tap,e,*redone,*key,true);
    if(!fresh||P::recheck(*r,chain,tap,e,*fresh,true)!=O::accepted_draft)return fail("fresh-witness");
    r->invalidate();
    if(P::recheck(*r,chain,tap,e,*fresh,true)!=O::roster_unavailable)
        return fail("invalidated-roster");
    return chain.review_preflight_current(tap,e);
}
}
