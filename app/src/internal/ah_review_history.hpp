#pragma once
#include "ah_insight_projection.hpp"

namespace rgsml::app::ah_insight {

// Owner-thread-only review decision history. Plans contain ordered exact
// instance identities, not executable recipes or permission to render.
// The future Product transaction must validate dependencies and materialize
// PCM from RAW, under its existing owner/resource/transport admission.
// Only an already committed complete native receipt may reconcile this model.
class ReviewHistory final {
public:
    enum class Action { veto, restore, undo, redo };
    struct Change {
        Id instance{};
        bool retained_before{};
        bool retained_after{};
        bool operator==(const Change&) const = default;
    };
    struct Plan {
        RunKey owner;
        Id sequence{};
        Action action{};
        std::vector<Change> changes;
        std::vector<Id> retained_in_original_order;
        bool operator==(const Plan&) const = default;
    };
    ReviewHistory(Projection& projection,RunKey key)
        :projection_(projection),owner_(key),revision_(projection.revision(key)) {}
    ReviewHistory(const ReviewHistory&)=delete;
    ReviewHistory& operator=(const ReviewHistory&)=delete;
    [[nodiscard]] bool current() const {
        return revision_ && projection_.revision(owner_)==revision_ &&
            !projection_.has_running_work(owner_);
    }
    [[nodiscard]] std::size_t undo_count() const {return current()?cursor_:0;}
    [[nodiscard]] std::size_t redo_count() const {return current()?decisions_.size()-cursor_:0;}
    [[nodiscard]] std::optional<Plan> veto(const Projection::BulkReviewSelection& selected) const {
        if(!current() || selected.owner!=owner_ || !projection_.bulk_review_current(selected))
            return std::nullopt;
        std::vector<Change> changes;
        for(const auto id:selected.instances)changes.push_back({id,true,false});
        return make_plan(Action::veto,std::move(changes));
    }
    [[nodiscard]] std::optional<Plan> restore(const std::vector<Id>& ids) const {
        std::vector<Change> changes;
        for(const auto id:ids)changes.push_back({id,false,true});
        return make_plan(Action::restore,std::move(changes));
    }
    [[nodiscard]] std::optional<Plan> undo() const {
        if(!current() || cursor_==0)return std::nullopt;
        auto changes=decisions_[cursor_-1];
        for(auto& c:changes)std::swap(c.retained_before,c.retained_after);
        return make_plan(Action::undo,std::move(changes));
    }
    [[nodiscard]] std::optional<Plan> redo() const {
        if(!current() || cursor_>=decisions_.size())return std::nullopt;
        return make_plan(Action::redo,decisions_[cursor_]);
    }
    // All-or-none presentation and history reconciliation. Validate the
    // entire receipt and prepare all allocations before swapping state.
    bool acknowledge(const Plan& plan,const std::vector<Event>& events) {
        if(!current() || plan.owner!=owner_ || plan.sequence!=*revision_ ||
            plan.changes.size()!=events.size())return false;
        std::optional<Plan> expected;
        if(plan.action==Action::undo)expected=undo();
        else if(plan.action==Action::redo)expected=redo();
        else if(plan.action==Action::veto || plan.action==Action::restore) {
            for(const auto& c:plan.changes)
                if(c.retained_before!=(plan.action==Action::veto) ||
                    c.retained_after!=(plan.action==Action::restore))return false;
            expected=make_plan(plan.action,plan.changes);
        }
        if(!expected || *expected!=plan)return false;
        Projection trial=projection_;
        auto remaining=plan.changes;
        for(const auto& event:events) {
            const auto it=std::find_if(remaining.begin(),remaining.end(),[&](const Change& c){
                return c.instance==event.instance;
            });
            if(it==remaining.end() ||
                event.stage!=(it->retained_after?Stage::review_restore_committed:Stage::review_veto_committed) ||
                !trial.ingest(event))return false;
            remaining.erase(it);
        }
        if(!remaining.empty())return false;
        auto next=decisions_;
        auto next_cursor=cursor_;
        if(plan.action==Action::undo)--next_cursor;
        else if(plan.action==Action::redo)++next_cursor;
        else {
            // A selective restore is a new committed decision, not a cursor
            // jump. Any alternate future (Redo) is discarded only on success.
            next.resize(next_cursor);
            next.push_back(plan.changes);
            ++next_cursor;
        }
        const auto next_revision=trial.revision(owner_);
        if(!next_revision)return false;
        projection_=std::move(trial);
        decisions_.swap(next);
        cursor_=next_cursor;
        revision_=next_revision;
        return true;
    }
private:
    [[nodiscard]] std::optional<Plan> make_plan(Action action,std::vector<Change> changes) const {
        if(!current() || changes.empty())return std::nullopt;
        const auto entries=projection_.review_entries(owner_);
        if(!entries)return std::nullopt;
        std::vector<Id> seen;
        for(const auto& c:changes) {
            if(c.instance==0 || c.retained_before==c.retained_after ||
                std::find(seen.begin(),seen.end(),c.instance)!=seen.end())return std::nullopt;
            seen.push_back(c.instance);
            const auto e=projection_.review_entry(owner_,c.instance);
            if(!e || e->event.mapping.intervention.empty() ||
                (e->event.stage!=Stage::review_veto_committed)!=c.retained_before)
                return std::nullopt;
        }
        Plan plan{owner_,*revision_,action,std::move(changes),{}};
        for(const auto& e:*entries) {
            bool keep=e.event.stage!=Stage::review_veto_committed;
            const auto it=std::find_if(plan.changes.begin(),plan.changes.end(),[&](const Change& c){
                return c.instance==e.event.instance;
            });
            if(it!=plan.changes.end())keep=it->retained_after;
            if(keep)plan.retained_in_original_order.push_back(e.event.instance);
        }
        return plan;
    }
    Projection& projection_;
    RunKey owner_;
    std::optional<Id> revision_;
    std::vector<std::vector<Change>> decisions_;
    std::size_t cursor_{};
};

} // namespace rgsml::app::ah_insight
