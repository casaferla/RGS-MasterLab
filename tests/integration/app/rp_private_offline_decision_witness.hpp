#pragma once
#include "internal/rp_private_offline_decision.hpp"
#include <future>

namespace rgsml::app::internal::offline_decision_witness {
using Draft=RpPrivateOfflineDecision;
using Choice=Draft::Choice;
using Chain=Draft::Chain;
using Tap=Draft::Tap;
using Evidence=Draft::Evidence;
inline bool sequence(Chain& chain,const Tap& tap,const std::shared_ptr<const Evidence>& e){
    std::atomic<bool> cancel{true};
    if(Draft::capture(chain,tap,e,4,false)||Draft::capture(chain,tap,e,1,true)||
       Draft::capture(chain,tap,e,4,true,&cancel)||Draft::capture(chain,tap,{},4,true))return false;
    auto d=Draft::capture(chain,tap,e,4,true);
    if(!d)return false;
    const auto initial=d->snapshot(chain,tap);
    if(!initial||initial->choice||initial->can_undo||initial->can_redo||initial->revision!=1||
       initial->family!=e->pin().family()||initial->ordinal!=tap.ordinal()||
       initial->predecessor!=tap.digest()||initial->candidate!=e->pin().candidate_digest()||
       initial->receipt!=e->receipt())return false;
    if(d->choose(chain,tap,1,Choice::accept,false)||d->choose(chain,tap,1,static_cast<Choice>(99),true)||
       d->choose(chain,tap,1,Choice::accept,true,&cancel)||d->undo(chain,tap,1,true)||
       d->redo(chain,tap,1,true)||!d->choose(chain,tap,1,Choice::accept,true))return false;
    auto s=d->snapshot(chain,tap);
    if(!s||s->choice!=Choice::accept||s->revision!=2||!s->can_undo||s->can_redo||
       d->choose(chain,tap,1,Choice::reject,true)||d->choose(chain,tap,2,Choice::accept,true)||
       !d->choose(chain,tap,2,Choice::reject,true))return false;
    s=d->snapshot(chain,tap);
    if(!s||s->choice!=Choice::reject||s->revision!=3||!d->choose(chain,tap,3,Choice::defer,true))return false;
    s=d->snapshot(chain,tap);
    if(!s||s->choice!=Choice::defer||s->revision!=4||
       d->choose(chain,tap,4,Choice::accept,true)||!d->undo(chain,tap,4,true))return false;
    s=d->snapshot(chain,tap);
    if(!s||s->revision!=5||s->choice!=Choice::reject||!s->can_redo||!d->redo(chain,tap,5,true)||
       !d->undo(chain,tap,6,true)||!d->choose(chain,tap,7,Choice::accept,true))return false;
    s=d->snapshot(chain,tap);
    if(!s||s->choice!=Choice::accept||s->revision!=8||s->can_redo||
       d->redo(chain,tap,8,true)||!d->undo(chain,tap,8,true)||!d->undo(chain,tap,9,true)||
       !d->undo(chain,tap,10,true))return false;
    s=d->snapshot(chain,tap);
    return s&&s->revision==11&&!s->choice&&!s->can_undo&&s->can_redo&&
        chain.review_preflight_current(tap,e);
}
inline bool lifecycle(Chain& chain,const Tap& tap,const std::shared_ptr<const Evidence>& e){
    auto d=Draft::capture(chain,tap,e,3,true);
    if(!d)return false;
    const auto foreign=std::async(std::launch::async,[&]{
        d->invalidate();
        return !d->snapshot(chain,tap)&&!d->choose(chain,tap,1,Choice::accept,true)&&
            !d->undo(chain,tap,1,true)&&!d->redo(chain,tap,1,true);
    }).get();
    if(!foreign||!d->choose(chain,tap,1,Choice::reject,true))return false;
    std::atomic<bool> cancel{true};
    if(d->undo(chain,tap,2,true,&cancel)||d->snapshot(chain,tap,&cancel))return false;
    auto s=d->snapshot(chain,tap);
    if(!s||s->choice!=Choice::reject||s->revision!=2)return false;
    d->invalidate();
    return !d->snapshot(chain,tap)&&!d->undo(chain,tap,2,true)&&
        !d->choose(chain,tap,2,Choice::accept,true)&&chain.review_preflight_current(tap,e);
}
}
