#include <rgsml/dsp/module_parameter_codec.hpp>

#include <rgsml/core/error.hpp>
#include <rgsml/core/uuid.hpp>

#include <nlohmann/json.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <set>
#include <type_traits>
#include <string_view>
#include <variant>
#include <vector>

namespace rgsml::dsp {
namespace {

using nlohmann::json;
using rgsml::core::Error;
using rgsml::core::ErrorCode;
using rgsml::core::Result;

constexpr auto kGainSchemaId = "rgsml.dsp.gain.parameters/1.0.0";
constexpr auto kEqSchemaId = "rgsml.dsp.parametric-eq.parameters/1.0.0";
constexpr auto kMbeqSchemaId = "rgsml.dsp.multiband-eq.parameters/1.0.0";
constexpr auto kCompressorSchemaId = "rgsml.dsp.compressor.parameters/1.0.0";
constexpr auto kStereoMsSchemaId = "rgsml.dsp.stereo-ms.parameters/1.0.0";
constexpr auto kTruePeakLimiterSchemaId = "rgsml.dsp.true-peak-limiter.parameters/1.0.0";
constexpr auto kStreamingP2SchemaId = "rgsml.dsp.streaming-true-peak-limiter.parameters/0.1.0";
constexpr auto kDynamicEqSchemaId = "rgsml.dsp.dynamic-eq.parameters/1.0.0";
constexpr auto kTransientSchemaId = "rgsml.dsp.transient-shaper.parameters/1.0.0";

[[nodiscard]] Error codec_error(ErrorCode code, std::string category, std::string message)
{
    return Error{code, std::move(message), {{"category", std::move(category)}}};
}

[[nodiscard]] std::string filter_type_to_string(EqFilterType type)
{
    switch (type) {
    case EqFilterType::BELL: return "BELL";
    case EqFilterType::NOTCH: return "NOTCH";
    case EqFilterType::LOW_SHELF: return "LOW_SHELF";
    case EqFilterType::HIGH_SHELF: return "HIGH_SHELF";
    case EqFilterType::HIGH_PASS: return "HIGH_PASS";
    case EqFilterType::LOW_PASS: return "LOW_PASS";
    }
    return "BELL";
}

[[nodiscard]] Result<EqFilterType> string_to_filter_type(std::string_view str)
{
    if (str == "BELL") return Result<EqFilterType>::success(EqFilterType::BELL);
    if (str == "NOTCH") return Result<EqFilterType>::success(EqFilterType::NOTCH);
    if (str == "LOW_SHELF") return Result<EqFilterType>::success(EqFilterType::LOW_SHELF);
    if (str == "HIGH_SHELF") return Result<EqFilterType>::success(EqFilterType::HIGH_SHELF);
    if (str == "HIGH_PASS") return Result<EqFilterType>::success(EqFilterType::HIGH_PASS);
    if (str == "LOW_PASS") return Result<EqFilterType>::success(EqFilterType::LOW_PASS);
    return Result<EqFilterType>::failure(codec_error(
        ErrorCode::InvalidArgument,
        "INVALID_FILTER_TYPE",
        "Unrecognized filter type string in JSON."));
}

[[nodiscard]] std::string routing_to_string(EqRouting routing)
{
    switch (routing) {
    case EqRouting::STEREO: return "STEREO";
    case EqRouting::MID: return "MID";
    case EqRouting::SIDE: return "SIDE";
    case EqRouting::LEFT: return "LEFT";
    case EqRouting::RIGHT: return "RIGHT";
    }
    return "STEREO";
}

[[nodiscard]] Result<EqRouting> string_to_routing(std::string_view str)
{
    if (str == "STEREO") return Result<EqRouting>::success(EqRouting::STEREO);
    if (str == "MID") return Result<EqRouting>::success(EqRouting::MID);
    if (str == "SIDE") return Result<EqRouting>::success(EqRouting::SIDE);
    if (str == "LEFT") return Result<EqRouting>::success(EqRouting::LEFT);
    if (str == "RIGHT") return Result<EqRouting>::success(EqRouting::RIGHT);
    return Result<EqRouting>::failure(codec_error(
        ErrorCode::InvalidArgument,
        "INVALID_ROUTING",
        "Unrecognized routing string in JSON."));
}

[[nodiscard]] Result<SlopeDbPerOctave> integer_to_slope(std::int64_t val)
{
    switch (val) {
    case 6: return Result<SlopeDbPerOctave>::success(SlopeDbPerOctave::DB_6);
    case 12: return Result<SlopeDbPerOctave>::success(SlopeDbPerOctave::DB_12);
    case 18: return Result<SlopeDbPerOctave>::success(SlopeDbPerOctave::DB_18);
    case 24: return Result<SlopeDbPerOctave>::success(SlopeDbPerOctave::DB_24);
    case 36: return Result<SlopeDbPerOctave>::success(SlopeDbPerOctave::DB_36);
    case 48: return Result<SlopeDbPerOctave>::success(SlopeDbPerOctave::DB_48);
    default:
        return Result<SlopeDbPerOctave>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "INVALID_SLOPE",
            "Slope value in JSON must be one of {6, 12, 18, 24, 36, 48}."));
    }
}

}  // namespace

Result<std::string> encode_gain_parameters_json(const GainParameters& params)
{
    json j;
    const double g = params.gain_db();
    j["gainDb"] = (g == 0.0 ? 0.0 : g);
    return Result<std::string>::success(j.dump());
}

