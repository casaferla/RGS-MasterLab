#pragma once
#include <array>
#include <cmath>
#include <algorithm>
#include <optional>
#include <vector>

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
[[nodiscard]] inline bool iso_level_within(std::optional<double> measured,double target) {
    return measured&&std::isfinite(*measured)&&std::isfinite(target)&&
        std::abs(*measured-target)<=iso_loudness_tolerance_lu;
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
} // namespace rgsml::app::l3_automatch::engine_v3
