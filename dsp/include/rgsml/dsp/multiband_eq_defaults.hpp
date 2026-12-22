#pragma once
#include <rgsml/dsp/multiband_eq_parameters.hpp>
#include <rgsml/core/error.hpp>
#include <array>
#include <span>

namespace rgsml::dsp {
// Fixed neutral Product template, not an optimizer or DSP approximation.
// Explicit decimals make the saved neutral shape platform independent.
inline constexpr std::array<double,32> native_mbeq_centers{20.000000, 24.992183, 31.230460, 39.025868, 48.767082, 60.939791, 76.150920, 95.158886, 118.911414, 148.592790, 185.682909, 232.031060, 289.948134, 362.321839, 452.760682, 565.773887, 706.996221, 883.468941, 1103.990864, 1379.557076, 1723.907133, 2154.210112, 2691.920648, 3363.848650, 4203.496023, 5252.727055, 6563.855745, 8202.254141, 10249.611754, 12808.008542, 16005.004556, 20000.000000};
inline constexpr double native_mbeq_q=4.0;

[[nodiscard]] inline core::Result<MultiBandEqParameters> native_mbeq_neutral(
    std::span<const core::Uuid> ids) {
    using R=core::Result<MultiBandEqParameters>;
    if(ids.size()!=native_mbeq_centers.size())return R::failure(
        core::Error{core::ErrorCode::InvalidArgument,"NATIVE_MBEQ_REQUIRES_32_IDS"});
    std::vector<EqBandParameters> bands;
    bands.reserve(ids.size());
    for(std::size_t i=0;i<ids.size();++i){
        auto band=EqBandParameters::create(ids[i],true,EqFilterType::BELL,EqRouting::STEREO,
            BellPayload{native_mbeq_centers[i],0.,native_mbeq_q});
        if(!band)return R::failure(*band.error());
        bands.push_back(*band.value());
    }
    return MultiBandEqParameters::create(std::move(bands));
}
[[nodiscard]] inline bool is_native_mbeq_neutral(const MultiBandEqParameters& parameters) noexcept {
    const auto& bands=parameters.bands();
    if(bands.size()!=native_mbeq_centers.size())return false;
    for(std::size_t i=0;i<bands.size();++i){
        const auto& band=bands[i];
        if(!band.enabled()||band.filter_type()!=EqFilterType::BELL||band.routing()!=EqRouting::STEREO||
           band.payload()!=EqBandPayload{BellPayload{native_mbeq_centers[i],0.,native_mbeq_q}})return false;
    }
    return true;
}
}
