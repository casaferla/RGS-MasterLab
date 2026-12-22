#pragma once
#include "rp_private_offline_plan_preflight.hpp"
#include "rp_private_offline_main_host.hpp"

namespace rgsml::app::internal {
// Explicit owner-thread composition for the offline pilot. The caller
// still owns the native chain and all independent render/stage policies.
// Publication is a separate explicit reviewed offline command; no audio endpoint
// or implicit approval.
class RpPrivateOfflinePilot final {
public:
    using Plan=RpPrivateOfflinePlanPreflight;
    using Transaction=RpPrivateOfflineTransactionPreflight;
    using Chain=Plan::Chain;
    using Roster=Plan::Roster;
    using Token=Plan::Token;
    using Key=Plan::Key;
    using Evidence=Plan::Evidence;
    using Outcome=Plan::Outcome;
    using Binding=RpPrivateOfflineGuiBinding;
    RpPrivateOfflinePilot(const RpPrivateOfflinePilot&)=delete;
    RpPrivateOfflinePilot& operator=(const RpPrivateOfflinePilot&)=delete;
    [[nodiscard]] static std::unique_ptr<RpPrivateOfflinePilot> capture(Chain& chain,
        std::size_t rowCapacity,std::size_t historyCapacity,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice||stopped(cancel))return {};
        try{
            auto roster=Roster::capture(chain,rowCapacity,historyCapacity,true,cancel);
            if(!roster)return {};
            auto pilot=std::unique_ptr<RpPrivateOfflinePilot>(
                new RpPrivateOfflinePilot(chain,std::move(roster)));
            return pilot->binding_.available()&&!stopped(cancel)?std::move(pilot):nullptr;
        }catch(...){return {};}
    }
    [[nodiscard]] Roster& roster()noexcept{return *roster_;}
    [[nodiscard]] Binding& binding()noexcept{return binding_;}
    [[nodiscard]] std::optional<Token> token(const std::atomic<bool>* cancel=nullptr){
        if(!ready())return {};
        Guard guard{busy_};
        return current_token(cancel);
    }
    // Register the exact review; the user-facing binding remains the
    // decision surface. Observation never manufactures an acceptance.
    [[nodiscard]] std::optional<Key> observe(const Chain::DownstreamTap& tap,
        const std::shared_ptr<const Evidence>& evidence,const Token& stamp,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!ready()||!explicitChoice||stopped(cancel))return {};
        Guard guard{busy_};
        const auto now=current_token(cancel);
        if(!now||!same(stamp,*now))return {};
        const auto key=roster_->observe(chain_,tap,evidence,stamp.revision,true,cancel);
        if(!key)return {};
        if(!binding_.refresh()||stopped(cancel))return {};
        return key;
    }
    [[nodiscard]] std::optional<Transaction::Witness> prepare_stage(
        const Chain::DownstreamTap& tap,const std::shared_ptr<const Evidence>& evidence,
        const Token& stamp,Key key,bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!ready()||!explicitChoice||stopped(cancel))return {};
        Guard guard{busy_};
        return Transaction::capture(*roster_,chain_,tap,evidence,stamp,key,true,cancel);
    }
    // The independently authorized native stage must already have been
    // appended by its original owner. This is diagnostic reconciliation.
    [[nodiscard]] Transaction::Reconciliation reconcile_stage(const Chain::PrefixPin& prefix,
        const std::shared_ptr<const Evidence>& evidence,const Transaction::Witness& witness,
        bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice)return Transaction::Reconciliation::explicit_choice_missing;
        if(stopped(cancel))return Transaction::Reconciliation::cancelled;
        if(!ready())return Transaction::Reconciliation::roster_unavailable;
        Guard guard{busy_};
        return Transaction::reconcile(*roster_,chain_,prefix,evidence,witness,true,cancel);
    }
    struct Report final {
        Outcome outcome;
        std::size_t stages=0;
        std::optional<RpNativePcmDigest> digest{};
    };
    // Full offline preflight; the report contains metadata only. In
    // particular it cannot be consumed by a renderer or Project writer.
    [[nodiscard]] Report finalize(ProjectSessionViewModel& project,const Token& stamp,
        bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice)return {Outcome::explicit_choice_missing};
        if(stopped(cancel))return {Outcome::cancelled};
        if(!ready())return {Outcome::roster_unavailable};
        Guard guard{busy_};
        try{
            const auto before=current_token(cancel);
            if(!before)return {stopped(cancel)?Outcome::cancelled:Outcome::roster_unavailable};
            if(!same(stamp,*before))return {Outcome::revision_mismatch};
            const auto prefix=chain_.complete(cancel);
            if(!prefix)return {stopped(cancel)?Outcome::cancelled:Outcome::incomplete_or_stale};
            const auto derived=Plan::derive(*roster_,chain_,*prefix,stamp,true,cancel);
            if(derived.outcome!=Outcome::matched_plan)return {derived.outcome};
            const auto checked=Plan::inspect(project,*roster_,chain_,*prefix,stamp,derived.manifestEntries,true,cancel);
            if(checked!=Outcome::matched_plan)return {checked};
            return {checked,prefix->count(),prefix->digest()};
        }catch(...){return {Outcome::preflight_exception};}
    }
    // Product-side offline transaction: unlike finalize(), this explicit
    // command consumes the reviewed plan and installs its exact PREPARED
    // carrier while the sink is empty. No authority for physical playback.
    [[nodiscard]] core::Status publish(ProjectSessionViewModel& project,const Token& stamp,
        bool explicitChoice,std::unique_ptr<RpOrdinaryProjectCommit::SerialHistory>& history,
        const std::atomic<bool>* cancel=nullptr){
        const auto fail=[](const char* reason){return core::Status::failure(
            core::Error{core::ErrorCode::InvalidState,reason});};
        if(!ready()||!explicitChoice||history||stopped(cancel))
            return fail("AH_OFFLINE_PUBLISH_NOT_ADMITTED");
        Guard guard{busy_};
        try{
            const auto now=current_token(cancel);
            if(!now||!same(stamp,*now))return fail("AH_OFFLINE_PUBLISH_STALE");
            const auto prefix=chain_.complete(cancel);
            if(!prefix)return fail("AH_OFFLINE_PUBLISH_INCOMPLETE");
            const auto derived=Plan::derive(*roster_,chain_,*prefix,stamp,true,cancel);
            if(derived.outcome!=Outcome::matched_plan||
               Plan::inspect(project,*roster_,chain_,*prefix,stamp,derived.manifestEntries,true,cancel)
                    !=Outcome::matched_plan)
                return fail("AH_OFFLINE_PUBLISH_PLAN_REFUSED");
            const auto result=RpOrdinaryProjectCommit::publish_reviewed_serial(project,chain_,*prefix,history,cancel);
            // Once publication occurs the previous owner cannot be reused.
            if(result){
                retired_=true;
                roster_->invalidate();
                // Presentation failure cannot rewrite a completed native receipt.
                try{(void)binding_.refresh();}catch(...){}
            }
            return result;
        }catch(...){return fail("AH_OFFLINE_PUBLISH_EXCEPTION");}
    }
    [[nodiscard]] bool present(QObject& root,bool explicitChoice){
        if(!ready()||!explicitChoice)return false;
        Guard guard{busy_};
        return binding_.refresh()&&RpPrivateOfflineMainHost::present(root,binding_,true);
    }
    [[nodiscard]] bool withdraw(QObject& root,bool explicitChoice){
        if(!ready()||!explicitChoice)return false;
        Guard guard{busy_};
        return RpPrivateOfflineMainHost::release(root,binding_,true);
    }
    // Invalidate only the draft; the native owner retains responsibility
    // for cancelling/draining workers and releasing its own PCM.
    [[nodiscard]] bool retire(bool explicitChoice){
        if(!ready()||!explicitChoice)return false;
        Guard guard{busy_};
        retired_=true;roster_->invalidate();(void)binding_.refresh();
        return true;
    }
