#pragma once
#include "internal/rp_private_offline_presentation.hpp"

namespace rgsml::app::internal::offline_presentation_witness {
using P=RpPrivateOfflinePresentation;
using Roster=P::Roster;
using Chain=P::Chain;
using State=P::DraftState;
using Gesture=P::RowGesture;
inline bool projection(Roster& roster,Chain& chain){
    const auto source=roster.snapshot(chain);
    const auto view=P::snapshot(roster,chain);
    if(!source||!view||view->token.revision!=source->revision||
       view->token.identity.expired()||source->identity.owner_before(view->token.identity)||
       view->token.identity.owner_before(source->identity)||
       view->rows.size()!=source->rows.size()||view->can_undo!=source->can_undo||
       view->can_redo!=source->can_redo||
       view->independent_dehum_recorded==chain.independent_dehum_identity().expired())return false;
    std::size_t sum=0;
    for(const auto& f:view->families){
        std::size_t pending=0,accepted=0,deferred=0,rejected=0;
        for(std::size_t i=0;i<view->rows.size();++i){
            const auto& row=view->rows[i];const auto& raw=source->rows[i];
            if(row.key!=raw.key||row.family!=raw.family||row.ordinal!=raw.ordinal||
               row.generation_retained!=raw.generation_retained)return false;
            const auto expected=raw.choice==P::Choice::accept?State::accepted:
                raw.choice==P::Choice::defer?State::deferred:
                raw.choice==P::Choice::reject?State::rejected:State::pending;
            if(row.draft!=expected||row.visible()!=(expected!=State::rejected))return false;
            if(row.family!=f.family)continue;
            switch(expected){
                case State::pending:++pending;break;
                case State::accepted:++accepted;break;
                case State::deferred:++deferred;break;
                case State::rejected:++rejected;break;
            }
        }
        if(f.pending!=pending||f.accepted!=accepted||f.deferred!=deferred||
           f.rejected!=rejected||f.visible()!=pending+accepted+deferred||
           f.can_reject()!=(pending+accepted+deferred!=0))return false;
        sum+=f.total();
    }
    return sum==source->rows.size();
}
inline bool sequence(Roster& roster,Chain& chain){
    const auto initial=P::snapshot(roster,chain);
    if(!initial||initial->rows.size()!=15||initial->can_undo||!projection(roster,chain))return false;
    const auto first=std::find_if(initial->rows.begin(),initial->rows.end(),
        [](const P::Row& r){return r.family==P::Family::declip;});
    if(first==initial->rows.end())return false;
    const auto key=first->key;
    std::atomic<bool> cancel{true};
    if(P::snapshot(roster,chain,&cancel)||
       P::gesture(roster,chain,initial->token,key,Gesture::trash,false)||
       P::gesture(roster,chain,initial->token,key,Gesture::swipe_preview,true)||
       P::gesture(roster,chain,initial->token,key,Gesture::swipe_cancelled,true)||
       P::gesture(roster,chain,initial->token,key,static_cast<Gesture>(99),true)||
       P::gesture(roster,chain,initial->token,key,Gesture::trash,true,&cancel)||
       P::gesture(roster,chain,initial->token,0,Gesture::trash,true)||
       P::undo(roster,chain,initial->token,true))return false;
    auto foreign=Roster::capture(chain,32,8,true);
    if(!foreign)return false;
    const auto foreignView=P::snapshot(*foreign,chain);
    if(!foreignView)return false;
    const P::Token wrong{initial->token.revision,foreignView->token.identity};
    if(P::gesture(roster,chain,wrong,key,Gesture::trash,true))return false;
    const auto unchanged=P::snapshot(roster,chain);
    if(!unchanged||unchanged->token.revision!=initial->token.revision||
       !P::gesture(roster,chain,initial->token,key,Gesture::swipe_completed,true))return false;
    const auto single=P::snapshot(roster,chain);
    if(!single||single->token.revision!=initial->token.revision+1||
       !single->can_undo||single->can_redo||!projection(roster,chain))return false;
    for(const auto& row:single->rows)if(row.visible()!=(row.key!=key))return false;
    if(P::gesture(roster,chain,initial->token,key,Gesture::trash,true)||
       P::gesture(roster,chain,single->token,key,Gesture::trash,true)||
       P::undo(roster,chain,single->token,false)||
       !P::undo(roster,chain,single->token,true))return false;
    const auto undone=P::snapshot(roster,chain);
    if(!undone||undone->can_undo||!undone->can_redo)return false;
    for(const auto& row:undone->rows)if(!row.visible())return false;
    if(!P::redo(roster,chain,undone->token,true))return false;
    const auto redone=P::snapshot(roster,chain);
    if(!redone||!redone->can_undo||redone->can_redo||!projection(roster,chain))return false;
    for(const auto& row:redone->rows)if(row.visible()!=(row.key!=key))return false;
    if(P::reject_family(roster,chain,redone->token,static_cast<P::Family>(99),true)||
       P::reject_family(roster,chain,redone->token,P::Family::declip,false)||
       P::reject_family(roster,chain,redone->token,P::Family::declip,true,&cancel)||
       !P::reject_family(roster,chain,redone->token,P::Family::declip,true))return false;
    const auto bulk=P::snapshot(roster,chain);
    if(!bulk||bulk->token.revision!=redone->token.revision+1||!projection(roster,chain))return false;
    std::size_t rejected=0;
    for(const auto& row:bulk->rows){
        if(row.family==P::Family::declip){if(row.visible())return false;++rejected;}
        else if(!row.visible())return false;
    }
    if(rejected<2||P::reject_family(roster,chain,bulk->token,P::Family::declip,true)||
       !P::undo(roster,chain,bulk->token,true))return false;
    const auto partial=P::snapshot(roster,chain);
    if(!partial||!partial->can_redo||!projection(roster,chain))return false;
    for(const auto& row:partial->rows)if(row.visible()!=(row.key!=key))return false;
    if(!P::undo(roster,chain,partial->token,true))return false;
    const auto all=P::snapshot(roster,chain);
    if(!all||all->can_undo||!all->can_redo||!projection(roster,chain))return false;
    for(const auto& row:all->rows)if(!row.visible())return false;
    // A new explicit action after Undo must discard the previous redo branch.
    if(!P::gesture(roster,chain,all->token,key,Gesture::trash,true))return false;
    const auto branch=P::snapshot(roster,chain);
    if(!branch||branch->can_redo||P::redo(roster,chain,branch->token,true)||
       !P::undo(roster,chain,branch->token,true))return false;
    return projection(roster,chain);
}
}
