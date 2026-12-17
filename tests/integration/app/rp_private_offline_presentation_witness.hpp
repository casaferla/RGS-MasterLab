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
       view->can_redo!=source->can_redo)return false;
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
}
