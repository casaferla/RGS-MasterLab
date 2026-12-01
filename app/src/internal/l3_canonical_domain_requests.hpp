#pragma once
#include "l3_canonical_seed_stream.hpp"

namespace rgsml::app::l3_automatch::canonical {
using DomainSeedRequests=std::array<std::vector<SeedRequest>,4>;
// A finite diagnostic menu, not authoritative M09 enumeration. Each
// request is still rendered on the actual ordinary DSP chain. Absent
// analytical evidence does not create a replacement seed.
[[nodiscard]] inline std::optional<DomainSeedRequests> domain_seed_requests(
    const Baseline& baseline,const m09_frozen::NativeFamilySeedBank& bank,
    const std::array<bool,4>& requested,bool allow_combined_stereo_hypothesis=false,bool allow_p2_candidates=true) {
    namespace m=m09_frozen;
    if(!baseline.inventory.usable()||bank.tonal.size()>6U||bank.spectral.size()>3U||bank.side.size()>3U)return {};
    DomainSeedRequests out;
    const auto add=[&](std::size_t domain,m::AbstractFamilyChoice f,
        GainDestination gain=GainDestination::input_gain,bool combine=false) {
        if(requested[domain])out[domain].push_back({f,gain,combine});
    };
    for(std::size_t i=0;i<bank.tonal.size();++i) {
        m::AbstractFamilyChoice f;f.tonal_eq_prefix=static_cast<std::uint8_t>(i+1U);add(0U,f);
    }
    // Rotate spectral, compressor, transient alternatives instead of
    // exhausting the entire seed cap on one dynamics processor.
    for(std::size_t i=0;i<3U;++i) {
        if(i<bank.spectral.size()){
            m::AbstractFamilyChoice f;f.spectral_dynamic_eq_prefix=static_cast<std::uint8_t>(i+1U);add(1U,f);
        }
        if(i<bank.macro.size()&&bank.macro[i]){
            m::AbstractFamilyChoice f;f.macro=static_cast<m::MacroMode>(i+1U);add(1U,f);
        }
        if(bank.micro[i]){
            m::AbstractFamilyChoice f;f.micro=static_cast<m::MicroMode>(i+1U);add(1U,f);
        }
    }
    for(std::size_t i=0;i<bank.stereo.size();++i) {
        if(i<bank.side.size()){
            m::AbstractFamilyChoice f;f.stereo_side_eq_prefix=static_cast<std::uint8_t>(i+1U);add(2U,f);
        }
        m::AbstractFamilyChoice f;f.stereo_mode_index=static_cast<std::uint8_t>(i+1U);
        if(m::native_family_role_payload(bank,f,m::IntentRole::stereo_ms))add(2U,f);
        if(allow_combined_stereo_hypothesis&&!bank.side.empty()&&
           m::native_family_role_payload(bank,f,m::IntentRole::stereo_ms)) {
            f.stereo_side_eq_prefix=1U;add(2U,f,GainDestination::input_gain,true);
        }
    }
    if(bank.gain) {
        m::AbstractFamilyChoice f;f.loudness=m::LoudnessMode::gain;add(3U,f);
        if(allow_p2_candidates&&baseline.inventory.has_p2())add(3U,f,GainDestination::p2_drive);
    }
    if(allow_p2_candidates&&baseline.inventory.has_p2()) {
        m::AbstractFamilyChoice f;f.loudness=m::LoudnessMode::terminal_limiter_only;add(3U,f);
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
