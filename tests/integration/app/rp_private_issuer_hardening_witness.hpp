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
}