Result<GainParameters> decode_gain_parameters_json(std::string_view json_text)
{
    json j = json::parse(json_text, nullptr, false);
    if (j.is_discarded()) {
        return Result<GainParameters>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "INVALID_JSON_SYNTAX",
            "Failed to parse Gain parameters JSON text."));
    }
    if (!j.is_object()) {
        return Result<GainParameters>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "INVALID_JSON_STRUCTURE",
            "Gain parameters JSON root must be an object."));
    }
    if (j.size() != 1U || !j.contains("gainDb")) {
        return Result<GainParameters>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "STRICT_SCHEMA_VIOLATION",
            "Gain parameters JSON object must contain exactly the 'gainDb' key."));
    }
    const auto& gain_val = j["gainDb"];
    if (!gain_val.is_number()) {
        return Result<GainParameters>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "INVALID_PARAMETER_TYPE",
            "'gainDb' field must be a binary64 number."));
    }

    const double raw_gain = gain_val.get<double>();
    return GainParameters::create(raw_gain);
}

static Result<std::string> encode_ordered_eq_bands_json(const std::vector<EqBandParameters>& bands)
{
    json bands_array = json::array();
    for (const auto& band : bands) {
        json b;
        b["bandId"] = band.band_id().to_string();
        b["enabled"] = band.enabled();
        b["filterType"] = filter_type_to_string(band.filter_type());
        b["routing"] = routing_to_string(band.routing());

        std::visit(
            [&b](const auto& payload) {
                using T = std::decay_t<decltype(payload)>;
                if constexpr (std::is_same_v<T, BellPayload>) {
                    b["frequencyHz"] = payload.frequency_hz;
                    b["gainDb"] = payload.gain_db == 0.0 ? 0.0 : payload.gain_db;
                    b["q"] = payload.q;
                } else if constexpr (std::is_same_v<T, NotchPayload>) {
                    b["frequencyHz"] = payload.frequency_hz;
                    b["q"] = payload.q;
                } else if constexpr (std::is_same_v<T, ShelfPayload>) {
                    b["frequencyHz"] = payload.frequency_hz;
                    b["gainDb"] = payload.gain_db == 0.0 ? 0.0 : payload.gain_db;
                    b["shelfSlope"] = payload.shelf_slope;
                } else if constexpr (std::is_same_v<T, PassPayload>) {
                    b["frequencyHz"] = payload.frequency_hz;
                    b["slopeDbPerOctave"] = static_cast<std::uint16_t>(payload.slope_db_per_octave);
                }
            },
            band.payload());

        bands_array.push_back(std::move(b));
    }

    json root;
    root["bands"] = std::move(bands_array);
    return Result<std::string>::success(root.dump());
}

