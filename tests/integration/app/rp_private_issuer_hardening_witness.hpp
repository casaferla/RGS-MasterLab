#pragma once
#include "internal/rp_private_native_issuer_session.hpp"

namespace rgsml::app::internal::issuer_witness {
using Session=RpPrivateNativeIssuerSession;
using Review=Session::Review;
using Observation=Session::Observation;
using Purpose=Session::Purpose;

// Software-only witness: no native installation or command submission.
inline bool reentry(const Observation& exact,const std::weak_ptr<const void>& issuer){
    Session* ptr=nullptr;
    unsigned calls=0;
    bool nestedDenied=false;
    Session approving(Purpose::physical_protection,issuer,[&](const auto& observed){
        ++calls;
        nestedDenied=!ptr->approve(observed,true);
        return true;
    });
    ptr=&approving;
    if(approving.approve(exact,true)||!nestedDenied||calls!=1||
       approving.phase()!=Session::Phase::terminal||approving.source().query(exact))return false;
    bool refresh=false;
    nestedDenied=false;
    Review::NativeIssuer source;
    Session querying(Purpose::physical_protection,issuer,[&](const auto& observed){
        if(refresh)nestedDenied=!source.query(observed);
        return true;
    });
    if(!querying.approve(exact,true))return false;
    source=querying.source();
    const auto grant=source.query(exact);
    if(!grant||grant->lifetime.expired())return false;
    refresh=true;
    return !source.query(exact)&&nestedDenied&&grant->lifetime.expired()&&
        querying.phase()==Session::Phase::terminal&&!source.query(exact);
}

inline bool stale_scope(const Observation& exact,const Observation& other){
    auto issuer=std::make_shared<const int>(616);
    unsigned calls=0;
    Session session(Purpose::physical_protection,issuer,[&](const auto&){++calls;return true;});
    if(!session.approve(exact,true))return false;
    const auto source=session.source();
    const auto grant=source.query(exact);
    if(!grant||calls!=2||source.query(other)||grant->lifetime.expired()||
       session.phase()!=Session::Phase::approved||calls!=2)return false;
    issuer.reset();
    return !source.query(other)&&grant->lifetime.expired()&&calls==2&&
        session.phase()==Session::Phase::terminal&&!source.query(exact);
}

inline bool aliases(const Observation& exact,const std::weak_ptr<const void>& independent){
    unsigned decisions=0,queries=0,boundaries=0;
    const std::weak_ptr<const void> input=exact.input_identity;
    for(const auto& issuer:{exact.owner_identity,input}){
        Session session(Purpose::physical_protection,issuer,[&](const auto&){++decisions;return true;});
        if(session.approve(exact,true)||session.phase()!=Session::Phase::terminal)return false;
        const auto query=[&](const auto&)->std::optional<Review::NativeGrant>{++queries;return {};};
        const auto boundary=[&]{++boundaries;return true;};
        const auto p=Review::compose_native_admission({issuer,query},{independent,query},boundary);
        const auto a=Review::compose_native_admission({independent,query},{issuer,query},boundary);
        if(p(exact)||a(exact))return false;
    }
    return decisions==0&&queries==0&&boundaries==0;
}

inline bool boundary(const Observation& exact,const Observation& other,
    const std::weak_ptr<const void>& protection,const std::weak_ptr<const void>& audition){
    unsigned boundaries=0,queries=0;
    const auto query=[&](const auto&)->std::optional<Review::NativeGrant>{++queries;return {};};
    const auto count=[&]{++boundaries;return true;};
    const auto invalid=Review::compose_native_admission({protection,query},{protection,query},count);
    if(invalid(exact)||boundaries||queries)return false;
    auto ephemeral=std::make_shared<const int>(617);
    const auto revoked=Review::compose_native_admission({ephemeral,query},{audition,query},
        [&]{++boundaries;ephemeral.reset();return true;});
    if(revoked(exact)||boundaries!=1||queries||revoked(exact)||boundaries!=1)return false;
    Session p(Purpose::physical_protection,protection,[](const auto&){return true;});
    Session a(Purpose::audition_permission,audition,[](const auto&){return true;});
    if(!p.approve(exact,true)||!a.approve(exact,true))return false;
    const auto sealed=Review::compose_native_admission(p.source(),a.source(),count);
    if(!sealed(exact))return false;
    const auto before=boundaries;
    return !sealed(other)&&!sealed(exact)&&boundaries==before;
}

inline bool retained_identity(const Observation& exact,
    const std::weak_ptr<const void>& protection,const std::weak_ptr<const void>& audition){
    Session p(Purpose::physical_protection,protection,[](const auto&){return true;});
    Session a(Purpose::audition_permission,audition,[](const auto&){return true;});
    if(!p.approve(exact,true)||!a.approve(exact,true))return false;
    auto composition=Review::compose_native_admission(p.source(),a.source());
    const auto grants=composition(exact);
    if(!grants)return false;
    const auto identities=grants->identities();
    const auto held=identities.protection.lock();
    if(!held||!identities.independent()||!identities.protection_validity)return false;
    if(!p.revoke()||identities.protection.expired()||identities.protection_validity->live())return false;
    return !identities.independent()&&!identities.matches(identities)&&!grants->scoped_for(exact)&&
        !composition(exact);
}

inline bool composer_lifetime(const Observation& exact,const Observation& other,
    const std::weak_ptr<const void>& protection,const std::weak_ptr<const void>& audition){
    Session p(Purpose::physical_protection,protection,[](const auto&){return true;});
    Session a(Purpose::audition_permission,audition,[](const auto&){return true;});
    if(!p.approve(exact,true)||!a.approve(exact,true))return false;
    auto compose=Review::compose_native_admission(p.source(),a.source());
    auto copy=compose;
    const auto grants=compose(exact);
    if(!grants||!grants->identities().independent())return false;
    compose={};
    if(!grants->identities().independent()||!copy(exact))return false;
    copy={};
    if(grants->identities().independent()||grants->identities().composition_validity->live())return false;
    const auto fresh=Review::compose_native_admission(p.source(),a.source());
    const auto next=fresh(exact);
    if(!next||!next->identities().independent()||fresh(other))return false;
    return !next->identities().independent()&&!fresh(exact)&&
        next->identities().protection_validity->live()&&next->identities().audition_validity->live();
}

inline bool latch_substitution(const Observation& exact,
    const std::weak_ptr<const void>& protection,const std::weak_ptr<const void>& audition){
    Session p(Purpose::physical_protection,protection,[](const auto&){return true;});
    Session a(Purpose::audition_permission,audition,[](const auto&){return true;});
    if(!p.approve(exact,true)||!a.approve(exact,true))return false;
    const auto composed=Review::compose_native_admission(p.source(),a.source());
    const auto grants=composed(exact);
    if(!grants)return false;
    const auto ids=grants->identities();
    auto stripped=ids;stripped.protection_validity.reset();
    auto changed=ids;
    auto latch=std::make_shared<platform::windows::internal::NativeRevocationLatch>();
    changed.composition_validity=latch;
    if(!ids.matches(ids)||ids.matches(stripped)||ids.matches(changed)||!changed.independent())return false;
    latch->revoke();
    return !changed.independent()&&!ids.matches(changed)&&ids.independent();
}

inline bool complete_envelope(const Observation& exact,
    const std::weak_ptr<const void>& protection,const std::weak_ptr<const void>& audition){
    Session p(Purpose::physical_protection,protection,[](const auto&){return true;});
    Session a(Purpose::audition_permission,audition,[](const auto&){return true;});
    if(!p.approve(exact,true)||!a.approve(exact,true))return false;
    const auto compose=Review::compose_native_admission(p.source(),a.source());
    const auto pair=compose(exact);
    if(!pair||!pair->native_eligible_for(exact)||!pair->identities().native_eligible())return false;
    auto stripped=*pair;
    stripped.physical_protection.validity.reset();
    if(!stripped.scoped_for(exact)||stripped.native_eligible_for(exact))return false;
    stripped=*pair;stripped.audition_permission.validity.reset();
    if(!stripped.scoped_for(exact)||stripped.native_eligible_for(exact))return false;
    stripped=*pair;stripped.composition_validity.reset();
    return stripped.scoped_for(exact)&&!stripped.native_eligible_for(exact);
}

inline bool distinct_envelope(const Observation& exact,
    const std::weak_ptr<const void>& protection,const std::weak_ptr<const void>& audition){
    Session p(Purpose::physical_protection,protection,[](const auto&){return true;});
    Session a(Purpose::audition_permission,audition,[](const auto&){return true;});
    if(!p.approve(exact,true)||!a.approve(exact,true))return false;
    const auto compose=Review::compose_native_admission(p.source(),a.source());
    const auto pair=compose(exact);
    if(!pair)return false;
    const auto ids=pair->identities();
    if(!ids.native_eligible())return false;
    auto duplicate=ids;duplicate.audition_validity=duplicate.protection_validity;
    if(duplicate.native_eligible())return false;
    duplicate=ids;duplicate.composition_validity=duplicate.protection_validity;
    if(duplicate.native_eligible())return false;
    duplicate=ids;duplicate.composition_validity=duplicate.audition_validity;
    return !duplicate.native_eligible()&&ids.native_eligible();
}

inline bool aliased_envelope(const Observation& exact,
    const std::weak_ptr<const void>& protection,const std::weak_ptr<const void>& audition){
    Session p(Purpose::physical_protection,protection,[](const auto&){return true;});
    Session a(Purpose::audition_permission,audition,[](const auto&){return true;});
    if(!p.approve(exact,true)||!a.approve(exact,true))return false;
    const auto compose=Review::compose_native_admission(p.source(),a.source());
    const auto pair=compose(exact);
    if(!pair)return false;
    const auto ids=pair->identities();
    if(!ids.native_eligible())return false;
    for(const auto& lease:ids.leases()){
        const auto held=lease.lock();
        if(!held)return false;
        // Real latch pointer, foreign control block; no forged object or dereference.
        const Review::ExternalIdentities::Latch alias(held,ids.composition_validity.get());
        auto bad=ids;bad.composition_validity=alias;
        if(!bad.independent()||bad.native_eligible())return false;
    }
    return ids.native_eligible();
}

inline bool revoked_envelope(const Observation& exact,
    const std::weak_ptr<const void>& protection,const std::weak_ptr<const void>& audition){
    Session p(Purpose::physical_protection,protection,[](const auto&){return true;});
    Session a(Purpose::audition_permission,audition,[](const auto&){return true;});
    if(!p.approve(exact,true)||!a.approve(exact,true))return false;
    auto compose=Review::compose_native_admission(p.source(),a.source());
    const auto pair=compose(exact);
    if(!pair||!pair->native_eligible_for(exact))return false;
    const auto held=pair->audition_permission.lifetime.lock();
    if(!held||!a.revoke()||pair->audition_permission.lifetime.expired())return false;
    return !pair->native_eligible_for(exact)&&!pair->identities().complete_validity()&&
        !compose(exact);
}
}
