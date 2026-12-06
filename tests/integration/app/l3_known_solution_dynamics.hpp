#pragma once
// Mission E: isolated native family proposals, diagnostic only.
// No generator payload, no oracle parameter transfer, no new DSP.
#include "l3_known_solution_generator.hpp"
#include "internal/l3_m09_native_family_seed_bank.hpp"

namespace rgsml::tests::known_solution {
namespace dyn=app::l3_automatch::m09_frozen;
namespace a=app::l3_automatch;
struct DynamicsProposal final {
    const char* role;
    can::Slot slot;
    dsp::ModuleParameterPayload payload;
};
[[nodiscard]] inline std::vector<DynamicsProposal> dynamics_proposals(
    const QString& fixture,const a::m11_frozen::NativeFixedPopulation& fixed,
    const a::m08_frozen::AmountConfig& amount,const std::array<bool,4>& requested){
    std::vector<DynamicsProposal> out;
    if(fixture=="dynamic-eq"){
        std::vector<core::Uuid> ids;
        for(const auto* raw:{"e9600000-0000-4000-8000-000000000001",
                            "e9600000-0000-4000-8000-000000000002",
                            "e9600000-0000-4000-8000-000000000003"}){
            const auto id=core::Uuid::parse(raw);
            if(!id)return {};
            ids.push_back(*id.value());
        }
        const auto prefixes=dyn::derive_native_dynamic_prefixes(fixed,amount,requested,ids,2U);
        qInfo("Mission E generation: family=dynamic-eq prefixes=%zu",prefixes.size());
        if(prefixes.empty())return out;
        const auto& seed=prefixes.front().payload;
        out.push_back({"E-deq-native",can::Slot::dynamic_eq,seed});
        // Fixed sensitivity probe: 6 dB lower
        // detector threshold. Same cluster, timing, ratio, range and ID.
        // STFT band RMS is not the DSP detector's exact calibration.
        std::vector<dsp::DynamicEqBandParameters> bands;
        bool changed=false;
        for(const auto& band:seed.bands()){
            auto spec=band.spec();
            const auto next=(std::max)(-120.0,spec.control.threshold_dbfs-6.0);
            changed=changed||next!=spec.control.threshold_dbfs;
            spec.control.threshold_dbfs=next;
            const auto shifted=dsp::DynamicEqBandParameters::create(spec);
            if(!shifted)return out;
            bands.push_back(*shifted.value());
        }
        if(changed){
            const auto shifted=dsp::DynamicEqParameters::create(std::move(bands));
            if(shifted)out.push_back({"E-deq-threshold",can::Slot::dynamic_eq,*shifted.value()});
        }
    }else if(fixture=="compressor"){
        dyn::NativeMacroAudit audit;
        const auto macro=dyn::derive_native_macro_seed(fixed,amount,requested,dyn::MacroMode::linked_max,true,&audit,true);
        qInfo("Mission E generation: family=compressor stage=%u coherent=%u mixed=%d",
            static_cast<unsigned>(audit.stage),static_cast<unsigned>(audit.coherent_groups),audit.mixed_direction_proposal?1:0);
        if(macro)out.push_back({"E-compressor",can::Slot::compressor,macro->payload});
    }else if(fixture=="transient"){
        const bool context=fixed.original_definition_authority&&
            fixed.original_definition_authority->d07_d09.same_exact_p04_policy_context_and_generation_attested;
        const auto micro=dyn::derive_native_micro_seed(fixed,amount,requested,context);
        const auto attack=dyn::native_micro_variant_payload(micro,dyn::MicroMode::attack);
        qInfo("Mission E generation: family=transient context=%d reason=%u",
            context?1:0,static_cast<unsigned>(micro.reason));
        if(attack)out.push_back({"E-transient",can::Slot::transient,*attack});
        else if(const auto crest=dyn::derive_native_crest_probe(fixed,amount,requested)){
            const auto probe=dyn::native_crest_probe_payload(*crest,dyn::MicroMode::attack);
            if(probe)out.push_back({"E-crest",can::Slot::transient,*probe});
        }
    }
    return out;
}
} // namespace rgsml::tests::known_solution