template<class Parameters>
static Result<Parameters> decode_ordered_eq_bands_json(std::string_view json_text)
{
    constexpr bool multiband=std::is_same_v<Parameters,MultiBandEqParameters>;
    constexpr std::size_t capacity=multiband?MultiBandEqParameters::maximum_bands:6U;
    bool duplicate=false;
    json root;
    if constexpr(multiband){
        // Keep legacy PEQ parse behaviour unchanged. The new schema
        // rejects duplicate keys even if JSON would otherwise overwrite them.
        std::vector<std::set<std::string>> object_keys;
        const json::parser_callback_t track=[&](int,json::parse_event_t event,json& parsed){
            if(event==json::parse_event_t::object_start)object_keys.emplace_back();
            else if(event==json::parse_event_t::object_end){
                if(object_keys.empty())duplicate=true;else object_keys.pop_back();
            }else if(event==json::parse_event_t::key){
                if(object_keys.empty()||!object_keys.back().insert(parsed.get<std::string>()).second)
                    duplicate=true;
            }
            return true;
        };
        root=json::parse(json_text,track,false);
        if(duplicate)return Result<Parameters>::failure(codec_error(
            ErrorCode::InvalidArgument,"STRICT_SCHEMA_VIOLATION","MBEQ JSON contains duplicate object keys."));
    }else root=json::parse(json_text,nullptr,false);
    if (root.is_discarded()) {
        return Result<Parameters>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "INVALID_JSON_SYNTAX",
            "Failed to parse Parametric EQ parameters JSON text."));
    }
    if (!root.is_object()) {
        return Result<Parameters>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "INVALID_JSON_STRUCTURE",
            "Parametric EQ parameters JSON root must be an object."));
    }
    if (root.size() != 1U || !root.contains("bands")) {
        return Result<Parameters>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "STRICT_SCHEMA_VIOLATION",
            "Parametric EQ parameters JSON object must contain exactly the 'bands' key."));
    }

    const auto& bands_val = root["bands"];
    if (!bands_val.is_array()) {
        return Result<Parameters>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "INVALID_PARAMETER_TYPE",
            "'bands' field must be a JSON array."));
    }

    if (bands_val.empty() || bands_val.size() > capacity) {
        return Result<Parameters>::failure(codec_error(
            ErrorCode::OutOfRange,
            "INVALID_BAND_COUNT",
            multiband?"MBEQ bands array must contain between 1 and 32 elements.":
            "Parametric EQ bands array must contain between 1 and 6 elements."));
    }

    std::vector<EqBandParameters> bands;
    bands.reserve(bands_val.size());

    for (const auto& band_json : bands_val) {
        if (!band_json.is_object()) {
            return Result<Parameters>::failure(codec_error(
                ErrorCode::InvalidArgument,
                "INVALID_JSON_STRUCTURE",
                "Each band in 'bands' array must be a JSON object."));
        }

        if (!band_json.contains("bandId") || !band_json.contains("enabled")
            || !band_json.contains("filterType") || !band_json.contains("routing")) {
            return Result<Parameters>::failure(codec_error(
                ErrorCode::InvalidArgument,
                "STRICT_SCHEMA_VIOLATION",
                "Band JSON object is missing required common fields."));
        }

        if (!band_json["bandId"].is_string() || !band_json["enabled"].is_boolean()
            || !band_json["filterType"].is_string() || !band_json["routing"].is_string()) {
            return Result<Parameters>::failure(codec_error(
                ErrorCode::InvalidArgument,
                "INVALID_PARAMETER_TYPE",
                "Band common fields contain invalid types."));
        }

        auto band_id_res = rgsml::core::Uuid::parse(band_json["bandId"].get<std::string_view>());
        if (!band_id_res) {
            return Result<Parameters>::failure(codec_error(
                ErrorCode::InvalidArgument,
                "INVALID_UUID",
                "bandId is not a valid UUID."));
        }
        const auto band_id = *band_id_res.value();
        const bool enabled = band_json["enabled"].get<bool>();

        auto filter_res = string_to_filter_type(band_json["filterType"].get<std::string_view>());
        if (!filter_res) {
            return Result<Parameters>::failure(*filter_res.error());
        }
        const auto filter_type = *filter_res.value();

        auto routing_res = string_to_routing(band_json["routing"].get<std::string_view>());
        if (!routing_res) {
            return Result<Parameters>::failure(*routing_res.error());
        }
        const auto routing = *routing_res.value();

        EqBandPayload payload;

        switch (filter_type) {
        case EqFilterType::BELL: {
            if (band_json.size() != 7U || !band_json.contains("frequencyHz")
                || !band_json.contains("gainDb") || !band_json.contains("q")) {
                return Result<Parameters>::failure(codec_error(
                    ErrorCode::InvalidArgument,
                    "STRICT_SCHEMA_VIOLATION",
                    "BELL band JSON object must contain exactly {bandId, enabled, filterType, routing, frequencyHz, gainDb, q}."));
            }
            if (!band_json["frequencyHz"].is_number() || !band_json["gainDb"].is_number()
                || !band_json["q"].is_number()) {
                return Result<Parameters>::failure(codec_error(
                    ErrorCode::InvalidArgument,
                    "INVALID_PARAMETER_TYPE",
                    "BELL band numeric fields must be numbers."));
            }
            payload = BellPayload{
                .frequency_hz = band_json["frequencyHz"].get<double>(),
                .gain_db = band_json["gainDb"].get<double>(),
                .q = band_json["q"].get<double>()};
            break;
        }
        case EqFilterType::NOTCH: {
            if (band_json.size() != 6U || !band_json.contains("frequencyHz")
                || !band_json.contains("q")) {
                return Result<Parameters>::failure(codec_error(
                    ErrorCode::InvalidArgument,
                    "STRICT_SCHEMA_VIOLATION",
                    "NOTCH band JSON object must contain exactly {bandId, enabled, filterType, routing, frequencyHz, q}."));
            }
            if (!band_json["frequencyHz"].is_number() || !band_json["q"].is_number()) {
                return Result<Parameters>::failure(codec_error(
                    ErrorCode::InvalidArgument,
                    "INVALID_PARAMETER_TYPE",
                    "NOTCH band numeric fields must be numbers."));
            }
            payload = NotchPayload{
                .frequency_hz = band_json["frequencyHz"].get<double>(),
                .q = band_json["q"].get<double>()};
            break;
        }
        case EqFilterType::LOW_SHELF:
        case EqFilterType::HIGH_SHELF: {
            if (band_json.size() != 7U || !band_json.contains("frequencyHz")
                || !band_json.contains("gainDb") || !band_json.contains("shelfSlope")) {
                return Result<Parameters>::failure(codec_error(
                    ErrorCode::InvalidArgument,
                    "STRICT_SCHEMA_VIOLATION",
                    "SHELF band JSON object must contain exactly {bandId, enabled, filterType, routing, frequencyHz, gainDb, shelfSlope}."));
            }
            if (!band_json["frequencyHz"].is_number() || !band_json["gainDb"].is_number()
                || !band_json["shelfSlope"].is_number()) {
                return Result<Parameters>::failure(codec_error(
                    ErrorCode::InvalidArgument,
                    "INVALID_PARAMETER_TYPE",
                    "SHELF band numeric fields must be numbers."));
            }
            payload = ShelfPayload{
                .frequency_hz = band_json["frequencyHz"].get<double>(),
                .gain_db = band_json["gainDb"].get<double>(),
                .shelf_slope = band_json["shelfSlope"].get<double>()};
            break;
        }
        case EqFilterType::HIGH_PASS:
        case EqFilterType::LOW_PASS: {
            if (band_json.size() != 6U || !band_json.contains("frequencyHz")
                || !band_json.contains("slopeDbPerOctave")) {
                return Result<Parameters>::failure(codec_error(
                    ErrorCode::InvalidArgument,
                    "STRICT_SCHEMA_VIOLATION",
                    "PASS band JSON object must contain exactly {bandId, enabled, filterType, routing, frequencyHz, slopeDbPerOctave}."));
            }
            if (!band_json["frequencyHz"].is_number() || !band_json["slopeDbPerOctave"].is_number_integer()) {
                return Result<Parameters>::failure(codec_error(
                    ErrorCode::InvalidArgument,
                    "INVALID_PARAMETER_TYPE",
                    "PASS band frequency must be number and slopeDbPerOctave must be integer."));
            }
            auto slope_res = integer_to_slope(band_json["slopeDbPerOctave"].get<std::int64_t>());
            if (!slope_res) {
                return Result<Parameters>::failure(*slope_res.error());
            }
            payload = PassPayload{
                .frequency_hz = band_json["frequencyHz"].get<double>(),
                .slope_db_per_octave = *slope_res.value()};
            break;
        }
        }

        auto band_param_res = EqBandParameters::create(
            band_id, enabled, filter_type, routing, std::move(payload));
        if (!band_param_res) {
            return Result<Parameters>::failure(*band_param_res.error());
        }

        bands.push_back(std::move(*band_param_res.value()));
    }

    return Parameters::create(std::move(bands));
}

