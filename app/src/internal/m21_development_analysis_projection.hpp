#pragma once
#include "m21_metrics_comparison_candidate.hpp"
#include <algorithm>
#include <cmath>

namespace rgsml::app::m21_private {
// Display-only observations from one independently authenticated scope.
// None of these functions creates Phase-6 eligibility or a match score.
[[nodiscard]] inline bool current_development_scope(const Snapshot& s) noexcept {
    return s.lifecycle==Lifecycle::current&&s.generation_token!=0&&
        !s.resource_identity.empty()&&s.scope_frames>0&&s.sample_rate_hz>0;
}
[[nodiscard]] inline Cell development_plr(const Snapshot& s) {
    if(!current_development_scope(s))return state_cell(s.lifecycle);
    const auto& tp=s.metrics[3];const auto& loudness=s.metrics[0];
    if(!usable(tp)||!usable(loudness))return {};
    const auto value=*tp.unrounded-*loudness.unrounded;
    if(!std::isfinite(value))return {};
    return {value,Quality::low_confidence,"Derived M16 TP minus integrated LUFS; development only"};
}
[[nodiscard]] inline Cell development_delta(const Cell& current,const Cell& reference) {
    if(!usable(current)||!usable(reference))return {};
    const double d=*reference.unrounded-*current.unrounded;
    if(!std::isfinite(d))return {};
    return {d,current.quality==Quality::low_confidence||reference.quality==Quality::low_confidence
        ?Quality::low_confidence:Quality::present,{}};
}
struct MeasuredBandDifference {double hz{};double db{};};
// Compare *measured energy*, not normalized tonal shape or a filter.
// Exact shared fully-supported 1/12-octave centers only; no interpolation
// across unmatched or zero-energy bands.
[[nodiscard]] inline std::vector<MeasuredBandDifference> development_band_difference(
    const Snapshot& current,const Snapshot& reference) {
    std::vector<MeasuredBandDifference> result;
    if(!current_development_scope(current)||!current_development_scope(reference)||
       current.analysis_scope_label!=reference.analysis_scope_label)return result;
    const auto& a=current.measured_band_energy_1_12;
    const auto& b=reference.measured_band_energy_1_12;
    if(a.size()>256U||b.size()>256U)return result;
    const auto valid=[](const auto& bands){
        double previous=0.0;
        for(const auto& band:bands){
            if(!std::isfinite(band.center_hz)||band.center_hz<=previous||
               !std::isfinite(band.linear_energy)||band.linear_energy<0.0)return false;
            previous=band.center_hz;
        }
        return true;
    };
    if(!valid(a)||!valid(b))return result;
    std::size_t i=0,j=0;
    while(i<a.size()&&j<b.size()){
        if(a[i].center_hz<b[j].center_hz){++i;continue;}
        if(b[j].center_hz<a[i].center_hz){++j;continue;}
        if(a[i].fully_supported&&b[j].fully_supported&&a[i].center_hz>=20.0&&
           a[i].center_hz<=20000.0&&a[i].linear_energy>0.0&&b[j].linear_energy>0.0){
            const auto d=10.0*(std::log10(b[j].linear_energy)-std::log10(a[i].linear_energy));
            if(std::isfinite(d))result.push_back({a[i].center_hz,d});
        }
        ++i;++j;
    }
    return result;
}
} // namespace rgsml::app::m21_private