private:
    Chain& chain_;
    const std::weak_ptr<const void> chainLease_;
    const QThread* thread_=QThread::currentThread();
    std::unique_ptr<Roster> roster_;
    Binding binding_;
    bool busy_=false,retired_=false;
    RpPrivateOfflinePilot(Chain& chain,std::unique_ptr<Roster> roster)
        :chain_(chain),chainLease_(chain.review_transport_owner_lifetime()),
         roster_(std::move(roster)),binding_(*roster_,chain,true){}
    struct Guard final{bool& busy;explicit Guard(bool& b):busy(b){busy=true;}~Guard(){busy=false;}};
    [[nodiscard]] bool ready()const noexcept{
        return QThread::currentThread()==thread_&&!busy_&&!retired_&&!chainLease_.expired();
    }
    [[nodiscard]] static bool stopped(const std::atomic<bool>* c)noexcept{
        return c&&c->load(std::memory_order_acquire);
    }
    [[nodiscard]] static bool same(const Token& a,const Token& b)noexcept{
        return a.revision==b.revision&&!a.identity.expired()&&!b.identity.expired()&&
            !a.identity.owner_before(b.identity)&&!b.identity.owner_before(a.identity);
    }
    [[nodiscard]] std::optional<Token> current_token(const std::atomic<bool>* cancel){
        if(chainLease_.expired()||retired_||stopped(cancel))return {};
        const auto v=roster_->snapshot(chain_,cancel);
        if(!v)return {};
        return Token{v->revision,v->identity};
    }
};
}
