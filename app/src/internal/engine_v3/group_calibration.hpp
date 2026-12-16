#pragma once
#include "residual_observation.hpp"
#include <span>
#include <vector>

namespace rgsml::app::l3_automatch::engine_v3 {

enum class CohortSplit : std::uint8_t { calibration, held_out };
struct GroupResidualRow final {
    Fingerprint group{},observation{},population{};
    CohortSplit split{CohortSplit::calibration};
    double absolute_error{};
    [[nodiscard]] bool valid()const noexcept {
        return present(group)&&present(observation)&&present(population)&&
            (split==CohortSplit::calibration||split==CohortSplit::held_out)&&
            std::isfinite(absolute_error)&&absolute_error>=0.0;
    }
};
// A protocol freezes the eligible model/feature and two independent
// population identities. Group identity must derive from source lineage,
// not from candidate, window, rate conversion or individual track excerpt.
// Caller-supplied fingerprints are NOT host-authenticated.
struct GroupCalibrationProtocol final {
    ResidualCohort calibration{};
    Fingerprint held_out_population{};
    std::uint32_t quantile_basis_points{};
    [[nodiscard]] bool valid()const noexcept {
        return calibration.valid()&&present(held_out_population)&&
            calibration.population!=held_out_population&&quantile_basis_points>0U&&
            quantile_basis_points<=10000U;
    }
};
[[nodiscard]] inline std::optional<GroupResidualRow> group_residual_row(
    const GroupCalibrationProtocol& protocol,const Prediction& p,const LocalMeasurement& m,
    CohortSplit split,const Fingerprint& group,const Fingerprint& observation) noexcept {
    if(!protocol.valid()||p.model!=protocol.calibration.model||
       p.context.metric_definitions!=protocol.calibration.metric_definitions||
       p.cell.feature!=protocol.calibration.feature||p.context.sample_rate!=protocol.calibration.rate||
       p.context.channels!=protocol.calibration.channels||p.cell.support!=protocol.calibration.support)
        return {};
    const auto r=local_residual(p,m);
    if(!r)return {};
    const GroupResidualRow row{group,observation,
        split==CohortSplit::calibration?protocol.calibration.population:protocol.held_out_population,
        split,r->absolute_error};
    return row.valid()?std::optional{row}:std::nullopt;
}

struct GroupCalibrationSummary final {
    std::size_t calibration_rows{},held_out_rows{},calibration_groups{},held_out_groups{};
    double observed_calibration_quantile{},calibration_maximum{},held_out_maximum{};
    std::size_t held_out_group_hits{};
};
// Descriptive nearest-rank quantile of per-source maxima, then independent
// held-out group coverage. No distributional or exchangeability guarantee,
// no automatic ErrorRadius or safety permission. Repeat fits on the held-out
// population invalidate its held-out status. No group leakage or duplicates.
// Bounded diagnostic batch, not a render-thread API.
[[nodiscard]] inline std::optional<GroupCalibrationSummary> summarize_group_residuals(
    const GroupCalibrationProtocol& protocol,std::span<const GroupResidualRow> rows) {
    constexpr std::size_t maximum_rows=65536U;
    if(!protocol.valid()||rows.empty()||rows.size()>maximum_rows)return {};
    std::vector<GroupResidualRow> sorted(rows.begin(),rows.end());
    for(const auto& row:sorted){
        if(!row.valid())return {};
        const auto& expected=row.split==CohortSplit::calibration?
            protocol.calibration.population:protocol.held_out_population;
        if(row.population!=expected)return {};
    }
    std::sort(sorted.begin(),sorted.end(),[](const auto& a,const auto& b){
        return a.observation<b.observation;
    });
    for(std::size_t i=1;i<sorted.size();++i)
        if(sorted[i].observation==sorted[i-1U].observation)return {};
    std::sort(sorted.begin(),sorted.end(),[](const auto& a,const auto& b){return a.group<b.group;});
    std::vector<double> calibration,holdout;
    GroupCalibrationSummary result{};
    for(std::size_t i=0;i<sorted.size();){
        const auto group=sorted[i].group;
        const auto split=sorted[i].split;
        double maximum=0.0;
        std::size_t j=i;
        for(;j<sorted.size()&&sorted[j].group==group;++j){
            if(sorted[j].split!=split)return {};
            maximum=std::max(maximum,sorted[j].absolute_error);
        }
        if(split==CohortSplit::calibration){
            calibration.push_back(maximum);result.calibration_rows+=j-i;
        }else{
            holdout.push_back(maximum);result.held_out_rows+=j-i;
        }
        i=j;
    }
    if(calibration.empty()||holdout.empty())return {};
    std::sort(calibration.begin(),calibration.end());
    // Max size 65536, use wide integer arithmetic for exact nearest rank.
    const auto rank=(static_cast<std::uint64_t>(calibration.size())*
        protocol.quantile_basis_points+9999U)/10000U;
    result.calibration_groups=calibration.size();result.held_out_groups=holdout.size();
    result.observed_calibration_quantile=calibration[static_cast<std::size_t>(rank-1U)];
    result.calibration_maximum=calibration.back();
    for(double value:holdout){
        result.held_out_maximum=std::max(result.held_out_maximum,value);
        if(value<=result.observed_calibration_quantile)++result.held_out_group_hits;
    }
    return result;
}
} // namespace rgsml::app::l3_automatch::engine_v3
