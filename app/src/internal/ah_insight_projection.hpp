#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <iterator>
#include <limits>
#include <string>
#include <vector>
#include <utility>

namespace rgsml::app::ah_insight {

// Presentation-only reducer. No DSP commands, admission or inferred events.
using Id = std::uint64_t;
struct RunKey {
    Id generation{};
    Id run{};
    bool operator==(const RunKey&) const = default;
};
struct Region {
    Id first{};
    Id end{}; // half-open source frame interval
    Id channel_mask{};
    bool operator==(const Region&) const = default;
};
enum class Stage {
    observation_started, observation_significant, observation_discarded,
    candidate_started, candidate_rejected, intervention_applied,
    verification_started, verification_significant, verification_discarded,
    safety_suspended, review_veto_committed, review_restore_committed
};
struct Mapping {
    std::string diagram;
    std::string intervention; // empty for non-intervention mapping
    bool operator==(const Mapping&) const = default;
};
struct Event {
    RunKey owner;
    Id sequence{};
    Id instance{};
    Mapping mapping;
    Stage stage{};
    std::optional<Region> region; // absent: no local claim
    bool operator==(const Event&) const = default;
};
struct Entry {
    Event event;
    bool operator==(const Entry&) const = default;
};

inline bool starts(Stage s) {
    return s==Stage::observation_started || s==Stage::candidate_started ||
        s==Stage::verification_started;
}
inline bool removed(Stage s) {
    return s==Stage::candidate_rejected || s==Stage::review_veto_committed ||
        s==Stage::observation_discarded || s==Stage::verification_discarded;
}
inline bool transition(Stage from, Stage to) {
    switch(from) {
    case Stage::observation_started:
        return to==Stage::observation_significant || to==Stage::observation_discarded ||
            to==Stage::safety_suspended;
    case Stage::candidate_started:
        return to==Stage::candidate_rejected || to==Stage::intervention_applied ||
            to==Stage::safety_suspended;
    case Stage::verification_started:
        return to==Stage::verification_significant || to==Stage::verification_discarded ||
            to==Stage::safety_suspended;
    case Stage::intervention_applied:
    case Stage::review_restore_committed:
        return to==Stage::review_veto_committed;
    case Stage::review_veto_committed:
        return to==Stage::review_restore_committed;
    default: return false;
    }
}

class Projection {
public:
    // Only the native owner can establish a run and supply admitted mappings.
    // No production wiring in this infrastructure lot.
    bool begin(RunKey key, std::vector<Mapping> admitted) {
        if(key.generation==0 || key.run==0 ||
            (owner_ && (key.generation<owner_->generation ||
                (key.generation==owner_->generation && key.run<=owner_->run))))
            return false;
        owner_=key;
        admitted_=std::move(admitted);
        sequence_=0;
        trace_.clear();
        latest_.clear();
        return true;
    }
    bool ingest(const Event& event) {
        if(!owner_ || event.owner!=*owner_ || event.sequence<=sequence_ ||
            event.instance==0 || event.mapping.diagram.empty() ||
            std::find(admitted_.begin(),admitted_.end(),event.mapping)==admitted_.end())
            return false;
        if(event.region && (event.region->first>=event.region->end || event.region->channel_mask==0))
            return false;
        const auto it=std::find_if(latest_.begin(),latest_.end(),[&](const Entry& entry){
            return entry.event.instance==event.instance;
        });
        if(it==latest_.end()) {
            if(!starts(event.stage))return false;
            if((event.stage==Stage::candidate_started)!=!event.mapping.intervention.empty())
                return false;
            latest_.push_back({event});
        } else {
            if(it->event.mapping!=event.mapping || it->event.region!=event.region ||
                !transition(it->event.stage,event.stage))return false;
            it->event=event;
        }
        sequence_=event.sequence;
        trace_.push_back(event);
        return true;
    }
    [[nodiscard]] std::vector<Entry> visible() const {
        std::vector<Entry> result;
        for(const auto& e:latest_)if(!removed(e.event.stage))result.push_back(e);
        return result;
    }
    // Only acknowledged user vetoes are recoverable. Automatic candidate
    // rejection, safety suspension and discarded observations never enter.
    // Restoration is an owner-acknowledged result, not a local audio command.
    [[nodiscard]] std::vector<Entry> review_trash() const {
        std::vector<Entry> result;
        for(const auto& e:latest_)
            if(e.event.stage==Stage::review_veto_committed)result.push_back(e);
        return result;
    }
    // TOTAL is a null filter, never a computational module or fake mapping.
    [[nodiscard]] std::optional<std::vector<Entry>> filtered(
        RunKey key, const std::optional<Mapping>& type) const {
        if(!owner_ || key!=*owner_)return std::nullopt;
        std::vector<Entry> result;
        for(const auto& e:latest_)
            if(!removed(e.event.stage) && (!type || e.event.mapping==*type))
                result.push_back(e);
        return result;
    }
    struct TypeGroup {
        Mapping mapping;
        std::vector<Stage> stages; // one stage per distinct retained instance
    };
    [[nodiscard]] std::optional<std::vector<TypeGroup>> type_groups(RunKey key) const {
        if(!owner_ || key!=*owner_)return std::nullopt;
        std::vector<TypeGroup> groups;
        // Order by first actual occurrence of the type in this run, even
        // after a veto and restoration; no rows for entirely removed types.
        for(const auto& e:latest_) {
            auto it=std::find_if(groups.begin(),groups.end(),[&](const TypeGroup& g){
                return g.mapping==e.event.mapping;
            });
            if(it==groups.end()) {
                groups.push_back({e.event.mapping,{}});
                it=std::prev(groups.end());
            }
            if(!removed(e.event.stage))it->stages.push_back(e.event.stage);
        }
        groups.erase(std::remove_if(groups.begin(),groups.end(),[](const TypeGroup& g){
            return g.stages.empty();
        }),groups.end());
        return groups;
    }
    // Shared ribbon/trash lookup: only acknowledged, reviewable instances.
    // The full owner key is mandatory even when numeric IDs repeat.
    [[nodiscard]] std::optional<Entry> review_entry(RunKey key, Id instance) const {
        if(!owner_ || key!=*owner_ || instance==0)return std::nullopt;
        const auto it=std::find_if(latest_.begin(),latest_.end(),[&](const Entry& entry){
            return entry.event.instance==instance;
        });
        if(it==latest_.end())return std::nullopt;
        const auto s=it->event.stage;
        if(s!=Stage::intervention_applied && s!=Stage::review_veto_committed &&
            s!=Stage::review_restore_committed)return std::nullopt;
        return *it;
    }
    // A native owner supplies the exact admitted mapping set for one type
    // or one family. No string-prefix classification, TOTAL or inferred
    // user proposal semantics. This snapshot is not permission to edit PCM.
    struct BulkReviewSelection {
        RunKey owner;
        Id sequence{};
        std::vector<Mapping> types;
        std::vector<Id> instances;
        std::optional<Id> single_instance{};
        bool operator==(const BulkReviewSelection&) const = default;
    };
    [[nodiscard]] std::optional<BulkReviewSelection> bulk_review_selection(
        RunKey key, const std::vector<Mapping>& types) const {
        if(!owner_ || key!=*owner_ || types.empty())return std::nullopt;
        for(std::size_t i=0;i<types.size();++i) {
            if(types[i].intervention.empty() ||
                std::find(admitted_.begin(),admitted_.end(),types[i])==admitted_.end() ||
                std::find(types.begin(),types.begin()+static_cast<std::ptrdiff_t>(i),types[i])
                    !=types.begin()+static_cast<std::ptrdiff_t>(i))return std::nullopt;
        }
        BulkReviewSelection selection{key,sequence_,types,{}};
        for(const auto& e:latest_) {
            if(std::find(types.begin(),types.end(),e.event.mapping)==types.end())continue;
            // Do not offer a partial bulk review while a matching candidate
            // is still running. Proposals require a separate native stage.
            if(e.event.stage==Stage::candidate_started)return std::nullopt;
            if(e.event.stage==Stage::intervention_applied ||
                e.event.stage==Stage::review_restore_committed)
                selection.instances.push_back(e.event.instance);
        }
        if(selection.instances.empty())return std::nullopt;
        return selection;
    }
    [[nodiscard]] std::optional<BulkReviewSelection> instance_review_selection(
        RunKey key, Id instance) const {
        const auto entry=review_entry(key,instance);
        if(!entry || entry->event.mapping.intervention.empty() ||
            (entry->event.stage!=Stage::intervention_applied &&
             entry->event.stage!=Stage::review_restore_committed))return std::nullopt;
        return BulkReviewSelection{key,sequence_,{entry->event.mapping},{instance},instance};
    }
    [[nodiscard]] bool bulk_review_current(const BulkReviewSelection& selection) const {
        const auto current=selection.single_instance
            ? instance_review_selection(selection.owner,*selection.single_instance)
            : bulk_review_selection(selection.owner,selection.types);
        return current && *current==selection;
    }
    // Called only for a native, already committed, complete batch receipt.
    // Atomic presentation reconciliation: validate every event on a copy
    // before replacing the visible projection. Never perform audio commands.
    bool ingest_bulk_veto(const BulkReviewSelection& selection,
                          const std::vector<Event>& acknowledged) {
        if(!bulk_review_current(selection) ||
            acknowledged.size()!=selection.instances.size())return false;
        Projection trial=*this;
        std::vector<Id> remaining=selection.instances;
        for(const auto& event:acknowledged) {
            if(event.stage!=Stage::review_veto_committed)return false;
            const auto it=std::find(remaining.begin(),remaining.end(),event.instance);
            if(it==remaining.end() || !trial.ingest(event))return false;
            remaining.erase(it);
        }
        if(!remaining.empty())return false;
        *this=std::move(trial);
        return true;
    }
    [[nodiscard]] std::optional<Id> revision(RunKey key) const {
        if(!owner_ || *owner_!=key)return std::nullopt;
        return sequence_;
    }
    // Retained or recoverable intervention entries in original operation order.
    // Diagnostic evidence and uncommitted candidates do not enter a replay.
    [[nodiscard]] std::optional<std::vector<Entry>> review_entries(RunKey key) const {
        if(!owner_ || *owner_!=key)return std::nullopt;
        std::vector<Entry> result;
        for(const auto& e:latest_) {
            if(e.event.stage==Stage::intervention_applied ||
                e.event.stage==Stage::review_restore_committed ||
                e.event.stage==Stage::review_veto_committed)result.push_back(e);
        }
        return result;
    }
    [[nodiscard]] bool has_running_work(RunKey key) const {
        if(!owner_ || *owner_!=key)return true;
        return std::any_of(latest_.begin(),latest_.end(),[](const Entry& e){
            return starts(e.event.stage);
        });
    }
    [[nodiscard]] const std::vector<Event>& trace() const { return trace_; }
private:
    std::optional<RunKey> owner_;
    Id sequence_{};
    std::vector<Mapping> admitted_;
    std::vector<Entry> latest_;
    std::vector<Event> trace_;
};

// Native, owner-thread-only confirmation receipt broker. The owner supplies
// admitted scope/targets and live permission; QML only echoes opaque strings.
// A consumed receipt is a request snapshot, NOT authority to mutate audio.
class ReviewConfirmation final {
public:
    enum class Scope { instance, type, family };
    struct View {
        std::string owner_key;
        std::string revision_key;
        std::string receipt_key;
        std::string scope;
        std::string target_key;
        std::string target_name;
        std::size_t count{};
        bool eligible{};
        bool operator==(const View&) const = default;
    };
    explicit ReviewConfirmation(const Projection& projection):projection_(projection) {}
    ReviewConfirmation(const ReviewConfirmation&)=delete;
    ReviewConfirmation& operator=(const ReviewConfirmation&)=delete;

