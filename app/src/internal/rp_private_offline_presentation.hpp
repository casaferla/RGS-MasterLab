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
        // Separate structural readback only: never a sixth typed draft or
        // a claim of current module authority. DC stays diagnostic-only.
        bool independent_dehum_recorded=false;
    };
    [[nodiscard]] static DraftState draft_state(std::optional<Choice> choice)noexcept{
        if(choice==Choice::accept)return DraftState::accepted;
        if(choice==Choice::defer)return DraftState::deferred;
        if(choice==Choice::reject)return DraftState::rejected;
        return DraftState::pending;
    }
    [[nodiscard]] static std::optional<View> snapshot(Roster& roster,Chain& chain,
        const std::atomic<bool>* cancel=nullptr){
        try{
            const auto source=roster.snapshot(chain,cancel);
            if(!source||source->identity.expired())return {};
            View out{Token{source->revision,source->identity},{},
                {{FamilySummary{Family::declip},FamilySummary{Family::declick},
                  FamilySummary{Family::decrackle},FamilySummary{Family::denoise},
                  FamilySummary{Family::dehiss}}},source->can_undo,source->can_redo};
            out.independent_dehum_recorded=!chain.independent_dehum_identity().expired();
            out.rows.reserve(source->rows.size());
            for(const auto& row:source->rows){
                const auto state=draft_state(row.choice);
                auto f=std::find_if(out.families.begin(),out.families.end(),
                    [&](const FamilySummary& s){return s.family==row.family;});
                if(f==out.families.end())return {};
                switch(state){
                    case DraftState::pending:++f->pending;break;
                    case DraftState::accepted:++f->accepted;break;
                    case DraftState::deferred:++f->deferred;break;
                    case DraftState::rejected:++f->rejected;break;
                }
                out.rows.push_back(Row{row.key,row.family,row.ordinal,state,row.generation_retained});
            }
            if(cancel&&cancel->load(std::memory_order_acquire))return {};
            return out;
        }catch(...){return {};}
    }
    // Accept/defer only the exact live observation, never a historical
    // alternative or a hidden rejected row. The roster rechecks authority.
    [[nodiscard]] static bool choose_row(Roster& roster,Chain& chain,const Token& token,
        Key key,Choice choice,bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice||(choice!=Choice::accept&&choice!=Choice::defer))return false;
        const auto view=snapshot(roster,chain,cancel);
        if(!view||!matches(token,view->token))return false;
        const auto row=std::find_if(view->rows.begin(),view->rows.end(),
            [&](const Row& r){return r.key==key&&r.visible()&&r.generation_retained;});
        return row!=view->rows.end()&&roster.choose_current(chain,key,token.revision,
            choice,explicitChoice,cancel);
    }
    // Both individual trash and completed swipe-out route to the same draft
    // dismissal. A preview or cancelled gesture supplies no explicit event.
    [[nodiscard]] static bool reject_row(Roster& roster,Chain& chain,const Token& token,
        Key key,bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice)return false;
        const auto view=snapshot(roster,chain,cancel);
        if(!view||!matches(token,view->token))return false;
        const auto row=std::find_if(view->rows.begin(),view->rows.end(),
            [&](const Row& r){return r.key==key&&r.visible();});
        return row!=view->rows.end()&&roster.reject_row(chain,key,token.revision,true,cancel);
    }
    enum class RowGesture { trash, swipe_completed, swipe_preview, swipe_cancelled };
    [[nodiscard]] static bool gesture(Roster& roster,Chain& chain,const Token& token,Key key,
        RowGesture event,bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(event!=RowGesture::trash&&event!=RowGesture::swipe_completed)return false;
        return reject_row(roster,chain,token,key,explicitChoice,cancel);
    }
    [[nodiscard]] static bool reject_family(Roster& roster,Chain& chain,const Token& token,
        Family family,bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice)return false;
        const auto view=snapshot(roster,chain,cancel);
        if(!view||!matches(token,view->token))return false;
        const auto f=std::find_if(view->families.begin(),view->families.end(),
            [&](const FamilySummary& s){return s.family==family&&s.can_reject();});
        return f!=view->families.end()&&roster.reject_family(chain,family,token.revision,true,cancel);
    }
    [[nodiscard]] static bool undo(Roster& roster,Chain& chain,const Token& token,
        bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice)return false;
        const auto view=snapshot(roster,chain,cancel);
        return view&&matches(token,view->token)&&view->can_undo&&
            roster.undo(chain,token.revision,true,cancel);
    }
    [[nodiscard]] static bool redo(Roster& roster,Chain& chain,const Token& token,
        bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice)return false;
        const auto view=snapshot(roster,chain,cancel);
        return view&&matches(token,view->token)&&view->can_redo&&
            roster.redo(chain,token.revision,true,cancel);
    }
private:
    [[nodiscard]] static bool matches(const Token& a,const Token& b)noexcept{
        return a.revision==b.revision&&!a.identity.expired()&&!b.identity.expired()&&
            !a.identity.owner_before(b.identity)&&!b.identity.owner_before(a.identity);
    }
};
}
