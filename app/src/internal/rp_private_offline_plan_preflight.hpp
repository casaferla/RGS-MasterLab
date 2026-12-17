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
    };
    enum class Outcome {
        explicit_choice_missing,cancelled,roster_unavailable,revision_mismatch,
        incomplete_or_stale,slot_count_mismatch,slot_identity_mismatch,
        decision_not_accepted,review_not_matched,extra_accepted_row,
        project_refused,matched_plan
    };
    // The existing Project owner performs all independent admission checks.
    // The final pass is callback-free; no new authority or publication path.
    [[nodiscard]] static Outcome inspect(ProjectSessionViewModel& project,Roster& roster,Chain& chain,
        const Chain::PrefixPin& pin,const Token& token,const std::vector<Slot>& slots,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice)return Outcome::explicit_choice_missing;
        if(stopped(cancel))return Outcome::cancelled;
        const auto before=structural(roster,chain,pin,token,slots,cancel);
        if(before!=Outcome::matched_plan)return before;
        if(!RpOrdinaryProjectCommit::preflight_serial_project(project,chain,pin,cancel))
            return stopped(cancel)?Outcome::cancelled:Outcome::project_refused;
        return structural(roster,chain,pin,token,slots,cancel);
    }
private:
    [[nodiscard]] static Outcome structural(Roster& roster,Chain& chain,const Chain::PrefixPin& pin,
        const Token& token,const std::vector<Slot>& slots,const std::atomic<bool>* cancel){
        if(stopped(cancel))return Outcome::cancelled;
        if(!roster.owner()||roster.busy_||roster.invalid_||!roster.scope(chain,cancel))
            return Outcome::roster_unavailable;
        if(roster.revision_!=token.revision||
           !identity(std::weak_ptr<const void>{roster.identity_},token.identity))
            return Outcome::revision_mismatch;
        if(!chain.structural_closure_current(pin))return Outcome::incomplete_or_stale;
        if(slots.size()!=pin.count())return Outcome::slot_count_mismatch;
        for(std::size_t i=0;i<slots.size();++i){
            if(stopped(cancel))return Outcome::cancelled;
            const auto& s=slots[i];
            const auto& entry=chain.entries_[i];
            if(s.ordinal!=i||s.disposition!=entry.disposition||
               !identity(s.intent,std::weak_ptr<const void>{entry.intent})||s.intent.lock()!=entry.intent)
                return Outcome::slot_identity_mismatch;
            if(s.disposition!=Disposition::typed_correction){
                const std::weak_ptr<const Evidence> empty;
                if(s.row||s.evidence.owner_before(empty)||empty.owner_before(s.evidence))
                    return Outcome::slot_identity_mismatch;
                continue;
            }
            const auto index=roster.index(s.row);
            const auto evidence=s.evidence.lock();
            if(!index||!evidence||!roster.exact(roster.rows_[*index],chain,evidence)||
               roster.rows_[*index].row.ordinal!=i||evidence->pin().ordinal()!=i)
                return Outcome::review_not_matched;
            if(roster.history_[roster.cursor_][*index]!=Roster::Choice::accept)
                return Outcome::decision_not_accepted;
            if(!chain.recorded_review_matches(evidence))return Outcome::review_not_matched;
        }
        // A contradictory accepted historical alternative cannot be silently ignored.
        for(std::size_t i=0;i<roster.rows_.size();++i){
            if(roster.history_[roster.cursor_][i]!=Roster::Choice::accept)continue;
            const auto key=roster.rows_[i].row.key;
            if(std::none_of(slots.begin(),slots.end(),[&](const Slot& s){return s.row==key;}))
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
