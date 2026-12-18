#pragma once
#include <rgsml/dsp/module_execution_binding.hpp>
#include <rgsml/dsp/multiband_eq_defaults.hpp>
#include <optional>

namespace rgsml::app::internal {
// Reset uses the same native typed defaults as the individual editors.
// Existing band identity supplies the one flat EQ/DEQ default; no new
// UUIDs or generated synthetic DSP definitions. The installed native
// MBEQ retains every one of its 32 band identities and neutral template.
struct OrdinaryResetPayload final {
    dsp::ModuleParameterPayload parameters;
    bool bypass;
};
template<class T>
[[nodiscard]] inline std::optional<OrdinaryResetPayload> ordinary_reset_payload_result(
    const core::Result<T>& result,bool bypass) {
    if(!result)return {};
    return OrdinaryResetPayload{dsp::ModuleParameterPayload{*result.value()},bypass};
}
[[nodiscard]] inline std::optional<OrdinaryResetPayload> ordinary_reset_payload(
    const dsp::ModuleParameterPayload& current,bool nativeMbeq) {
    using namespace dsp;
    if(nativeMbeq){
        const auto* mb=std::get_if<MultiBandEqParameters>(&current);
        if(!mb)return {};
        std::vector<core::Uuid> ids;
        for(const auto& band:mb->bands())ids.push_back(band.band_id());
        return ordinary_reset_payload_result(native_mbeq_neutral(ids),true);
    }
    if(std::holds_alternative<GainParameters>(current))
        return ordinary_reset_payload_result(GainParameters::create(0.0),false);
    if(std::holds_alternative<CompressorParameters>(current))
        return ordinary_reset_payload_result(CompressorParameters::create_default(),true);
    if(std::holds_alternative<TransientShaperParameters>(current))
        return ordinary_reset_payload_result(TransientShaperParameters::create_default(),true);
    if(std::holds_alternative<StereoMsParameters>(current))
        return ordinary_reset_payload_result(StereoMsParameters::create_default(),true);
    if(const auto* de=std::get_if<DynamicEqParameters>(&current)){
        if(de->bands().empty())return {};
        return ordinary_reset_payload_result(DynamicEqParameters::create_default(
            de->bands().front().spec().band_id),true);
    }
    const auto flat=[](const auto& parameters){
        return EqBandParameters::create(parameters.bands().front().band_id(),true,
            EqFilterType::BELL,EqRouting::STEREO,BellPayload{1000.,0.,0.707});
    };
    if(const auto* eq=std::get_if<ParametricEqParameters>(&current)){
        if(eq->bands().empty())return {};
        const auto band=flat(*eq);
        if(!band)return {};
        return ordinary_reset_payload_result(ParametricEqParameters::create({*band.value()}),false);
    }
    if(const auto* eq=std::get_if<MultiBandEqParameters>(&current)){
        if(eq->bands().empty())return {};
        const auto band=flat(*eq);
        if(!band)return {};
        return ordinary_reset_payload_result(MultiBandEqParameters::create({*band.value()}),true);
    }
    // P2 has no reset policy; the caller must carry it through unchanged.
    return {};
}
} // namespace rgsml::app::internal
