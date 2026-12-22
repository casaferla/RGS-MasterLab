// AH-03R F3 independent clipping-audit counterexample and classification tests.
// Pure C++20, no Qt/DSP/PCM mutation. Legacy over-unity metric is preserved
// separately and is never called clipping.
#include "../../experimental/autoheal_common/clip_audit.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

using rgsml::autoheal_experimental::clip_audit::Result;
using rgsml::autoheal_experimental::clip_audit::evaluate;

namespace {
int checks = 0;
bool failed = false;
void check(bool condition, const char* label) {
    ++checks;
    if (!condition) { failed = true; std::fprintf(stderr, "FAIL %s\n", label); }
}
using Plane = std::vector<double>;
using Planes = std::vector<Plane>;
} // namespace

int main() {
    // 1. Core F3 counterexample: variable clean peaks beyond a rail, input farther
    // from clean, output saturated at a constant rail. Proximity/error improvement
    // relative to clean must not exonerate the plateau as reconstruction.
    for (double polarity : {1.0, -1.0}) {
        for (double rail : {0.45, 1.0}) {
            Planes clean(1, {polarity * rail * 0.2, polarity * rail * 2.4,
                polarity * rail * 1.7, polarity * rail * 2.9, polarity * rail * 0.2});
            Planes input(1, {polarity * rail * 0.2, polarity * rail * 4.0,
                polarity * rail * 5.0, polarity * rail * 4.5, polarity * rail * 0.2});
            Planes output(1, {polarity * rail * 0.2, polarity * rail, polarity * rail,
                polarity * rail, polarity * rail * 0.2});
            const auto without = evaluate(input, output);
            check(without.introduced_runs >= 1 && without.introduced_samples >= 3 &&
                without.suspicious_runs >= 1 && without.reconstruction_runs == 0,
                "F3 counterexample without reference is suspicious/introduced");
            const auto with = evaluate(input, output, &clean);
            check(with.introduced_runs >= 1 && with.reference_clipping_runs >= 1 &&
                with.reconstruction_runs == 0,
                "F3 counterexample with reference is reference clipping");
            check(with.over_unity_added_samples >= (std::abs(rail) > 1.0 ? 3 : 0),
                "F3 over-unity legacy metric separate");
        }
    }
    // 2. Partial overlap, DC-shift and natural plateau classifications.
    {
        Planes in(1, {0.1, 0.3, 1.0, 1.0, 0.3, 0.3, 0.1, 0.0});
        Planes out(1, {0.1, 0.3, 1.0, 1.0, 1.0, 1.0, 0.1, 0.0});
        const auto r = evaluate(in, out);
        check(r.introduced_runs >= 1 && r.suspicious_runs >= 1 && r.ambiguous_runs == 0,
            "partial overlap preexisting output plateau is suspicious");
    }
    {
        Planes in(1, {0.2, 0.2, 1.0, 1.0, 1.0, 0.2, 0.2, 0.2});
        Planes shifted = in;
        for (auto& v : shifted[0]) v += 0.03;
        const auto dc = evaluate(in, shifted);
        check(dc.dc_shifted_runs >= 1 && dc.introduced_runs == 0 &&
            dc.ambiguous_runs == 0 && dc.suspicious_runs == 0,
            "DC shift of preexisting plateau classified DC-shifted");
        const auto pre = evaluate(in, in);
        check(pre.preexisting_runs >= 1 && pre.introduced_runs == 0,
            "unchanged natural plateau classified preexisting");
    }
    // 3. Reference-confirmed legitimate reconstruction and non-flat reconstruction.
    {
        Planes in(1, {0.2, 0.2, 0.9, -0.4, 0.2, 0.2, 0.2});
        Planes out(1, {0.2, 0.2, 0.2, 0.2, 0.2, 0.2, 0.2});
        Planes clean(1, {0.2, 0.2, 0.2, 0.2, 0.2, 0.2, 0.2});
        const auto recon = evaluate(in, out, &clean);
        check(recon.introduced_runs == 0 && recon.reconstruction_runs >= 1,
            "reference-confirmed constant reconstruction not clipping");
        // Slightly different reference within documented tolerance.
        for (auto& v : clean[0]) v = 0.2 + 1e-15;
        const auto reconTol = evaluate(in, out, &clean);
        check(reconTol.introduced_runs == 0 && reconTol.reconstruction_runs >= 1,
            "reference constant within tolerance is reconstruction");
        // Analytic non-flat legitimate reconstruction: no equal-run plateau.
        Planes curved(1, {0.2, 0.21, 0.22, 0.23, 0.22, 0.21, 0.2});
        const auto nonflat = evaluate(in, curved, &clean);
        check(nonflat.introduced_runs == 0 && nonflat.reconstruction_runs == 0,
            "legitimate non-flat reconstruction is not a flat plateau");
    }
    // 4. Reference ambiguity and tolerance edges.
    {
        Planes in(1, {0.2, 0.2, 0.9, -0.4, 0.2, 0.2, 0.2});
        Planes out(1, {0.2, 0.2, 0.5, 0.5, 0.2, 0.2, 0.2});
        Planes clean(1, {0.2, 0.2, 0.1, 0.1, 0.2, 0.2, 0.2});
        const auto ambiguous = evaluate(in, out, &clean);
        check(ambiguous.introduced_runs >= 1 && ambiguous.ambiguous_runs >= 1 &&
            ambiguous.reconstruction_runs == 0 && ambiguous.reference_clipping_runs == 0,
            "reference constant differing from output is ambiguous, not reconstruction");
        Planes straddle(1, {0.2, 0.2, 0.6, 0.4, 0.2, 0.2, 0.2});
        const auto st = evaluate(in, out, &straddle);
        check(st.introduced_runs >= 1 && st.ambiguous_runs >= 1,
            "variable reference straddling plateau is ambiguous");
        // Near-equal but not bitwise flat is not a plateau.
        Planes nearb(1, {0.1, 0.5, 0.4, 0.1});
        Planes neara(1, {0.1, 0.2, std::nextafter(0.2, 1.0), 0.1});
        Planes nearref(1, {0.1, 0.2, 0.2, 0.1});
        const auto nearr = evaluate(nearb, neara, &nearref);
        check(nearr.introduced_runs == 0, "near-equal non-flat values are not a plateau");
        // Signed zero and zero plateau are not clipping.
        Planes zero(1, {0.0, -0.0, 0.0, 0.0, 0.0, 0.0});
        const auto z = evaluate(zero, zero);
        check(z.introduced_runs == 0 && z.over_unity_added_samples == 0,
            "signed zero/silence run is not clipping");
    }
    // 5. Stereo heterogeneous: a tiny new plateau on the quiet channel is not
    // hidden by the loud companion channel.
    {
        Planes in(2, Plane(64, 0.0));
        Planes out(2, Plane(64, 0.0));
        for (std::size_t i = 0; i < 64; ++i) {
            in[0][i] = 0.8 * std::sin(0.3 * static_cast<double>(i));
            out[0][i] = in[0][i];
            in[1][i] = 0.01 * std::sin(0.5 * static_cast<double>(i));
            out[1][i] = in[1][i];
        }
        out[1][20] = out[1][21] = out[1][22] = 0.001;
        const auto r = evaluate(in, out);
        check(r.introduced_runs >= 1 && r.introduced_samples >= 3,
            "heterogeneous stereo tiny new plateau detected");
    }
    // 6. Reference-provided legitimate declip restoration above unity remains
    // not clipping, while legacy over-unity count is preserved separately.
    {
        Planes clean(1, Plane(512, 0.0));
        Planes clipped(1, Plane(512, 0.0));
        for (std::size_t i = 0; i < 512; ++i) {
            clean[0][i] = 1.25 * std::sin(6.283185307179586 * 440.0 *
                static_cast<double>(i) / 48000.0 + 0.13);
            clipped[0][i] = std::max(-1.0, std::min(1.0, clean[0][i]));
        }
        const auto restored = evaluate(clipped, clean, &clean);
        check(restored.introduced_runs == 0 && restored.over_unity_added_samples > 0,
            "declip restoration above unity not clipping; legacy over-unity preserved");
    }
    // 7. Nonfinite inputs do not crash and are not classified as finite clipping.
    {
        Planes in(1, {0.1, 0.2, 0.3, 0.1});
        Planes out(1, {0.1, std::numeric_limits<double>::quiet_NaN(),
            std::numeric_limits<double>::quiet_NaN(), 0.1});
        const auto r = evaluate(in, out);
        check(r.introduced_runs == 0, "nonfinite output not classified as clipping plateau");
    }
    if (failed) {
        std::fprintf(stderr, "AH03R_CLIP_AUDIT_TESTS=FAIL checks=%d\n", checks);
        return EXIT_FAILURE;
    }
    std::printf("AH03R_CLIP_AUDIT_TESTS=PASS checks=%d\n", checks);
    return EXIT_SUCCESS;
}
