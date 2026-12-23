// AH-03/AH-03R standalone native qualification for Math Insight diagnostic
// and contextual carriers. No Qt, no PCM publication, no DSP mutation, no
// production admission. Compile with C++20 warnings-as-errors.
#include "../../../app/src/internal/ah_math_insight_diagnostic_runtime.hpp"
#include "../../../app/src/internal/ah_math_insight_diagnostic_runner.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <numbers>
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
bool near(double a, double b, double tol = 1.0e-9) {
    return std::isfinite(a) && std::isfinite(b) && std::abs(a - b) <= tol;
}
double param_value(const InsightSnapshot& s, const char* name) {
    for (const auto& p : s.parameters) if (p.name == name) return p.value;
    return std::numeric_limits<double>::quiet_NaN();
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

template <std::size_t N>
std::array<std::uint32_t, N> limbs32(std::uint64_t value) {
    std::array<std::uint32_t, N> out{};
    for (std::size_t i = 0; i < N; ++i) {
        out[i] = static_cast<std::uint32_t>(value);
        value >>= 32;
    }
    return out;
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
    // ---- DC 6 implementable ----
    {
        DcDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 8; in.end = 72;
        in.pcm = make_mono(128, 0.1);
        in.after = in.pcm;
        for (std::size_t i = in.first; i < in.end; ++i) in.after[0][i] += 0.01;
        in.fs = 48000;
        in.residual_lower = -0.01; in.residual_upper = 0.01;
        in.bias_premises = {true, true, true, true};
        in.offset_grid = {{0.0}};
        in.zero_bias_supplied_premise = true;
        in.limits = dspi::DcStudyImpactLimits{1.0, 1.0, 1.0};
        add("DC-04", make_dc04_diagnostic(in));
        DcDiagnosticInput bias = in;
        bias.pcm = Planes{std::vector<double>(64, 0.125)};
        bias.first = 0; bias.end = 64; bias.residual_lower = -0.01; bias.residual_upper = 0.01;
        add("DC-05", make_dc05_diagnostic(bias));
        add("DC-06", make_dc06_diagnostic(bias));
        add("DC-07", make_dc07_diagnostic(in));
        add("DC-08", make_dc08_diagnostic(in));
        add("DC-09", make_dc09_diagnostic(in));
    }
    // ---- DH 17 implementable ----
    {
        DehumDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 2; in.channel = 0; in.first = 16; in.end = 240;
        in.pcm = make_stereo(512); in.after = in.pcm;
        for (std::size_t i = in.first; i < in.end; ++i) in.after[0][i] += 0.002;
        in.fs = 48000; in.frequency_hz = 1000.0; in.q = 20.0; in.depth_db = -12.0;
        in.section_cap = 2; in.plan_cap = 16;
        in.probes = {45.0, 50.0, 55.0, 60.0};
        in.amplitudes = {0.1, 1.0, 0.2, 0.05};
        in.radii = {0.01, 0.01, 0.01, 0.01};
        in.bands = {{{90, 1}, {110, 1}}};
        in.assignment = {2};
        in.fundamental = {{40, 1}, {60, 1}};
        in.nyquist = {24000, 1};
        in.search_bands = {{1, 45.0, 55.0}, {2, 60.0, 70.0}};
        in.weights = {1, 2};
        in.routing = rgsml::dsp::EqRouting::LEFT;
        in.region_begin = 4; in.region_end = 508; in.left_ramp = 2; in.right_ramp = 2;
        in.qo_a = 10.0; in.qo_b = 40.0; in.qo_pivot = 20.0;
        in.qo_target_norm_upper = 1.0; in.qo_factor_sum_upper = 1.0;
        in.qo_transfer_premises_ok = true;
        in.shifted_norm_lower = 1.0; in.delta_norm_lower = 1.0; in.hum_norm_upper = 0.1;
        in.radius_lower = 1.0; in.epsilon_upper = 0.1; in.qo_score_premises_ok = true;
        in.search_supports = 1; in.search_channels = 1; in.set_cardinality = 2;
        in.budget = dspi::DehumReferenceSearchBudget{{16, 100000, 100000, 100, 100, 100, 100}, {}};
        in.transfer_k = 0.1; in.transfer_rho = 0.2; in.transfer_eta = 0.3;
        in.transfer_premises_ok = true;
        in.disjoint_cardinality_cap = 2; in.disjoint_cell_cap = 512; in.disjoint_set_cap = 128;
        in.divisions = 1;
        in.shape_options = {{{rgsml::dsp::EqFilterType::NOTCH, 20.0, std::nullopt}}};
        in.routes = {rgsml::dsp::EqRouting::STEREO};
        in.scopes = {{512, 0, 512, 0, 0}};
        in.band_cap = 8; in.grid_cap = 64; in.plan_cap = 64;
        in.impact_scales = {{224, 224, 1.0, 1.0}};
        in.global_peak_limit = 1.0; in.window_cap = 8; in.sample_cap = 100000;
        in.bank_section_cap = 2; in.bank_routes = 1; in.bank_scopes = 1; in.bank_plan_cap = 1024;
        in.candidate_scores = {-1.0, -2.0, -3.0, -4.0};
        in.search_count = 4; in.evaluation_cap = 8; in.qo_search_premises_ok = true;
        in.crop_begin = 4; in.crop_end = 20;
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
    // ---- CL 13 implementable ----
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
        in.repair_length = 4; in.amount_percent = 50.0;
        in.peak_ratio = 4.0; in.energy_ratio = 16.0;
        in.ridge_relative = 1.0e-4; in.energy_floor = 0.0; in.reflection_limit = 0.99;
        in.order = 2; in.support_ratio = 2;
        in.left_interval = {0.1, 0.2}; in.right_interval = {0.2, 0.3};
        in.curvature = {-0.001, 0.001};
        in.region_cap = 4096; in.tap_sample_cap = 100000; in.component_cap = 8;
        in.context_cap = 64;
        in.postfit_scope = {{64, 72}};
        in.postfit_limits = {4.0, 4.0, 4.0};
        in.latent_bounds.clear();
        for (std::size_t i = in.first; i < in.end; ++i) {
            const double x = in.pcm[0][i], y = in.after[0][i];
            in.latent_bounds.push_back({std::min(x, y) - 0.01, std::max(x, y) + 0.01});
        }
        add("CL-02", make_cl02_diagnostic(in));
        add("CL-03", make_cl03_diagnostic(in));
        DeclipDiagnosticInput fusion = in;
        fusion.left_context = {0.1, 0.2, 0.15, 0.25, 0.2, 0.3, 0.22, 0.28};
        fusion.right_context = {0.3, 0.25, 0.22, 0.2, 0.18, 0.12, 0.1, 0.05};
        add("CL-04", make_cl04_diagnostic(fusion));
        DeclipDiagnosticInput hermite = in;
        hermite.left_context = {0.1, 0.12, 0.14, 0.16, 0.18, 0.2, 0.22, 0.24};
        hermite.right_context = {0.4, 0.38, 0.36, 0.34, 0.32, 0.3, 0.28, 0.26};
        add("CL-05", make_cl05_diagnostic(hermite));
        add("CL-06", make_cl06_diagnostic(in));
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
        add("CL-11", make_cl11_diagnostic(guard));
        add("CL-12", make_cl12_diagnostic(hermite));
        add("CL-13", make_cl13_diagnostic(hermite));
        DeclipDiagnosticInput evidence = in;
        evidence.pcm = Planes{std::vector<double>(32, 0.0)};
        for (std::size_t i = 0; i < 32; ++i) evidence.pcm[0][i] = 0.4 + 0.01 * static_cast<double>(i % 5);
        evidence.after = evidence.pcm;
        evidence.first = 4; evidence.end = 12;
        evidence.rail = {0.1, 4.0};
        evidence.evidence_rows.clear();
        for (std::size_t i = evidence.first; i < evidence.end; ++i) {
            const double x = evidence.pcm[0][i];
            evidence.evidence_rows.push_back({{x - 0.05, x + 0.05},
                {std::max(0.001, x - 0.02), x + 0.02}});
        }
        evidence.postfit_scope = {{4, 12}};
        evidence.latent_bounds.clear();
        for (std::size_t i = evidence.first; i < evidence.end; ++i) {
            const double x = evidence.pcm[0][i];
            evidence.latent_bounds.push_back({x - 0.05, x + 0.05});
        }
        add("CL-14", make_cl14_diagnostic(evidence));
        add("CL-15", make_cl15_diagnostic(in));
    }
    // ---- NO 15 implementable ----
    {
        NoiseDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 0; in.end = 256;
        in.pcm = make_mono(256, 0.0); in.after = in.pcm;
        for (std::size_t i = 0; i < 256; ++i) in.after[0][i] += 0.001 * std::sin(0.7 * static_cast<double>(i));
        in.fs = 48000; in.window = 64; in.window_cap = 64; in.tap_sample_cap = 100000;
        in.bank_supports = {{0, 256}};
        in.bank_lengths = {1};
        in.bank_caps = {1024, 100000, 100000};
        in.profile_starts = {0};
        in.profile = std::vector<double>(33, 0.25);
        in.energy = 1.0; in.profile_value = 0.5; in.minimum_gain = 0.1; in.frequency_weight = 1.0;
        in.bin_hz = 1000.0; in.band_low = 500.0; in.band_high = 4000.0;
        in.norm_lower = 0.5; in.norm_upper = 1.5; in.contamination = 0.05;
        in.gain_lower = 0.5; in.gain_upper = 1.5; in.residual = 0.05;
        in.alpha = 0.5; in.floor = 0.5;
        in.norm_premise_justified = true; in.transfer_premise_justified = true;
        in.candidate_caps = {1024, 100000, 100000};
        in.block_centers = {std::vector<double>(256, 0.0)};
        in.block_radii = {0.1};
        in.block_centers_justified = true; in.k = 8;
        in.selection_gates = {dspi::NoiseSelectionGate::pass,
            dspi::NoiseSelectionGate::pass, dspi::NoiseSelectionGate::pass};
        in.receipt_complete = true; in.receipt_current = true;
        in.selection_complete = true; in.selection_current = true;
        in.selection_policy = true; in.selection_bound = true;
        in.impact_scales = {{256, 256, 4.0, 4.0, 4.0, std::nullopt, std::nullopt}};
        in.impact_global_limit = 4.0; in.impact_window_cap = 8;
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
        stereo.bank_supports = {{0, 128}};
        stereo.block_centers = {std::vector<double>(128, 0.0), std::vector<double>(128, 0.0)};
        stereo.block_radii = {0.1, 0.1};
        stereo.impact_scales = {{128, 128, 4.0, 4.0, 4.0, 4.0, 4.0}};
        add("NO-13", make_no13_diagnostic(stereo));
        add("NO-14", make_no14_diagnostic(in));
        add("NO-15", make_no15_diagnostic(in));
    }
    // ---- IM 9 implementable ----
    {
        ImpulseDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 0; in.end = 64;
        in.pcm = make_mono(64, 0.1);
        in.after = in.pcm;
        in.fs = 48000; in.support_begin = 8; in.support_end = 16;
        in.hypothesis_lengths = {2, 3};
        in.hypothesis_caps = {256, 4096};
        in.protected_intervals = {};
        in.protection_independently_justified = true; in.row_cap = 1024;
        in.curvature_states.assign(13, dspi::ImpulseCurvatureState::incompatible);
        in.domains = {{0, 0, 64}};
        in.parameters = {2, 8, 2, 8, 32, 1.0e-4, 1.0e-8, 64, 65536, true};
        in.same_tap_justified = true;
        in.alternative_caps = {8, 65536, 1000000, 100000};
        in.crop_begin = 0; in.crop_end = 64;
        in.component_p = 2; in.component_min_flank = 2;
        in.component_maxlen = 8; in.component_maxspan = 16;
        in.singleton_component = false;
        in.ls_rows = 5; in.ls_columns = 2;
        in.ls_matrix = {1, 0, 0, 1, 1, 1, 1, -1, 2, 1};
        in.ls_rhs = {1.0, 2.0, 3.0, 0.0, 5.0};
        in.ls_rcond = 1.0e-10; in.ls_sweep_budget = 64;
        in.anchor_curvature = 0.01;
        in.anchor_endpoints_justified = true; in.anchor_curvature_justified = true;
        in.common_binding_justified = true;
        in.coordinate_cap = 128; in.sample_cap = 100000;
        add("IM-02", make_im02_diagnostic(in));
        ImpulseDiagnosticInput protected_in = in;
        protected_in.protected_intervals = {{0, 9, 16}};
        add("IM-03", make_im03_diagnostic(protected_in));
        add("IM-04", make_im04_diagnostic(in));
        ImpulseDiagnosticInput comp = in;
        comp.records = {{0, 8, 10}, {0, 14, 16}};
        comp.selected = {1, 0};
        add("IM-05", make_im05_diagnostic(comp));
        ImpulseDiagnosticInput singleton = in;
        singleton.records = {{0, 20, 22}};
        singleton.selected = {1};
        add("IM-06", make_im06_diagnostic(singleton));
        ImpulseDiagnosticInput joint = in;
        joint.parameters.singleton_record = false;
        joint.records = {{0, 20, 22}, {0, 23, 25}};
        joint.selected = {1, 1};
        add("IM-07", make_im07_diagnostic(joint));
        add("IM-08", make_im08_diagnostic(in));
        ImpulseDiagnosticInput score = in;
        for (std::size_t i = 9; i < 16; ++i) score.after[0][i] += 0.001;
        add("IM-09", make_im09_diagnostic(score));
        ImpulseDiagnosticInput aug = in;
        aug.ls_rows = 6;
        aug.ls_matrix = {1, 0, 0, 1, 1, 1, 1, -1, 2, 1, 0.5, 0.25};
        aug.ls_rhs = {1.0, 2.0, 3.0, 0.0, 5.0, 1.25};
        add("IM-10", make_im10_diagnostic(aug));
    }
    // ---- AH-03R recovery 4 ----
    {
        Dc10DiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 8; in.end = 72;
        in.pcm = make_mono(128, 0.1);
        in.after = in.pcm;
        for (std::size_t i = in.first; i < in.end; ++i) in.after[0][i] += 0.025;
        in.fs = 48000; in.zero_bias_supplied_premise = true;
        in.limits = {{1.0, 1.0, 1.0}};
        {
            dspi::DcReferenceExactSum bias_sum;
            check(bias_sum.add(-0.1, 1), "bias endpoint exact sum");
            const auto numerator = bias_sum.sum_units();
            in.bias = {dspi::DcStudyBias{
                dspi::DcReferenceBiasEndpoint{numerator, 1},
                dspi::DcReferenceBiasEndpoint{numerator, 1}}};
        }
        in.route = dspi::DcStudyReviewRoute::explicit_intent;
        in.review = {true, true, true, true, true, true, true, true,
            true, true, false, false, {dspi::DcStudyGate::pass, dspi::DcStudyGate::pass,
             dspi::DcStudyGate::pass, dspi::DcStudyGate::pass, dspi::DcStudyGate::pass,
             dspi::DcStudyGate::pass}, dspi::DcStudyRisk::low, 0};
        in.selection = {dspi::DcStudySelectionStatus::no_certified_benefit, {}, false};
        in.full_tap_premise = true;
        in.stage = {true, true, true, true, true, dspi::DcStudyDecision::accept};
        add("DC-10", make_dc10_diagnostic(in));

        Dc11DiagnosticInput p;
        p.owner = kOwner; p.instance = kInstance; p.revision = kRevision;
        p.channel_count = 1; p.channel = 0; p.first = 8; p.end = 72;
        p.pcm = make_mono(128, 0.2);
        p.after = p.pcm;
        for (std::size_t i = p.first; i < p.end; ++i) p.after[0][i] += 0.025;
        p.fs = 48000; p.zero_bias_supplied_premise = true;
        p.limits = {{1.0, 1.0, 1.0}};
        {
            dspi::DcReferenceExactSum bias_sum;
            check(bias_sum.add(-0.1, 1), "bias endpoint exact sum");
            const auto numerator = bias_sum.sum_units();
            p.bias = {dspi::DcStudyBias{
                dspi::DcReferenceBiasEndpoint{numerator, 1},
                dspi::DcReferenceBiasEndpoint{numerator, 1}}};
        }
        p.independent_exact_limits = true;
        p.route = dspi::DcStudyReviewRoute::explicit_intent;
        p.review = {true, true, true, true, true, true, true, true,
            true, true, false, false, {dspi::DcStudyGate::pass, dspi::DcStudyGate::pass,
             dspi::DcStudyGate::pass, dspi::DcStudyGate::pass, dspi::DcStudyGate::pass,
             dspi::DcStudyGate::pass}, dspi::DcStudyRisk::low, 0};
        p.selection = {dspi::DcStudySelectionStatus::no_certified_benefit, {}, false};
        p.common_gain = 0.5;
        p.sample_cap = 65536;
        add("DC-11", make_dc11_diagnostic(p));

        Cl08DiagnosticInput c;
        c.owner = kOwner; c.instance = kInstance; c.revision = kRevision;
        c.channel_count = 1; c.channel = 0; c.first = 4; c.end = 12;
        c.pcm = Planes{std::vector<double>(32, 0.5)};
        c.fs = 48000;
        c.polarity = rgsml::dsp::DeclipH10Polarity::positive;
        c.latent = std::vector<dspi::DeclipEvidenceInterval>(8, {0.6, 1.4});
        c.observed_radii = std::vector<double>(8, 0.0);
        c.rail = {0.1, 2.0};
        c.evidence_premises = {dspi::DeclipEvidenceGate::pass,
            dspi::DeclipEvidenceGate::pass, dspi::DeclipEvidenceGate::pass,
            dspi::DeclipEvidenceGate::pass, dspi::DeclipEvidenceGate::pass};
        c.prerequisite = {{{dspi::DeclipEvidenceGate::pass, dspi::DeclipEvidenceGate::pass,
            dspi::DeclipEvidenceGate::pass, dspi::DeclipEvidenceGate::pass,
            dspi::DeclipEvidenceGate::pass, dspi::DeclipEvidenceGate::pass}},
            false, false, dspi::DeclipEvidenceGate::pass, dspi::DeclipEvidenceGate::pass,
            dspi::DeclipEvidenceGate::pass, dspi::DeclipEvidenceGate::pass,
            dspi::DeclipEvidenceGate::pass};
        c.region_cap = 64; c.tap_sample_cap = 1024;
        add("CL-08", make_cl08_diagnostic(c));

        Cl16DiagnosticInput b;
        b.owner = kOwner; b.instance = kInstance; b.revision = kRevision;
        b.channel_count = 1; b.channel = 0; b.first = 0; b.end = 16;
        b.has_materialized_budget = false;
        b.rational_ms_numerator = 3; b.rational_ms_denominator = 2;
        b.fs = 48000;
        add("CL-16", make_cl16_diagnostic(b));
    }
    // ---- AH-03R explicit contextual 11 ----
    for (const char* id : kContextualBindingIds) {
        add(id, make_contextual_diagnostic(id, kOwner, kInstance, kRevision,
            2, 0, 0, 256));
    }
    return out;
}

void validate_all_and_negatives(const std::map<std::string, InsightSnapshot>& positives) {
    std::set<std::string> implementable;
    for (const auto& entry : kSchemas)
        if (entry.classification == SchemaClassification::implementable)
            implementable.insert(entry.id);
    check_eq_id(std::to_string(positives.size()), "75", "75 total native/contextual positive snapshots");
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
        auto bad = snapshot; bad.parameters.pop_back();
        check(validate_snapshot(bad) == "missing_parameters", (id + " missing param refused").c_str());
        bad = snapshot; bad.parameters.front().unit = ParameterUnit::bits;
        check(validate_snapshot(bad) == "parameter_unit_mismatch", (id + " wrong unit refused").c_str());
        bad = snapshot; bad.parameters.front().value = std::numeric_limits<double>::quiet_NaN();
        check(validate_snapshot(bad) == "invalid_parameter", (id + " NaN refused").c_str());
        bad = snapshot; bad.parameters.front().channel = "X";
        check(validate_snapshot(bad) == "invalid_channel", (id + " bad channel refused").c_str());
        bad = snapshot; bad.interval->end = bad.interval->first;
        check(validate_snapshot(bad) == "invalid_interval", (id + " interval refused").c_str());
        bad = snapshot; bad.owner = {0, 1};
        check(validate_snapshot(bad) == "invalid_owner", (id + " owner refused").c_str());
        bad = snapshot; bad.state = InsightState::applied; bad.repair_applied = true;
        check(validate_snapshot(bad) == "applied_requires_committed_receipt",
            (id + " forged applied refused").c_str());
        bad = snapshot; bad.repair_applied = true;
        check(validate_snapshot(bad) == "repair_state_mismatch",
            (id + " forged repair refused").c_str());
        auto stale = snapshot; stale.stale = true;
        check(!is_live(stale), (id + " stale not live").c_str());
        InsightSelection selection;
        check(selection.select(snapshot), (id + " select").c_str());
        auto forgedOther = snapshot; forgedOther.owner = {99, 99}; forgedOther.revision++;
        check(!selection.update(forgedOther), (id + " foreign owner update refused").c_str());
        std::optional<InsightSnapshot> current;
        check(selection.current(current) && current && current->schema_id == id,
            (id + " current preserved").c_str());
        selection.revoke(snapshot.owner);
        check(!selection.current(current) && selection.revoked(), (id + " revoked").c_str());
    }
    // Recovery (4) and contextual (11) carriers: positive, negatives and
    // refusal of applied/parameters/state forgery.
    for (const char* id : {"DC-10", "DC-11", "CL-08", "CL-16"}) {
        const auto it = positives.find(id);
        check(it != positives.end(), (std::string(id) + " recovery present").c_str());
        if (it == positives.end()) continue;
        const auto& s = it->second;
        check(recovery_binding(id) != nullptr, (std::string(id) + " recovery binding").c_str());
        check(validate_snapshot(s).empty() && is_live(s), (std::string(id) + " recovery validates").c_str());
        check(!s.repair_applied && s.state != InsightState::applied,
            (std::string(id) + " recovery not applied").c_str());
        auto bad = s; bad.parameters.pop_back();
        check(validate_snapshot(bad) == "missing_parameters", (std::string(id) + " missing param").c_str());
        bad = s; bad.parameters.front().unit = ParameterUnit::hertz;
        check(validate_snapshot(bad) == "parameter_unit_mismatch", (std::string(id) + " wrong unit").c_str());
        bad = s; bad.parameters.front().value = std::numeric_limits<double>::quiet_NaN();
        check(validate_snapshot(bad) == "invalid_parameter", (std::string(id) + " NaN").c_str());
        bad = s; bad.parameters.front().channel = "X";
        check(validate_snapshot(bad) == "invalid_channel", (std::string(id) + " channel").c_str());
        bad = s; bad.interval->end = bad.interval->first;
        check(validate_snapshot(bad) == "invalid_interval", (std::string(id) + " interval").c_str());
        bad = s; bad.owner = {0, 1};
        check(validate_snapshot(bad) == "invalid_owner", (std::string(id) + " owner").c_str());
        bad = s; bad.state = InsightState::applied; bad.repair_applied = true;
        check(validate_snapshot(bad) == "applied_requires_committed_receipt",
            (std::string(id) + " forged applied").c_str());
        bad = s; bad.repair_applied = true;
        check(validate_snapshot(bad) == "repair_state_mismatch", (std::string(id) + " forged repair").c_str());
        auto stale = s; stale.stale = true;
        check(!is_live(stale), (std::string(id) + " stale").c_str());
        check(summarize_snapshot(s).diagram_asset == id, (std::string(id) + " asset").c_str());
    }
    for (const char* id : kContextualBindingIds) {
        const auto it = positives.find(id);
        check(it != positives.end(), (std::string(id) + " contextual present").c_str());
        if (it == positives.end()) continue;
        const auto& s = it->second;
        check(contextual_binding(id), (std::string(id) + " contextual binding").c_str());
        check(validate_snapshot(s).empty() && is_live(s), (std::string(id) + " contextual validates").c_str());
        check(s.state == InsightState::contextual && !s.repair_applied && s.parameters.empty(),
            (std::string(id) + " context only/no values").c_str());
        check(summarize_snapshot(s).diagram_asset == id, (std::string(id) + " context asset").c_str());
        auto bad = s; bad.parameters.push_back({"invented", "C", 1.0, ParameterUnit::count, true});
        check(validate_snapshot(bad) == "context_parameters_not_applicable",
            (std::string(id) + " invented context parameter refused").c_str());
        bad = s; bad.state = InsightState::applied; bad.repair_applied = true;
        check(validate_snapshot(bad) == "contextual_state_mismatch",
            (std::string(id) + " applied context refused").c_str());
        bad = s; bad.owner = {0, 1};
        check(validate_snapshot(bad) == "invalid_owner", (std::string(id) + " context owner").c_str());
        bad = s; bad.interval->end = bad.interval->first;
        check(validate_snapshot(bad) == "invalid_interval", (std::string(id) + " context interval").c_str());
        auto stale = s; stale.stale = true;
        check(!is_live(stale), (std::string(id) + " context stale").c_str());
    }
}

