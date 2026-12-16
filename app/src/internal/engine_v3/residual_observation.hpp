#pragma once
#include "prediction_contract.hpp"
#include <limits>

namespace rgsml::app::l3_automatch::engine_v3 {

// Observational carrier only. The caller must bind measured PCM and
// feature value to the actual host receipt; fingerprints are not proofs.
struct LocalMeasurement final {
    PredictionContext context{};
    Fingerprint candidate_graph{};
    Fingerprint output_pcm{};
    Fingerprint measurement_receipt{};
    FeatureKey feature{};
    double value{};
    [[nodiscard]] bool valid()const noexcept {
        return context.valid()&&present(candidate_graph)&&present(output_pcm)&&
            present(measurement_receipt)&&valid_quantity(feature.quantity)&&
            std::isfinite(value);
    }
};
struct LocalResidual final {
    double signed_error{}; // actual minus predicted
    double absolute_error{};
    std::optional<bool> within_radius;
};
[[nodiscard]] inline std::optional<LocalResidual> local_residual(
    const Prediction& p,const LocalMeasurement& actual) noexcept {
    if(!p.available()||!actual.valid()||p.context!=actual.context||
       p.candidate_graph!=actual.candidate_graph||p.cell.feature!=actual.feature)return {};
    const double e=actual.value-*p.cell.estimate;
    if(!std::isfinite(e))return {};
    const double a=std::abs(e);
    return LocalResidual{e,a,p.cell.radius?
        std::optional<bool>{a<=p.cell.radius->absolute}:std::nullopt};
}

// Deliberately separate immutable cohort identity from per-item context.
// Aggregate diagnostics only; never convert max observed error into a
// universal bound, a confidence level, or an Apply decision.
struct ResidualCohort final {
    Fingerprint protocol{},model{},metric_definitions{},population{};
    FeatureKey feature{};
    std::uint32_t rate{},channels{};
    Support support{Support::unavailable};
    [[nodiscard]] bool valid()const noexcept {
        return present(protocol)&&present(model)&&present(metric_definitions)&&
            present(population)&&valid_quantity(feature.quantity)&&supported_rate(rate)&&
            (channels==1U||channels==2U)&&
            (support==Support::exact_local_model||support==Support::approximate_local_model);
    }
};
struct ResidualSummary final {
    std::uint64_t observations{},radius_observations{},radius_hits{};
    double mean_absolute_error{},maximum_absolute_error{},mean_signed_error{};
};
class ResidualAccumulator final {
public:
    explicit ResidualAccumulator(ResidualCohort cohort) noexcept:cohort_(cohort){}
    // Unique observations and population membership must be enforced by
    // the future host. Do not mix training/calibration/held-out receipts.
    [[nodiscard]] bool add(const Prediction& p,const LocalMeasurement& m,
                           const Fingerprint& population) noexcept {
        if(!cohort_.valid()||population!=cohort_.population||
           p.model!=cohort_.model||p.context.metric_definitions!=cohort_.metric_definitions||
           p.cell.feature!=cohort_.feature||p.context.sample_rate!=cohort_.rate||
           p.context.channels!=cohort_.channels||p.cell.support!=cohort_.support)return false;
        const auto r=local_residual(p,m);
        if(!r||summary_.observations==std::numeric_limits<std::uint64_t>::max())return false;
        auto next=summary_;
        ++next.observations;
        const double n=static_cast<double>(next.observations);
        // Weighted means avoid a potentially overflowing accumulated sum
        // or subtraction of two large signed residuals.
        const double old_weight=1.0-1.0/n;
        next.mean_absolute_error=old_weight*next.mean_absolute_error+r->absolute_error/n;
        next.mean_signed_error=old_weight*next.mean_signed_error+r->signed_error/n;
        next.maximum_absolute_error=std::max(next.maximum_absolute_error,r->absolute_error);
        if(r->within_radius.has_value()){
            ++next.radius_observations;
            if(*r->within_radius)++next.radius_hits;
        }
        if(!std::isfinite(next.mean_absolute_error)||!std::isfinite(next.mean_signed_error))return false;
        summary_=next;
        return true;
    }
    [[nodiscard]] ResidualSummary summary()const noexcept{return summary_;}
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
private:
    ResidualCohort cohort_;
    ResidualSummary summary_{};
};
} // namespace rgsml::app::l3_automatch::engine_v3