Result<std::string> encode_parametric_eq_parameters_json(const ParametricEqParameters& params)
{
    return encode_ordered_eq_bands_json(params.bands());
}
Result<ParametricEqParameters> decode_parametric_eq_parameters_json(std::string_view json_text)
{
    return decode_ordered_eq_bands_json<ParametricEqParameters>(json_text);
}
Result<std::string> encode_multiband_eq_parameters_json(const MultiBandEqParameters& params)
{
    return encode_ordered_eq_bands_json(params.bands());
}
Result<MultiBandEqParameters> decode_multiband_eq_parameters_json(std::string_view json_text)
{
    return decode_ordered_eq_bands_json<MultiBandEqParameters>(json_text);
}

Result<std::string> encode_compressor_parameters_json(const CompressorParameters& params)
{
    json j;
    j["detectorMode"] = (params.detector_mode() == CompressorDetectorMode::PEAK) ? "PEAK" : "RMS";
    switch (params.channel_link()) {
    case CompressorChannelLink::LINKED_MAX: j["channelLink"] = "LINKED_MAX"; break;
    case CompressorChannelLink::LINKED_MEAN: j["channelLink"] = "LINKED_MEAN"; break;
    case CompressorChannelLink::DUAL_MONO: j["channelLink"] = "DUAL_MONO"; break;
    }
    j["thresholdDbfs"] = (params.threshold_dbfs() == 0.0 ? 0.0 : params.threshold_dbfs());
    j["ratio"] = params.ratio();
    j["kneeDb"] = (params.knee_db() == 0.0 ? 0.0 : params.knee_db());
    j["attackMs"] = params.attack_ms();
    j["releaseMs"] = params.release_ms();
    j["rmsTimeConstantMs"] = params.rms_time_constant_ms();
    j["lookAheadMs"] = (params.look_ahead_ms() == 0.0 ? 0.0 : params.look_ahead_ms());
    j["mixPercent"] = (params.mix_percent() == 0.0 ? 0.0 : params.mix_percent());
    j["makeupGainDb"] = (params.makeup_gain_db() == 0.0 ? 0.0 : params.makeup_gain_db());
    return Result<std::string>::success(j.dump());
}

Result<CompressorParameters> decode_compressor_parameters_json(std::string_view json_text)
{
    json j = json::parse(json_text, nullptr, false);
    if (j.is_discarded()) {
        return Result<CompressorParameters>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "INVALID_JSON_SYNTAX",
            "Failed to parse Compressor parameters JSON text."));
    }
    if (!j.is_object()) {
        return Result<CompressorParameters>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "INVALID_JSON_STRUCTURE",
            "Compressor parameters JSON root must be an object."));
    }
    if (j.size() != 11U
        || !j.contains("detectorMode")
        || !j.contains("channelLink")
        || !j.contains("thresholdDbfs")
        || !j.contains("ratio")
        || !j.contains("kneeDb")
        || !j.contains("attackMs")
        || !j.contains("releaseMs")
        || !j.contains("rmsTimeConstantMs")
        || !j.contains("lookAheadMs")
        || !j.contains("mixPercent")
        || !j.contains("makeupGainDb")) {
        return Result<CompressorParameters>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "STRICT_SCHEMA_VIOLATION",
            "Compressor parameters JSON object must contain exactly the 11 required keys."));
    }

    if (!j["detectorMode"].is_string() || !j["channelLink"].is_string()
        || !j["thresholdDbfs"].is_number() || !j["ratio"].is_number()
        || !j["kneeDb"].is_number() || !j["attackMs"].is_number()
        || !j["releaseMs"].is_number() || !j["rmsTimeConstantMs"].is_number()
        || !j["lookAheadMs"].is_number() || !j["mixPercent"].is_number()
        || !j["makeupGainDb"].is_number()) {
        return Result<CompressorParameters>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "INVALID_PARAMETER_TYPE",
            "Compressor parameters contained an invalid field type."));
    }

    const auto det_str = j["detectorMode"].get<std::string_view>();
    CompressorDetectorMode det_mode = CompressorDetectorMode::RMS;
    if (det_str == "PEAK") {
        det_mode = CompressorDetectorMode::PEAK;
    } else if (det_str == "RMS") {
        det_mode = CompressorDetectorMode::RMS;
    } else {
        return Result<CompressorParameters>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "INVALID_COMPRESSOR_PARAMETER",
            "detectorMode string is unrecognized."));
    }

    const auto link_str = j["channelLink"].get<std::string_view>();
    CompressorChannelLink channel_link = CompressorChannelLink::LINKED_MAX;
    if (link_str == "LINKED_MAX") {
        channel_link = CompressorChannelLink::LINKED_MAX;
    } else if (link_str == "LINKED_MEAN") {
        channel_link = CompressorChannelLink::LINKED_MEAN;
    } else if (link_str == "DUAL_MONO") {
        channel_link = CompressorChannelLink::DUAL_MONO;
    } else {
        return Result<CompressorParameters>::failure(codec_error(
            ErrorCode::InvalidArgument,
            "INVALID_COMPRESSOR_PARAMETER",
            "channelLink string is unrecognized."));
    }

    return CompressorParameters::create(
        det_mode,
        channel_link,
        j["thresholdDbfs"].get<double>(),
        j["ratio"].get<double>(),
        j["kneeDb"].get<double>(),
        j["attackMs"].get<double>(),
        j["releaseMs"].get<double>(),
        j["rmsTimeConstantMs"].get<double>(),
        j["lookAheadMs"].get<double>(),
        j["mixPercent"].get<double>(),
        j["makeupGainDb"].get<double>());
}