// Independent expected-value checks (F2): values are derived from the fixture
// arithmetic above and from the published schema formulas, not by merely
// asking the builder for a carrier.
void independent_expected_checks(const std::map<std::string, InsightSnapshot>& p) {
    auto get = [&](const char* id) -> const InsightSnapshot& {
        const auto it = p.find(id);
        if (it == p.end()) {
            static const InsightSnapshot missing{};
            check(false, (std::string("independent expected carrier missing: ") + id).c_str());
            return missing;
        }
        return it->second;
    };
    // DC-04/05/06 exact mean 0.125.
    {
        double sum = 0.0;
        for (std::size_t i = 8; i < 72; ++i)
            sum += 0.1 + 0.25 * std::sin(6.283185307179586 * 440.0 *
                static_cast<double>(i) / 48000.0) + 0.01 * static_cast<double>(i % 7);
        check(near(param_value(get("DC-04"), "mean_fs"), sum / 64.0, 1e-11),
            "DC-04 independent mean");
    }
    check(param_value(get("DC-04"), "sample_count") == 64.0, "DC-04 support count");
    check(near(param_value(get("DC-05"), "bias_lower"), 0.115, 1e-12) &&
        near(param_value(get("DC-05"), "bias_upper"), 0.135, 1e-12),
        "DC-05 independent residual bounds");
    check(param_value(get("DC-06"), "zero_compatible") == 0.0, "DC-06 conditional_nonzero");
    check(param_value(get("DC-07"), "grid_plans") == 1.0 &&
        param_value(get("DC-07"), "scope_samples") == 64.0, "DC-07 independent grid/count");
    check(near(param_value(get("DC-08"), "delta_lower"), 64.0 * 0.01 * 0.01, 1e-12) &&
        near(param_value(get("DC-08"), "delta_upper"), 64.0 * 0.01 * 0.01, 1e-12),
        "DC-08 independent squared-error delta");
    check(near(param_value(get("DC-09"), "edit_peak"), 0.01, 1e-15) &&
        near(param_value(get("DC-09"), "edit_mean_square"), 0.01 * 0.01, 1e-18),
        "DC-09 independent peak/mean-square (not sum)");
    // DH-02..DH-18 independent values.
    check(near(param_value(get("DH-02"), "probe_frequency"), 50.0) &&
        near(param_value(get("DH-02"), "probe_amplitude"), 1.0), "DH-02 independent strict peak");
    check(near(param_value(get("DH-03"), "interval_low_hz"), 45.0) &&
        near(param_value(get("DH-03"), "interval_high_hz"), 55.0), "DH-03 independent harmonic interval");
    check(near(param_value(get("DH-04"), "center_hz"), 1000.0) &&
        near(param_value(get("DH-04"), "q_factor"), 20.0) &&
        near(param_value(get("DH-04"), "depth_db"), -12.0), "DH-04 explicit shape parameters");
    check(param_value(get("DH-05"), "section_count") == 1.0 &&
        param_value(get("DH-05"), "plan_count") == 1.0, "DH-05 independent plan counts");
    check(param_value(get("DH-06"), "routing_code") ==
        static_cast<double>(static_cast<int>(rgsml::dsp::EqRouting::LEFT)) &&
        param_value(get("DH-06"), "channels") == 2.0, "DH-06 exact routing/channels");
    check(param_value(get("DH-07"), "region_begin") == 4.0 &&
        param_value(get("DH-07"), "region_end") == 508.0 &&
        param_value(get("DH-07"), "ramp_frames") == 4.0, "DH-07 explicit T1 geometry");
    check(near(param_value(get("DH-08"), "epsilon_upper"), 1.0 / 3.0, 1e-12) &&
        near(param_value(get("DH-08"), "score_lower"), 2.6, 1e-12),
        "DH-08 independent QO bound arithmetic");
    check(param_value(get("DH-09"), "series_profiles") == 1.0 &&
        param_value(get("DH-09"), "alternative_sets") == 1.0, "DH-09 independent finite search");
    check(near(param_value(get("DH-10"), "transfer_energy"), 0.1 * 0.2 + 0.3, 1e-12) &&
        param_value(get("DH-10"), "transfer_upper") >= 0.1 * 0.2 + 0.3,
        "DH-10 independent transfer formula");
    check(param_value(get("DH-11"), "alternative_sets") == 3.0 &&
        near(param_value(get("DH-11"), "band_low_hz"), 45.0) &&
        near(param_value(get("DH-11"), "band_high_hz"), 55.0), "DH-11 independent disjoint sets");
    check(param_value(get("DH-12"), "plan_count") >= 1.0 &&
        param_value(get("DH-12"), "line_centre_hz") >= 90.0 &&
        param_value(get("DH-12"), "line_centre_hz") <= 110.0, "DH-12 real materialized centre");
    check(near(param_value(get("DH-13"), "window_peak"), 0.002, 1e-15) &&
        near(param_value(get("DH-13"), "window_mean_square"), 0.002 * 0.002, 1e-18),
        "DH-13 independent mean-square denominator");
    check(param_value(get("DH-14"), "bank_count") == 5.0 &&
        param_value(get("DH-14"), "ordinal_count") == 5.0, "DH-14 independent bank count");
    check(near(param_value(get("DH-15"), "winner_upper"), -4.0) &&
        param_value(get("DH-15"), "pruned_count") == 0.0, "DH-15 explicit candidate study");
    check(param_value(get("DH-16"), "cap_work_units") == 200416.0 &&
        param_value(get("DH-16"), "used_work_units") > 0.0, "DH-16 independent budget sums");
    check(param_value(get("DH-17"), "kernel_sections") == 1.0 &&
        param_value(get("DH-17"), "kernel_output_peak") > 0.0, "DH-17 measured kernel peak");
    check(param_value(get("DH-18"), "crop_frames") == 16.0 &&
        param_value(get("DH-18"), "full_origin_frames") == 512.0 &&
        param_value(get("DH-18"), "exact_match") == 1.0, "DH-18 exact crop");
    // CL-02..CL-15.
    check(param_value(get("CL-02"), "context_frames") == 128.0 &&
        param_value(get("CL-02"), "region_begin") == 64.0 &&
        param_value(get("CL-02"), "region_end") == 72.0, "CL-02 independent flank geometry");
    check(param_value(get("CL-03"), "prediction_frames") == 4.0 &&
        param_value(get("CL-03"), "coefficient_count") >= 1.0, "CL-03 explicit Burg model");
    check(param_value(get("CL-04"), "fusion_samples") == 8.0 &&
        param_value(get("CL-04"), "fusion_peak") > 0.0, "CL-04 fusion samples");
    check(param_value(get("CL-05"), "prediction_frames") == 4.0 &&
        param_value(get("CL-05"), "guard_peak_pass") == 1.0, "CL-05 safe Hermite stage");
    {
        double blended_peak = 0.0;
        const Planes pcm = make_mono(256, 0.4);
        Planes after = pcm;
        for (std::size_t i = 64; i < 72; ++i) after[0][i] += 0.003;
        for (std::size_t i = 64; i < 72; ++i)
            blended_peak = std::max(blended_peak,
                std::abs(0.5 * pcm[0][i] + 0.5 * after[0][i]));
        check(near(param_value(get("CL-06"), "amount_percent"), 50.0) &&
            near(param_value(get("CL-06"), "blended_peak"), blended_peak, 1e-15),
            "CL-06 independent blend peak");
    }
    check(param_value(get("CL-07"), "envelope_low") <= param_value(get("CL-07"), "envelope_high"),
        "CL-07 ordered envelope");
    check(near(param_value(get("CL-09"), "actual_peak"), 0.003, 1e-15) &&
        near(param_value(get("CL-09"), "global_peak"), 0.003, 1e-15) &&
        param_value(get("CL-09"), "impact_pass") == 1.0, "CL-09 independent edit delta");
    check(param_value(get("CL-10"), "centered_order") == 3.0 &&
        param_value(get("CL-10"), "reflection_count") == 2.0, "CL-10 explicit Burg counts");
    check(param_value(get("CL-11"), "peak_pass") == 1.0 &&
        param_value(get("CL-11"), "prediction_peak") > 0.0, "CL-11 raw guard");
    check(param_value(get("CL-12"), "prediction_frames") == 4.0 &&
        param_value(get("CL-12"), "missing_endpoint") == 0.0, "CL-12 Hermite present endpoints");
    check(param_value(get("CL-13"), "hermite_peak") > 0.0 &&
        param_value(get("CL-13"), "energy_pass") == 1.0, "CL-13 Hermite guard");
    check(param_value(get("CL-14"), "forced_samples") >= 0.0 &&
        param_value(get("CL-14"), "forced_samples") <= 8.0 &&
        param_value(get("CL-14"), "rail_lower") <= param_value(get("CL-14"), "rail_upper"),
        "CL-14 conditional rail evidence");
    check(near(param_value(get("CL-15"), "global_edit_peak"), 0.003, 1e-15) &&
        param_value(get("CL-15"), "component_count") == 1.0, "CL-15 component impact");
    // NO-01..NO-15.
    check(param_value(get("NO-01"), "window_frames") == 64.0 &&
        param_value(get("NO-01"), "hop_frames") == 16.0, "NO-01 canonical grid");
    check(param_value(get("NO-02"), "planned_profiles") == 13.0 &&
        param_value(get("NO-02"), "planned_bins") == 429.0, "NO-02 bounded plan counts");
    check(param_value(get("NO-03"), "profile_bins") == 33.0, "NO-03 pooled bins");
    {
        const double e = 1.0, pr = 0.5, gmin = 0.1;
        const double expected = pr >= e ? gmin : std::max(gmin, 1.0 - pr / e);
        check(near(param_value(get("NO-04"), "amplitude_gain"), expected) &&
            param_value(get("NO-04"), "bin_energy") == 1.0, "NO-04 independent real gain");
    }
    {
        const double f = 1000.0, lo = 500.0, hi = 4000.0;
        const double expected = (1.0 - std::cos(std::numbers::pi * ((f - lo) / (hi - lo)))) / 2.0;
        check(near(param_value(get("NO-05"), "cosine_weight"), expected, 1e-12),
            "NO-05 independent cosine weight");
    }
    check(param_value(get("NO-06"), "crop_samples") == 256.0 &&
        param_value(get("NO-06"), "changed_samples") > 0.0, "NO-06 measured changed samples");
    check(near(param_value(get("NO-07"), "energy_lower"), 0.45 * 0.45, 1e-12) &&
        near(param_value(get("NO-07"), "energy_upper"), 1.55 * 1.55, 1e-12),
        "NO-07 independent NB2 interval");
    check(param_value(get("NO-08"), "transfer_lower") >= 0.0 &&
        param_value(get("NO-08"), "transfer_upper") >= param_value(get("NO-08"), "transfer_lower"),
        "NO-08 ordered transfer interval");
    check(param_value(get("NO-09"), "candidate_count") == 13.0 &&
        param_value(get("NO-09"), "alpha") == 0.5, "NO-09 explicit candidate grid");
    check(param_value(get("NO-10"), "score_lower") <= param_value(get("NO-10"), "score_upper"),
        "NO-10 ordered temporal score");
    check(param_value(get("NO-11"), "receipt_count") == 1.0,
        "NO-11 explicit NS2 receipt");
    check(param_value(get("NO-12"), "window_count") == 1.0,
        "NO-12 explicit scale window count");
    check(param_value(get("NO-13"), "mid_energy") >= 0.0 &&
        param_value(get("NO-13"), "side_energy") >= 0.0, "NO-13 nonnegative M/S proxy");
    check(param_value(get("NO-14"), "canonical_hop") == 16.0 &&
        param_value(get("NO-14"), "last_grid_index") == 15.0, "NO-14 canonical jH grid");
    check(param_value(get("NO-15"), "neutral_identity") == 1.0 &&
        param_value(get("NO-15"), "neutral_samples") == 256.0, "NO-15 neutral bit identity");
    // IM-02..IM-10.
    check(param_value(get("IM-02"), "hypotheses") == 13.0 &&
        param_value(get("IM-02"), "alternative_plans") >= 1.0, "IM-02 independent hypothesis count");
    check(param_value(get("IM-03"), "protected_overlap") >= 0.0 &&
        param_value(get("IM-03"), "eligible_count") >= 0.0, "IM-03 explicit protected flags");
    check(param_value(get("IM-04"), "coefficient_count") == 2.0 &&
        near(param_value(get("IM-04"), "rcond"), 1e-10), "IM-04 explicit LS columns");
    check(param_value(get("IM-05"), "component_count") == 1.0 &&
        param_value(get("IM-05"), "component_span") == 2.0, "IM-05 dependency span");
    check(param_value(get("IM-06"), "singleton_components") == 1.0 &&
        param_value(get("IM-06"), "changed_samples") > 0.0, "IM-06 singleton residual solve");
    check(param_value(get("IM-07"), "selected_samples") == 4.0 &&
        param_value(get("IM-07"), "outside_preserved") == 1.0, "IM-07 selected/outside preservation");
    check(param_value(get("IM-08"), "hypothesis_sets") >= 1.0 &&
        param_value(get("IM-08"), "expanded_plans") >= 1.0, "IM-08 finite disjoint alternatives");
    check(param_value(get("IM-09"), "score_denominator") >= 1.0 &&
        param_value(get("IM-09"), "score_lower") <= param_value(get("IM-09"), "score_upper"),
        "IM-09 ordered exact score interval");
    check(param_value(get("IM-10"), "augmented_rows") == 6.0 &&
        param_value(get("IM-10"), "coefficient_count") == 2.0, "IM-10 explicit augmented rows");
    // Recovery carrier expected encodings.
    check(param_value(get("DC-10"), "route_code") ==
        static_cast<double>(static_cast<int>(dspi::DcStudyReviewRoute::explicit_intent)) &&
        param_value(get("DC-10"), "review_state_code") ==
        static_cast<double>(static_cast<int>(dspi::DcStudyReviewState::review_required)),
        "DC-10 explicit route predicate");
    check(param_value(get("DC-11"), "common_gain") == 0.5 &&
        param_value(get("DC-11"), "crop_frames") > 0.0, "DC-11 explicit A/B common gain");
    check(param_value(get("CL-08"), "context_status") ==
        static_cast<double>(static_cast<int>(dspi::DeclipPrerequisiteStatus::conditional_prerequisites_met)) &&
        param_value(get("CL-08"), "full_strict") == 1.0, "CL-08 prerequisite predicate");
    check(param_value(get("CL-16"), "effective_frames") == 72.0 &&
        param_value(get("CL-16"), "rational_floor") == 1.0,
        "CL-16 independent checked floor 48000*3/(1000*2)=72? fixture 3/2 ms");
}

