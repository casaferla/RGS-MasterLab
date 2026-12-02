#pragma once
#include "l3_m09_native_family_seed_bank.hpp"
#include <algorithm>
#include <cmath>

namespace rgsml::app::l3_automatch::canonical {
// Empirical research hypothesis, not a change to the frozen M09 seed.
// Positive spread corrections can require considerably greater envelope
// modulation than the +/-2 dB initial seed. Keep native center, threshold,
// routing and band identity. Every alternative must be rendered and gated.
[[nodiscard]] inline std::optional<dsp::DynamicEqParameters> adaptive_expansion_payload(
    const m09_frozen::NativeDynamicPrefix& prefix,std::uint32_t rate,std::uint32_t channels) {
    if(prefix.payload.bands().size()!=1U||prefix.seeds.size()!=1U||
       prefix.ranked_clusters.size()!=1U)return {};
    const auto& seed=prefix.seeds.front();
    const auto raw=seed.raw_range_db;
    if(!std::isfinite(raw)||raw<=0.0||!std::isfinite(seed.raw_threshold_dbfs))return {};
    auto spec=prefix.payload.bands().front().spec();
    if(!spec.enabled||spec.routing!=dsp::EqRouting::STEREO||
       spec.control.range_db<=0.0||spec!=seed.payload.spec())return {};
    // Scale positive residual, not the track-specific 65 Hz witness.
    // These are exploratory caps; no claim of perceptual optimality.
    const double range=std::clamp(raw*3.0,2.0,15.0);
    if(range<=spec.control.range_db)return {};
    spec.control.range_db=range;
    spec.control.base_gain_db=-std::min(4.0,range/3.0);
    spec.control.threshold_dbfs=std::clamp(seed.raw_threshold_dbfs,-120.0,0.0);
    spec.control.ratio=4.0;
    spec.control.rms_time_constant_ms=20.0;
    spec.control.attack_ms=4.0;
    spec.control.release_ms=110.0;
    const auto band=dsp::DynamicEqBandParameters::create(spec);
    if(!band||!band.value()->validate_for_audio(rate,channels))return {};
    const auto payload=dsp::DynamicEqParameters::create({*band.value()});
    if(!payload)return {};
    return *payload.value();
}
} // namespace rgsml::app::l3_automatch::canonical
