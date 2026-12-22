#pragma once
#include "l3_canonical_slots.hpp"
#include <array>
namespace rgsml::app::l3_automatch::canonical {
using InteractionMask=std::array<bool,7>;
// Hypothesis-only revisit adjacency. Do not equate physical causality
// with optimizer coupling: the downstream DSP never changes its input.
[[nodiscard]] constexpr InteractionMask idir_revisit_mask(Slot changed) noexcept {
    switch(changed) {
    case Slot::input_gain:return {true,true,true,true,true,false,true};
    case Slot::peq:return {true,true,true,true,true,true,true};
    case Slot::dynamic_eq:return {true,true,true,true,true,false,true};
    case Slot::transient:return {true,false,true,true,true,false,true};
    case Slot::compressor:return {true,true,true,true,true,false,true};
    case Slot::stereo:return {true,true,false,false,false,true,true};
    case Slot::p2:return {true,true,true,true,true,true,true};
    }
    return {};
}
} // namespace rgsml::app::l3_automatch::canonical
