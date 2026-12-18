#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>

namespace rgsml::app::l3_automatch::canonical::native_gold_detail {

struct LossPair final { double prepared{},candidate{}; };
struct Decomposition final {
    std::vector<double> contributions_pp;
    double sum_pp{},reconciliation_error{},reconciliation_tolerance{};
};
struct CompensatedSum final {
    double sum{},correction{};
    void add(double value) noexcept {
        const double next=sum+value;
        correction+=std::abs(sum)>=std::abs(value)?(sum-next)+value:(value-next)+sum;
        sum=next;
    }
    [[nodiscard]] double value() const noexcept { return sum+correction; }
};
[[nodiscard]] inline bool finite_nonnegative(double value) noexcept {
    return std::isfinite(value)&&value>=0.0;
}
[[nodiscard]] inline std::optional<Decomposition> decompose_ordinary(
    const std::vector<LossPair>& rows,double effective_mass,double prepared_distance,
    double candidate_distance,double canonical_pp) {
    if(rows.empty()||!std::isfinite(effective_mass)||effective_mass<=0.0||
       !std::isfinite(prepared_distance)||prepared_distance<=0.0||
       !finite_nonnegative(candidate_distance)||!std::isfinite(canonical_pp))return {};
    double prepared_loss=0.0,candidate_loss=0.0;
    for(const auto& row:rows) {
        if(!finite_nonnegative(row.prepared)||!finite_nonnegative(row.candidate))return {};
        prepared_loss+=row.prepared;
        candidate_loss+=row.candidate;
        if(!std::isfinite(prepared_loss)||!std::isfinite(candidate_loss))return {};
    }
    if(prepared_loss<=0.0||
       std::sqrt(prepared_loss/effective_mass)!=prepared_distance||
       std::sqrt(candidate_loss/effective_mass)!=candidate_distance)return {};
    const double ratio=candidate_distance/prepared_distance;
    if(!finite_nonnegative(ratio)||100.0*(1.0-ratio)!=canonical_pp)return {};
    Decomposition out;
    out.contributions_pp.reserve(rows.size());
    double scale=(std::max)(1.0,std::abs(canonical_pp));
    for(const auto& row:rows) {
        const double delta=row.prepared-row.candidate;
        const double contribution=100.0*(ratio<=1.0?
            (delta/prepared_loss)/(1.0+ratio):
            ((delta/candidate_loss)*(ratio/(1.0+ratio))*ratio));
        if(!std::isfinite(contribution))return {};
        out.contributions_pp.push_back(contribution);
        scale=(std::max)(scale,std::abs(contribution));
    }
    CompensatedSum net,magnitude;
    for(const double contribution:out.contributions_pp) {
        net.add(contribution/scale);
        magnitude.add(std::abs(contribution)/scale);
    }
    out.reconciliation_error=std::abs(net.value()-canonical_pp/scale);
    out.reconciliation_tolerance=1e-9*((std::max)(1.0,std::abs(canonical_pp))/scale)+
        64.0*std::numeric_limits<double>::epsilon()*magnitude.value();
    if(!finite_nonnegative(out.reconciliation_error)||
       !finite_nonnegative(out.reconciliation_tolerance)||
       out.reconciliation_error>out.reconciliation_tolerance)return {};
    out.sum_pp=net.value()*scale;
    if(!std::isfinite(out.sum_pp))return {};
    return out;
}

} // namespace rgsml::app::l3_automatch::canonical::native_gold_detail