Result<std::string> encode_stereo_ms_parameters_json(const StereoMsParameters& params)
{
    json j;
    j["midGainDb"] = params.mid_gain_db();
    j["sideGainDb"] = params.side_gain_db();
    j["sideMuted"] = params.side_muted();
    switch (params.mono_bass_mode()) {
    case MonoBassMode::OFF: j["monoBassMode"] = "OFF"; break;
    case MonoBassMode::LR12: j["monoBassMode"] = "LR12"; break;
    case MonoBassMode::LR24: j["monoBassMode"] = "LR24"; break;
    }
    j["monoBassCutoffHz"] = params.mono_bass_cutoff_hz();
    j["lowBandWidthPercent"] = params.low_band_width_percent();
    return Result<std::string>::success(j.dump());
}

Result<StereoMsParameters> decode_stereo_ms_parameters_json(std::string_view json_text)
{
    json j = json::parse(json_text, nullptr, false);
    if (j.is_discarded()) {
        return Result<StereoMsParameters>::failure(codec_error(
            ErrorCode::InvalidArgument, "INVALID_JSON_SYNTAX",
            "Failed to parse Stereo/M-S parameter JSON."));
    }
    if (!j.is_object()) {
        return Result<StereoMsParameters>::failure(codec_error(
            ErrorCode::InvalidArgument, "INVALID_JSON_STRUCTURE",
            "Stereo/M-S parameter JSON root must be an object."));
    }
    if (j.size() != 6U
        || !j.contains("midGainDb") || !j.contains("sideGainDb")
        || !j.contains("sideMuted") || !j.contains("monoBassMode")
        || !j.contains("monoBassCutoffHz") || !j.contains("lowBandWidthPercent")) {
        return Result<StereoMsParameters>::failure(codec_error(
            ErrorCode::InvalidArgument, "STRICT_SCHEMA_VIOLATION",
            "Stereo/M-S JSON must have exactly six canonical fields."));
    }
    if (!j["midGainDb"].is_number() || !j["sideGainDb"].is_number()
        || !j["sideMuted"].is_boolean() || !j["monoBassMode"].is_string()
        || !j["monoBassCutoffHz"].is_number()
        || !j["lowBandWidthPercent"].is_number()) {
        return Result<StereoMsParameters>::failure(codec_error(
            ErrorCode::InvalidArgument, "INVALID_PARAMETER_TYPE",
            "Stereo/M-S JSON field types do not match the schema."));
    }

    const auto mode = j["monoBassMode"].get<std::string_view>();
    MonoBassMode parsed_mode;
    if (mode == "OFF") {
        parsed_mode = MonoBassMode::OFF;
    } else if (mode == "LR12") {
        parsed_mode = MonoBassMode::LR12;
    } else if (mode == "LR24") {
        parsed_mode = MonoBassMode::LR24;
    } else {
        return Result<StereoMsParameters>::failure(codec_error(
            ErrorCode::InvalidArgument, "INVALID_STEREO_MS_MODE",
            "Mono Bass mode is not a canonical enum token."));
    }
    return StereoMsParameters::create(
        j["midGainDb"].get<double>(),
        j["sideGainDb"].get<double>(),
        j["sideMuted"].get<bool>(),
        parsed_mode,
        j["monoBassCutoffHz"].get<double>(),
        j["lowBandWidthPercent"].get<double>());
}


Result<std::string> encode_true_peak_limiter_parameters_json(
    const TruePeakLimiterParameters& params)
{
    json j = json::object();
    j["ceilingDbTp"] = params.ceiling_db_tp();
    return Result<std::string>::success(j.dump());
}