// Extra F2 independent tests: DC-09 different lengths/same amplitude, zero,
// nonfinite, overflow, internal scope boundaries; DH-13 denominator.
void dc09_and_dh13_independent_contracts() {
    auto dc09 = [](std::size_t n, std::size_t begin, std::size_t end, double delta) {
        DcDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = begin; in.end = end;
        in.pcm = Planes{std::vector<double>(n, 0.25)};
        in.after = in.pcm;
        for (std::size_t i = begin; i < end; ++i) in.after[0][i] += delta;
        in.fs = 48000; in.zero_bias_supplied_premise = true;
        in.limits = {1.0, 1.0, 1.0};
        in.residual_lower = -0.001; in.residual_upper = 0.001;
        in.bias_premises = {true, true, true, true};
        in.offset_grid = {{0.0}};
        return make_dc09_diagnostic(in);
    };
    const auto n8 = dc09(32, 4, 12, 0.125);
    const auto n16 = dc09(48, 8, 24, 0.125);
    check(n8 && n16, "DC-09 different lengths same amplitude built");
    if (n8 && n16) {
        // mean square = (count * 0.125^2) / count = 0.015625 both lengths.
        check(near(param_value(*n8, "edit_mean_square"), 0.015625, 1e-18) &&
            near(param_value(*n16, "edit_mean_square"), 0.015625, 1e-18),
            "DC-09 mean square independent of length");
        check(near(param_value(*n8, "edit_peak"), 0.125) &&
            near(param_value(*n16, "edit_peak"), 0.125), "DC-09 peak exact");
        check(near(param_value(*n8, "edit_mean_square"),
            param_value(*n8, "edit_peak") * param_value(*n8, "edit_peak"), 1e-18),
            "DC-09 mean square equals peak squared for constant edit");
    }
    // Internal boundary / outside-scope change is refused by the actual pair
    // primitive (outside scope must remain bit-identical).
    {
        DcDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 4; in.end = 12;
        in.pcm = Planes{std::vector<double>(32, 0.25)};
        in.after = in.pcm;
        in.after[0][20] = 0.5;
        in.fs = 48000; in.zero_bias_supplied_premise = true;
        in.limits = {1.0, 1.0, 1.0};
        check(!make_dc09_diagnostic(in).has_value(), "DC-09 outside-scope edit refused");
    }
    // Zero edit -> exact zero peak/MSE (no fake nonzero).
    const auto zero = dc09(32, 4, 12, 0.0);
    check(zero && param_value(*zero, "edit_peak") == 0.0 &&
        param_value(*zero, "edit_mean_square") == 0.0, "DC-09 zero edit exact zero");
    // Nonfinite refusal and overflow (squared value beyond finite binary64).
    {
        DcDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 4; in.end = 12;
        in.pcm = Planes{std::vector<double>(32, 0.25)};
        in.after = in.pcm; in.after[0][5] = std::numeric_limits<double>::quiet_NaN();
        in.fs = 48000; in.zero_bias_supplied_premise = true;
        in.limits = {1.0, 1.0, 1.0};
        check(!make_dc09_diagnostic(in).has_value(), "DC-09 NaN refused");
        in.after[0][5] = std::numeric_limits<double>::infinity();
        check(!make_dc09_diagnostic(in).has_value(), "DC-09 Inf refused");
    }
    {
        DcDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 0; in.end = 2;
        in.pcm = Planes{std::vector<double>(4, 0.0)};
        in.after = in.pcm;
        in.pcm[0][0] = -1.0e308; in.after[0][0] = 1.0e308;
        in.pcm[0][1] = -1.0e308; in.after[0][1] = 1.0e308;
        in.fs = 48000; in.zero_bias_supplied_premise = true;
        in.limits = {1.0, 1.0, 1.0};
        check(!make_dc09_diagnostic(in).has_value(), "DC-09 finite overflow refused");
    }
    // DH-13 mean-square denominator check: constant .125 delta over 4-sample
    // window must report .015625, not raw sum .0625.
    {
        DehumDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 0; in.end = 8;
        in.pcm = Planes{std::vector<double>(8, 0.25)};
        in.after = in.pcm;
        for (std::size_t i = 0; i < 4; ++i) in.after[0][i] += 0.125;
        in.fs = 48000;
        in.impact_scales = {{4, 4, 1.0, 1.0}};
        in.global_peak_limit = 1.0; in.window_cap = 8; in.sample_cap = 1000;
        const auto s = make_dh13_diagnostic(in);
        check(s.has_value(), "DH-13 denominator fixture built");
        if (s) {
            check(near(param_value(*s, "window_peak"), 0.125) &&
                near(param_value(*s, "window_mean_square"), 0.015625, 1e-18),
                "DH-13 mean square divided by actual window length");
        }
    }
}

