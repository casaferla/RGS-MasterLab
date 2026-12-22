#pragma once
#include "l3_canonical_search_experiment.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace rgsml::app::l3_automatch::canonical {
// Empirical envelope of the existing measured, admissible search ledger.
// Independent maxima are NOT a joint candidate or a theoretical endpoint.
// The best simultaneous minimum always belongs to one measured draft.
// Nothing here changes the objective, candidate order or Apply authority.
struct ObservedEndpoint final {
    std::array<std::optional<double>,4> independent_max{};
    std::optional<double> simultaneous_min;
    std::array<std::optional<double>,4> simultaneous_scores{};
    std::size_t admissible_observations{},complete_observations{};
};
inline void accumulate_endpoint(ObservedEndpoint& out,bool admissible,
    const std::optional<AttemptObservation>& observation) {
    if(!admissible||!observation||!observation->peak_pass||
       !observation->protected_pass||!observation->stereo_pass)return;
    ++out.admissible_observations;
    auto values=observation->domain_proximity;
    bool complete=true;
    for(std::size_t d=0;d<values.size();++d) {
        if(!values[d]||!std::isfinite(*values[d])){complete=false;continue;}
        if(!out.independent_max[d]||*values[d]>*out.independent_max[d])
            out.independent_max[d]=values[d];
    }
    if(!complete)return;
    ++out.complete_observations;
    double minimum=*values[0];
    for(const auto& v:values)minimum=(std::min)(minimum,*v);
    if(!out.simultaneous_min||minimum>*out.simultaneous_min){
        out.simultaneous_min=minimum;
        out.simultaneous_scores=values;
    }
}
[[nodiscard]] inline ObservedEndpoint observed_endpoint(const SearchExperiment& run) {
    ObservedEndpoint out;
    if(run.cancelled)return out;
    for(const auto& trial:run.screen.trials)
        accumulate_endpoint(out,trial.admissible,trial.observation);
    if(run.complements)for(const auto& item:run.complements->attempts)
        accumulate_endpoint(out,item.trial.admissible,item.trial.observation);
    if(run.peak_repairs)for(const auto& item:run.peak_repairs->attempts)
        accumulate_endpoint(out,item.trial.admissible,item.trial.observation);
    if(run.mbeq_repairs)for(const auto& item:run.mbeq_repairs->attempts)
        accumulate_endpoint(out,item.trial.admissible,item.trial.observation);
    if(run.tonal_gain)for(const auto& item:run.tonal_gain->attempts)
        accumulate_endpoint(out,item.trial.admissible,item.trial.observation);
    if(run.refinement)for(const auto& trial:run.refinement->ledger.attempts)
        accumulate_endpoint(out,trial.admissible,trial.observation);
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