    [[nodiscard]] std::optional<View> issue_instance(
        RunKey key, Id instance, const std::string& target_name, bool owner_allows) {
        revoke();
        if(!owner_allows)return std::nullopt;
        return issue(projection_.instance_review_selection(key,instance),
            Scope::instance,std::to_string(instance),target_name);
    }
    [[nodiscard]] std::optional<View> issue_group(
        RunKey key, Scope scope, const std::string& target_key,
        const std::string& target_name, const std::vector<Mapping>& owner_types,
        bool owner_allows) {
        revoke();
        if(!owner_allows || (scope!=Scope::type && scope!=Scope::family) ||
            (scope==Scope::type && owner_types.size()!=1))return std::nullopt;
        return issue(projection_.bulk_review_selection(key,owner_types),
            scope,target_key,target_name);
    }
    [[nodiscard]] std::optional<View> current(bool owner_allows) const {
        if(!owner_allows || !pending_ || !projection_.bulk_review_current(pending_->selection))
            return std::nullopt;
        return pending_->view;
    }
    [[nodiscard]] std::optional<Projection::BulkReviewSelection> consume(
        const std::string& owner_key, const std::string& revision_key,
        const std::string& receipt_key, const std::string& scope,
        const std::string& target_key, std::size_t count, bool owner_allows) {
        // Any attempted confirmation consumes this particular outstanding
        // receipt; a stale duplicate must never consume a newer receipt.
        if(!pending_ || pending_->view.receipt_key!=receipt_key)return std::nullopt;
        auto pending=std::move(*pending_);
        revoke();
        const auto& v=pending.view;
        if(!owner_allows || v.owner_key!=owner_key || v.revision_key!=revision_key ||
            v.scope!=scope || v.target_key!=target_key || v.count!=count ||
            !projection_.bulk_review_current(pending.selection))return std::nullopt;
        return std::move(pending.selection);
    }
    void revoke() { pending_.reset(); }
private:
    struct Pending { View view; Projection::BulkReviewSelection selection; };
    [[nodiscard]] std::optional<View> issue(
        std::optional<Projection::BulkReviewSelection> selection, Scope scope,
        const std::string& target_key,const std::string& target_name) {
        if(!selection || target_key.empty() || target_name.find_first_not_of(" \t\r\n")==std::string::npos ||
            selection->instances.size()>2147483647ULL || serial_==std::numeric_limits<Id>::max())
            return std::nullopt;
        const auto owner=std::to_string(selection->owner.generation)+":"+std::to_string(selection->owner.run);
        const auto revision=std::to_string(selection->sequence);
        const auto name=scope==Scope::instance?"instance":scope==Scope::type?"type":"family";
        View v{owner,revision,owner+":"+std::to_string(++serial_),name,
            target_key,target_name,selection->instances.size(),true};
        pending_=Pending{v,std::move(*selection)};
        return v;
    }
    const Projection& projection_;
    Id serial_{}; // single broker lifetime per owner; never reuse after revoke
    std::optional<Pending> pending_;
};

// Pure frame-domain audition plan. A missing interval is not evidence of
// global scope; the native owner must explicitly attest that scope.
// Margins are caller-supplied frame counts, pending module qualification.
enum class AuditionScope { unknown, local, whole_source };
struct AuditionPlan {
    Id first{};
    Id end{};
    bool install_loop{};
    bool operator==(const AuditionPlan&) const = default;
};
[[nodiscard]] inline std::optional<AuditionPlan> plan_audition(
    const Projection& projection, RunKey key, Id instance, AuditionScope scope,
    Id source_frames, Id before, Id after)
{
    const auto entry=projection.review_entry(key,instance);
    if(!entry || source_frames==0)return std::nullopt;
    const auto& region=entry->event.region;
    if(scope==AuditionScope::whole_source) {
        if(region && (region->first!=0 || region->end!=source_frames))
            return std::nullopt;
        return AuditionPlan{0,source_frames,false};
    }
    if(scope!=AuditionScope::local || !region || region->first>=region->end ||
        region->end>source_frames)return std::nullopt;
    // Saturation by subtraction avoids unsigned overflow near source bounds.
    const Id first=region->first-std::min(before,region->first);
    const Id end=region->end+std::min(after,source_frames-region->end);
    return AuditionPlan{first,end,true};
}

// Exact affected interval (not the expanded listening loop). Keep frame
// identity native; floating coordinates are solely a display projection.
struct OverviewHighlight {
    double first{};
    double end{};
    AuditionScope scope{};
};
[[nodiscard]] inline std::optional<OverviewHighlight> overview_highlight(
    const Projection& projection, RunKey key, Id instance, AuditionScope scope,
    Id source_frames)
{
    const auto plan=plan_audition(projection,key,instance,scope,source_frames,0,0);
    if(!plan)return std::nullopt;
    const auto denominator=static_cast<double>(source_frames);
    const auto first=static_cast<double>(plan->first)/denominator;
    const auto end=static_cast<double>(plan->end)/denominator;
    // Do not invent a display extent if precision collapses the interval.
    if(first>=end)return std::nullopt;
    return OverviewHighlight{first,end,scope};
}

} // namespace rgsml::app::ah_insight
