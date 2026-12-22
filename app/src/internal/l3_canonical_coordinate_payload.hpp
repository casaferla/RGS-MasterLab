#pragma once
#include "l3_m09_native_coordinate_payload.hpp"

namespace rgsml::app::l3_automatch::canonical {
// The legacy frozen decoder assumes every band belongs to AutoMatch.
// Ordinary DSPs may contain unrelated user routes and filter types.
// Apply its exact automatic-use law only to the explicitly selected
// band; preserve all other bands byte-for-byte, in their original order.
[[nodiscard]] inline std::optional<dsp::ModuleParameterPayload> apply_canonical_physical_fields(
    const dsp::ModuleParameterPayload& seed,std::span<const m09_frozen::NativePhysicalField> fields) {
    using namespace m09_frozen;
    if(!valid_native_physical_fields(fields))return {};
    if(fields.empty())return seed;
    if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&seed)) {
        auto bands=eq->bands();
        std::size_t matched=0U;
        for(auto& band:bands) {
            std::vector<NativePhysicalField> selected;
            for(const auto& field:fields)
                if(field.band_id&&*field.band_id==band.band_id())selected.push_back(field);
            if(selected.empty())continue;
            const auto one=dsp::ParametricEqParameters::create({band});
            if(!one)return {};
            const auto changed=apply_native_physical_fields(dsp::ModuleParameterPayload{*one.value()},selected);
            if(!changed)return {};
            const auto* typed=std::get_if<dsp::ParametricEqParameters>(&*changed);
            if(!typed||typed->bands().size()!=1U||typed->bands().front().band_id()!=band.band_id())return {};
            band=typed->bands().front();matched+=selected.size();
        }
        if(matched!=fields.size())return {};
        const auto result=dsp::ParametricEqParameters::create(std::move(bands));
        if(!result)return {};
        return dsp::ModuleParameterPayload{*result.value()};
    }
    if(const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&seed)) {
        auto bands=eq->bands();
        std::size_t matched=0U;
        for(auto& band:bands) {
            for(const auto& field:fields) {
                if(!field.band_id||*field.band_id!=band.band_id())continue;
                if(field.field!=NativeField::gain_db||!band.enabled()||
                   band.routing()!=dsp::EqRouting::STEREO||band.filter_type()!=dsp::EqFilterType::BELL)return {};
                const auto* prior=std::get_if<dsp::BellPayload>(&band.payload());
                if(!prior||!std::isfinite(field.value)||field.value< -3.0||field.value>3.0)return {};
                auto next=*prior;next.gain_db=field.value;
                const auto changed=dsp::EqBandParameters::create(band.band_id(),band.enabled(),
                    band.filter_type(),band.routing(),next);
                if(!changed)return {};
                band=*changed.value();++matched;
            }
        }
        if(matched!=fields.size())return {};
        const auto result=dsp::MultiBandEqParameters::create(std::move(bands));
        if(!result)return {};
        return dsp::ModuleParameterPayload{*result.value()};
    }
    if(const auto* dynamic=std::get_if<dsp::DynamicEqParameters>(&seed)) {
        auto bands=dynamic->bands();
        std::size_t matched=0U;
        for(auto& band:bands) {
            std::vector<NativePhysicalField> selected;
            for(const auto& field:fields)
                if(field.band_id&&*field.band_id==band.spec().band_id)selected.push_back(field);
            if(selected.empty())continue;
            const auto one=dsp::DynamicEqParameters::create({band});
            if(!one)return {};
            const auto changed=apply_native_physical_fields(dsp::ModuleParameterPayload{*one.value()},selected);
            if(!changed)return {};
            const auto* typed=std::get_if<dsp::DynamicEqParameters>(&*changed);
            if(!typed||typed->bands().size()!=1U||typed->bands().front().spec().band_id!=band.spec().band_id)return {};
            band=typed->bands().front();matched+=selected.size();
        }
        if(matched!=fields.size())return {};
        const auto result=dsp::DynamicEqParameters::create(std::move(bands));
        if(!result)return {};
        return dsp::ModuleParameterPayload{*result.value()};
    }
    return apply_native_physical_fields(seed,fields);
}
} // namespace rgsml::app::l3_automatch::canonical