Result<TruePeakLimiterParameters> decode_true_peak_limiter_parameters_json(
    std::string_view json_text)
{
    // A regular JSON object map silently collapses duplicate keys.
    // Count parser KEY events before the object is materialized, so even
    // {"ceilingDbTp":-6,"ceilingDbTp":-1} is categorically rejected.
    std::size_t seen_keys = 0;
    const auto count_keys = [&seen_keys](
        int, json::parse_event_t event, json&) -> bool {
        if (event == json::parse_event_t::key) {
            ++seen_keys;
        }
        return true;
    };
    json j = json::parse(
        json_text.begin(), json_text.end(), count_keys, false);
    if (j.is_discarded()) {
        return Result<TruePeakLimiterParameters>::failure(codec_error(
            ErrorCode::InvalidArgument, "INVALID_JSON_SYNTAX",
            "Failed to parse True Peak Limiter parameter JSON."));
    }
    if (!j.is_object() || j.size() != 1U || seen_keys != 1U
        || !j.contains("ceilingDbTp")) {
        return Result<TruePeakLimiterParameters>::failure(codec_error(
            ErrorCode::InvalidArgument, "STRICT_SCHEMA_VIOLATION",
            "True Peak Limiter JSON must contain exactly one unique ceilingDbTp key."));
    }
    const auto& value = j["ceilingDbTp"];
    if (!value.is_number()) {
        return Result<TruePeakLimiterParameters>::failure(codec_error(
            ErrorCode::InvalidArgument, "INVALID_PARAMETER_TYPE",
            "ceilingDbTp must be a finite JSON number, not text or boolean."));
    }
    return TruePeakLimiterParameters::create(value.get<double>());
}


Result<std::string> encode_streaming_true_peak_limiter_parameters_json(
    const StreamingTruePeakLimiterParameters& p)
{
    json j = json::object();
    j["ceilingDbTp"] = p.ceiling_db_tp();
    j["driveDb"] = p.drive_db();
    j["marginPercent"] = p.margin_percent();
    return Result<std::string>::success(j.dump());
}

Result<StreamingTruePeakLimiterParameters>
decode_streaming_true_peak_limiter_parameters_json(std::string_view source)
{
    std::size_t keys = 0;
    const auto key_count = [&keys](int, json::parse_event_t e, json&) -> bool {
        if (e == json::parse_event_t::key) ++keys;
        return true;
    };
    json j = json::parse(source.begin(),source.end(),key_count,false);
    if (j.is_discarded())
        return Result<StreamingTruePeakLimiterParameters>::failure(
            codec_error(ErrorCode::InvalidArgument,"INVALID_JSON_SYNTAX",
                        "Streaming P2 JSON is malformed."));
    if (!j.is_object() || j.size()!=3U || keys!=3U ||
        !j.contains("ceilingDbTp") || !j.contains("driveDb") ||
        !j.contains("marginPercent"))
        return Result<StreamingTruePeakLimiterParameters>::failure(
            codec_error(ErrorCode::InvalidArgument,"STRICT_SCHEMA_VIOLATION",
                        "Streaming P2 requires three distinct keys."));
    if (!j["ceilingDbTp"].is_number() || !j["driveDb"].is_number() ||
        !j["marginPercent"].is_number_integer())
        return Result<StreamingTruePeakLimiterParameters>::failure(
            codec_error(ErrorCode::InvalidArgument,"INVALID_PARAMETER_TYPE",
                        "Streaming P2 JSON values have incorrect types."));
    return StreamingTruePeakLimiterParameters::create(
        j["ceilingDbTp"].get<double>(),j["driveDb"].get<double>(),
        j["marginPercent"].get<int>());
}


namespace {
// Count EVERY native JSON key event before nlohmann builds the DOM.
// Root and every nested band key must remain unique; normal object
// materialization otherwise silently discards duplicate source keys.
[[nodiscard]] json l3_strict_parameter_parse(std::string_view source,
                                              std::size_t& key_events) {
    key_events=0U;
    const auto count=[&key_events](int,json::parse_event_t event,json&)->bool {
        if(event==json::parse_event_t::key)++key_events;
        return key_events<=100U;
    };
    return json::parse(source.begin(),source.end(),count,false);
}
[[nodiscard]] bool l3_is_number(const json& v) noexcept {
    return v.is_number() &&!v.is_boolean();
}
[[nodiscard]] std::string l3_filter_name(DynamicEqFilterType type) {
    switch(type) {
    case DynamicEqFilterType::BELL:return "BELL";
    case DynamicEqFilterType::LOW_SHELF:return "LOW_SHELF";
    case DynamicEqFilterType::HIGH_SHELF:return "HIGH_SHELF";
    }
    return "";
}
} // namespace

Result<std::string>
encode_dynamic_eq_parameters_json(const DynamicEqParameters& params)
{
    json bands=json::array();
    for(const auto& band:params.bands()) {
        const auto& spec=band.spec();
        json row;
        row["bandId"]=spec.band_id.to_string();
        row["enabled"]=spec.enabled;
        row["filterType"]=l3_filter_name(spec.filter_type);
        row["routing"]=routing_to_string(spec.routing);
        if(const auto* bell=std::get_if<DynamicEqBellShape>(&spec.shape)) {
            row["frequencyHz"]=bell->frequency_hz;
            row["q"]=bell->q;
        }else if(const auto* shelf=
                  std::get_if<DynamicEqShelfShape>(&spec.shape)) {
            row["frequencyHz"]=shelf->frequency_hz;
            row["shelfSlope"]=shelf->shelf_slope;
        }else return Result<std::string>::failure(codec_error(
            ErrorCode::InvalidArgument,"INVALID_DYNAMIC_EQ_SHAPE",
            "Dynamic EQ must use one discriminated valid shape."));
        const auto& control=spec.control;
        row["baseGainDb"]=control.base_gain_db;
        row["rangeDb"]=control.range_db;
        row["thresholdDbfs"]=control.threshold_dbfs;
        row["ratio"]=control.ratio;
        row["rmsTimeConstantMs"]=control.rms_time_constant_ms;
        row["attackMs"]=control.attack_ms;
        row["releaseMs"]=control.release_ms;
        bands.push_back(std::move(row));
    }
    json root;
    root["bands"]=std::move(bands);
    return Result<std::string>::success(root.dump());
}

