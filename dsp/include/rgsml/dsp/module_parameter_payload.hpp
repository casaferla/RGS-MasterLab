#pragma once

#include <rgsml/dsp/compressor_parameters.hpp>
#include <rgsml/dsp/dynamic_eq_parameters.hpp>
#include <rgsml/dsp/transient_shaper_parameters.hpp>
#include <rgsml/dsp/gain_parameters.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <rgsml/dsp/multiband_eq_parameters.hpp>
#include <rgsml/dsp/stereo_ms_parameters.hpp>
#include <rgsml/dsp/true_peak_limiter_parameters.hpp>
#include <rgsml/dsp/streaming_true_peak_limiter_parameters.hpp>

#include <variant>

namespace rgsml::dsp {

using ModuleParameterPayload = std::variant<
    GainParameters,
    ParametricEqParameters,
    CompressorParameters,
    StereoMsParameters,
    TruePeakLimiterParameters,
    StreamingTruePeakLimiterParameters,
    DynamicEqParameters,
    TransientShaperParameters,
    MultiBandEqParameters>;

}  // namespace rgsml::dsp
