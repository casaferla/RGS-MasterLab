#pragma once

#include <rgsml/core/result.hpp>
#include <rgsml/dsp/compressor_parameters.hpp>
#include <rgsml/dsp/dynamic_eq_parameters.hpp>
#include <rgsml/dsp/transient_shaper_parameters.hpp>
#include <rgsml/dsp/gain_parameters.hpp>
#include <rgsml/dsp/module_parameter_payload.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <rgsml/dsp/multiband_eq_parameters.hpp>
#include <rgsml/dsp/stereo_ms_parameters.hpp>
#include <rgsml/dsp/true_peak_limiter_parameters.hpp>

#include <string>
#include <string_view>

namespace rgsml::dsp {

// Existing ONE canonical DSP parameter codec, now with current L3
// frozen public Dynamic EQ / Transient Shaper schemas. Strict decoder
// rejects duplicates, unknown keys, wrong union shape and nonfinite.
[[nodiscard]] rgsml::core::Result<std::string>
encode_dynamic_eq_parameters_json(const DynamicEqParameters& params);
[[nodiscard]] rgsml::core::Result<DynamicEqParameters>
decode_dynamic_eq_parameters_json(std::string_view json_text);
[[nodiscard]] rgsml::core::Result<std::string>
encode_transient_shaper_parameters_json(const TransientShaperParameters& params);
[[nodiscard]] rgsml::core::Result<TransientShaperParameters>
decode_transient_shaper_parameters_json(std::string_view json_text);
[[nodiscard]] rgsml::core::Result<std::string> encode_module_parameters_json(
    const ModuleParameterPayload& payload);

[[nodiscard]] rgsml::core::Result<std::string> encode_gain_parameters_json(
    const GainParameters& params);

[[nodiscard]] rgsml::core::Result<std::string> encode_parametric_eq_parameters_json(
    const ParametricEqParameters& params);

[[nodiscard]] rgsml::core::Result<std::string> encode_compressor_parameters_json(
    const CompressorParameters& params);

[[nodiscard]] rgsml::core::Result<std::string> encode_stereo_ms_parameters_json(
    const StereoMsParameters& params);
[[nodiscard]] rgsml::core::Result<std::string>
encode_streaming_true_peak_limiter_parameters_json(
    const StreamingTruePeakLimiterParameters& params);
[[nodiscard]] rgsml::core::Result<StreamingTruePeakLimiterParameters>
decode_streaming_true_peak_limiter_parameters_json(std::string_view json_text);

// Existing M17 codec declaration follows unchanged.
[[nodiscard]] rgsml::core::Result<std::string> encode_true_peak_limiter_parameters_json(
    const TruePeakLimiterParameters& params);

[[nodiscard]] rgsml::core::Result<ModuleParameterPayload> decode_module_parameters_json(
    std::string_view schema_id,
    std::string_view json_text);

[[nodiscard]] rgsml::core::Result<GainParameters> decode_gain_parameters_json(
    std::string_view json_text);

[[nodiscard]] rgsml::core::Result<ParametricEqParameters> decode_parametric_eq_parameters_json(
    std::string_view json_text);

[[nodiscard]] rgsml::core::Result<CompressorParameters> decode_compressor_parameters_json(
    std::string_view json_text);

[[nodiscard]] rgsml::core::Result<StereoMsParameters> decode_stereo_ms_parameters_json(
    std::string_view json_text);
[[nodiscard]] rgsml::core::Result<TruePeakLimiterParameters> decode_true_peak_limiter_parameters_json(
    std::string_view json_text);

// Separate typed codec; generic module dispatch is enabled only with the
// complete ordinary Product carrier/registry integration.
[[nodiscard]] core::Result<std::string> encode_multiband_eq_parameters_json(
    const MultiBandEqParameters& params);
[[nodiscard]] core::Result<MultiBandEqParameters> decode_multiband_eq_parameters_json(
    std::string_view json_text);

}  // namespace rgsml::dsp