Result<DynamicEqParameters>
decode_dynamic_eq_parameters_json(std::string_view bytes)
{
    using R=Result<DynamicEqParameters>;
    const auto fail=[](const char* category)->R {
        return R::failure(codec_error(
            ErrorCode::InvalidArgument,category,
            "Frozen L3 Dynamic EQ parameter schema mismatch."));
    };
    std::size_t keys=0U;
    const auto doc=l3_strict_parameter_parse(bytes,keys);
    if(doc.is_discarded()||!doc.is_object()||doc.size()!=1U||
       !doc.contains("bands")||!doc["bands"].is_array()||
       doc["bands"].empty()||doc["bands"].size()>6U)
        return fail("L3_DYN_EQ_STRICT_ROOT");
    const auto& array=doc["bands"];
    if(keys!=1U+array.size()*13U)
        return fail("L3_DYN_EQ_DUPLICATE_OR_UNKNOWN_KEYS");
    constexpr std::array<std::string_view,13> required{{
        "bandId","enabled","filterType","routing","frequencyHz",
        "baseGainDb","rangeDb","thresholdDbfs","ratio",
        "rmsTimeConstantMs","attackMs","releaseMs","q"
    }};
    std::vector<DynamicEqBandParameters> result;
    result.reserve(array.size());
    for(const auto& row:array) {
        if(!row.is_object()||row.size()!=13U)
            return fail("L3_DYN_EQ_STRICT_BAND_KEYS");
        for(std::size_t j=0;j<12U;++j)
            if(!row.contains(std::string(required[j])))
                return fail("L3_DYN_EQ_STRICT_BAND_KEYS");
        if(!row.contains("q")&&!row.contains("shelfSlope"))
            return fail("L3_DYN_EQ_DISCRIMINATED_SHAPE");
        if(row.contains("q")&&row.contains("shelfSlope"))
            return fail("L3_DYN_EQ_SHAPE_COLLISION");
        if(!row["bandId"].is_string()||
           !row["enabled"].is_boolean()||
           !row["filterType"].is_string()||
           !row["routing"].is_string())
            return fail("L3_DYN_EQ_IDENTITY_TYPE");
        for(const auto key:{
                "frequencyHz","baseGainDb","rangeDb","thresholdDbfs",
                "ratio","rmsTimeConstantMs","attackMs","releaseMs"})
            if(!l3_is_number(row.at(key)))
                return fail("L3_DYN_EQ_NUMERIC_TYPE");
        const bool is_bell=row["filterType"]=="BELL";
        const bool is_low=row["filterType"]=="LOW_SHELF";
        const bool is_high=row["filterType"]=="HIGH_SHELF";
        if(!(is_bell||is_low||is_high))
            return fail("L3_DYN_EQ_FILTER_TYPE");
        if(is_bell!=row.contains("q")||
           !l3_is_number(row.at(is_bell?"q":"shelfSlope")))
            return fail("L3_DYN_EQ_FILTER_SHAPE");
        const auto band_id=core::Uuid::parse(
            row["bandId"].get<std::string_view>());
        if(!band_id)return R::failure(*band_id.error());
        const auto routing=string_to_routing(
            row["routing"].get<std::string_view>());
        if(!routing)return R::failure(*routing.error());
        DynamicEqBandSpec spec;
        spec.band_id=*band_id.value();
        spec.enabled=row["enabled"].get<bool>();
        spec.filter_type=is_bell?DynamicEqFilterType::BELL:
            is_low?DynamicEqFilterType::LOW_SHELF:
                   DynamicEqFilterType::HIGH_SHELF;
        spec.routing=*routing.value();
        if(is_bell)
            spec.shape=DynamicEqBellShape{
                row["frequencyHz"].get<double>(),row["q"].get<double>()};
        else
            spec.shape=DynamicEqShelfShape{
                row["frequencyHz"].get<double>(),
                row["shelfSlope"].get<double>()};
        spec.control={
            row["baseGainDb"].get<double>(),
            row["rangeDb"].get<double>(),
            row["thresholdDbfs"].get<double>(),
            row["ratio"].get<double>(),
            row["rmsTimeConstantMs"].get<double>(),
            row["attackMs"].get<double>(),
            row["releaseMs"].get<double>()};
        auto band=DynamicEqBandParameters::create(std::move(spec));
        if(!band)return R::failure(*band.error());
        result.push_back(std::move(*band.value()));
    }
    return DynamicEqParameters::create(std::move(result));
}
Result<std::string> encode_transient_shaper_parameters_json(
    const TransientShaperParameters& params)
{
    json row;
    row["attackAmountDb"]=params.attack_amount_db();
    row["sustainAmountDb"]=params.sustain_amount_db();
    return Result<std::string>::success(row.dump());
}
Result<TransientShaperParameters>
decode_transient_shaper_parameters_json(std::string_view bytes)
{
    using R=Result<TransientShaperParameters>;
    std::size_t keys=0U;
    const auto row=l3_strict_parameter_parse(bytes,keys);
    if(row.is_discarded()||!row.is_object()||row.size()!=2U||
       keys!=2U||!row.contains("attackAmountDb")||
       !row.contains("sustainAmountDb")||
       !l3_is_number(row["attackAmountDb"])||
       !l3_is_number(row["sustainAmountDb"]))
        return R::failure(codec_error(
            ErrorCode::InvalidArgument,"L3_M03_STRICT_PARAMETER_SCHEMA",
            "Transient Shaper has exactly two numeric signed dB controls."));
    return TransientShaperParameters::create(
        row["attackAmountDb"].get<double>(),
        row["sustainAmountDb"].get<double>());
}

