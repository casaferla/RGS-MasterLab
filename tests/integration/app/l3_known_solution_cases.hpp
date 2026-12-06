#pragma once
// Mission A preregistered typed generator catalog. Test-only. A changed
// PCM is not proof of compressor/limiter activity or admissibility.
#include "internal/l3_canonical_ordinary_additions.hpp"
#include <QString>

namespace rgsml::tests::known_solution {
namespace can=app::l3_automatch::canonical;
[[nodiscard]] inline bool supported_case(const QString& name){
    return name=="identity"||name=="gain"||name=="stereo"||name=="peq"||name=="peq-cut"||
        name=="side-eq"||name=="dynamic-eq"||name=="compressor"||name=="peq-multi-cut"||
        name=="transient"||name=="p2"||name=="peq-compressor"||name=="gain-stereo-p2";
}
[[nodiscard]] inline std::optional<std::vector<can::OrdinaryAddition>> case_additions(const QString& name){
    if(!supported_case(name))return {};
    std::vector<can::OrdinaryAddition> out;
    const auto append=[&](std::size_t family,const dsp::ModuleParameterPayload& payload){
        core::Uuid::Bytes bytes{};bytes[0]=0xe9;bytes[6]=0x40;bytes[8]=0x80;
        bytes[15]=static_cast<std::uint8_t>(out.size()+1U);
        const auto instance=dsp::ModuleInstanceId::from_uuid(core::Uuid{bytes});
        if(!instance)return false;
        out.push_back({0U,*instance.value(),std::string(can::slot_types[family]),payload});
        return true;
    };
    const auto bandId=core::Uuid::parse("e9300000-0000-4000-8000-000000000101");
    if(!bandId)return {};
    if(name=="gain"||name=="gain-stereo-p2"){
        const auto gain=dsp::GainParameters::create(-2.0);
        if(!gain||!append(0,*gain.value()))return {};
    }
    if(name=="peq"||name=="peq-cut"||name=="side-eq"||name=="peq-compressor"){
        const bool side=name=="side-eq";
        const auto band=dsp::EqBandParameters::create(*bandId.value(),true,dsp::EqFilterType::BELL,
            side?dsp::EqRouting::SIDE:dsp::EqRouting::STEREO,
            dsp::BellPayload{side?250.0:1000.0,(side||name=="peq-cut")?-1.5:1.5,1.0});
        if(!band)return {};
        const auto eq=dsp::ParametricEqParameters::create({*band.value()});
        if(!eq||!append(1,*eq.value()))return {};
    }
    // D2 complex target, independent of the fitting dictionary. Cuts
    // only: avoid intentionally overloading the known reference.
    if(name=="peq-multi-cut"){
        constexpr std::array<double,12> hz{70,115,190,315,520,850,1400,2250,3650,5650,8500,12500};
        std::vector<dsp::EqBandParameters> bands;
        for(std::size_t i=0;i<hz.size();++i){
            core::Uuid::Bytes bytes{};bytes[0]=0xed;bytes[6]=0x40;bytes[8]=0x80;
            bytes[15]=static_cast<std::uint8_t>(i+1U);
            const auto band=dsp::EqBandParameters::create(core::Uuid{bytes},true,dsp::EqFilterType::BELL,
                dsp::EqRouting::STEREO,dsp::BellPayload{hz[i],i%2U?-1.5:-2.5,i%2U?2.5:3.5});
            if(!band)return {};
            bands.push_back(*band.value());
            if(bands.size()==6U){
                const auto eq=dsp::ParametricEqParameters::create(std::move(bands));
                if(!eq||!append(1,*eq.value()))return {};
                bands.clear();
            }
        }
    }
    if(name=="dynamic-eq"){
        dsp::DynamicEqBandSpec spec;spec.band_id=*bandId.value();
        spec.shape=dsp::DynamicEqBellShape{1000.0,0.707};
        spec.control.range_db=-2.0;spec.control.threshold_dbfs=-30.0;
        const auto band=dsp::DynamicEqBandParameters::create(spec);
        if(!band)return {};
        const auto eq=dsp::DynamicEqParameters::create({*band.value()});
        if(!eq||!append(2,*eq.value()))return {};
    }
    if(name=="transient"){
        const auto ts=dsp::TransientShaperParameters::create(-1.0,0.0);
        if(!ts||!append(3,*ts.value()))return {};
    }
    if(name=="compressor"||name=="peq-compressor"){
        const auto comp=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
            dsp::CompressorChannelLink::LINKED_MAX,-24.0,1.5,6.0,30.0,200.0,50.0,5.0,100.0,0.0);
        if(!comp||!append(4,*comp.value()))return {};
    }
    if(name=="stereo"||name=="gain-stereo-p2"){
        const auto stereo=dsp::StereoMsParameters::create(0.0,-2.0);
        if(!stereo||!append(5,*stereo.value()))return {};
    }
    if(name=="p2"||name=="gain-stereo-p2"){
        const auto p2=dsp::StreamingTruePeakLimiterParameters::create(0.0,5.0,2);
        if(!p2||!append(6,*p2.value()))return {};
    }
    if(out.empty()!=(name=="identity"))return {};
    return out;
}
} // namespace rgsml::tests::known_solution
