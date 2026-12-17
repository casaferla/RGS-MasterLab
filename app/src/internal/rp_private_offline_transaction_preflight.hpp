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
    enum class Outcome {
        explicit_choice_missing,cancelled,roster_unavailable,revision_mismatch,
        candidate_not_current,pending,rejected,deferred,accepted_draft
    };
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