Result<std::string> encode_module_parameters_json(const ModuleParameterPayload& payload)
{
    return std::visit(
        [](const auto& params) {
            using T = std::decay_t<decltype(params)>;
            if constexpr (std::is_same_v<T, GainParameters>) {
                return encode_gain_parameters_json(params);
            } else if constexpr (std::is_same_v<T, ParametricEqParameters>) {
                return encode_parametric_eq_parameters_json(params);
            } else if constexpr (std::is_same_v<T, MultiBandEqParameters>) {
                return encode_multiband_eq_parameters_json(params);
            } else if constexpr (std::is_same_v<T, CompressorParameters>) {
                return encode_compressor_parameters_json(params);
            } else if constexpr (std::is_same_v<T, StereoMsParameters>) {
                return encode_stereo_ms_parameters_json(params);
            } else if constexpr (std::is_same_v<T, TruePeakLimiterParameters>) {
                return encode_true_peak_limiter_parameters_json(params);
            } else if constexpr (std::is_same_v<T, StreamingTruePeakLimiterParameters>) {
                return encode_streaming_true_peak_limiter_parameters_json(params);
            } else if constexpr (std::is_same_v<T,DynamicEqParameters>) {
                return encode_dynamic_eq_parameters_json(params);
            } else if constexpr (std::is_same_v<T,TransientShaperParameters>) {
                return encode_transient_shaper_parameters_json(params);
            } else {
                return Result<std::string>::failure(codec_error(
                    ErrorCode::UnsupportedOperation,
                    "UNRECOGNIZED_PARAMETER_PAYLOAD",
                    "No current canonical parameter codec for this payload."));
            }
        },
        payload);
}

Result<ModuleParameterPayload> decode_module_parameters_json(
    std::string_view schema_id,
    std::string_view json_text)
{
    if(schema_id==kDynamicEqSchemaId) {
        auto p=decode_dynamic_eq_parameters_json(json_text);
        if(!p)return Result<ModuleParameterPayload>::failure(*p.error());
        return Result<ModuleParameterPayload>::success(
            ModuleParameterPayload{std::move(*p.value())});
    }
    if(schema_id==kTransientSchemaId) {
        auto p=decode_transient_shaper_parameters_json(json_text);
        if(!p)return Result<ModuleParameterPayload>::failure(*p.error());
        return Result<ModuleParameterPayload>::success(
            ModuleParameterPayload{std::move(*p.value())});
    }
    if (schema_id == kGainSchemaId) {
        auto gain_res = decode_gain_parameters_json(json_text);
        if (!gain_res) {
            return Result<ModuleParameterPayload>::failure(*gain_res.error());
        }
        return Result<ModuleParameterPayload>::success(ModuleParameterPayload{std::move(*gain_res.value())});
    }
    if (schema_id == kMbeqSchemaId) {
        auto p = decode_multiband_eq_parameters_json(json_text);
        if (!p) return Result<ModuleParameterPayload>::failure(*p.error());
        return Result<ModuleParameterPayload>::success(
            ModuleParameterPayload{std::move(*p.value())});
    }
    if (schema_id == kEqSchemaId) {
        auto eq_res = decode_parametric_eq_parameters_json(json_text);
        if (!eq_res) {
            return Result<ModuleParameterPayload>::failure(*eq_res.error());
        }
        return Result<ModuleParameterPayload>::success(ModuleParameterPayload{std::move(*eq_res.value())});
    }
    if (schema_id == kCompressorSchemaId) {
        auto comp_res = decode_compressor_parameters_json(json_text);
        if (!comp_res) {
            return Result<ModuleParameterPayload>::failure(*comp_res.error());
        }
        return Result<ModuleParameterPayload>::success(ModuleParameterPayload{std::move(*comp_res.value())});
    }

    if (schema_id == kStereoMsSchemaId) {
        auto ms_res = decode_stereo_ms_parameters_json(json_text);
        if (!ms_res) {
            return Result<ModuleParameterPayload>::failure(*ms_res.error());
        }
        return Result<ModuleParameterPayload>::success(
            ModuleParameterPayload{std::move(*ms_res.value())});
    }

    if (schema_id == kStreamingP2SchemaId) {
        auto p = decode_streaming_true_peak_limiter_parameters_json(json_text);
        if (!p) return Result<ModuleParameterPayload>::failure(*p.error());
        return Result<ModuleParameterPayload>::success(
            ModuleParameterPayload{std::move(*p.value())});
    }
    if (schema_id == kTruePeakLimiterSchemaId) {
        auto limiter = decode_true_peak_limiter_parameters_json(json_text);
        if (!limiter) {
            return Result<ModuleParameterPayload>::failure(*limiter.error());
        }
        return Result<ModuleParameterPayload>::success(
            ModuleParameterPayload{std::move(*limiter.value())});
    }

    return Result<ModuleParameterPayload>::failure(codec_error(
        ErrorCode::InvalidArgument,
        "UNSUPPORTED_PARAMETER_SCHEMA",
        "Parameter schema ID is unrecognized or unsupported by codec."));
}

}  // namespace rgsml::dsp
