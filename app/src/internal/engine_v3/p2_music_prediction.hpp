#pragma once
#include "dynamic_control_prediction.hpp"
#include <limits>

namespace rgsml::app::l3_automatch::engine_v3 {

struct P2Parameters final {
    double ceiling_db_tp{},drive_db{};
    std::uint32_t margin_percent{2U},sample_rate{48000U};
    [[nodiscard]] bool valid()const noexcept {
        return in_range(ceiling_db_tp,-12.0,0.0)&&in_range(drive_db,-24.0,24.0)&&
            (margin_percent==2U||margin_percent==5U)&&supported_rate(sample_rate);
    }
};
struct P2MusicState final {
    double gain{1.0};
    std::uint32_t hold{};
};
struct P2MusicStep final {
    P2MusicState state;
    double required_gain{};
};

// Local predictive-music envelope only, conditioned on an ordered peak
// from the *driven* source (ITU FIR and native sample peak maximum).
// The separate P2 Stream safety planner can change gains afterwards.
[[nodiscard]] inline std::optional<P2MusicStep> p2_music_step(
    double driven_peak,P2MusicState previous,const P2Parameters& p) noexcept {
    if(!p.valid()||!std::isfinite(driven_peak)||driven_peak<0.0||
       !in_range(previous.gain,0.0,1.0)||previous.hold>p.sample_rate/20U)return {};
    const auto target=0.985*std::pow(10.0,p.ceiling_db_tp/20.0);
    const auto required=driven_peak>target?target/driven_peak:1.0;
    const auto release=time_coefficient(p.sample_rate,100.0);
    if(!release||!in_range(required,0.0,1.0))return {};
    auto next=previous;
    if(required<=previous.gain&&required<1.0){
        next.gain=required;next.hold=p.sample_rate/20U;
    }else if(previous.hold>0U){
        --next.hold;
    }else{
        next.gain=std::min(required,1.0-(1.0-previous.gain)*(*release));
    }
    if(!in_range(next.gain,0.0,1.0))return {};
    return P2MusicStep{next,required};
}

inline constexpr double p2_itu4x_l1_norm=16571.0/8192.0;
struct P2NeutralScreen final {
    double driven_sample_peak{};
    double ideal_fir_peak_bound{};
    double music_target{};
    double safety_nominal_margin_target{};
    bool music_neutral_possible{};
    bool safety_margin_interior{};
};
// A sufficient mathematical interior screen for a fresh, complete source
// under scalar drive, with zero FIR boundary history. Not a measured TP,
// bitwise identity, proof of native safety, or a full P2 prediction.
// Deliberate 32-epsilon margin avoids classifying rounded equality as
// interior; this is not a rigorously directed native FP proof.
[[nodiscard]] inline std::optional<P2NeutralScreen> p2_neutral_screen(
    double complete_input_sample_peak,const P2Parameters& p) noexcept {
    if(!p.valid()||!std::isfinite(complete_input_sample_peak)||
       complete_input_sample_peak<0.0)return {};
    const auto drive=std::pow(10.0,p.drive_db/20.0);
    const auto ceiling=std::pow(10.0,p.ceiling_db_tp/20.0);
    const auto sample=complete_input_sample_peak*drive;
    const auto bound=sample*p2_itu4x_l1_norm;
    if(!std::isfinite(sample)||!std::isfinite(bound)||
       (complete_input_sample_peak>0.0&&sample==0.0))return {};
    const auto music=0.985*ceiling;
    const auto safety=ceiling*(1.0-static_cast<double>(p.margin_percent)/100.0);
    constexpr double interior=1.0-32.0*std::numeric_limits<double>::epsilon();
    return P2NeutralScreen{sample,bound,music,safety,bound<music*interior,bound<safety*interior};
}
[[nodiscard]] constexpr bool p2_prediction_authorizes_apply() noexcept{return false;}

} // namespace rgsml::app::l3_automatch::engine_v3
