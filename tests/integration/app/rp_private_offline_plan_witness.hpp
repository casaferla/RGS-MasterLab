#pragma once
#include "internal/rp_private_offline_pilot.hpp"
#include <QDebug>

namespace rgsml::app::internal::offline_plan_witness {
using P=RpPrivateOfflinePlanPreflight;
using Chain=P::Chain;
using O=P::Outcome;
using Slot=P::Slot;
using D=P::Disposition;
using Roster=P::Roster;
using Evidence=P::Evidence;
using Pilot=RpPrivateOfflinePilot;
struct Fixture final {
    std::unique_ptr<Pilot> pilot;
    Roster* roster;
    std::vector<Slot> manifestSlots;
    std::optional<Pilot::Transaction::Witness> latestWitness{};
};
inline bool fail(const char* stage){qWarning("AH_OFFLINE_PLAN_FAIL stage=%s",stage);return false;}
inline std::optional<P::Token> token(Fixture& f,Chain& c){
    const auto v=f.roster->snapshot(c);
    if(!v)return {};
    return P::Token{v->revision,v->identity};
}
inline std::optional<Fixture> begin(Chain& chain,const Chain::Intent& dehum){
    std::atomic<bool> cancel{true};
    if(Pilot::capture(chain,8,16,false)||Pilot::capture(chain,8,16,true,&cancel))return {};
    auto pilot=Pilot::capture(chain,8,16,true);
    if(!pilot)return {};
    auto* r=&pilot->roster();
    return Fixture{std::move(pilot),r,{{0,D::dehum,dehum,0,{},{},chain.independent_dehum_identity()}}};
}
using DecisionDispatch=std::function<bool(Pilot&,Roster::Key)>;
inline bool observe(Fixture& f,Chain& c,const Chain::DownstreamTap& tap,
    const std::shared_ptr<const Evidence>& e,const DecisionDispatch& dispatch={}){
    const auto before=token(f,c);
    if(!before)return fail("observe-token");
    if(f.pilot->observe(tap,e,*before,false))return fail("observe-explicit");
    const auto key=f.pilot->observe(tap,e,*before,true);
    const auto pending=token(f,c);
    if(!key||!pending||f.pilot->prepare_stage(tap,e,*pending,*key,true))
        return fail("observe-pending");
    auto& binding=f.pilot->binding();
    const auto target=QString::number(static_cast<qulonglong>(*key));
    if(dispatch?!dispatch(*f.pilot,*key):
        !binding.submitKey(QStringLiteral("accept"),binding.revision_key(),target,true))
        return fail("observe-accept");
    const auto accepted=token(f,c);
    if(!accepted||f.pilot->prepare_stage(tap,e,*pending,*key,true))
        return fail("observe-prepare");
    const auto witness=f.pilot->prepare_stage(tap,e,*accepted,*key,true);
    if(!witness)return fail("observe-witness");
    f.latestWitness.emplace(*witness);
    f.manifestSlots.push_back(Slot{tap.ordinal(),D::typed_correction,tap.intent(),*key,e});
    return true;
}
inline bool reconcile_latest(Fixture& f,const Chain::PrefixPin& pin,
    const std::shared_ptr<const Evidence>& evidence){
    return f.latestWitness&&f.pilot->reconcile_stage(pin,evidence,*f.latestWitness,true)==
        Pilot::Transaction::Reconciliation::matched_draft;
}
inline bool reviewed_end_to_end(ProjectSessionViewModel& project,Fixture& f,Chain& c,
    const Chain::PrefixPin& pin,std::size_t expected){
    const auto t=token(f,c);
    if(!t||pin.count()!=expected||f.manifestSlots.size()!=expected)return fail("e2e-count");
    const auto native=rp_native_view_digest(pin.carrier()->view());
    const auto report=f.pilot->finalize(project,*t,true);
    if(!native||report.outcome!=O::matched_plan||report.stages!=expected||
       report.digest!=native||report.digest!=pin.digest())return fail("e2e-native-digest");
    const auto snapshot=f.roster->snapshot(c);
    if(!snapshot||snapshot->rows.size()+1U!=expected)return fail("e2e-rows");
    for(const auto& row:snapshot->rows)
        if(row.choice!=Roster::Choice::accept||row.generation_retained)return fail("e2e-retired-accepted");
    for(const auto& entry:f.manifestSlots)
        if(entry.disposition==D::typed_correction&&!entry.evidence.expired())return fail("e2e-retained-evidence");
    return true;
}
inline O inspect(ProjectSessionViewModel& project,Fixture& f,Chain& c,const Chain::PrefixPin& pin){
    const auto t=token(f,c);
    return t?P::inspect(project,*f.roster,c,pin,*t,f.manifestSlots,true):O::roster_unavailable;
}
// Positive complete plans must match all slots and native Project gates.
// Refuse stale tokens, missing/extra/reordered slots and wrong disposition.
inline bool complete(ProjectSessionViewModel& project,Fixture& f,Chain& c,const Chain::PrefixPin& pin,
    bool expectMatch){
    const auto t=token(f,c);
    if(!t)return fail("complete-token");
    const auto run=[&](const std::vector<Slot>& s,const P::Token& stamp,bool explicitChoice=true,
        const std::atomic<bool>* cancel=nullptr){
        return P::inspect(project,*f.roster,c,pin,stamp,s,explicitChoice,cancel);
    };
    if(!expectMatch){
        const auto report=f.pilot->finalize(project,*t,true);
        return run(f.manifestSlots,*t)==O::slot_count_mismatch&&
            report.outcome==O::review_not_matched&&!report.digest&&!report.stages;
    }
    if(run(f.manifestSlots,*t)!=O::matched_plan)return fail("complete-match");
    const auto report=f.pilot->finalize(project,*t,true);
    if(report.outcome!=O::matched_plan||report.stages!=pin.count()||report.digest!=pin.digest())
        return fail("pilot-derived-match");
    std::atomic<bool> cancel{true};
    if(run(f.manifestSlots,*t,false)!=O::explicit_choice_missing||
       run(f.manifestSlots,*t,true,&cancel)!=O::cancelled||
       f.pilot->finalize(project,*t,false).outcome!=O::explicit_choice_missing||
       f.pilot->finalize(project,*t,true,&cancel).outcome!=O::cancelled)return fail("explicit-cancel");
    auto missing=f.manifestSlots;missing.pop_back();
    auto extra=f.manifestSlots;extra.push_back(extra.back());
    if(run(missing,*t)!=O::slot_count_mismatch||run(extra,*t)!=O::slot_count_mismatch)
        return fail("count");
    auto reordered=f.manifestSlots;std::swap(reordered[0],reordered[1]);
    auto wrong=f.manifestSlots;wrong[1].disposition=D::explicit_noop;
    if(run(reordered,*t)!=O::slot_identity_mismatch||run(wrong,*t)!=O::slot_identity_mismatch)
        return fail("order-kind");
    wrong=f.manifestSlots;wrong[0].dehumStage.reset();
    if(run(wrong,*t)!=O::slot_identity_mismatch)return fail("missing-dehum-stage");
    wrong=f.manifestSlots;
    const auto unrelated=std::make_shared<const int>(0);
    wrong[0].dehumStage=unrelated;
    if(run(wrong,*t)!=O::slot_identity_mismatch)return fail("foreign-dehum-stage");
    wrong=f.manifestSlots;wrong[1].dehumStage=wrong[0].dehumStage;
    if(run(wrong,*t)!=O::slot_identity_mismatch)return fail("dehum-stage-on-typed-slot");
    wrong=f.manifestSlots;wrong[1].intent=wrong[0].intent;
    if(run(wrong,*t)!=O::slot_identity_mismatch)return fail("intent");
    wrong=f.manifestSlots;wrong[1].evidence.reset();
    if(run(wrong,*t)!=O::review_not_matched)return fail("missing-review");
    wrong=f.manifestSlots;
    if(wrong.size()>2){
        wrong[1].evidence=wrong[2].evidence;
        if(run(wrong,*t)!=O::review_not_matched)return fail("foreign-retired-review");
    }
    wrong=f.manifestSlots;wrong[1].row=0;
    if(run(wrong,*t)!=O::review_not_matched)return fail("missing-row");
    auto foreign=Roster::capture(c,8,16,true);
    if(!foreign||P::inspect(project,*foreign,c,pin,*t,f.manifestSlots,true)!=O::revision_mismatch)
        return fail("foreign-roster");
    if(!f.roster->reject_row(c,f.manifestSlots[1].row,t->revision,true))return fail("reject");
    const auto rejected=token(f,c);
    if(!rejected||run(f.manifestSlots,*t)!=O::revision_mismatch||
       run(f.manifestSlots,*rejected)!=O::decision_not_accepted||
       f.pilot->finalize(project,*t,true).outcome!=O::revision_mismatch||
       f.pilot->finalize(project,*rejected,true).outcome!=O::decision_not_accepted)
        return fail("rejected-plan");
    if(!f.roster->undo(c,rejected->revision,true))return fail("undo");
    const auto restored=token(f,c);
    if(!restored||run(f.manifestSlots,*t)!=O::revision_mismatch||run(f.manifestSlots,*restored)!=O::matched_plan)
        return fail("restored-new-revision");
    const auto restoredReport=f.pilot->finalize(project,*restored,true);
    if(restoredReport.outcome!=O::matched_plan||restoredReport.stages!=pin.count()||
       restoredReport.digest!=pin.digest())return fail("pilot-restored");
    qInfo("AH_OFFLINE_PILOT_DERIVED_PASS");
    qInfo("AH_OFFLINE_PLAN_DEHUM_IDENTITY_PASS");
    return true;
}
}
