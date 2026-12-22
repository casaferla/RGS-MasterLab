#pragma once

#include <cstddef>
#include <vector>

namespace autoheal_m02_fixture {

// Deterministic dense Decrackle fixture position generator. The original
// M02 runner wrote these positions directly into a 96000-frame vector without
// a bounds guard; the 33rd step exceeded the buffer and triggered a Debug
// vector subscript assertion / Release access violation. Keep the exact
// deterministic spacing while stopping before the buffer end.
inline std::vector<std::size_t> dense_crackle_positions(
    std::size_t frames, std::size_t start = 10000U, std::size_t max_count = 33U)
{
    std::vector<std::size_t> positions;
    if (frames == 0U || start >= frames || max_count == 0U) {
        return positions;
    }
    std::size_t at = start;
    for (std::size_t k = 0; k < max_count; ++k) {
        if (at >= frames) {
            break;
        }
        positions.push_back(at);
        const std::size_t step = 1700U + (k * 331U) % 1997U;
        if (step > (frames - 1U) - at) {
            break;
        }
        at += step;
    }
    return positions;
}

} // namespace autoheal_m02_fixture
