#pragma once
#include "rp_private_offline_transaction_preflight.hpp"
#include "rp_ordinary_project_commit.hpp"

namespace rgsml::app::internal {
// Complete ordered-plan diagnostic only. No PCM or grant is issued.
class RpPrivateOfflinePlanPreflight final {
public:
    using Roster=RpPrivateOfflineRoster;
    using Chain=Roster::Chain;
    using Evidence=Roster::Evidence;
    using Key=Roster::Key;
    using Token=RpPrivateOfflinePresentation::Token;
    using Disposition=Chain::StageDisposition;
    struct Slot final {
        std::size_t ordinal;
        Disposition disposition;
        std::weak_ptr<const void> intent;
        Key row=0;
        std::weak_ptr<const Evidence> evidence;
        std::weak_ptr<const void> residual{};
        // Exact independently admitted Dehum entry, not typed-review or
        // no-op evidence. The manifest never owns this stage generation.
        std::weak_ptr<const void> dehumStage{};
    };
    enum class Outcome {
        explicit_choice_missing,cancelled,roster_unavailable,revision_mismatch,
        incomplete_or_stale,slot_count_mismatch,slot_identity_mismatch,
        decision_not_accepted,review_not_matched,extra_accepted_row,
        project_refused,manifest_changed,preflight_exception,matched_plan,ambiguous_review
    };
    struct Derived final {
        Outcome outcome;
        std::vector<Slot> manifestEntries;
    };
    // Build the manifest from recorded native entries and exact roster
    // provenance, not caller-selected slot identities or matching PCM.
    // No policy callback, no retained carrier in the returned manifest.
    [[nodiscard]] static Derived derive(Roster& roster,Chain& chain,const Chain::PrefixPin& pin,
        const Token& token,bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice)return {Outcome::explicit_choice_missing,{}};
        if(stopped(cancel))return {Outcome::cancelled,{}};
        try{
            if(!roster.owner()||roster.busy_||roster.invalid_||!roster.scope(chain,cancel))
                return {Outcome::roster_unavailable,{}};
            if(roster.revision_!=token.revision||
               !identity(std::weak_ptr<const void>{roster.identity_},token.identity))
                return {Outcome::revision_mismatch,{}};
            if(!chain.structural_closure_current(pin))return {Outcome::incomplete_or_stale,{}};
            std::vector<Slot> manifestEntries;
            manifestEntries.reserve(pin.count());
            for(std::size_t i=0;i<pin.count();++i){
                if(stopped(cancel))return {Outcome::cancelled,{}};
                const auto& entry=chain.entries_[i];
                Slot slot{i,entry.disposition,entry.intent};
                if(entry.disposition==Disposition::dehum){
                    slot.dehumStage=chain.independent_dehum_identity();
                    if(slot.dehumStage.expired())return {Outcome::slot_identity_mismatch,{}};
                }else if(entry.disposition==Disposition::explicit_noop){
                    slot.residual=entry.residualIdentity;
                    if(slot.residual.expired())return {Outcome::slot_identity_mismatch,{}};
                }else if(entry.disposition==Disposition::typed_correction){
                    bool found=false;
                    for(const auto& row:roster.rows_){
                        if(stopped(cancel))return {Outcome::cancelled,{}};
                        if(row.row.ordinal!=i||row.provenance.ordinal!=i||
                           !identity(row.owner,chain.review_transport_owner_lifetime())||
                           !chain.recorded_historical_matches(row.provenance))continue;
                        if(found)return {Outcome::ambiguous_review,{}};
                        found=true;
                        slot.row=row.row.key;slot.evidence=row.evidence;
                    }
                    if(!found)return {Outcome::review_not_matched,{}};
                }else return {Outcome::slot_identity_mismatch,{}};
                manifestEntries.push_back(std::move(slot));
            }
            const auto checked=structural(roster,chain,pin,token,manifestEntries,cancel);
            if(checked!=Outcome::matched_plan)return {checked,{}};
            return {checked,std::move(manifestEntries)};
        }catch(...){return {Outcome::preflight_exception,{}};}
    }
    // The existing Project owner performs all independent admission checks.
    // The final pass is callback-free; no new authority or publication path.
    [[nodiscard]] static Outcome inspect(ProjectSessionViewModel& project,Roster& roster,Chain& chain,
        const Chain::PrefixPin& pin,const Token& token,const std::vector<Slot>& manifestSlots,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice)return Outcome::explicit_choice_missing;
        if(stopped(cancel))return Outcome::cancelled;
        try{
            const auto stamp=token;
            const auto captured=manifestSlots;
            const auto prefix=pin;
            const auto before=structural(roster,chain,prefix,stamp,captured,cancel);
            if(before!=Outcome::matched_plan)return before;
            if(!RpOrdinaryProjectCommit::preflight_serial_project(project,chain,prefix,cancel))
                return stopped(cancel)?Outcome::cancelled:Outcome::project_refused;
            if(stopped(cancel))return Outcome::cancelled;
            if(stamp.revision!=token.revision||!identity(stamp.identity,token.identity)||
               !same_manifest(captured,manifestSlots)||!chain.structural_closure_current(pin))
                return Outcome::manifest_changed;
            return structural(roster,chain,prefix,stamp,captured,cancel);
        }catch(...){return Outcome::preflight_exception;}
    }
