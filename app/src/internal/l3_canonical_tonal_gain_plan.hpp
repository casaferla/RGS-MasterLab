#pragma once
#include "l3_canonical_measured_tonal_gain.hpp"
#include "l3_canonical_seed_screen_reduce.hpp"
#include <algorithm>
#include <cmath>

namespace rgsml::app::l3_automatch::canonical {
struct TonalGainProposal final {
    std::size_t parent_index{};
    double parent_l01_db{},target_l01_db{},parent_peak{},tonal_proximity{};
    CandidateDraft draft;
};
// Only a compact nomination, never native qualification of the new graph.
// The parent is tied to the exact seed stream and its joined measurement.
[[nodiscard]] inline std::optional<std::vector<TonalGainProposal>> plan_tonal_gain_probes(
    const Baseline& baseline,const std::vector<SeedStreamEntry>& stream,
    const SeedScreenResult& screen,const SeedPermissions& permissions,
    double ceiling_db_tp,double target_l01_db,std::size_t limit) {
    if(screen.cancelled||!limit||limit>2U||!std::isfinite(target_l01_db)||
       !std::isfinite(ceiling_db_tp)||ceiling_db_tp>0.0)return {};
    std::vector<std::size_t> indices;
    std::vector<m10_frozen::ExactCacheBytes> seen;
    for(const auto& entry:stream)if(entry.candidate)seen.push_back(entry.candidate->candidate_identity);
    std::vector<TonalGainProposal> proposals;
    for(const auto& t:screen.trials) {
        if(t.stream_index>=stream.size()||
           std::find(indices.begin(),indices.end(),t.stream_index)!=indices.end())return {};
        indices.push_back(t.stream_index);
        const auto& entry=stream[t.stream_index];
        if(entry.disposition!=SeedDisposition::ready||!entry.candidate)return {};
        if(!t.measured||!t.admissible||!t.balanced_target||
           !std::isfinite(*t.balanced_target)||!t.observation)continue;
        const auto& f=entry.request.family;
        using L=m09_frozen::LoudnessMode;
        if(!f.tonal_eq_prefix||f.spectral_dynamic_eq_prefix||f.macro!=m09_frozen::MacroMode::none||
           f.micro!=m09_frozen::MicroMode::none||f.stereo_side_eq_prefix||f.stereo_mode_index||
           f.loudness!=L::none)continue;
        const auto& o=*t.observation;
        if(!o.peak_pass||!o.protected_pass||!o.stereo_pass||
           !o.independent_ceiling||*o.independent_ceiling!=ceiling_db_tp||
           !o.full_m16_peak||!o.measured_l01_db||!std::isfinite(*o.measured_l01_db)||
           !o.domain_proximity[0]||!std::isfinite(*o.domain_proximity[0])||*o.domain_proximity[0]<=0.0)continue;
        auto draft=detail::tonal_gain_from_parent_peak(baseline,*entry.candidate,permissions,
            ceiling_db_tp,*o.full_m16_peak,target_l01_db-*o.measured_l01_db);
        if(!draft||std::find(seen.begin(),seen.end(),draft->candidate_identity)!=seen.end())continue;
        seen.push_back(draft->candidate_identity);
        proposals.push_back({t.stream_index,*o.measured_l01_db,target_l01_db,*o.full_m16_peak,
            *o.domain_proximity[0],std::move(*draft)});
    }
    std::stable_sort(proposals.begin(),proposals.end(),[](const auto& a,const auto& b){
        if(a.tonal_proximity!=b.tonal_proximity)return a.tonal_proximity>b.tonal_proximity;
        return a.parent_index<b.parent_index;
    });
    if(proposals.size()>limit)proposals.erase(proposals.begin()+static_cast<std::ptrdiff_t>(limit),proposals.end());
    return proposals;
}
} // namespace rgsml::app::l3_automatch::canonical
