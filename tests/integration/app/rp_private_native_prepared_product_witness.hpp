#pragma once
#include "internal/rp_private_review_product_port.hpp"

namespace rgsml::app::internal::prepared_witness {
using Port=RpPrivateReviewProductPort;
using Review=Port::Review;
using Handoff=Port::Handoff;
using Weak=Handoff::Weak;
struct Context final {
    Port& port;
    Review::Chain& chain;
    const Review::Chain::DownstreamTap& tap;
    std::shared_ptr<const Review::Input> input;
    Review::Mode mode;
    Weak protection,audition;
    bool native;
    [[nodiscard]] Port::Prepared prepare(Handoff::Decision p,Handoff::Decision a,
        bool choice=true,const std::atomic<bool>* cancel=nullptr)const{
        return port.prepare_native_handoff(chain,tap,input,mode,choice,protection,std::move(p),
            audition,std::move(a),cancel);
    }
    [[nodiscard]] bool approve_p(Port::Prepared p,bool choice=true,const std::atomic<bool>* cancel=nullptr)const{
        return port.approve_prepared_protection(std::move(p),chain,tap,input,choice,cancel);
    }
    [[nodiscard]] bool approve_a(Port::Prepared p,bool choice=true,const std::atomic<bool>* cancel=nullptr)const{
        return port.approve_prepared_audition(std::move(p),chain,tap,input,choice,cancel);
    }
    [[nodiscard]] bool quiet()const{
        return port.ready()&&!port.retained()&&port.recovery_key().isEmpty();
    }
};
// No synthetic authority is permitted to reach physical installation.
inline bool preparation(const Context& c){
    unsigned calls=0;
    const auto decision=[&](const auto&){++calls;return true;};
    std::atomic<bool> cancelled{true};
    if(c.prepare(decision,decision,false)||c.prepare(decision,decision,true,&cancelled)||
       c.prepare({},decision)||c.prepare(decision,{})||
       c.port.prepare_native_handoff(c.chain,c.tap,c.input,c.mode,true,c.protection,decision,c.protection,decision)||
       c.approve_p({})||c.approve_a({})||c.port.cancel_prepared({},true)||calls||!c.quiet())return false;
    auto p=c.prepare(decision,decision);
    if(bool(p)!=c.native||calls||!c.quiet())return false;
    if(!p)return true;
    return p->phase()==Handoff::Phase::fresh&&c.port.cancel_prepared(p,true)&&
        p->phase()==Handoff::Phase::terminal&&!c.approve_p(p)&&!calls&&c.quiet();
}

inline bool decisions(const Context& c){
    unsigned pCalls=0,aCalls=0;
    auto p=c.prepare([&](const auto&){++pCalls;return true;},
        [&](const auto&){++aCalls;return true;});
    if(bool(p)!=c.native||pCalls||aCalls)return false;
    if(!p)return c.quiet();
    if(c.approve_a(p)||c.approve_p(p,false)||pCalls||aCalls||
       !c.approve_p(p)||pCalls!=1||aCalls||c.approve_p(p)||c.approve_a(p,false))return false;
    if(!c.approve_a(p)||pCalls!=3||aCalls!=1||p->phase()!=Handoff::Phase::both_approved||
       c.port.cancel_prepared(p,false)||!c.quiet())return false;
    return c.port.cancel_prepared(p,true)&&p->phase()==Handoff::Phase::terminal&&c.quiet();
}

inline bool changed_owner(const Context& c,QObject& root){
    unsigned calls=0;
    const auto p=c.prepare([&](const auto&){++calls;root.setProperty("monitorExclusive",true);return true;},
        [](const auto&){return true;});
    if(bool(p)!=c.native)return false;
    if(!p)return !calls&&c.quiet();
    const bool approved=c.approve_p(p);
    root.setProperty("monitorExclusive",false);
    if(approved||calls!=1||p->phase()!=Handoff::Phase::terminal||!c.quiet())return false;
    const auto q=c.prepare([&](const auto&){++calls;return true;},[](const auto&){return true;});
    if(!q)return false;
    Port other;
    if(other.approve_prepared_protection(q,c.chain,c.tap,c.input,true)||other.cancel_prepared(q,true)||
       q->phase()!=Handoff::Phase::fresh||calls!=1)return false;
    std::atomic<bool> cancelled{true};
    return !c.approve_p(q,true,&cancelled)&&q->phase()==Handoff::Phase::terminal&&calls==1&&c.quiet();
}

inline bool denied_installation(const Context& c){
    unsigned pCalls=0,aCalls=0,parkCalls=0,endpointCalls=0,deviceCalls=0,commandCalls=0;
    auto p=c.prepare([&](const auto&){++pCalls;return true;},[&](const auto&){++aCalls;return true;});
    if(bool(p)!=c.native)return false;
    if(!p)return c.quiet()&&!pCalls&&!aCalls;
    const auto park=[&](const auto&){++parkCalls;return false;};
    const auto endpoint=[&](const auto&,const auto&){++endpointCalls;return false;};
    const auto protection=[&](const auto&,const auto&){++deviceCalls;return false;};
    const auto command=[&](const auto&,const auto&,const auto&){++commandCalls;return false;};
    const auto open=[&](bool choice){return c.port.open_prepared_native(p,c.chain,c.tap,c.input,
        choice,park,protection,endpoint,command);};
    if(open(true)||!c.approve_p(p)||!c.approve_a(p)||open(false)||parkCalls||
       endpointCalls||deviceCalls||commandCalls)return false;
    // Explicit opening is deliberately refused at the parked policy,
    // before native grants are queried or any candidate can be installed.
    if(open(true)||parkCalls!=1||endpointCalls||deviceCalls||commandCalls||
       p->phase()!=Handoff::Phase::terminal||!c.quiet()||open(true))return false;
    return parkCalls==1;
}
}
