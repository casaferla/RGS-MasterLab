#include "m02_dense_fixture.hpp"
#include "m02_invariants.hpp"

#include <cstddef>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

bool check_case(std::size_t frames, std::size_t expectedCount, bool expectEmpty,
    std::size_t expectedLast, std::size_t& totalPositions)
{
    const auto positions = autoheal_m02_fixture::dense_crackle_positions(frames);
    if (expectEmpty) {
        return positions.empty();
    }
    if (positions.size() != expectedCount) {
        std::cerr << "count mismatch frames=" << frames << " got=" << positions.size()
                  << " expected=" << expectedCount << "\n";
        return false;
    }
    for (std::size_t i = 0; i < positions.size(); ++i) {
        if (positions[i] >= frames) {
            std::cerr << "out-of-bounds position frames=" << frames << " pos=" << positions[i] << "\n";
            return false;
        }
        if (i > 0 && positions[i] <= positions[i - 1]) {
            std::cerr << "non-increasing position frames=" << frames << " index=" << i << "\n";
            return false;
        }
    }
    if (!positions.empty() && positions.back() != expectedLast) {
        std::cerr << "last position mismatch frames=" << frames << " got=" << positions.back()
                  << " expected=" << expectedLast << "\n";
        return false;
    }
    // Exercise the same write the M02 runner performs to prove the fixture no
    // longer indexes outside the allocated buffer. Skip huge-size guard-bound
    // probing where allocation is intentionally not the subject of the test.
    if (frames <= 200000U) {
        std::vector<double> pcm(frames, 0.0);
        for (const std::size_t at : positions) {
            pcm[at] += 0.12;
        }
    }
    totalPositions += positions.size();
    return true;
}

}

int main()
{
    std::size_t total = 0;
    bool ok = true;
    ok = check_case(0U, 0U, true, 0U, total) && ok;
    ok = check_case(1U, 0U, true, 0U, total) && ok;
    ok = check_case(9999U, 0U, true, 0U, total) && ok;
    ok = check_case(10000U, 0U, true, 0U, total) && ok;
    ok = check_case(10001U, 1U, false, 10000U, total) && ok;
    ok = check_case(20000U, 5U, false, 18786U, total) && ok;
    ok = check_case(96000U, 31U, false, 93153U, total) && ok;
    ok = check_case(98772U, 33U, false, 98771U, total) && ok;
    ok = check_case(131072U, 33U, false, 98771U, total) && ok;
    ok = check_case(std::numeric_limits<std::size_t>::max(), 33U, false, 98771U, total) && ok;

    using autoheal_m02_invariants::is_violation;
    const bool invNormal = is_violation("candidate_rendered_reference_crop",
        "ok | left_channel_bitexact=0", false, false, false, false, false);
    const bool invNegativeControl = is_violation("candidate_rendered_reference_crop",
        "routing mismatch | left_channel_bitexact=0,negative_control=1", false, false, false, false, false);
    const bool invUnselected = is_violation("candidate_rendered_reference_crop",
        "unselected_records_bitexact=0", false, false, false, false, false);
    const bool invHarness = is_violation("bench_error_harness", "", false, false, false, false, false);
    const bool invProposal = is_violation("proposal_unexpectedly_repaired", "", false, false, false, false, false);
    const bool invOutside = is_violation("candidate_rendered_reference_crop", "", true, false, false, false, false);
    const bool invAbstain = is_violation("candidate_rendered_reference_crop", "", false, false, true, true, false);
    const bool invClean = is_violation("candidate_rendered_reference_crop", "left_channel_bitexact=1", true, true, false, true, true);
    const bool invariantsOk = invNormal && !invNegativeControl && invUnselected && invHarness && invProposal &&
        invOutside && invAbstain && !invClean;
    if (!ok || !invariantsOk) {
        std::cerr << "AH_M02_FIXTURE_BOUNDS_FAIL bounds_ok=" << ok << " invariants_ok=" << invariantsOk << "\n";
        return 1;
    }
    std::cout << "AH_M02_FIXTURE_BOUNDS_PASS cases=10 positions=" << total
              << " dense_96000_count=31 last=93153 invariant_policy=PASS\n";
    return 0;
}
