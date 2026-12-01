#pragma once
#include "l3_canonical_seed_screen_reduce.hpp"
#include <algorithm>
#include <cmath>

namespace rgsml::app::l3_automatch::canonical {
// Compact nominations for research diagnostics. An index is NOT a
// native qualification receipt; a future restart must retain or
// independently remeasure the exact native evidence within its cap.
struct SeedArchiveNominations final {
    std::optional<std::size_t> overall,tonal,dynamics,active_gain_joint;
    [[nodiscard]] std::vector<std::size_t> distinct()const {
        std::vector<std::size_t> out;
        for(const auto& item:{overall,tonal,dynamics,active_gain_joint})
            if(item&&std::find(out.begin(),out.end(),*item)==out.end())out.push_back(*item);
        return out;
    }
};
[[nodiscard]] inline SeedArchiveNominations nominate_seed_centers(
    const std::vector<SeedStreamEntry>& stream,const SeedScreenResult& screen,
    const std::array<bool,4>& requested) {
    SeedArchiveNominations out;
    if(screen.cancelled)return out;
    std::optional<double> overall_cost,tonal_score,dynamics_score,joint_cost;
    for(const auto& t:screen.trials) {
        if(!t.measured||!t.admissible||!t.observation||!t.balanced_target||
           !std::isfinite(*t.balanced_target)||t.stream_index>=stream.size())continue;
        const auto& entry=stream[t.stream_index];
        if(entry.disposition!=SeedDisposition::ready||!entry.candidate)continue;
        const auto& o=*t.observation;
        if(!o.peak_pass||!o.protected_pass||(o.stereo_required&&!o.stereo_pass))continue;
        bool complete=true;
        for(std::size_t d=0;d<requested.size();++d)
            if(requested[d]&&(!o.domain_target[d]||!o.domain_proximity[d]||
               !std::isfinite(*o.domain_target[d])||!std::isfinite(*o.domain_proximity[d])))complete=false;
        if(!complete)continue;
        const auto choose=[&](auto& index,auto& best,double value,bool maximize) {
            if(!best||(maximize?value>*best:value<*best)||
               (value==*best&&t.stream_index<*index)) {
                index=t.stream_index;best=value;
            }
        };
        choose(out.overall,overall_cost,*t.balanced_target,false);
        if(requested[0])choose(out.tonal,tonal_score,*o.domain_proximity[0],true);
        if(requested[1])choose(out.dynamics,dynamics_score,*o.domain_proximity[1],true);
        const auto nodes=entry.candidate->chain.instances();
        if(nodes.size()>=6U&&nodes[0].active()&&
           std::any_of(nodes.begin()+1,nodes.begin()+6,[](const auto& n){return n.active();}))
            choose(out.active_gain_joint,joint_cost,*t.balanced_target,false);
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
