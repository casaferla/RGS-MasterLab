#pragma once
#include "internal/rp_private_offline_roster.hpp"
#include <future>
#include "rp_private_offline_presentation_witness.hpp"
#include "rp_private_offline_gui_witness.hpp"
#include "rp_private_offline_transaction_witness.hpp"

namespace rgsml::app::internal::offline_roster_witness {
using Roster=RpPrivateOfflineRoster;
using Chain=Roster::Chain;
using Tap=Roster::Tap;
using Evidence=Roster::Evidence;
using Choice=Roster::Choice;
using Family=Roster::Family;
inline bool observe(Roster& r,Chain& chain,const Tap& tap,const std::shared_ptr<const Evidence>& e){
    const auto prior=r.snapshot(chain);
    if(!prior)return false;
    const auto rev=prior->revision;
    std::atomic<bool> cancel{true};
    if(r.observe(chain,tap,e,rev,false)||r.observe(chain,tap,e,rev,true,&cancel)||
       r.observe(chain,tap,{},rev,true))return false;
    const auto key=r.observe(chain,tap,e,rev,true);
    const auto now=r.snapshot(chain);
    if(!key||!now||now->revision!=rev+1||now->rows.size()!=prior->rows.size()+1||
       now->rows.back().key!=*key||now->rows.back().family!=e->pin().family()||
       now->rows.back().ordinal!=tap.ordinal()||now->rows.back().predecessor!=tap.digest()||
       now->rows.back().candidate!=e->pin().candidate_digest()||now->rows.back().receipt!=e->receipt()||
       !now->rows.back().generation_retained||now->rows.back().choice||
       r.observe(chain,tap,e,now->revision,true)||r.choose(chain,tap,e,*key,rev,Choice::accept,true)||
       !r.choose(chain,tap,e,*key,now->revision,Choice::accept,true)||
       r.current_choice(chain,tap,e,*key)!=Choice::accept||
       !offline_presentation_witness::projection(r,chain)||
       !r.undo(chain,now->revision+1,true)||r.current_choice(chain,tap,e,*key))return false;
    if(!offline_presentation_witness::projection(r,chain)||
       !offline_gui_witness::live_decisions(r,chain,tap,e,*key)||
       !offline_transaction_witness::sequence(chain,tap,e))return false;
    qInfo("AH_OFFLINE_TRANSACTION_PASS family=%d",static_cast<int>(e->pin().family()));
    return chain.review_preflight_current(tap,e);
}
inline bool group(Roster& r,Chain& chain){
    const auto initial=r.snapshot(chain);
    if(!initial||initial->rows.size()!=15||initial->can_undo)return false;
    for(const auto& row:initial->rows)if(row.choice||row.generation_retained)return false;
    const auto rev=initial->revision;
    const auto foreign=std::async(std::launch::async,[&]{
        r.invalidate();
        return !r.snapshot(chain)&&!r.reject_family(chain,Family::declip,rev,true);
    }).get();
    std::atomic<bool> cancel{true};
    if(!foreign||r.reject_family(chain,Family::declip,rev,false)||
       r.reject_family(chain,Family::declip,rev,true,&cancel)||
       r.reject_family(chain,static_cast<Family>(99),rev,true)||r.reject_row(chain,0,rev,true)||
       !r.reject_family(chain,Family::declip,rev,true))return false;
    const auto after=r.snapshot(chain);
    if(!after||after->revision!=rev+1||!after->can_undo||after->can_redo)return false;
    unsigned count=0;
    for(const auto& row:after->rows){
        if(row.family==Family::declip){if(row.choice!=Choice::reject)return false;++count;}
        else if(row.choice)return false;
    }
    if(count<2||r.reject_family(chain,Family::declip,rev+1,true)||
       !r.undo(chain,rev+1,true))return false;
    const auto undone=r.snapshot(chain);
    if(!undone||undone->revision!=rev+2||!undone->can_redo)return false;
    for(const auto& row:undone->rows)if(row.choice)return false;
    if(!r.redo(chain,rev+2,true)||!r.undo(chain,rev+3,true))return false;
    const auto key=initial->rows.back().key;
    if(!r.reject_row(chain,key,rev+4,true)||r.redo(chain,rev+5,true))return false;
    const auto single=r.snapshot(chain);
    if(!single||single->can_redo)return false;
    for(const auto& row:single->rows)if(row.choice!=(row.key==key?std::optional<Choice>{Choice::reject}:std::nullopt))return false;
    if(!r.undo(chain,rev+5,true)||!offline_presentation_witness::sequence(r,chain)){
        qWarning("AH_OFFLINE_ROSTER_QML_FAIL stage=prior-native-sequence");
        return false;
    }
    qInfo("AH_OFFLINE_ROSTER_NATIVE_SEQUENCE_PASS");
    return !qEnvironmentVariableIsSet("RGSML_AH_QML_WORKER_TEST")||
        offline_gui_witness::sequence(r,chain);
}
}
