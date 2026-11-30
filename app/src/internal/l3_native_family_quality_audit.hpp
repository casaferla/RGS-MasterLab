#pragma once
#include "l3_m09_abstract_family_enumeration.hpp"
#include <array>
#include <cstdint>
#include <string_view>
#include <algorithm>
namespace rgsml::app::l3_automatch {
struct FamilyRoleCounts final {
    std::uint32_t families{};
    std::array<std::uint32_t,8> roles{};
    void observe(const m09_frozen::AbstractFamilyChoice& f) noexcept {
        using namespace m09_frozen;
        ++families;
        const std::array<bool,8> present{
            f.tonal_eq_prefix!=0,f.spectral_dynamic_eq_prefix!=0,
            f.macro!=MacroMode::none,f.micro!=MicroMode::none,
            f.stereo_side_eq_prefix!=0,f.stereo_mode_index!=0,
            f.loudness==LoudnessMode::gain||f.loudness==LoudnessMode::gain_with_terminal_limiter,
            f.loudness==LoudnessMode::gain_with_terminal_limiter||f.loudness==LoudnessMode::terminal_limiter_only};
        for(std::size_t i=0;i<roles.size();++i)if(present[i])++roles[i];
    }
};
struct FamilyStageAudit final {
    FamilyRoleCounts examined,legal,available,not_applicable,unresolved,retained;
    [[nodiscard]] bool reconciled() const noexcept {
        if(examined.families!=legal.families+not_applicable.families+unresolved.families||
           available.families>legal.families)return false;
        for(std::size_t i=0;i<examined.roles.size();++i)
            if(examined.roles[i]!=legal.roles[i]+not_applicable.roles[i]+unresolved.roles[i]||
               available.roles[i]>legal.roles[i]||retained.roles[i]>legal.roles[i])
                return false;
        return true;
    }
    // Fixed-size first reason per role, no allocations or rank influence.
    std::array<std::array<char,96>,8> first_exclusion{};
    void record_exclusion(const m09_frozen::AbstractFamilyChoice& f,
        std::string_view reason) noexcept {
        FamilyRoleCounts counts;counts.observe(f);
        for(std::size_t i=0;i<counts.roles.size();++i)
            if(counts.roles[i]&&first_exclusion[i][0]=='\0'){
                const auto n=(std::min)(reason.size(),first_exclusion[i].size()-1);
                std::copy_n(reason.begin(),n,first_exclusion[i].begin());
            }
    }
};
struct NativeFamilyQualityAudit final {
    bool domain_observed{},domain_ready{},combined_observed{},combined_complete{};
    std::array<FamilyStageAudit,4> domains;
    FamilyStageAudit combined;
    bool shortlist_observed{};
    FamilyRoleCounts shortlisted,shortlisted_available;
};
} // namespace rgsml::app::l3_automatch
