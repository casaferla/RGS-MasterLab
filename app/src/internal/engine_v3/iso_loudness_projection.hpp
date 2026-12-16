#pragma once
#include <array>
#include <cmath>
#include <algorithm>
#include <optional>
#include <vector>
#include <utility>
#include <cstddef>

namespace rgsml::app::l3_automatch::engine_v3 {
// Research-only iso-output policy. Same Fixed normalizers as Jbalanced;
// remove only L from its sum. Not a new native production ranking key.
[[nodiscard]] inline std::optional<double> iso_tds_cost(
    const std::array<std::optional<double>,4>& fixed,
    const std::array<std::optional<double>,4>& losses) {
    double sum=0.0,scaleSum=0.0;
    for(std::size_t d=0;d<4U;++d){
        if(!fixed[d]||!losses[d]||!std::isfinite(*fixed[d])||!std::isfinite(*losses[d])||
           *fixed[d]<0.0||*losses[d]<0.0)return {};
        const double scale=(std::max)(1.0,*fixed[d]);scaleSum+=scale;
        if(d<3U)sum+=*losses[d]/scale;
    }
    const auto value=sum*scaleSum/16.0;
    if(!std::isfinite(value))return {};
    return value;
}
inline constexpr double iso_loudness_tolerance_lu=0.05;
// Headroom-aware research radius, using only the admitted anchor's
// measured linear peak. This is a probe proposal, not peak admission:
// compressor and other nonlinearity still require actual native gates.
// Half the measured dB margin, with a small charged exploratory floor;
// never enlarge the original radius. A zero/negative margin uses the
// floor and may be refused by the unchanged native protections.
[[nodiscard]] inline std::optional<double> iso_headroom_gain_radius(
    double original,std::optional<double> peak,double ceiling_db) {
    if(!std::isfinite(original)||original<=0.0||!peak||
       !std::isfinite(*peak)||*peak<=0.0||!std::isfinite(ceiling_db))return {};
    const auto margin=ceiling_db-20.0*std::log10(*peak);
    if(!std::isfinite(margin))return {};
    return (std::min)(original,(std::max)(0.05,0.5*margin));
}

// Research-only preventive gain staging: fixed perturbation for causal
// feasibility, independent of programme and engine. Never mutate PREPARED.
// Threshold translation is optional, because it may change the benefit.
struct IsoStagingPlan final {
    double input_db{},threshold_delta_db{};
};
[[nodiscard]] inline std::optional<IsoStagingPlan> iso_staging_plan(
    double attenuation_db,bool translate_thresholds) {
    if(!std::isfinite(attenuation_db)||attenuation_db>0.0||attenuation_db<-6.0)return {};
    return IsoStagingPlan{attenuation_db,translate_thresholds?attenuation_db:0.0};
}
// An explicit downstream gain stage is proposed from a measured full
// intermediate render. Its actual final render must still be audited.
[[nodiscard]] inline std::optional<double> iso_staging_restore(
    double intermediate_lufs,double original_target_lufs) {
    if(!std::isfinite(intermediate_lufs)||!std::isfinite(original_target_lufs))return {};
    const auto gain=original_target_lufs-intermediate_lufs;
    if(!std::isfinite(gain)||std::abs(gain)>12.0)return {};
    return gain;
}
[[nodiscard]] inline bool iso_level_within(std::optional<double> measured,double target) {
    return measured&&std::isfinite(*measured)&&std::isfinite(target)&&
        std::abs(*measured-target)<=iso_loudness_tolerance_lu;
}
// Small frozen, shared candidate set for the placement comparison.
// Not V2/V3, not a trained policy. Three candidates, two renders each,
// plus at most one independent terminal replay. The measured original
// anchor is common to the arms and charged separately by the caller.
struct IsoStagingProbe final { double ratio,peq_db; };
inline constexpr std::array<IsoStagingProbe,3> iso_staging_probes{{
    {1.05,0.0},{1.0,1.5},{1.05,1.5}
}};
[[nodiscard]] inline bool iso_staging_improves(
    std::optional<double> eligible_cost,double best) {
    return eligible_cost&&std::isfinite(*eligible_cost)&&*eligible_cost>=0.0&&
        std::isfinite(best)&&best>=0.0&&*eligible_cost+1e-12<best;
}
// Eliminate the gain degree of freedom using authenticated scalar
// secants. No clamping: infeasible points are refused. This predicts
// pre-compressor gain effects, not post-render normalization.
[[nodiscard]] inline std::optional<std::vector<double>> iso_project_gain(
    const std::vector<double>& fractions,const std::vector<double>& slopes,
    const std::vector<int>& signs,std::size_t gain_axis,double anchor,double target) {
    const auto n=fractions.size();
    if(n<2U||n!=slopes.size()||n!=signs.size()||gain_axis>=n||
       !std::isfinite(anchor)||!std::isfinite(target)||
       !std::isfinite(slopes[gain_axis])||std::abs(slopes[gain_axis])<1e-6)return {};
    auto projected=fractions;
    double level=anchor;
    for(std::size_t j=0;j<n;++j){
        if((signs[j]!=1&&signs[j]!=-1)||!std::isfinite(slopes[j])||
           !std::isfinite(fractions[j])||std::abs(fractions[j])>1.0||
           (signs[j]<0&&fractions[j]>0.0))return {};
        if(j!=gain_axis)level+=fractions[j]*slopes[j];
    }
    const auto gain=(target-level)/slopes[gain_axis];
    if(!std::isfinite(gain)||std::abs(gain)>1.0||(signs[gain_axis]<0&&gain>0.0))return {};
    projected[gain_axis]=gain;
    return projected;
}
// Shared-prefix control: select solely from individually measured TDS
// improvements, then use the identical scalar level correction as V3.
// No projected TDS, mixed residual model, or search over fractions.
// If the full ranked set is infeasible, drop the least improving axis.
[[nodiscard]] inline std::optional<std::vector<double>> iso_measured_prefix(
    double anchor_tds,double anchor_lufs,const std::vector<double>& measured_tds,
    const std::vector<double>& measured_lufs,const std::vector<int>& signs,
    std::size_t gain_axis) {
    const auto n=signs.size();
    if(n<2U||gain_axis>=n||measured_tds.size()!=n||measured_lufs.size()!=n||
       !std::isfinite(anchor_tds)||anchor_tds<0.0||!std::isfinite(anchor_lufs))return {};
    std::vector<double> slopes;
    std::vector<std::pair<double,std::size_t>> ranked;
    for(std::size_t j=0;j<n;++j){
        if((signs[j]!=1&&signs[j]!=-1)||!std::isfinite(measured_tds[j])||
           measured_tds[j]<0.0||!std::isfinite(measured_lufs[j]))return {};
        slopes.push_back((measured_lufs[j]-anchor_lufs)*static_cast<double>(signs[j]));
        if(j!=gain_axis&&measured_tds[j]+1e-12<anchor_tds)
            ranked.emplace_back(measured_tds[j],j);
    }
    std::sort(ranked.begin(),ranked.end());
    while(!ranked.empty()){
        std::vector<double> fractions(n,0.0);
        for(const auto& item:ranked)fractions[item.second]=static_cast<double>(signs[item.second]);
        auto projected=iso_project_gain(fractions,slopes,signs,gain_axis,anchor_lufs,anchor_lufs);
        if(projected)return projected;
        ranked.pop_back();
    }
    return {};
}
} // namespace rgsml::app::l3_automatch::engine_v3