void recovery_and_context_contracts(const std::map<std::string, InsightSnapshot>& p) {
    (void)p;
    // Parameter/premise negative tests: missing/false premises refuse instead
    // of forcing a true flag.
    {
        DcDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 8; in.end = 72;
        in.pcm = make_mono(128, 0.1); in.after = in.pcm;
        in.fs = 48000;
        in.residual_lower = -0.01; in.residual_upper = 0.01;
        check(!make_dc05_diagnostic(in).has_value(), "DC-05 missing premise refused");
        in.bias_premises = {true, false, true, true};
        check(!make_dc05_diagnostic(in).has_value(), "DC-05 false premise refused");
        in.offset_grid = {};
        check(!make_dc07_diagnostic(in).has_value(), "DC-07 missing offset grid refused");
        in.zero_bias_supplied_premise = false;
        check(!make_dc08_diagnostic(in).has_value(), "DC-08 missing zero-bias premise refused");
    }
    {
        DehumDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 0; in.end = 64;
        in.pcm = make_mono(128); in.after = in.pcm; in.fs = 48000;
        in.probes = {45, 50, 55}; in.amplitudes = {0.1, 1.0, 0.2};
        check(!make_dh02_diagnostic(in).has_value(), "DH-02 missing explicit radii refused");
        in.radii = {0.01, 0.01, 0.01};
        in.qo_transfer_premises_ok = false; in.qo_score_premises_ok = false;
        check(!make_dh08_diagnostic(in).has_value(), "DH-08 missing premises refused");
        in.transfer_premises_ok = false;
        check(!make_dh10_diagnostic(in).has_value(), "DH-10 missing premises refused");
        in.qo_search_premises_ok = false;
        check(!make_dh15_diagnostic(in).has_value(), "DH-15 missing premises refused");
    }
    {
        DeclipDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 64; in.end = 72;
        in.pcm = make_mono(256, 0.4); in.after = in.pcm; in.fs = 48000;
        check(!make_cl03_diagnostic(in).has_value(), "CL-03 missing context refused");
        check(!make_cl04_diagnostic(in).has_value(), "CL-04 missing context refused");
        check(!make_cl05_diagnostic(in).has_value(), "CL-05 missing context refused");
        in.evidence_rows.clear(); in.region_cap = 4096;
        check(!make_cl14_diagnostic(in).has_value(), "CL-14 missing explicit evidence refused");
        in.latent_bounds.clear(); in.postfit_scope = {{64, 72}};
        in.postfit_limits = {4, 4, 4}; in.tap_sample_cap = 1000; in.component_cap = 8;
        check(!make_cl09_diagnostic(in).has_value(), "CL-09 missing latent bounds refused");
        // CL-12 missing endpoint is explicit flag 1 with 0 prediction frames.
        in.repair_length = 4; in.peak_ratio = 4; in.energy_ratio = 16;
        const auto missing = make_cl12_diagnostic(in);
        check(missing && param_value(*missing, "missing_endpoint") == 1.0 &&
            param_value(*missing, "prediction_frames") == 0.0,
            "CL-12 missing endpoint explicit, no fabricated prediction");
    }
    {
        NoiseDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 0; in.end = 64;
        in.pcm = make_mono(64); in.after = in.pcm; in.fs = 48000; in.window = 64;
        in.norm_lower = 0.5; in.norm_upper = 1.5; in.contamination = 0.05;
        in.gain_lower = 0.5; in.gain_upper = 1.5; in.residual = 0.05;
        check(!make_no07_diagnostic(in).has_value(), "NO-07 unjustified premise refused");
        check(!make_no08_diagnostic(in).has_value(), "NO-08 unjustified premise refused");
        in.norm_premise_justified = true; in.transfer_premise_justified = false;
        check(!make_no08_diagnostic(in).has_value(), "NO-08 false transfer premise refused");
        in.block_centers_justified = false; in.k = 8;
        check(!make_no10_diagnostic(in).has_value(), "NO-10 unjustified centers refused");
    }
    {
        ImpulseDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 0; in.end = 64;
        in.pcm = make_mono(64, 0.1); in.after = in.pcm; in.fs = 48000;
        in.ls_rows = 5; in.ls_columns = 2; in.ls_matrix = {1,0,0,1,1,1,1,-1,2,1};
        in.ls_rhs = {1,2,3,0,5}; in.ls_rcond = 1e-10; in.ls_sweep_budget = 64;
        in.first = 0; in.end = 64;
        check(make_im04_diagnostic(in).has_value(), "IM-04 explicit matrix accepted");
        in.ls_matrix.clear();
        check(!make_im04_diagnostic(in).has_value(), "IM-04 missing matrix refused");
        in.fs = 48000; in.support_begin = 8; in.support_end = 16;
        in.crop_begin = 0; in.crop_end = 64;
        check(!make_im06_diagnostic(in).has_value(), "IM-06 missing records refused");
        check(!make_im09_diagnostic(in).has_value(), "IM-09 missing anchor premises refused");
    }
    // Recovery premise/overflow negatives.
    {
        Dc10DiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 8; in.end = 72;
        in.pcm = make_mono(128, 0.1); in.after = in.pcm; in.fs = 48000;
        in.zero_bias_supplied_premise = false; in.limits = {{1,1,1}};
        check(!make_dc10_diagnostic(in).has_value(), "DC-10 missing bias premise refused");
        in.zero_bias_supplied_premise = true;
        in.route = dspi::DcStudyReviewRoute::explicit_intent;
        in.review = {false, true, true, true, true, true, true, true,
            true, true, false, false, {dspi::DcStudyGate::pass, dspi::DcStudyGate::pass,
             dspi::DcStudyGate::pass, dspi::DcStudyGate::pass, dspi::DcStudyGate::pass,
             dspi::DcStudyGate::pass}, dspi::DcStudyRisk::low, 0};
        in.selection = {dspi::DcStudySelectionStatus::invalid, {}, false};
        in.full_tap_premise = true;
        in.stage = {true, true, true, true, true, dspi::DcStudyDecision::accept};
        const auto s = make_dc10_diagnostic(in);
        check(s && param_value(*s, "review_state_code") ==
            static_cast<double>(static_cast<int>(dspi::DcStudyReviewState::withhold)) &&
            param_value(*s, "stage_predicate") == 0.0, "DC-10 incomplete premise withholds");
    }
    {
        Cl16DiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 0; in.end = 16;
        in.has_materialized_budget = false; in.rational_ms_numerator = 1;
        in.rational_ms_denominator = 0; in.fs = 48000;
        check(!make_cl16_diagnostic(in).has_value(), "CL-16 zero denominator refused");
        in.rational_ms_denominator = 1;
        in.rational_ms_numerator = (std::numeric_limits<std::uint64_t>::max)();
        check(!make_cl16_diagnostic(in).has_value(), "CL-16 rational overflow refused");
        in.rational_ms_numerator = 20; in.rational_ms_denominator = 1; in.fs = 1000;
        const auto exact = make_cl16_diagnostic(in);
        check(exact && param_value(*exact, "effective_frames") == 20.0 &&
            param_value(*exact, "materialized") == 0.0 &&
            param_value(*exact, "rational_floor") == 1.0, "CL-16 exact 20ms*1kHz=20 frames");
        in.has_materialized_budget = true; in.materialized_frames = 7;
        in.rational_ms_numerator = 20; in.fs = 1000;
        const auto mat = make_cl16_diagnostic(in);
        check(mat && param_value(*mat, "effective_frames") == 7.0 &&
            param_value(*mat, "materialized") == 1.0 &&
            param_value(*mat, "rational_floor") == 0.0,
            "CL-16 materialized integer frames take precedence");
        in.has_materialized_budget = true; in.materialized_frames = 0;
        check(!make_cl16_diagnostic(in).has_value(), "CL-16 zero materialized refused");
        in.has_materialized_budget = false; in.rational_ms_numerator = 1;
        in.rational_ms_denominator = 1000000; in.fs = 1;
        const auto zero_frames = make_cl16_diagnostic(in);
        check(zero_frames && param_value(*zero_frames, "effective_frames") == 0.0,
            "CL-16 tiny budget floors to zero (no minimum-one rule)");
    }
    // Contextual negatives: unknown schema refused, stale not live, no params.
    check(!make_contextual_diagnostic("CA-99", kOwner, kInstance, kRevision,
        1, 0, 0, 16).has_value(), "unknown contextual schema refused");
    check(!make_contextual_diagnostic("DC-03", {0, 1}, kInstance, kRevision,
        1, 0, 0, 16).has_value(), "contextual zero owner refused");
    check(!make_contextual_diagnostic("DC-03", kOwner, kInstance, kRevision,
        1, 0, 8, 8).has_value(), "contextual empty interval refused");
    // All 80 schema IDs now have either verified, diagnostic, recovery or
    // contextual support (no silently dropped original coverage).
    std::set<std::string> covered;
    for (const auto& e : kSchemas)
        if (verified_binding(e.id) || any_diagnostic_binding(e.id) || contextual_binding(e.id))
            covered.insert(e.id);
    check_eq_id(std::to_string(covered.size()), "80", "all 80 schemas have an explicit carrier");
}

