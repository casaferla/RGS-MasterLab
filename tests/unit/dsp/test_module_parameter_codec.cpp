#include <rgsml/core/error.hpp>
#include <rgsml/core/uuid.hpp>
#include <rgsml/dsp/gain_parameters.hpp>
#include <rgsml/dsp/dynamic_eq_parameters.hpp>
#include <rgsml/dsp/transient_shaper_parameters.hpp>
#include <rgsml/dsp/module_parameter_codec.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <rgsml/dsp/stereo_ms_parameters.hpp>

#include <QtTest/QTest>

#include <cmath>
#include <string>
#include <vector>

namespace rgsml::tests {
namespace {

using namespace rgsml::dsp;
using rgsml::core::Uuid;

class ModuleParameterCodecTest final : public QObject {
    Q_OBJECT

private slots:
    void gainRoundTripAndBoundaries();
    void gainRejections();
    void gainNegativeZeroCanonicalization();
    void eqRoundTripAllFilterTypes();
    void multibandEqStrictRoundTrip();
    void eqRejectionsAndMalformedJson();
    void genericModuleParameterCodecApi();
    void stereoMsRoundTripAndNonEffectivePersistence();
    void stereoMsStrictSchemaAndBoundaryRejections();
    void stereoMsGenericCodecDispatch();
    void dynamicEqOfflineCodecFailClosed();
    void dynamicEqMultipleFrozenShapeRoutesRoundtrip();
};

void ModuleParameterCodecTest::gainRoundTripAndBoundaries()
{
    for (const double expected_db : {-24.0, -12.5, 0.0, 3.1415926535, 24.0}) {
        auto params = GainParameters::create(expected_db);
        QVERIFY(params);

        auto encoded = encode_gain_parameters_json(*params.value());
        QVERIFY(encoded);
        QVERIFY(!encoded.value()->empty());

        auto decoded = decode_gain_parameters_json(*encoded.value());
        QVERIFY(decoded);
        QCOMPARE(decoded.value()->gain_db(), params.value()->gain_db());
        QCOMPARE(*decoded.value(), *params.value());
    }
}

void ModuleParameterCodecTest::gainRejections()
{
    // Out of range [-24, +24]
    QVERIFY(!decode_gain_parameters_json("{\"gainDb\": -24.1}"));
    QVERIFY(!decode_gain_parameters_json("{\"gainDb\": 24.1}"));

    // Invalid JSON syntax / structural malformation
    QVERIFY(!decode_gain_parameters_json("invalid json"));
    QVERIFY(!decode_gain_parameters_json("[0.0]"));
    QVERIFY(!decode_gain_parameters_json("{}"));

    // Wrong field type
    QVERIFY(!decode_gain_parameters_json("{\"gainDb\": \"0.0\"}"));
    QVERIFY(!decode_gain_parameters_json("{\"gainDb\": null}"));
    QVERIFY(!decode_gain_parameters_json("{\"gainDb\": true}"));

    // Strict schema: no extra keys allowed
    QVERIFY(!decode_gain_parameters_json("{\"gainDb\": 0.0, \"extra\": 1}"));
}

void ModuleParameterCodecTest::gainNegativeZeroCanonicalization()
{
    auto neg_zero = GainParameters::create(-0.0);
    QVERIFY(neg_zero);

    auto encoded = encode_gain_parameters_json(*neg_zero.value());
    QVERIFY(encoded);
    QCOMPARE(*encoded.value(), std::string("{\"gainDb\":0.0}"));

    auto decoded_from_neg = decode_gain_parameters_json("{\"gainDb\": -0.0}");
    QVERIFY(decoded_from_neg);
    QCOMPARE(decoded_from_neg.value()->gain_db(), 0.0);
    QVERIFY(!std::signbit(decoded_from_neg.value()->gain_db()));
}

void ModuleParameterCodecTest::eqRoundTripAllFilterTypes()
{
    const auto id1 = *Uuid::parse("00000000-0000-4000-8000-000000000001").value();
    const auto id2 = *Uuid::parse("00000000-0000-4000-8000-000000000002").value();
    const auto id3 = *Uuid::parse("00000000-0000-4000-8000-000000000003").value();
    const auto id4 = *Uuid::parse("00000000-0000-4000-8000-000000000004").value();
    const auto id5 = *Uuid::parse("00000000-0000-4000-8000-000000000005").value();
    const auto id6 = *Uuid::parse("00000000-0000-4000-8000-000000000006").value();

    std::vector<EqBandParameters> bands;

    // Band 1: BELL Stereo
    bands.push_back(*EqBandParameters::create(
        id1, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{100.0, -3.5, 1.414}).value());

    // Band 2: NOTCH Mid
    bands.push_back(*EqBandParameters::create(
        id2, false, EqFilterType::NOTCH, EqRouting::MID, NotchPayload{500.0, 5.0}).value());

    // Band 3: LOW_SHELF Side
    bands.push_back(*EqBandParameters::create(
        id3, true, EqFilterType::LOW_SHELF, EqRouting::SIDE, ShelfPayload{80.0, 4.0, 0.75}).value());

    // Band 4: HIGH_SHELF Left
    bands.push_back(*EqBandParameters::create(
        id4, true, EqFilterType::HIGH_SHELF, EqRouting::LEFT, ShelfPayload{8000.0, -2.0, 0.90}).value());

    // Band 5: HIGH_PASS Right
    bands.push_back(*EqBandParameters::create(
        id5, true, EqFilterType::HIGH_PASS, EqRouting::RIGHT, PassPayload{30.0, SlopeDbPerOctave::DB_24}).value());

    // Band 6: LOW_PASS Stereo
    bands.push_back(*EqBandParameters::create(
        id6, false, EqFilterType::LOW_PASS, EqRouting::STEREO, PassPayload{18000.0, SlopeDbPerOctave::DB_48}).value());

    auto orig_eq = ParametricEqParameters::create(bands);
    QVERIFY(orig_eq);

    auto encoded = encode_parametric_eq_parameters_json(*orig_eq.value());
    QVERIFY(encoded);
    QVERIFY(!encoded.value()->empty());

    auto decoded = decode_parametric_eq_parameters_json(*encoded.value());
    QVERIFY(decoded);
    QCOMPARE(*decoded.value(), *orig_eq.value());

    // The new schema must preserve every existing discriminated shape and
    // mixed routing, including inactive filters, in exactly the same order.
    const auto multi = MultiBandEqParameters::create(bands);
    QVERIFY(multi);
    const auto multiJson = encode_multiband_eq_parameters_json(*multi.value());
    QVERIFY(multiJson);
    QCOMPARE(*multiJson.value(), *encoded.value());
    const auto multiRead = decode_multiband_eq_parameters_json(*multiJson.value());
    QVERIFY(multiRead);
    QVERIFY(*multiRead.value() == *multi.value());
}

void ModuleParameterCodecTest::multibandEqStrictRoundTrip()
{
    std::vector<EqBandParameters> bands;
    for(std::size_t i=0;i<32U;++i){
        Uuid::Bytes bytes{};bytes[0]=0xbc;bytes[6]=0x40;bytes[8]=0x80;
        bytes[15]=static_cast<std::uint8_t>(i+1U);
        const auto band=EqBandParameters::create(Uuid{bytes},i%3U!=0U,
            EqFilterType::BELL,EqRouting::STEREO,
            BellPayload{100.0+100.0*static_cast<double>(i),i%2U==0U?0.25:-0.5,0.707});
        QVERIFY(band);bands.push_back(*band.value());
    }
    const auto full=MultiBandEqParameters::create(bands);
    QVERIFY(full);
    const auto encoded=encode_multiband_eq_parameters_json(*full.value());
    QVERIFY(encoded);
    const auto decoded=decode_multiband_eq_parameters_json(*encoded.value());
    QVERIFY(decoded);
    QVERIFY(*decoded.value()==*full.value());
    const auto again=encode_multiband_eq_parameters_json(*decoded.value());
    QVERIFY(again);
    QCOMPARE(*again.value(),*encoded.value());
    QVERIFY(!decode_parametric_eq_parameters_json(*encoded.value()));
    const auto generic = decode_module_parameters_json(
        "rgsml.dsp.multiband-eq.parameters/1.0.0", *encoded.value());
    QVERIFY(generic);
    const auto* typed = std::get_if<MultiBandEqParameters>(generic.value());
    QVERIFY(typed && *typed == *full.value());
    const auto genericEncoded = encode_module_parameters_json(*generic.value());
    QVERIFY(genericEncoded);
    QCOMPARE(*genericEncoded.value(), *encoded.value());
    QVERIFY(!decode_module_parameters_json(
        "rgsml.dsp.multiband-eq.parameters/2.0.0", *encoded.value()));
    QVERIFY(!decode_module_parameters_json(
        "rgsml.dsp.parametric-eq.parameters/1.0.0", *encoded.value()));
    // A distinct 33rd identity must fail on capacity, not on duplicates.
    auto oversized = *encoded.value();
    const auto endArray = oversized.rfind(']');
    QVERIFY(endArray != std::string::npos);
    oversized.insert(endArray,
        R"(,{"bandId":"00000000-0000-4000-8000-000000000033","enabled":true,"filterType":"BELL","routing":"STEREO","frequencyHz":1000,"gainDb":0,"q":1})");
    const auto tooMany = decode_multiband_eq_parameters_json(oversized);
    QVERIFY(!tooMany);
    QVERIFY(tooMany.error()->code() == rgsml::core::ErrorCode::OutOfRange);
    QVERIFY(!decode_multiband_eq_parameters_json(R"({"bands":[]})"));
    // Frozen PEQ bytes unchanged for the same six-band payload.
    bands.erase(bands.begin()+6,bands.end());
    const auto peq=ParametricEqParameters::create(bands);
    const auto mbeq=MultiBandEqParameters::create(bands);
    QVERIFY(peq&&mbeq);
    const auto oldJson=encode_parametric_eq_parameters_json(*peq.value());
    const auto newJson=encode_multiband_eq_parameters_json(*mbeq.value());
    QVERIFY(oldJson&&newJson);
    QCOMPARE(*oldJson.value(),*newJson.value());
    QVERIFY(!decode_multiband_eq_parameters_json(R"({"bands":[],"bands":[]})"));
    const std::string one=R"({"bands":[{"bandId":"00000000-0000-4000-8000-000000000001","enabled":true,"filterType":"BELL","routing":"STEREO","frequencyHz":1000,"gainDb":0,"q":1}]})";
    QVERIFY(decode_multiband_eq_parameters_json(one));
    auto duplicate=one;
    const auto index=duplicate.find("\"gainDb\":0");
    QVERIFY(index!=std::string::npos);
    duplicate.insert(index,"\"gainDb\":1,");
    QVERIFY(!decode_multiband_eq_parameters_json(duplicate));
    auto nil=one;
    const auto id=std::string("00000000-0000-4000-8000-000000000001");
    const auto position=nil.find(id);
    QVERIFY(position!=std::string::npos);
    nil.replace(position,id.size(),"00000000-0000-0000-0000-000000000000");
    QVERIFY(!decode_multiband_eq_parameters_json(nil));
    auto extra=one;
    extra.insert(extra.find("\"q\":1"),"\"unknown\":1,");
    QVERIFY(!decode_multiband_eq_parameters_json(extra));
    auto repeated=one;
    const auto first=one.find('[')+1U;
    const auto end=one.rfind(']');
    repeated.insert(end,","+one.substr(first,end-first));
    QVERIFY(!decode_multiband_eq_parameters_json(repeated));
}

void ModuleParameterCodecTest::eqRejectionsAndMalformedJson()
{
    // Syntax errors
    QVERIFY(!decode_parametric_eq_parameters_json("not json"));

    // Root not object
    QVERIFY(!decode_parametric_eq_parameters_json("[]"));

    // Root missing 'bands' or containing extra keys
    QVERIFY(!decode_parametric_eq_parameters_json("{}"));
    QVERIFY(!decode_parametric_eq_parameters_json("{\"bands\":[], \"extra\":1}"));

    // 'bands' not an array
    QVERIFY(!decode_parametric_eq_parameters_json("{\"bands\":{}}"));

    // Band count out of range (0 or >6)
    QVERIFY(!decode_parametric_eq_parameters_json("{\"bands\":[]}"));

    // Invalid band element type
    QVERIFY(!decode_parametric_eq_parameters_json("{\"bands\":[123]}"));

    // Missing common fields
    QVERIFY(!decode_parametric_eq_parameters_json(
        "{\"bands\":[{\"bandId\":\"00000000-0000-4000-8000-000000000001\",\"enabled\":true}]}'"));

    // Extra field in band object
    QVERIFY(!decode_parametric_eq_parameters_json(
        "{\"bands\":[{\"bandId\":\"00000000-0000-4000-8000-000000000001\",\"enabled\":true,\"filterType\":\"BELL\",\"routing\":\"STEREO\",\"frequencyHz\":1000.0,\"gainDb\":0.0,\"q\":0.707,\"unknownField\":123}]}"));

    // Out of range parameter values in band
    // Frequency < 20
    QVERIFY(!decode_parametric_eq_parameters_json(
        "{\"bands\":[{\"bandId\":\"00000000-0000-4000-8000-000000000001\",\"enabled\":true,\"filterType\":\"BELL\",\"routing\":\"STEREO\",\"frequencyHz\":10.0,\"gainDb\":0.0,\"q\":0.707}]}"));

    // Gain > +18
    QVERIFY(!decode_parametric_eq_parameters_json(
        "{\"bands\":[{\"bandId\":\"00000000-0000-4000-8000-000000000001\",\"enabled\":true,\"filterType\":\"BELL\",\"routing\":\"STEREO\",\"frequencyHz\":1000.0,\"gainDb\":20.0,\"q\":0.707}]}"));

    // Invalid slope integer (10)
    QVERIFY(!decode_parametric_eq_parameters_json(
        "{\"bands\":[{\"bandId\":\"00000000-0000-4000-8000-000000000001\",\"enabled\":true,\"filterType\":\"HIGH_PASS\",\"routing\":\"STEREO\",\"frequencyHz\":1000.0,\"slopeDbPerOctave\":10}]}"));

    // Duplicate band ID
    QVERIFY(!decode_parametric_eq_parameters_json(
        "{\"bands\":["
        "{\"bandId\":\"00000000-0000-4000-8000-000000000001\",\"enabled\":true,\"filterType\":\"BELL\",\"routing\":\"STEREO\",\"frequencyHz\":1000.0,\"gainDb\":0.0,\"q\":0.707},"
        "{\"bandId\":\"00000000-0000-4000-8000-000000000001\",\"enabled\":true,\"filterType\":\"BELL\",\"routing\":\"STEREO\",\"frequencyHz\":2000.0,\"gainDb\":0.0,\"q\":0.707}"
        "]}"));
}

void ModuleParameterCodecTest::stereoMsRoundTripAndNonEffectivePersistence()
{
    auto defaults = StereoMsParameters::create_default();
    QVERIFY(defaults);
    auto default_json = encode_stereo_ms_parameters_json(*defaults.value());
    QVERIFY(default_json);
    auto default_roundtrip = decode_stereo_ms_parameters_json(*default_json.value());
    QVERIFY(default_roundtrip);
    QCOMPARE(*default_roundtrip.value(), *defaults.value());

    for (auto mode : {MonoBassMode::OFF, MonoBassMode::LR12, MonoBassMode::LR24}) {
        for (bool muted : {false, true}) {
            // Stored values survive even where OFF/mute makes them non-effective.
            auto source = StereoMsParameters::create(
                -12.0, 12.0, muted, mode, 300.0, 0.0);
            QVERIFY(source);
            auto json = encode_stereo_ms_parameters_json(*source.value());
            QVERIFY(json);
            auto decoded = decode_stereo_ms_parameters_json(*json.value());
            QVERIFY(decoded);
            QCOMPARE(*decoded.value(), *source.value());
            QCOMPARE(decoded.value()->side_gain_db(), 12.0);
            QCOMPARE(decoded.value()->mono_bass_cutoff_hz(), 300.0);
            QCOMPARE(decoded.value()->low_band_width_percent(), 0.0);
        }
    }

    auto negzero = StereoMsParameters::create(
        -0.0, -0.0, true, MonoBassMode::LR12, 120.0, -0.0);
    QVERIFY(negzero);
    auto json = encode_stereo_ms_parameters_json(*negzero.value());
    QVERIFY(json);
    auto decoded = decode_stereo_ms_parameters_json(*json.value());
    QVERIFY(decoded);
    QVERIFY(!std::signbit(decoded.value()->mid_gain_db()));
    QVERIFY(!std::signbit(decoded.value()->side_gain_db()));
    QVERIFY(!std::signbit(decoded.value()->low_band_width_percent()));
    QVERIFY(decoded.value()->side_muted());
}

void ModuleParameterCodecTest::stereoMsStrictSchemaAndBoundaryRejections()
{
    // Six exact keys, canonical enum tokens, real numeric types and boolean mute.
    const std::string valid =
        R"({"midGainDb":0,"sideGainDb":0,"sideMuted":false,"monoBassMode":"OFF","monoBassCutoffHz":120,"lowBandWidthPercent":100})";
    QVERIFY(decode_stereo_ms_parameters_json(valid));
    QVERIFY(!decode_stereo_ms_parameters_json("garbled"));
    QVERIFY(!decode_stereo_ms_parameters_json("[]"));
    QVERIFY(!decode_stereo_ms_parameters_json("{}"));
    QVERIFY(!decode_stereo_ms_parameters_json(
        R"({"midGainDb":0,"sideGainDb":0,"sideMuted":false,"monoBassMode":"OFF","monoBassCutoffHz":120})"));
    QVERIFY(!decode_stereo_ms_parameters_json(
        R"({"midGainDb":0,"sideGainDb":0,"sideMuted":false,"monoBassMode":"OFF","monoBassCutoffHz":120,"lowBandWidthPercent":100,"widthPercent":100})"));
    QVERIFY(!decode_stereo_ms_parameters_json(
        R"({"midGainDb":0,"sideGainDb":0,"sideMuted":0,"monoBassMode":"OFF","monoBassCutoffHz":120,"lowBandWidthPercent":100})"));
    QVERIFY(!decode_stereo_ms_parameters_json(
        R"({"midGainDb":0,"sideGainDb":0,"sideMuted":false,"monoBassMode":"LR48","monoBassCutoffHz":120,"lowBandWidthPercent":100})"));
    QVERIFY(!decode_stereo_ms_parameters_json(
        R"({"midGainDb":"0","sideGainDb":0,"sideMuted":false,"monoBassMode":"OFF","monoBassCutoffHz":120,"lowBandWidthPercent":100})"));
    QVERIFY(!decode_stereo_ms_parameters_json(
        R"({"midGainDb":0,"sideGainDb":0,"sideMuted":false,"monoBassMode":"LR12","monoBassCutoffHz":39.999,"lowBandWidthPercent":100})"));
    QVERIFY(!decode_stereo_ms_parameters_json(
        R"({"midGainDb":0,"sideGainDb":0,"sideMuted":false,"monoBassMode":"LR24","monoBassCutoffHz":300.001,"lowBandWidthPercent":100})"));
    QVERIFY(!decode_stereo_ms_parameters_json(
        R"({"midGainDb":0,"sideGainDb":0,"sideMuted":false,"monoBassMode":"OFF","monoBassCutoffHz":120,"lowBandWidthPercent":100.001})"));
    QVERIFY(!decode_stereo_ms_parameters_json(
        R"({"midGainDb":12.01,"sideGainDb":0,"sideMuted":false,"monoBassMode":"OFF","monoBassCutoffHz":120,"lowBandWidthPercent":100})"));
    QVERIFY(!decode_stereo_ms_parameters_json(
        R"({"midGainDb":0,"sideGainDb":-24.01,"sideMuted":false,"monoBassMode":"OFF","monoBassCutoffHz":120,"lowBandWidthPercent":100})"));
}

void ModuleParameterCodecTest::stereoMsGenericCodecDispatch()
{
    auto p = StereoMsParameters::create(
        -3.0, 5.5, true, MonoBassMode::LR24, 80.0, 25.0);
    QVERIFY(p);
    const ModuleParameterPayload payload{*p.value()};
    const auto encoded = encode_module_parameters_json(payload);
    QVERIFY(encoded);
    const auto decoded = decode_module_parameters_json(
        "rgsml.dsp.stereo-ms.parameters/1.0.0", *encoded.value());
    QVERIFY(decoded);
    QVERIFY(std::holds_alternative<StereoMsParameters>(*decoded.value()));
    QCOMPARE(std::get<StereoMsParameters>(*decoded.value()), *p.value());
    QVERIFY(!decode_module_parameters_json(
        "rgsml.dsp.stereo-ms.parameters/9.9.9", *encoded.value()));
}

void ModuleParameterCodecTest::genericModuleParameterCodecApi()
{
    // Generic Gain payload
    ModuleParameterPayload gain_payload{*GainParameters::create(-6.0).value()};
    auto encoded_gain = encode_module_parameters_json(gain_payload);
    QVERIFY(encoded_gain);

    auto decoded_gain = decode_module_parameters_json("rgsml.dsp.gain.parameters/1.0.0", *encoded_gain.value());
    QVERIFY(decoded_gain);
    QVERIFY(std::holds_alternative<GainParameters>(*decoded_gain.value()));
    QCOMPARE(std::get<GainParameters>(*decoded_gain.value()).gain_db(), -6.0);

    // Generic EQ payload
    ModuleParameterPayload eq_payload{*ParametricEqParameters::create_legacy_default().value()};
    auto encoded_eq = encode_module_parameters_json(eq_payload);
    QVERIFY(encoded_eq);

    auto decoded_eq = decode_module_parameters_json("rgsml.dsp.parametric-eq.parameters/1.0.0", *encoded_eq.value());
    QVERIFY(decoded_eq);
    QVERIFY(std::holds_alternative<ParametricEqParameters>(*decoded_eq.value()));

    // Invalid schema ID rejection
    QVERIFY(!decode_module_parameters_json("rgsml.dsp.unknown.schema/1.0.0", "{}"));
}

void ModuleParameterCodecTest::
dynamicEqMultipleFrozenShapeRoutesRoundtrip()
{
    DynamicEqBandSpec first;
    first.band_id=*Uuid::parse(
        "71111111-7111-4111-8111-711111111111").value();
    first.filter_type=DynamicEqFilterType::LOW_SHELF;
    first.shape=DynamicEqShelfShape{120.0,0.55};
    first.routing=EqRouting::MID;
    first.control.base_gain_db=-3.0;
    first.control.range_db=2.0;
    auto low=DynamicEqBandParameters::create(std::move(first));
    QVERIFY(low);
    DynamicEqBandSpec second;
    second.band_id=*Uuid::parse(
        "72222222-7222-4222-8222-722222222222").value();
    second.filter_type=DynamicEqFilterType::BELL;
    second.shape=DynamicEqBellShape{3200.0,3.4};
    second.routing=EqRouting::RIGHT;
    second.enabled=false;
    second.control.range_db=-8.0;
    auto bell=DynamicEqBandParameters::create(std::move(second));
    QVERIFY(bell);
    std::vector<DynamicEqBandParameters> bands;
    bands.push_back(std::move(*low.value()));
    bands.push_back(std::move(*bell.value()));
    const auto params=DynamicEqParameters::create(std::move(bands));
    QVERIFY(params);
    const auto payload=ModuleParameterPayload{*params.value()};
    const auto encoded=encode_module_parameters_json(payload);
    QVERIFY(encoded);
    const auto decoded=decode_module_parameters_json(
        "rgsml.dsp.dynamic-eq.parameters/1.0.0",*encoded.value());
    QVERIFY(decoded);
    const auto* d=std::get_if<DynamicEqParameters>(decoded.value());
    QVERIFY(d);
    QCOMPARE(*d,*params.value());
    QCOMPARE(d->bands().size(),std::size_t{2});
    QCOMPARE(d->bands()[0].spec().filter_type,
             DynamicEqFilterType::LOW_SHELF);
    QCOMPARE(d->bands()[1].spec().filter_type,
             DynamicEqFilterType::BELL);
    QVERIFY(!d->bands()[1].spec().enabled);
    const auto reencoded=encode_module_parameters_json(*decoded.value());
    QVERIFY(reencoded);
    QCOMPARE(*reencoded.value(),*encoded.value());
    std::string malformed=*encoded.value();
    const auto pos=malformed.find("\"shelfSlope\":");
    QVERIFY(pos!=std::string::npos);
    malformed.replace(pos,std::string("\"shelfSlope\"").size(),
                      "\"q\"");
    QVERIFY(!decode_module_parameters_json(
        "rgsml.dsp.dynamic-eq.parameters/1.0.0",malformed));
}
void ModuleParameterCodecTest::dynamicEqOfflineCodecFailClosed()
{
    // Current frozen L3 parameter schemas now persist through the
    // SAME DSP codec as legacy modules. Unknown keys, duplicates,
    // invalid discriminated shape or controls still fail closed.
    const auto id=*Uuid::parse(
        "77777777-7777-4777-8777-777777777777").value();
    const auto params=DynamicEqParameters::create_default(id);
    QVERIFY(params);
    const ModuleParameterPayload payload{*params.value()};
    const auto result=encode_module_parameters_json(payload);
    QVERIFY(result);
    const auto restored=decode_module_parameters_json(
        "rgsml.dsp.dynamic-eq.parameters/1.0.0",*result.value());
    QVERIFY(restored);
    QVERIFY(std::holds_alternative<DynamicEqParameters>(*restored.value()));
    QCOMPARE(std::get<DynamicEqParameters>(*restored.value()),
             *params.value());
    const auto reencoded=encode_module_parameters_json(*restored.value());
    QVERIFY(reencoded);
    QCOMPARE(*reencoded.value(),*result.value());
    QVERIFY(!decode_module_parameters_json(
        "rgsml.dsp.dynamic-eq.parameters/1.0.0","{}"));
    QVERIFY(!decode_module_parameters_json(
        "rgsml.dsp.dynamic-eq.parameters/1.0.0",
        R"({"bands":[{"bandId":"77777777-7777-4777-8777-777777777777","enabled":true,"filterType":"BELL","routing":"STEREO","frequencyHz":1000,"q":0.707,"baseGainDb":0,"rangeDb":0,"thresholdDbfs":-24,"ratio":2,"rmsTimeConstantMs":10,"attackMs":30,"releaseMs":200,"shelfSlope":1}]})"));
    const auto transient=TransientShaperParameters::create(6.0,-3.0);
    QVERIFY(transient);
    const ModuleParameterPayload payloadM03{*transient.value()};
    const auto encoded=encode_module_parameters_json(payloadM03);
    QVERIFY(encoded);
    const auto decoded=decode_module_parameters_json(
        "rgsml.dsp.transient-shaper.parameters/1.0.0",
        *encoded.value());
    QVERIFY(decoded);
    QVERIFY(std::holds_alternative<TransientShaperParameters>(
        *decoded.value()));
    QCOMPARE(std::get<TransientShaperParameters>(*decoded.value()),
             *transient.value());
    QVERIFY(!decode_module_parameters_json(
        "rgsml.dsp.transient-shaper.parameters/1.0.0",
        R"({"attackAmountDb":0,"attackAmountDb":1,"sustainAmountDb":0})"));
    QVERIFY(!decode_module_parameters_json(
        "rgsml.dsp.transient-shaper.parameters/1.0.0",
        R"({"attackAmountDb":0,"sustainAmountDb":0,"lookAheadMs":5})"));
    QVERIFY(!decode_module_parameters_json(
        "rgsml.dsp.transient-shaper.parameters/1.0.0",
        R"({"attackAmountDb":30,"sustainAmountDb":0})"));
}

}  // namespace
}  // namespace rgsml::tests

QTEST_APPLESS_MAIN(rgsml::tests::ModuleParameterCodecTest)

#include "test_module_parameter_codec.moc"
