#pragma once
#include "l3_canonical_idir_interactions.hpp"
#include "l3_m07_frozen_binding_projection.hpp"

namespace rgsml::app::l3_automatch::canonical {
// A routing hypothesis for proposal scheduling, not proof of DSP
// causality. Explicit stable IDs make the D10/D11/D12 and T06
// distinction visible rather than relying on a positional range.
[[nodiscard]] constexpr InteractionMask residual_routes(std::string_view id) noexcept {
    using namespace std::string_view_literals;
    if(id.starts_with("rgsml.reference-match.binding.tonal."sv))
        return {false,true,false,false,false,false,false};
    if(id.ends_with(".d04"sv)||id.ends_with(".d06"sv))
        return {false,false,false,true,true,false,false};
    if(id.ends_with(".d01"sv)||id.ends_with(".d02"sv)||id.ends_with(".d03"sv)||id.ends_with(".d05"sv))
        return {false,false,false,false,true,false,false};
    if(id.ends_with(".d07"sv)||id.ends_with(".d08"sv)||id.ends_with(".d09"sv))
        return {false,false,false,true,false,false,false};
    if(id.ends_with(".d10"sv)||id.ends_with(".d11"sv)||id.ends_with(".d12"sv))
        return {false,false,true,false,false,false,false};
    if(id.ends_with(".s03"sv)||id.ends_with(".s04"sv))
        return {false,true,false,false,false,true,false};
    if(id.ends_with(".s01"sv)||id.ends_with(".s02"sv)||id.ends_with(".s05"sv)||id.ends_with(".s06"sv))
        return {false,false,false,false,false,true,false};
    if(id.starts_with("rgsml.reference-match.binding.loudness."sv))
        return {true,false,false,false,false,false,true};
    return {};
}
} // namespace rgsml::app::l3_automatch::canonical
