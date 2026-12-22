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
// Maximum supported batch width, including the owner lane.
inline constexpr std::uint32_t max_offline_lanes=16U;
// Profile requests are caps, never an admission grant.
[[nodiscard]] constexpr std::uint32_t profile_lane_cap(ProcessingProfile p) noexcept {
    switch(p){
    case ProcessingProfile::background:return 4U;
    case ProcessingProfile::balanced:return 8U;
    case ProcessingProfile::automatic:case ProcessingProfile::high_performance:return max_offline_lanes;
    }
    return 1U;
}
[[nodiscard]] constexpr bool profile_allows_companion(ProcessingProfile p) noexcept {
    return profile_lane_cap(p)>=2U;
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
