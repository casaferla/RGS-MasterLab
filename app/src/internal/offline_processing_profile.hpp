#pragma once
#include <cstdint>
#include <optional>
#include <string_view>

namespace rgsml::app::offline {
// No selected button is AUTO. A request never represents permission to
// allocate resources or a promise of a particular effective lane count.
enum class ProcessingProfile : std::uint8_t { automatic, background, balanced, high_performance };
[[nodiscard]] constexpr bool valid_profile(ProcessingProfile p) noexcept {
    switch(p){
    case ProcessingProfile::automatic: case ProcessingProfile::background:
    case ProcessingProfile::balanced: case ProcessingProfile::high_performance:return true;
    }
    return false;
}
[[nodiscard]] constexpr ProcessingProfile toggle_profile(ProcessingProfile selected,
    ProcessingProfile pressed) noexcept {
    if(!valid_profile(selected))selected=ProcessingProfile::automatic;
    if(!valid_profile(pressed)||pressed==ProcessingProfile::automatic)return selected;
    return pressed==selected?ProcessingProfile::automatic:pressed;
}
// Conservative two-lane Product cap: Background uses one lane.
// This is an upper bound, not a resource grant.
[[nodiscard]] constexpr bool profile_allows_companion(ProcessingProfile p) noexcept {
    return valid_profile(p)&&p!=ProcessingProfile::background;
}
[[nodiscard]] constexpr std::string_view profile_name(ProcessingProfile p) noexcept {
    switch(p){
    case ProcessingProfile::automatic:return "AUTO";
    case ProcessingProfile::background:return "Background";
    case ProcessingProfile::balanced:return "Balanced";
    case ProcessingProfile::high_performance:return "High Performance";
    }
    return "UNKNOWN";
}
} // namespace rgsml::app::offline