void cancellation_and_off_ui_boundary() {
    std::atomic<bool> cancelled{true};
    DcDiagnosticInput dc;
    dc.owner = kOwner; dc.instance = kInstance; dc.revision = kRevision;
    dc.channel_count = 1; dc.channel = 0; dc.first = 8; dc.end = 72;
    dc.pcm = make_mono(128, 0.1); dc.fs = 48000;
    check(!make_dc04_diagnostic(dc, &cancelled).has_value(), "DC-04 cancellation respected");
    DehumDiagnosticInput dh;
    dh.owner = kOwner; dh.instance = kInstance; dh.revision = kRevision;
    dh.channel_count = 2; dh.channel = 0; dh.first = 16; dh.end = 240;
    dh.pcm = make_stereo(512); dh.after = dh.pcm; dh.fs = 48000;
    dh.frequency_hz = 1000; dh.q = 20; dh.depth_db = -12;
    check(!make_dh17_diagnostic(dh, &cancelled).has_value(), "DH-17 cancellation respected");
    DeclipDiagnosticInput cl;
    cl.owner = kOwner; cl.instance = kInstance; cl.revision = kRevision;
    cl.channel_count = 1; cl.channel = 0; cl.first = 64; cl.end = 72;
    cl.pcm = make_mono(256, 0.4); cl.after = cl.pcm;
    cl.left_context.assign(32, 0.2); cl.right_context.assign(32, 0.1);
    cl.order = 2; cl.support_ratio = 2; cl.ridge_relative = 1e-4;
    cl.energy_floor = 0; cl.reflection_limit = 0.99; cl.repair_length = 4;
    check(!make_cl03_diagnostic(cl, &cancelled).has_value(), "CL-03 cancellation respected");
    NoiseDiagnosticInput no;
    no.owner = kOwner; no.instance = kInstance; no.revision = kRevision;
    no.channel_count = 1; no.channel = 0; no.first = 0; no.end = 256;
    no.pcm = make_mono(256, 0.0); no.after = no.pcm; no.fs = 48000; no.window = 64;
    no.window_cap = 64; no.tap_sample_cap = 100000;
    no.bank_supports = {{0, 256}}; no.bank_lengths = {1};
    no.bank_caps = {1024, 100000, 100000};
    check(!make_no03_diagnostic(no, &cancelled).has_value(), "NO-03 cancellation respected");
    ImpulseDiagnosticInput im;
    im.owner = kOwner; im.instance = kInstance; im.revision = kRevision;
    im.channel_count = 1; im.channel = 0; im.first = 0; im.end = 64;
    im.pcm = make_mono(64, 0.1); im.after = im.pcm; im.fs = 48000;
    im.support_begin = 8; im.support_end = 16; im.hypothesis_lengths = {2,3};
    im.hypothesis_caps = {256, 4096};
    im.records = {{0, 20, 22}}; im.selected = {1}; im.domains = {{0,0,64}};
    im.parameters = {2,8,2,8,32,1e-4,1e-8,64,65536,true};
    im.crop_begin = 0; im.crop_end = 64;
    check(!make_im06_diagnostic(im, &cancelled).has_value(), "IM-06 cancellation respected");
    // Recovery cancellation refusal.
    Cl16DiagnosticInput b;
    b.owner = kOwner; b.instance = kInstance; b.revision = kRevision;
    b.channel_count = 1; b.channel = 0; b.first = 0; b.end = 16;
    b.rational_ms_numerator = 1; b.rational_ms_denominator = 1; b.fs = 1000;
    check(make_cl16_diagnostic(b).has_value(), "CL-16 cancellation-independent geometry");
    Dc10DiagnosticInput d10;
    d10.owner = kOwner; d10.instance = kInstance; d10.revision = kRevision;
    d10.channel_count = 1; d10.channel = 0; d10.first = 8; d10.end = 72;
    d10.pcm = make_mono(128, 0.1); d10.after = d10.pcm; d10.fs = 48000;
    d10.zero_bias_supplied_premise = true; d10.limits = {{1,1,1}};
    check(!make_dc10_diagnostic(d10, &cancelled).has_value(), "DC-10 cancellation respected");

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

void exact_ratio_regressions() {
    const auto bits = [](double value) {
        return std::bit_cast<std::uint64_t>(value);
    };
    // Subnormal ties-to-even: 3 * 2^-1074 / 2 = 1.5 * min_subnormal -> 2 units.
    const auto sub_tie_up = exact_ratio_units_to_double(
        limbs32<4>(3), false, 2, -1074);
    check(sub_tie_up && bits(*sub_tie_up) == 0x2ULL,
        "exact ratio 3*2^-1074/2 ties to even 2*2^-1074");
    const auto sub_tie_up_negative = exact_ratio_units_to_double(
        limbs32<4>(3), true, 2, -1074);
    check(sub_tie_up_negative && bits(*sub_tie_up_negative) == 0x8000000000000002ULL,
        "exact ratio negative subnormal tie preserves sign");
    // 1 * 2^-1074 / 2 = 0.5 * min_subnormal -> even zero.
    const auto sub_tie_down = exact_ratio_units_to_double(
        limbs32<4>(1), false, 2, -1074);
    check(sub_tie_down && bits(*sub_tie_down) == 0x0ULL,
        "exact ratio half-min-subnormal ties to even zero");
    const auto sub_tie_down_negative = exact_ratio_units_to_double(
        limbs32<4>(1), true, 2, -1074);
    check(sub_tie_down_negative && bits(*sub_tie_down_negative) == 0x8000000000000000ULL,
        "exact ratio negative underflow preserves negative zero");
    // Exact minimum subnormal, positive and negative.
    const auto min_sub = exact_ratio_units_to_double(
        limbs32<4>(1), false, 1, -1074);
    check(min_sub && bits(*min_sub) == 0x1ULL,
        "exact ratio minimum subnormal");
    const auto min_sub_negative = exact_ratio_units_to_double(
        limbs32<4>(1), true, 1, -1074);
    check(min_sub_negative && bits(*min_sub_negative) == 0x8000000000000001ULL,
        "exact ratio negative minimum subnormal");
    // Max subnormal + half ULP rounds to minimum normal (tie-to-even upward).
    const auto max_sub_tie = exact_ratio_units_to_double(
        limbs32<4>((1ULL << 53) - 1), false, 2, -1074);
    check(max_sub_tie && bits(*max_sub_tie) == 0x0010000000000000ULL,
        "exact ratio max subnormal tie rounds to min normal");
    // Negative zero and denominator zero.
    const auto negative_zero = exact_ratio_units_to_double(
        limbs32<4>(0), true, 1, -1074);
    check(negative_zero && bits(*negative_zero) == 0x8000000000000000ULL,
        "exact ratio negative zero preserves sign");
    check(!exact_ratio_units_to_double(
        limbs32<4>(1), false, 0, -1074).has_value(),
        "exact ratio zero denominator refused");

    // Normal/fractional normalization and ties-to-even.
    const auto one = exact_ratio_units_to_double(
        limbs32<4>(1), false, 1, 0);
    check(one && bits(*one) == 0x3ff0000000000000ULL,
        "exact ratio integral normalization 1.0");
    const auto half = exact_ratio_units_to_double(
        limbs32<4>(1), false, 2, 0);
    check(half && bits(*half) == 0x3fe0000000000000ULL,
        "exact ratio fractional normalization 0.5");
    const auto negative_one_half = exact_ratio_units_to_double(
        limbs32<4>(3), true, 2, 0);
    check(negative_one_half && bits(*negative_one_half) == 0xbff8000000000000ULL,
        "exact ratio negative normal sign -1.5");
    // 1 + 2^-53 is exactly halfway; lower 1.0 is even -> round down.
    const auto normal_tie_down = exact_ratio_units_to_double(
        limbs32<4>((1ULL << 53) + 1), false, 1ULL << 53, 0);
    check(normal_tie_down && bits(*normal_tie_down) == 0x3ff0000000000000ULL,
        "exact ratio normal tie-to-even down");
    // 1 + 3*2^-53 ties between odd and even significands -> round to even +2.
    const auto normal_tie_up = exact_ratio_units_to_double(
        limbs32<4>((1ULL << 53) + 3), false, 1ULL << 53, 0);
    check(normal_tie_up && bits(*normal_tie_up) == 0x3ff0000000000002ULL,
        "exact ratio normal tie-to-even up");

    // Overflow refusal, max finite, and rounding-overflow at the tie.
    check(!exact_ratio_units_to_double(
        limbs32<4>(1), false, 1, 1024).has_value(),
        "exact ratio overflow refused");
    const auto max_finite = exact_ratio_units_to_double(
        limbs32<4>((1ULL << 53) - 1), false, 1, 971);
    check(max_finite && bits(*max_finite) == 0x7fefffffffffffffULL,
        "exact ratio maximum finite");
    check(!exact_ratio_units_to_double(
        limbs32<4>((1ULL << 54) - 1), false, 1, 970).has_value(),
        "exact ratio rounding overflow refused");

    // Direct 34-limb ratio: raw numerator 2^1075 exceeds binary64 range,
    // but 2^1075 / 2^62 * 2^-1074 = 2^-61 remains finite.
    std::array<std::uint64_t, 34> huge{};
    huge[16] = std::uint64_t{1} << 51;
    const auto huge_ratio = exact_ratio_units_to_double(
        huge, false, std::uint64_t{1} << 62, -1074);
    check(huge_ratio && bits(*huge_ratio) == bits(std::ldexp(1.0, -61)),
        "exact ratio direct 34-limb avoids intermediate overflow");
    const auto huge_ratio_negative = exact_ratio_units_to_double(
        huge, true, std::uint64_t{1} << 62, -1074);
    check(huge_ratio_negative && bits(*huge_ratio_negative) ==
        bits(-std::ldexp(1.0, -61)),
        "exact ratio direct 34-limb negative avoids intermediate overflow");

    // DC-05/DC-06 direct exact-ratio bounds (0.125 +/- 0.01).
    {
        DcDiagnosticInput in;
        in.owner = kOwner; in.instance = kInstance; in.revision = kRevision;
        in.channel_count = 1; in.channel = 0; in.first = 0; in.end = 64;
        in.pcm = Planes{std::vector<double>(64, 0.125)};
        in.fs = 48000;
        in.residual_lower = -0.01; in.residual_upper = 0.01;
        in.bias_premises = {true, true, true, true};
        const auto dc05 = make_dc05_diagnostic(in);
        const auto dc06 = make_dc06_diagnostic(in);
        check(dc05 && near(param_value(*dc05, "bias_lower"), 0.115, 1e-12) &&
            near(param_value(*dc05, "bias_upper"), 0.135, 1e-12),
            "DC-05 direct exact ratio bounds 0.115/0.135");
        check(dc06 && near(param_value(*dc06, "bias_lower"), 0.115, 1e-12) &&
            near(param_value(*dc06, "bias_upper"), 0.135, 1e-12) &&
            param_value(*dc06, "zero_compatible") == 0.0,
            "DC-06 direct exact ratio bounds/state");
    }
}
} // namespace

int main() {
    const auto positives = build_all_positive();
    validate_all_and_negatives(positives);
    independent_expected_checks(positives);
    dc09_and_dh13_independent_contracts();
    recovery_and_context_contracts(positives);
    cancellation_and_off_ui_boundary();
    exact_ratio_regressions();
    if (failed) {
        std::fprintf(stderr, "AH03R_DIAGNOSTIC_TESTS=FAIL checks=%d\n", checks);
        return EXIT_FAILURE;
    }
    std::printf("AH03R_DIAGNOSTIC_TESTS=PASS checks=%d schemas=80 implementable=60 recovery=4 contextual=11\n", checks);
    return EXIT_SUCCESS;
}