private:
    template<class A,class B>
    [[nodiscard]] static bool same_owner(const std::weak_ptr<A>& a,const std::weak_ptr<B>& b)noexcept{
        return !a.owner_before(b)&&!b.owner_before(a);
    }
    [[nodiscard]] static bool same_manifest(const std::vector<Slot>& a,const std::vector<Slot>& b)noexcept{
        if(a.size()!=b.size())return false;
        for(std::size_t i=0;i<a.size();++i){
            if(a[i].ordinal!=b[i].ordinal||a[i].disposition!=b[i].disposition||a[i].row!=b[i].row||
               !same_owner(a[i].intent,b[i].intent)||a[i].intent.lock()!=b[i].intent.lock()||
               !same_owner(a[i].evidence,b[i].evidence)||a[i].evidence.lock()!=b[i].evidence.lock()||
               !same_owner(a[i].residual,b[i].residual)||a[i].residual.lock()!=b[i].residual.lock()||
               !same_owner(a[i].dehumStage,b[i].dehumStage)||a[i].dehumStage.lock()!=b[i].dehumStage.lock())return false;
        }
        return true;
    }
    [[nodiscard]] static Outcome structural(Roster& roster,Chain& chain,const Chain::PrefixPin& pin,
        const Token& token,const std::vector<Slot>& manifestSlots,const std::atomic<bool>* cancel){
        if(stopped(cancel))return Outcome::cancelled;
        if(!roster.owner()||roster.busy_||roster.invalid_||!roster.scope(chain,cancel))
            return Outcome::roster_unavailable;
        if(roster.revision_!=token.revision||
           !identity(std::weak_ptr<const void>{roster.identity_},token.identity))
            return Outcome::revision_mismatch;
        if(!chain.structural_closure_current(pin))return Outcome::incomplete_or_stale;
        if(manifestSlots.size()!=pin.count())return Outcome::slot_count_mismatch;
        for(std::size_t i=0;i<manifestSlots.size();++i){
            if(stopped(cancel))return Outcome::cancelled;
            const auto& s=manifestSlots[i];
            const auto& entry=chain.entries_[i];
            if(s.ordinal!=i||s.disposition!=entry.disposition||
               !identity(s.intent,std::weak_ptr<const void>{entry.intent})||s.intent.lock()!=entry.intent)
                return Outcome::slot_identity_mismatch;
            const std::weak_ptr<const void> emptyResidual;
            if(s.disposition==Disposition::explicit_noop){
                if(!identity(s.residual,entry.residualIdentity)||s.residual.lock()!=entry.residualIdentity.lock())
                    return Outcome::slot_identity_mismatch;
            }else if(!same_owner(s.residual,emptyResidual))return Outcome::slot_identity_mismatch;
            const std::weak_ptr<const void> emptyDehum;
            if(s.disposition==Disposition::dehum){
                const auto exact=chain.independent_dehum_identity();
                if(i!=0||!identity(s.dehumStage,exact)||s.dehumStage.lock()!=exact.lock())
                    return Outcome::slot_identity_mismatch;
            }else if(!same_owner(s.dehumStage,emptyDehum))return Outcome::slot_identity_mismatch;
            if(s.disposition!=Disposition::typed_correction){
                const std::weak_ptr<const Evidence> empty;
                if(s.row||!same_owner(s.evidence,empty))
                    return Outcome::slot_identity_mismatch;
                continue;
            }
            const auto index=roster.index(s.row);
            if(!index)return Outcome::review_not_matched;
            const auto& row=roster.rows_[*index];
            // Expired evidence remains identifiable by its nonempty weak
            // control block. No caller-supplied digest can substitute it.
            if(!chain.recorded_identity(s.evidence,row.evidence)||
               s.evidence.lock()!=row.evidence.lock()||
               !identity(row.owner,chain.review_transport_owner_lifetime())||
               row.row.ordinal!=i||row.provenance.ordinal!=i)
                return Outcome::review_not_matched;
            if(roster.history_[roster.cursor_][*index]!=Roster::Choice::accept)
                return Outcome::decision_not_accepted;
            if(!chain.recorded_historical_matches(row.provenance))return Outcome::review_not_matched;
        }
        // A contradictory accepted historical alternative cannot be silently ignored.
        for(std::size_t i=0;i<roster.rows_.size();++i){
            if(roster.history_[roster.cursor_][i]!=Roster::Choice::accept)continue;
            const auto key=roster.rows_[i].row.key;
            if(std::none_of(manifestSlots.begin(),manifestSlots.end(),[&](const Slot& s){return s.row==key;}))
                return Outcome::extra_accepted_row;
        }
        return stopped(cancel)?Outcome::cancelled:Outcome::matched_plan;
    }
    [[nodiscard]] static bool stopped(const std::atomic<bool>* c)noexcept{
        return c&&c->load(std::memory_order_acquire);
    }
    template<class A,class B>
    [[nodiscard]] static bool identity(const std::weak_ptr<A>& a,const std::weak_ptr<B>& b)noexcept{
        return !a.expired()&&!b.expired()&&!a.owner_before(b)&&!b.owner_before(a);
    }
};
}
