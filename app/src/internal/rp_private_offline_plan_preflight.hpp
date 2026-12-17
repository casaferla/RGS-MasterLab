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
private:
    [[nodiscard]] static bool stopped(const std::atomic<bool>* c)noexcept{
        return c&&c->load(std::memory_order_acquire);
    }
    template<class A,class B>
    [[nodiscard]] static bool identity(const std::weak_ptr<A>& a,const std::weak_ptr<B>& b)noexcept{
        return !a.expired()&&!b.expired()&&!a.owner_before(b)&&!b.owner_before(a);
    }
};
}
