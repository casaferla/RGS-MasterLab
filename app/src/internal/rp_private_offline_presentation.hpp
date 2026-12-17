#pragma once
#include "rp_private_offline_roster.hpp"
#include <algorithm>
#include <array>

namespace rgsml::app::internal {
// Private value projection only: no PCM, renderer, transport or stage authority.
class RpPrivateOfflinePresentation final {
public:
    using Roster=RpPrivateOfflineRoster;
    using Chain=Roster::Chain;
    using Family=Roster::Family;
    using Choice=Roster::Choice;
    using Key=Roster::Key;
    struct Token final {
        std::uint64_t revision;
        std::weak_ptr<const void> identity;
    };
    enum class DraftState { pending, accepted, deferred, rejected };
    struct Row final {
        Key key;
        Family family;
        std::size_t ordinal;
        DraftState draft;
        // Retention is diagnostic only; it does not assert owner-currentness.
        bool generation_retained;
        [[nodiscard]] bool visible()const noexcept{return draft!=DraftState::rejected;}
    };
    struct FamilySummary final {
        Family family;
        std::size_t pending=0,accepted=0,deferred=0,rejected=0;
        [[nodiscard]] std::size_t visible()const noexcept{return pending+accepted+deferred;}
        [[nodiscard]] std::size_t total()const noexcept{return visible()+rejected;}
        [[nodiscard]] bool can_reject()const noexcept{return visible()!=0;}
    };
    struct View final {
        Token token;
        std::vector<Row> rows;
        std::array<FamilySummary,5> families;
        bool can_undo,can_redo;
    };
    [[nodiscard]] static DraftState draft_state(std::optional<Choice> choice)noexcept{
        if(choice==Choice::accept)return DraftState::accepted;
        if(choice==Choice::defer)return DraftState::deferred;
        if(choice==Choice::reject)return DraftState::rejected;
        return DraftState::pending;
    }
};
}
