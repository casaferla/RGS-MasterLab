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
}
