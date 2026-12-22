#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
namespace rgsml::app::l3_automatch::canonical {
enum class Slot:std::uint8_t { input_gain,peq,dynamic_eq,transient,compressor,stereo,p2 };
inline constexpr std::array<std::string_view,7> slot_types{
    "rgsml.dsp.gain","rgsml.dsp.parametric-eq","rgsml.dsp.dynamic-eq",
    "rgsml.dsp.transient-shaper","rgsml.dsp.compressor","rgsml.dsp.stereo-ms",
    "rgsml.dsp.streaming-true-peak-limiter"};
[[nodiscard]] constexpr std::optional<Slot> slot_for_type(std::string_view type) noexcept {
    for(std::size_t i=0;i<slot_types.size();++i)
        if(slot_types[i]==type)return static_cast<Slot>(i);
    return {};
}
// Variable ordinary topology is distinct from the seven legacy primary slots.
inline constexpr std::string_view multiband_eq_type="rgsml.dsp.multiband-eq";
[[nodiscard]] constexpr bool ordinary_streaming_type(std::string_view type) noexcept {
    return slot_for_type(type).has_value()||type==multiband_eq_type;
}
[[nodiscard]] constexpr std::optional<std::size_t> slot_index(Slot s) noexcept {
    const auto i=static_cast<std::size_t>(s);
    return i<slot_types.size()?std::optional<std::size_t>{i}:std::nullopt;
}
} // namespace rgsml::app::l3_automatch::canonical
