#pragma once
#include "dynamic_control_prediction.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Proposal step only, not a safety bound or predicted official L01.
// A scalar scaling hypothesis uses a measured whole-programme peak as
// a conservative nomination screen. Gating and finite precision still
// require independent actual rendering and measurement.
struct GainResidualStep final {
    double signed_residual_db{},peak_headroom_db{},delta_db{};
};
[[nodiscard]] inline std::optional<GainResidualStep> bounded_gain_residual_step(
    double desired_l01,double measured_l01,double measured_linear_peak,
    double ceiling_db_tp,double trust_radius_db) noexcept {
    if(!std::isfinite(desired_l01)||!std::isfinite(measured_l01)||
       !std::isfinite(measured_linear_peak)||measured_linear_peak<=0.0||
       !std::isfinite(ceiling_db_tp)||ceiling_db_tp>0.0||
       !in_range(trust_radius_db,0.0,6.0)||trust_radius_db==0.0)return {};
    const double residual=desired_l01-measured_l01;
    const double headroom=ceiling_db_tp-20.0*std::log10(measured_linear_peak);
    if(!std::isfinite(residual)||!std::isfinite(headroom)||headroom<0.0||residual==0.0)return {};
    double delta=std::clamp(residual,-trust_radius_db,trust_radius_db);
    if(delta>0.0)delta=std::min(delta,headroom);
    if(!std::isfinite(delta)||delta==0.0)return {};
    return GainResidualStep{residual,headroom,delta};
}
} // namespace rgsml::app::l3_automatch::engine_v3
