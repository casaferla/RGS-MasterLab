#pragma once
#include "l3_m09_native_family_seed_bank.hpp"
#include <algorithm>
namespace rgsml::app::l3_automatch {
struct NativeDynamicsSeedAudit final {
    std::array<m09_frozen::NativeMacroAudit,2> macro{};
    std::array<bool,2> compressor_available{};
    m09_frozen::NativeMicroStage micro_stage{m09_frozen::NativeMicroStage::not_observed};
    m09_frozen::MicroReason micro_reason{m09_frozen::MicroReason::missing_exact_fixed_or_event_evidence};
    bool micro_observed{};
    std::array<bool,3> transient_available{};
};
[[nodiscard]] inline NativeDynamicsSeedAudit inspect_native_dynamics_seed_bank(
    const m09_frozen::NativeFamilySeedBank& bank) {
    NativeDynamicsSeedAudit out;
    out.macro=bank.macro_audit;
    for(std::size_t i=0;i<out.compressor_available.size();++i)
        out.compressor_available[i]=bank.macro[i].has_value();
    out.micro_stage=bank.micro_stage;
    out.micro_reason=bank.micro_reason;
    out.micro_observed=bank.micro_observed;
    for(std::size_t i=0;i<out.transient_available.size();++i)
        out.transient_available[i]=bank.micro[i].has_value();
    return out;
}
struct NativeSeedQualityAudit final {
    bool observed{};
    std::array<std::size_t,8> alternatives{};
    std::array<m09_frozen::NativeMacroAudit,2> macro{};
    m09_frozen::NativeMicroStage micro_stage{m09_frozen::NativeMicroStage::not_observed};
    m09_frozen::MicroReason micro_reason{m09_frozen::MicroReason::missing_exact_fixed_or_event_evidence};
    bool micro_observed{};
    std::optional<m09_frozen::NativeCrestProbe> crest_probe{};
    bool exact_event_context{},exact_fixed_stereo_insertion{},manual_p2{},p2_factory{};
    std::array<std::size_t,3> post_side_modes{};
    bool standalone_preterminal_required{},standalone_preterminal_observed{};
};
[[nodiscard]] inline NativeSeedQualityAudit inspect_native_seed_bank(
    const m09_frozen::NativeFamilySeedBank& bank,bool event_context,
    bool exact_insertion,bool manual_p2,bool p2_factory) {
    NativeSeedQualityAudit out;
    out.observed=true;
    const auto count=[](const auto& items){
        return static_cast<std::size_t>(std::count_if(items.begin(),items.end(),
            [](const auto& item){return item.has_value();}));
    };
    out.alternatives={bank.tonal.size(),bank.spectral.size(),count(bank.macro),
        count(bank.micro),bank.side.size(),count(bank.stereo),
        bank.gain?std::size_t{1}:std::size_t{0},
        bank.owned_p2&&m09_frozen::valid_native_owned_p2_seed(*bank.owned_p2)?std::size_t{1}:std::size_t{0}};
    out.macro=bank.macro_audit;out.micro_stage=bank.micro_stage;out.micro_reason=bank.micro_reason;
    out.micro_observed=bank.micro_observed;out.crest_probe=bank.crest_probe;
    out.exact_event_context=event_context;out.exact_fixed_stereo_insertion=exact_insertion;
    out.manual_p2=manual_p2;out.p2_factory=p2_factory;
    out.standalone_preterminal_required=bank.standalone_preterminal_observation_required;
    out.standalone_preterminal_observed=!bank.standalone_preterminal_graph.empty();
    for(std::size_t i=0;i<bank.post_side_stereo.size();++i)
        if(bank.post_side_stereo[i])out.post_side_modes[i]=count(bank.post_side_stereo[i]->modes);
    return out;
}
} // namespace rgsml::app::l3_automatch
