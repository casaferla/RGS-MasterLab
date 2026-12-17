#pragma once
#include "rp_private_offline_presentation.hpp"

namespace rgsml::app::internal {
// Non-issuing stage-decision preflight. Deliberately cannot append a
// stage, acquire a grant, own PCM, publish a closure or mutate Project.
class RpPrivateOfflineTransactionPreflight final {
public:
    using Roster=RpPrivateOfflineRoster;
    using Chain=Roster::Chain;
    using Tap=Roster::Tap;
    using Evidence=Roster::Evidence;
    using Key=Roster::Key;
    using Token=RpPrivateOfflinePresentation::Token;
    using Choice=Roster::Choice;
    enum class Reconciliation {
        explicit_choice_missing,cancelled,roster_unavailable,revision_mismatch,
        candidate_mismatch,decision_not_accepted,stage_not_matched,matched_draft
    };
    enum class Outcome {
        explicit_choice_missing,cancelled,roster_unavailable,revision_mismatch,
        candidate_not_current,pending,rejected,deferred,accepted_draft
    };
    // A diagnostic stamp does not keep a roster, chain or evidence alive.
    // It is not accepted by any stage/transport/publisher API.
    class Witness final {
    public:
        [[nodiscard]] Key key()const noexcept{return key_;}
        [[nodiscard]] std::uint64_t revision()const noexcept{return token_.revision;}
    private:
        friend class RpPrivateOfflineTransactionPreflight;
        Witness(Token token,Key key,std::weak_ptr<const void> chain,
            const std::shared_ptr<const Evidence>& evidence)
            :token_(std::move(token)),key_(key),chain_(std::move(chain)),evidence_(evidence){}
        const Token token_;
        const Key key_;
        const std::weak_ptr<const void> chain_;
        const std::weak_ptr<const Evidence> evidence_;
    };
    // A positive result is only the exact current draft choice. All
    // independently required module, stage and Project gates still apply.
    [[nodiscard]] static Outcome inspect(Roster& roster,Chain& chain,const Tap& tap,
        const std::shared_ptr<const Evidence>& evidence,const Token& token,Key key,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice)return Outcome::explicit_choice_missing;
        if(stopped(cancel))return Outcome::cancelled;
        const auto snapshot=roster.snapshot(chain,cancel);
        if(stopped(cancel))return Outcome::cancelled;
        if(!snapshot)return Outcome::roster_unavailable;
        if(snapshot->revision!=token.revision||!same(snapshot->identity,token.identity))
            return Outcome::revision_mismatch;
        const auto current=roster.current_observation(chain,tap,evidence,key,token.revision,cancel);
        if(stopped(cancel))return Outcome::cancelled;
        if(!current)return Outcome::candidate_not_current;
        if(!current->choice)return Outcome::pending;
        switch(*current->choice){
            case Choice::accept:return Outcome::accepted_draft;
            case Choice::reject:return Outcome::rejected;
            case Choice::defer:return Outcome::deferred;
        }
        return Outcome::candidate_not_current;
    }
    [[nodiscard]] static std::optional<Witness> capture(Roster& roster,Chain& chain,const Tap& tap,
        const std::shared_ptr<const Evidence>& evidence,const Token& token,Key key,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(inspect(roster,chain,tap,evidence,token,key,explicitChoice,cancel)!=Outcome::accepted_draft)
            return {};
        const auto chainLease=chain.review_transport_owner_lifetime();
        if(chainLease.expired()||token.identity.expired()||!evidence||!evidence->structurally_live()||stopped(cancel))
            return {};
        return Witness{token,key,chainLease,evidence};
    }
    [[nodiscard]] static Outcome recheck(Roster& roster,Chain& chain,const Tap& tap,
        const std::shared_ptr<const Evidence>& evidence,const Witness& witness,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice)return Outcome::explicit_choice_missing;
        if(stopped(cancel))return Outcome::cancelled;
        if(!evidence||!same(witness.chain_,chain.review_transport_owner_lifetime())||
           !same(witness.evidence_,evidence)||witness.evidence_.lock()!=evidence)
            return Outcome::candidate_not_current;
        return inspect(roster,chain,tap,evidence,witness.token_,witness.key_,true,cancel);
    }
    // Read-only post-append reconciliation; evidence is expected to be
    // retired by the typed stage owner. Does not grant application.
    [[nodiscard]] static Reconciliation reconcile(Roster& roster,Chain& chain,
        const Chain::PrefixPin& prefix,const std::shared_ptr<const Evidence>& evidence,
        const Witness& witness,bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice)return Reconciliation::explicit_choice_missing;
        if(stopped(cancel))return Reconciliation::cancelled;
        if(!evidence||!same(witness.chain_,chain.review_transport_owner_lifetime())||
           !same(witness.evidence_,evidence)||witness.evidence_.lock()!=evidence)
            return Reconciliation::candidate_mismatch;
        const auto snapshot=roster.snapshot(chain,cancel);
        if(stopped(cancel))return Reconciliation::cancelled;
        if(!snapshot)return Reconciliation::roster_unavailable;
        if(snapshot->revision!=witness.token_.revision||!same(snapshot->identity,witness.token_.identity))
            return Reconciliation::revision_mismatch;
        const auto row=std::find_if(snapshot->rows.begin(),snapshot->rows.end(),
            [&](const Roster::Row& r){return r.key==witness.key_;});
        if(row==snapshot->rows.end()||row->choice!=Choice::accept)
            return Reconciliation::decision_not_accepted;
        const bool matched=chain.appended_review_matches(prefix,evidence,cancel);
        if(stopped(cancel))return Reconciliation::cancelled;
        if(!matched)return Reconciliation::stage_not_matched;
        // Existing stage authority callbacks may invalidate the draft.
        const auto after=roster.snapshot(chain,cancel);
        if(stopped(cancel))return Reconciliation::cancelled;
        if(!after)return Reconciliation::roster_unavailable;
        if(after->revision!=witness.token_.revision||!same(after->identity,witness.token_.identity))
            return Reconciliation::revision_mismatch;
        return Reconciliation::matched_draft;
    }
private:
    using Weak=std::weak_ptr<const void>;
    [[nodiscard]] static bool same(const Weak& a,const Weak& b)noexcept{
        return !a.expired()&&!b.expired()&&!a.owner_before(b)&&!b.owner_before(a);
    }
    [[nodiscard]] static bool stopped(const std::atomic<bool>* cancel)noexcept{
        return cancel&&cancel->load(std::memory_order_acquire);
    }
};
}
