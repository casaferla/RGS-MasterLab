#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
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
    [[nodiscard]] const std::vector<Event>& trace() const { return trace_; }
private:
    std::optional<RunKey> owner_;
    Id sequence_{};
    std::vector<Mapping> admitted_;
    std::vector<Entry> latest_;
    std::vector<Event> trace_;
};

} // namespace rgsml::app::ah_insight
