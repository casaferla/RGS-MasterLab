// AH-03 standalone native qualification for all 60 IMPLEMENTABLE Math
// Insight diagnostic carriers. No Qt, no PCM publication, no DSP mutation,
// no production admission. Compile with C++20 warnings-as-errors.
#include "../../../app/src/internal/ah_math_insight_diagnostic_runtime.hpp"
#include "../../../app/src/internal/ah_math_insight_diagnostic_runner.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace rgsml::app::ah_insight;
using namespace rgsml::app::ah_insight::diagnostic;

namespace {
int checks = 0;
bool failed = false;
void check(bool condition, const char* label) {
    ++checks;
    if (!condition) {
        failed = true;
        std::fprintf(stderr, "FAIL %s\n", label);
    }
}
void check_eq_id(const std::string& actual, const std::string& expected, const char* label) {
    ++checks;
    if (actual != expected) {
        failed = true;
        std::fprintf(stderr, "FAIL %s actual=%s expected=%s\n", label,
            actual.c_str(), expected.c_str());
    }
}
constexpr RunKey kOwner{31, 9};
constexpr Id kInstance = 17;
constexpr Id kRevision = 5;

Planes make_mono(std::size_t n, double base = 0.0) {
    Planes p(1, std::vector<double>(n, base));
    for (std::size_t i = 0; i < n; ++i)
        p[0][i] = base + 0.25 * std::sin(6.283185307179586 * 440.0 *
            static_cast<double>(i) / 48000.0) + 0.01 * static_cast<double>(i % 7);
    return p;
}
Planes make_stereo(std::size_t n) {
    Planes p = make_mono(n, 0.1);
    p.push_back(make_mono(n, 0.2)[0]);
    return p;
}

std::map<std::string, InsightSnapshot> build_all_positive() {
    std::map<std::string, InsightSnapshot> out;
    auto add = [&](const char* expected, const std::optional<InsightSnapshot>& snapshot) {
        check(snapshot.has_value(), (std::string("positive builder ") + expected).c_str());
        if (!snapshot) return;
        check_eq_id(snapshot->schema_id, expected, "positive schema id");
        check(snapshot->schema_id == expected, "positive schema identity");
        out[std::string(expected)] = *snapshot;
    };
    // ---- DC 6 ----
    {
        DcDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 8; in.end = 72;
        in.pcm = make_mono(128, 0.1);
        in.after = in.pcm;
        for (std::size_t i = in.first; i < in.end; ++i) in.after[0][i] += 0.01;
        in.offsets = {0.0};
        add("DC-04", make_dc04_diagnostic(in));
        DcDiagnosticInput bias = in;
        bias.pcm = Planes{std::vector<double>(64, 0.125)};
        bias.first = 0; bias.end = 64; bias.residual_lower = -0.01; bias.residual_upper = 0.01;
        add("DC-05", make_dc05_diagnostic(bias));
        add("DC-06", make_dc06_diagnostic(bias));
        DcDiagnosticInput grid = in;
        grid.offsets = {0.0};
        add("DC-07", make_dc07_diagnostic(grid));
        add("DC-08", make_dc08_diagnostic(in));
        add("DC-09", make_dc09_diagnostic(in));
    }
    // ---- DH 17 ----
    {
        DehumDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 2; in.channel = 0; in.first = 16; in.end = 240;
        in.pcm = make_stereo(512); in.after = in.pcm;
        for (std::size_t i = in.first; i < in.end; ++i) in.after[0][i] += 0.002;
        in.fs = 48000; in.frequency_hz = 1000.0; in.q = 20.0; in.depth_db = -12.0;
        in.probes = {45.0, 50.0, 55.0, 60.0};
        in.amplitudes = {0.1, 1.0, 0.2, 0.05};
        in.radii = {0.01, 0.01, 0.01, 0.01};
        in.bands = {{{90, 1}, {110, 1}}};
        in.assignment = {2};
        in.fundamental = {{40, 1}, {60, 1}};
        in.nyquist = {24000, 1};
        in.search_bands = {{1, 45.0, 55.0}, {2, 60.0, 70.0}};
        in.weights = {1, 2};
        add("DH-02", make_dh02_diagnostic(in));
        add("DH-03", make_dh03_diagnostic(in));
        add("DH-04", make_dh04_diagnostic(in));
        add("DH-05", make_dh05_diagnostic(in));
        add("DH-06", make_dh06_diagnostic(in));
        add("DH-07", make_dh07_diagnostic(in));
        add("DH-08", make_dh08_diagnostic(in));
        add("DH-09", make_dh09_diagnostic(in));
        add("DH-10", make_dh10_diagnostic(in));
        add("DH-11", make_dh11_diagnostic(in));
        add("DH-12", make_dh12_diagnostic(in));
        add("DH-13", make_dh13_diagnostic(in));
        add("DH-14", make_dh14_diagnostic(in));
        add("DH-15", make_dh15_diagnostic(in));
        add("DH-16", make_dh16_diagnostic(in));
        add("DH-17", make_dh17_diagnostic(in));
        add("DH-18", make_dh18_diagnostic(in));
    }
    // ---- CL 13 ----
    {
        DeclipDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 64; in.end = 72;
        in.pcm = make_mono(256, 0.4);
        in.after = in.pcm;
        for (std::size_t i = in.first; i < in.end; ++i) in.after[0][i] += 0.003;
        in.fs = 48000;
        in.left_context.resize(32); in.right_context.resize(32);
        for (std::size_t i = 0; i < 32; ++i) {
            in.left_context[i] = 0.2 + 0.03 * std::sin(0.4 * static_cast<double>(i)) +
                0.002 * static_cast<double>(i);
            in.right_context[i] = 0.1 + 0.02 * std::cos(0.3 * static_cast<double>(i)) -
                0.001 * static_cast<double>(i);
        }
        in.curvature = {-0.001, 0.001};
        add("CL-02", make_cl02_diagnostic(in));
        add("CL-03", make_cl03_diagnostic(in));
        DeclipDiagnosticInput fusion = in;
        fusion.left_context = {0.1, 0.2, 0.15, 0.25, 0.2, 0.3, 0.22, 0.28};
        fusion.right_context = {0.3, 0.25, 0.22, 0.2, 0.18, 0.12, 0.1, 0.05};
        add("CL-04", make_cl04_diagnostic(fusion));
        DeclipDiagnosticInput hermite = in;
        hermite.left_context = {0.1, 0.12, 0.14, 0.16, 0.18, 0.2, 0.22, 0.24};
        hermite.right_context = {0.4, 0.38, 0.36, 0.34, 0.32, 0.3, 0.28, 0.26};
        hermite.repair_length = 4; hermite.peak_ratio = 4.0; hermite.energy_ratio = 16.0;
        add("CL-05", make_cl05_diagnostic(hermite));
        DeclipDiagnosticInput amount = in;
        add("CL-06", make_cl06_diagnostic(amount));
        add("CL-07", make_cl07_diagnostic(in));
        add("CL-09", make_cl09_diagnostic(in));
        DeclipDiagnosticInput burg = in;
        burg.left_context = {0.10, -0.12, 0.20, -0.18, 0.15, -0.09, 0.22, -0.21,
            0.11, -0.14, 0.19, -0.17, 0.13, -0.08, 0.24, -0.20,
            0.12, -0.15, 0.18, -0.16, 0.14, -0.07, 0.23, -0.22,
            0.09, -0.13, 0.21, -0.19, 0.16, -0.10, 0.25, -0.23};
        add("CL-10", make_cl10_diagnostic(burg));
        DeclipDiagnosticInput guard = in;
        guard.left_context.assign(16, 0.0);
        for (std::size_t i = 0; i < 16; ++i)
            guard.left_context[i] = 0.2 + 0.02 * std::sin(0.5 * static_cast<double>(i));
        guard.right_context = {0.2, 0.22, 0.21, 0.23};
        guard.peak_ratio = 4.0; guard.energy_ratio = 16.0;
        add("CL-11", make_cl11_diagnostic(guard));
        add("CL-12", make_cl12_diagnostic(hermite));
        add("CL-13", make_cl13_diagnostic(hermite));
        DeclipDiagnosticInput evidence = in;
        evidence.pcm = Planes{std::vector<double>(32, 0.0)};
        for (std::size_t i = 0; i < 32; ++i) evidence.pcm[0][i] = 0.4 + 0.01 * static_cast<double>(i % 5);
        evidence.after = evidence.pcm;
        evidence.first = 4; evidence.end = 12;
        add("CL-14", make_cl14_diagnostic(evidence));
        add("CL-15", make_cl15_diagnostic(in));
    }
    // ---- NO 15 ----
    {
        NoiseDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 0; in.end = 256;
        in.pcm = make_mono(256, 0.0); in.after = in.pcm;
        for (std::size_t i = 0; i < 256; ++i) in.after[0][i] += 0.001 * std::sin(0.7 * static_cast<double>(i));
        in.fs = 48000; in.window = 64; in.profile_starts = {0};
        in.profile = std::vector<double>(33, 0.25);
        in.energy = 1.0; in.profile_value = 0.5; in.minimum_gain = 0.1; in.frequency_weight = 1.0;
        in.bin_hz = 1000.0; in.band_low = 500.0; in.band_high = 4000.0;
        in.norm_lower = 0.5; in.norm_upper = 1.5; in.contamination = 0.05;
        in.gain_lower = 0.5; in.gain_upper = 1.5; in.residual = 0.05;
        in.alpha = 0.5; in.floor = 0.5; in.block_radius = 0.1; in.k = 8;
        add("NO-01", make_no01_diagnostic(in));
        add("NO-02", make_no02_diagnostic(in));
        add("NO-03", make_no03_diagnostic(in));
        add("NO-04", make_no04_diagnostic(in));
        add("NO-05", make_no05_diagnostic(in));
        add("NO-06", make_no06_diagnostic(in));
        add("NO-07", make_no07_diagnostic(in));
        add("NO-08", make_no08_diagnostic(in));
        add("NO-09", make_no09_diagnostic(in));
        add("NO-10", make_no10_diagnostic(in));
        add("NO-11", make_no11_diagnostic(in));
        add("NO-12", make_no12_diagnostic(in));
        NoiseDiagnosticInput stereo = in;
        stereo.channel_count = 2; stereo.channel = 0;
        stereo.pcm = make_stereo(128); stereo.after = stereo.pcm;
        for (std::size_t i = 0; i < 128; ++i) {
            stereo.after[0][i] += 0.001 * std::sin(0.3 * static_cast<double>(i));
            stereo.after[1][i] -= 0.001 * std::cos(0.2 * static_cast<double>(i));
        }
        stereo.end = 128;
        add("NO-13", make_no13_diagnostic(stereo));
        add("NO-14", make_no14_diagnostic(in));
        add("NO-15", make_no15_diagnostic(in));
    }
    // ---- IM 9 ----
    {
        ImpulseDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 0; in.end = 64;
        in.pcm = make_mono(64, 0.1);
        in.after = in.pcm;
        in.fs = 48000; in.support_begin = 8; in.support_end = 16;
        in.hypothesis_lengths = {2, 3};
        add("IM-02", make_im02_diagnostic(in));
        add("IM-03", make_im03_diagnostic(in));
        add("IM-04", make_im04_diagnostic(in));
        add("IM-05", make_im05_diagnostic(in));
        add("IM-06", make_im06_diagnostic(in));
        add("IM-07", make_im07_diagnostic(in));
        add("IM-08", make_im08_diagnostic(in));
        ImpulseDiagnosticInput score = in;
        for (std::size_t i = 9; i < 16; ++i) score.after[0][i] += 0.001;
        add("IM-09", make_im09_diagnostic(score));
        add("IM-10", make_im10_diagnostic(in));
    }
    return out;
}

void validate_all_and_negatives(const std::map<std::string, InsightSnapshot>& positives) {
    std::set<std::string> implementable;
    for (const auto& entry : kSchemas)
        if (entry.classification == SchemaClassification::implementable)
            implementable.insert(entry.id);
    check_eq_id(std::to_string(positives.size()), "60", "all 60 implementable positive snapshots");
    check_eq_id(std::to_string(implementable.size()), "60", "60 implementable schemas");
    for (const auto& id : implementable) {
        const auto it = positives.find(id);
        check(it != positives.end(), (id + " positive snapshot present").c_str());
        if (it == positives.end()) continue;
        const auto& snapshot = it->second;
        check(validate_snapshot(snapshot).empty(), (id + " validates").c_str());
        check(is_live(snapshot), (id + " live").c_str());
        check(!snapshot.repair_applied, (id + " not applied").c_str());
        check(snapshot.state != InsightState::applied, (id + " not applied state").c_str());
        const auto summary = summarize_snapshot(snapshot);
        check_eq_id(summary.diagram_asset, id, "summary asset exact");
        check(!summary.repair_claimed, "summary no repair");
        check(summary.diagram_available, "summary diagram available");
        check(snapshot.mapping == Mapping{id, ""}, "mapping exact");
        check(diagnostic_binding(id) != nullptr, "binding present");
        check(verified_binding(id) == nullptr, "not falsely verified product binding");
        // Negative: missing parameter.
        auto bad = snapshot; bad.parameters.pop_back();
        check(validate_snapshot(bad) == "missing_parameters", (id + " missing param refused").c_str());
        // Negative: wrong unit.
        bad = snapshot; bad.parameters.front().unit = ParameterUnit::bits;
        check(validate_snapshot(bad) == "parameter_unit_mismatch", (id + " wrong unit refused").c_str());
        // Negative: NaN value.
        bad = snapshot; bad.parameters.front().value = std::numeric_limits<double>::quiet_NaN();
        check(validate_snapshot(bad) == "invalid_parameter", (id + " NaN refused").c_str());
        // Negative: unknown channel.
        bad = snapshot; bad.parameters.front().channel = "X";
        check(validate_snapshot(bad) == "invalid_channel", (id + " bad channel refused").c_str());
        // Negative: empty interval.
        bad = snapshot; bad.interval->end = bad.interval->first;
        check(validate_snapshot(bad) == "invalid_interval", (id + " interval refused").c_str());
        // Negative: zero owner.
        bad = snapshot; bad.owner = {0, 1};
        check(validate_snapshot(bad) == "invalid_owner", (id + " owner refused").c_str());
        // Negative: forged applied.
        bad = snapshot; bad.state = InsightState::applied; bad.repair_applied = true;
        check(validate_snapshot(bad) == "applied_requires_committed_receipt",
            (id + " forged applied refused").c_str());
        // Negative: forged repair on observation/simulation.
        bad = snapshot; bad.repair_applied = true;
        check(validate_snapshot(bad) == "repair_state_mismatch",
            (id + " forged repair refused").c_str());
        // Negative: stale withheld.
        auto stale = snapshot; stale.stale = true;
        check(!is_live(stale), (id + " stale not live").c_str());
        // Negative: revoked selection and wrong owner update.
        InsightSelection selection;
        check(selection.select(snapshot), (id + " select").c_str());
        auto forgedOther = snapshot; forgedOther.owner = {99, 99}; forgedOther.revision++;
        check(!selection.update(forgedOther), (id + " foreign owner update refused").c_str());
        std::optional<InsightSnapshot> current;
        check(selection.current(current) && current && current->schema_id == id,
            (id + " current preserved").c_str());
        selection.revoke(snapshot.owner);
        check(!selection.current(current) && selection.revoked(),
            (id + " revoked").c_str());
    }
}


void cancellation_and_off_ui_boundary() {
    std::atomic<bool> cancelled{true};
    DcDiagnosticInput dc;
    dc.owner = kOwner; dc.instance = kInstance; dc.revision = kRevision;
    dc.channel_count = 1; dc.channel = 0; dc.first = 8; dc.end = 72;
    dc.pcm = make_mono(128, 0.1);
    check(!make_dc04_diagnostic(dc, &cancelled).has_value(),
        "DC-04 cancellation respected");
    DehumDiagnosticInput dh;
    dh.owner = kOwner; dh.instance = kInstance; dh.revision = kRevision;
    dh.channel_count = 2; dh.channel = 0; dh.first = 16; dh.end = 240;
    dh.pcm = make_stereo(512); dh.after = dh.pcm;
    check(!make_dh17_diagnostic(dh, &cancelled).has_value(),
        "DH-17 cancellation respected");
    DeclipDiagnosticInput cl;
    cl.owner = kOwner; cl.instance = kInstance; cl.revision = kRevision;
    cl.channel_count = 1; cl.channel = 0; cl.first = 64; cl.end = 72;
    cl.pcm = make_mono(256, 0.4); cl.after = cl.pcm;
    cl.left_context.assign(32, 0.2); cl.right_context.assign(32, 0.1);
    check(!make_cl03_diagnostic(cl, &cancelled).has_value(),
        "CL-03 cancellation respected");
    NoiseDiagnosticInput no;
    no.owner = kOwner; no.instance = kInstance; no.revision = kRevision;
    no.channel_count = 1; no.channel = 0; no.first = 0; no.end = 256;
    no.pcm = make_mono(256, 0.0); no.after = no.pcm;
    no.fs = 48000; no.window = 64; no.profile_starts = {0};
    check(!make_no03_diagnostic(no, &cancelled).has_value(),
        "NO-03 cancellation respected");
    ImpulseDiagnosticInput im;
    im.owner = kOwner; im.instance = kInstance; im.revision = kRevision;
    im.channel_count = 1; im.channel = 0; im.first = 0; im.end = 64;
    im.pcm = make_mono(64, 0.1); im.after = im.pcm; im.fs = 48000;
    check(!make_im06_diagnostic(im, &cancelled).has_value(),
        "IM-06 cancellation respected");

    std::atomic<bool> published{false};
    {
        DiagnosticJobRunner runner;
        check(!runner.start(0, 1, [](const std::atomic<bool>*) {
            return std::optional<InsightSnapshot>{}; }, {}),
            "runner refuses zero generation");
        check(runner.start(1, 1, [](const std::atomic<bool>* token) {
            return token && token->load() ? std::optional<InsightSnapshot>{}
                                         : std::optional<InsightSnapshot>{};
        }, [&](Id generation, Id run, std::optional<InsightSnapshot>) {
            published = generation == 1 && run == 1;
        }), "runner starts off-UI job");
        runner.cancel_and_join();
    }
    check(published.load(), "runner publishes generation/run identity");
}
} // namespace

int main() {
    const auto positives = build_all_positive();
    validate_all_and_negatives(positives);
    cancellation_and_off_ui_boundary();
    if (failed) {
        std::fprintf(stderr, "AH03_DIAGNOSTIC_TESTS=FAIL checks=%d\n", checks);
        return EXIT_FAILURE;
    }
    std::printf("AH03_DIAGNOSTIC_TESTS=PASS checks=%d schemas=60 implementable=60\n", checks);
    return EXIT_SUCCESS;
}
