#pragma once
#include "internal/rp_private_offline_plan_preflight.hpp"
#include <QDebug>

namespace rgsml::app::internal::offline_plan_witness {
using P=RpPrivateOfflinePlanPreflight;
using Chain=P::Chain;
using O=P::Outcome;
using Slot=P::Slot;
using D=P::Disposition;
using Roster=P::Roster;
using Evidence=P::Evidence;
struct Fixture final {
    std::unique_ptr<Roster> roster;
    std::vector<Slot> slots;
};
inline bool fail(const char* stage){qWarning("AH_OFFLINE_PLAN_FAIL stage=%s",stage);return false;}
inline std::optional<P::Token> token(Fixture& f,Chain& c){
    const auto v=f.roster->snapshot(c);
    if(!v)return {};
    return P::Token{v->revision,v->identity};
}
inline std::optional<Fixture> begin(Chain& chain,const Chain::Intent& dehum){
    auto r=Roster::capture(chain,8,16,true);
    if(!r)return {};
    return Fixture{std::move(r),{{0,D::dehum,dehum,0,{}}}};
}
inline bool observe(Fixture& f,Chain& c,const Chain::DownstreamTap& tap,
    const std::shared_ptr<const Evidence>& e){
    const auto before=token(f,c);
    if(!before)return fail("observe-token");
    const auto key=f.roster->observe(c,tap,e,before->revision,true);
    const auto pending=token(f,c);
    if(!key||!pending||!f.roster->choose(c,tap,e,*key,pending->revision,Roster::Choice::accept,true))
        return fail("observe-accept");
    f.slots.push_back(Slot{tap.ordinal(),D::typed_correction,tap.intent(),*key,e});
    return true;
}
inline O inspect(ProjectSessionViewModel& project,Fixture& f,Chain& c,const Chain::PrefixPin& pin){
    const auto t=token(f,c);
    return t?P::inspect(project,*f.roster,c,pin,*t,f.slots,true):O::roster_unavailable;
}
}
