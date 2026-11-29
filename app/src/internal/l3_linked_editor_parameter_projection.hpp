#pragma once
// Presentation only: project the accepted native C00/C01 parameters with
// the research editor's vocabulary. No default values, edits or telemetry.
#include "l3_linked_editor_snapshot.hpp"
#include "../../../dsp/src/internal/dynamic_eq_c01_coefficients.hpp"
#include <rgsml/dsp/parametric_eq_response.hpp>
#include <type_traits>
#include <cmath>
#include <complex>
#include <numbers>
#include <QVariantList>
#include <QVariantMap>

namespace rgsml::app::l3_automatch {
[[nodiscard]] inline QString linked_editor_filter_name(dsp::DynamicEqFilterType type)
{
    switch(type) {
    case dsp::DynamicEqFilterType::BELL:return QStringLiteral("BELL");
    case dsp::DynamicEqFilterType::LOW_SHELF:return QStringLiteral("LOW_SHELF");
    case dsp::DynamicEqFilterType::HIGH_SHELF:return QStringLiteral("HIGH_SHELF");
    }
    return {};
}
[[nodiscard]] inline QString linked_editor_routing_name(dsp::EqRouting route)
{
    switch(route) {
    case dsp::EqRouting::STEREO:return QStringLiteral("STEREO");
    case dsp::EqRouting::MID:return QStringLiteral("MID");
    case dsp::EqRouting::SIDE:return QStringLiteral("SIDE");
    case dsp::EqRouting::LEFT:return QStringLiteral("LEFT");
    case dsp::EqRouting::RIGHT:return QStringLiteral("RIGHT");
    }
    return {};
}
[[nodiscard]] inline QVariantMap project_linked_dynamic_band(
    const dsp::DynamicEqBandSpec& band)
{
    const auto filter=linked_editor_filter_name(band.filter_type);
    const auto routing=linked_editor_routing_name(band.routing);
    if(filter.isEmpty()||routing.isEmpty()||band.band_id.is_nil())return {};
    const auto& c=band.control;
    QVariantMap out{
        {"bandId",QString::fromStdString(band.band_id.to_string())},
        {"enabled",band.enabled},{"filter",filter},{"routing",routing},
        {"frequency",std::visit([](const auto& b){return b.frequency_hz;},band.shape)},
        {"gain",c.base_gain_db},{"gainApplicable",true},
        {"dynamics",QVariantMap{{"range",c.range_db},{"threshold",c.threshold_dbfs},
             {"ratio",c.ratio},{"rmsTime",c.rms_time_constant_ms},
             {"attack",c.attack_ms},{"release",c.release_ms}}}
    };
    if(const auto* bell=std::get_if<dsp::DynamicEqBellShape>(&band.shape)) {
        if(band.filter_type!=dsp::DynamicEqFilterType::BELL)return {};
        out.insert("q",bell->q);
        out.insert("qApplicable",true);
        out.insert("shelfSlopeApplicable",false);
    } else if(const auto* shelf=std::get_if<dsp::DynamicEqShelfShape>(&band.shape)) {
        if(band.filter_type==dsp::DynamicEqFilterType::BELL)return {};
        out.insert("shelfSlope",shelf->shelf_slope);
        out.insert("shelfSlopeApplicable",true);
        out.insert("qApplicable",false);
    } else return {};
    return out;
}
// Exact C01 base-gain coefficients, not detector/activity or an Overall curve.
[[nodiscard]] inline QVariantList project_dynamic_response(
    const dsp::DynamicEqParameters& parameters,int band_index,
    std::uint32_t fs,std::uint32_t channels)
{
    if(!fs||band_index<0||static_cast<std::size_t>(band_index)>=parameters.bands().size())return {};
    const auto& band=parameters.bands()[static_cast<std::size_t>(band_index)];
    if(!band.spec().enabled)return {};
    auto generator=dsp::internal::C01CoefficientGenerator::create(band,fs,channels);
    if(!generator)return {};
    const auto coeff=generator.value()->audio_coefficients(band.spec().control.base_gain_db);
    if(!coeff)return {};
    const auto c=*coeff.value();
    const double max_hz=std::min(20000.0,0.45*static_cast<double>(fs));
    QVariantList out;
    constexpr int count=257;
    out.reserve(count);
    for(int i=0;i<count;++i) {
        const double hz=20.0*std::pow(max_hz/20.0,static_cast<double>(i)/(count-1));
        const auto z=std::polar(1.0,-2.0*std::numbers::pi*hz/static_cast<double>(fs));
        const auto denominator=1.0+c.a1*z+c.a2*z*z;
        if(std::abs(denominator)==0.0)return {};
        const auto h=(c.b0+c.b1*z+c.b2*z*z)/denominator;
        const double magnitude=std::abs(h);
        if(!std::isfinite(magnitude)||magnitude<=0.0)return {};
        const double db=20.0*std::log10(magnitude);
        if(!std::isfinite(db))return {};
        out.append(QVariantMap{{"frequency",hz},{"magnitudeDb",db},{"phaseRad",std::arg(h)}});
    }
    return out;
}
[[nodiscard]] inline QVariantList project_linked_dynamic_response(
    const LinkedEditorSnapshot& snapshot,int band_index)
{
    const auto* p=std::get_if<dsp::DynamicEqParameters>(&snapshot.parameters);
    const auto prepared=snapshot.prepared_owner();
    if(!p||!prepared)return {};
    const auto format=prepared->view().format();
    return project_dynamic_response(*p,band_index,format.sample_rate().value(),
        static_cast<std::uint32_t>(format.channel_count()));
}
[[nodiscard]] inline QVariantList project_linked_parametric_response(
    const LinkedEditorSnapshot& snapshot,int index)
{
    const auto* p=std::get_if<dsp::ParametricEqParameters>(&snapshot.parameters);
    const auto prepared=snapshot.prepared_owner();
    if(!p||!prepared||index < -1||
       (index>=0&&static_cast<std::size_t>(index)>=p->bands().size()))return {};
    const auto fs=prepared->view().format().sample_rate();
    const double max_hz=std::min(20000.0,0.45*static_cast<double>(fs.value()));
    if(max_hz<=20.0)return {};
    std::vector<double> frequencies;
    for(int i=0;i<=256;++i)
        frequencies.push_back(i==256?max_hz:20.0*std::pow(max_hz/20.0,i/256.0));
    const auto response=index<0?dsp::evaluate_parametric_eq_response(*p,frequencies,fs):
        dsp::evaluate_band_response(p->bands()[static_cast<std::size_t>(index)],frequencies,fs);
    if(!response)return {};
    QVariantList out;
    for(const auto& point:*response.value())
        out.append(QVariantMap{{"frequency",point.frequency_hz},
            {"magnitudeDb",point.magnitude_db},{"phaseRad",point.phase_rad}});
    return out;
}
[[nodiscard]] inline QVariantMap project_linked_parametric_band(const dsp::EqBandParameters& b)
{
    QString filter;
    switch(b.filter_type()) {
    case dsp::EqFilterType::BELL:filter=QStringLiteral("BELL");break;
    case dsp::EqFilterType::NOTCH:filter=QStringLiteral("NOTCH");break;
    case dsp::EqFilterType::LOW_SHELF:filter=QStringLiteral("LOW_SHELF");break;
    case dsp::EqFilterType::HIGH_SHELF:filter=QStringLiteral("HIGH_SHELF");break;
    case dsp::EqFilterType::LOW_PASS:filter=QStringLiteral("LOW_PASS");break;
    case dsp::EqFilterType::HIGH_PASS:filter=QStringLiteral("HIGH_PASS");break;
    }
    QVariantMap out{{"bandId",QString::fromStdString(b.band_id().to_string())},
        {"enabled",b.enabled()},{"filter",filter},{"routing",linked_editor_routing_name(b.routing())},
        {"gainApplicable",false}};
    std::visit([&](const auto& v){
        using T=std::decay_t<decltype(v)>;
        out.insert("frequency",v.frequency_hz);
        if constexpr(std::is_same_v<T,dsp::BellPayload>||std::is_same_v<T,dsp::ShelfPayload>) {
            out.insert("gain",v.gain_db);out.insert("gainApplicable",true);
        }
        if constexpr(std::is_same_v<T,dsp::BellPayload>||std::is_same_v<T,dsp::NotchPayload>)
            out.insert("q",v.q);
        if constexpr(std::is_same_v<T,dsp::ShelfPayload>)out.insert("shelfSlope",v.shelf_slope);
        if constexpr(std::is_same_v<T,dsp::PassPayload>)out.insert("slopeDbPerOct",static_cast<int>(v.slope_db_per_octave));
    },b.payload());
    return out;
}
[[nodiscard]] inline QVariantMap project_linked_editor_parameters(
    const LinkedEditorSnapshot& snapshot)
{
    const auto type=snapshot.instance.module_type_id();
    QVariantMap out{{"manualEditable",false},{"activityAuthorized",false},
        {"instanceId",QString::fromStdString(snapshot.instance.instance_id().to_string())}};
    if(type=="rgsml.dsp.parametric-eq") {
        const auto* p=std::get_if<dsp::ParametricEqParameters>(&snapshot.parameters);
        const auto prepared=snapshot.prepared_owner();
        if(!p||!prepared||p->bands().empty())return {};
        QVariantList bands;
        for(const auto& b:p->bands())bands.append(project_linked_parametric_band(b));
        out.insert("bands",bands);
        out.insert("maximumFrequencyHz",std::min(20000.0,0.45*static_cast<double>(
            prepared->view().format().sample_rate().value())));
        return out;
    }
    if(type=="rgsml.dsp.gain") {
        const auto* p=std::get_if<dsp::GainParameters>(&snapshot.parameters);
        if(!p)return {};
        out.insert("gainDb",p->gain_db());
        return out;
    }
    if(type=="rgsml.dsp.streaming-true-peak-limiter") {
        const auto* p=std::get_if<dsp::StreamingTruePeakLimiterParameters>(&snapshot.parameters);
        if(!p)return {};
        out.insert("ceilingDbTp",p->ceiling_db_tp());
        out.insert("driveDb",p->drive_db());
        return out;
    }
    if(type=="rgsml.dsp.transient-shaper") {
        const auto* p=std::get_if<dsp::TransientShaperParameters>(&snapshot.parameters);
        if(!p)return {};
        out.insert("attackAmountDb",p->attack_amount_db());
        out.insert("sustainAmountDb",p->sustain_amount_db());
        return out;
    }
    if(type!="rgsml.dsp.dynamic-eq")return {};
    const auto* p=std::get_if<dsp::DynamicEqParameters>(&snapshot.parameters);
    if(!p||p->bands().empty())return {};
    QVariantList bands;
    for(const auto& band:p->bands()) {
        auto entry=project_linked_dynamic_band(band.spec());
        if(entry.isEmpty())return {};
        bands.append(entry);
    }
    const auto prepared=snapshot.prepared_owner();
    if(!prepared)return {};
    const auto fs=prepared->view().format().sample_rate().value();
    out.insert("maximumFrequencyHz",std::min(20000.0,0.45*static_cast<double>(fs)));
    out.insert("bands",bands);
    return out;
}
} // namespace rgsml::app::l3_automatch
