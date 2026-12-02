"""Bounded public-corpus IDIR A/B, diagnostic only; no Product Apply authority."""
import json
import re
from pathlib import Path

from l3_public_music_corpus import digest, run_cases, PAIRS
from l3_canonical_quality_report import summary
from compare_l3_canonical_seed_parity import graph_rows, normalized_rows, validate_graph_evidence
from compare_l3_canonical_gain_recovery import serial_mode
from compare_l3_canonical_music import DOMAIN_NAMES, read_report

MAX_COUPLED_CASES = 2


def select_cases(baseline, limit=MAX_COUPLED_CASES):
    """Only spend a second replay on a real ordinary multidimensional starting graph.

    A gain-only winner is a valid negative opportunity observation, not a failed A/B.
    Selection uses graph activity, not the achieved percentages.
    """
    if not 1 <= limit <= MAX_COUPLED_CASES:
        raise ValueError("invalid bounded coupled case count")
    result, skipped = [], {}
    for case in baseline["cases"]:
        key = case["id"]
        context = case.get("idir_context") or {}
        if not case.get("harness_pass"):
            skipped[key] = "baseline-harness-unavailable"
        elif not context.get("input_gain_active"):
            skipped[key] = "no-active-input-gain-at-idir-start"
        elif not context.get("other_active_slots"):
            skipped[key] = "gain-only-idir-start"
        elif not (context.get("eligible_mask") or 0) & 62:
            skipped[key] = "no-eligible-ordinary-non-gain-coordinate"
        elif len(result) >= limit:
            skipped[key] = "bounded-case-limit"
        else:
            result.append((key, case["source"], case["reference"], case["category"]))
    return result, skipped


def bind_arm_identity(left, right, case_id):
    """Require the same executable, checkout, decoded pair and replay context."""
    if (left.get("idir_mode") != "standard" or right.get("idir_mode") != "coupled"
            or left.get("diagnostic_only") is not True or right.get("diagnostic_only") is not True):
        raise ValueError("invalid public diagnostic arms")
    if (re.fullmatch(r"[a-f0-9]{40}", left.get("commit") or "") is None
            or re.fullmatch(r"[a-f0-9]{64}", left.get("executable_sha256") or "") is None
            or re.fullmatch(r"[a-f0-9]{64}", (left.get("decoder") or {}).get("sha256") or "") is None):
        raise ValueError("unattested public comparison build or decoder identity")
    keys = ("commit", "executable_sha256", "rate", "amount", "policy", "decoder", "sources")
    if any(left.get(k) != right.get(k) for k in keys):
        raise ValueError("different public arm provenance")
    def find(manifest):
        matches = [c for c in manifest["cases"] if c["id"] == case_id]
        if len(matches) != 1:
            raise ValueError("missing or duplicate public arm case")
        return matches[0]
    a, b = find(left), find(right)
    if any(a.get(k) != b.get(k) for k in ("source", "reference", "category", "pair_pcm")):
        raise ValueError("different physical public comparison inputs")
    if not a.get("pair_pcm"):
        raise ValueError("missing exact public pair PCM evidence")
    return a, b


def load_bound_report(root, case):
    path = root / (case["id"] + ".txt")
    if not path.is_file() or digest(path) != case.get("report_sha256"):
        raise ValueError("public comparison native report hash mismatch")
    return read_report(path)


def compare_reports(baseline, experiment):
    """Reuse the full native graph validator; do not compare unrelated seed screens."""
    a, b = summary(baseline), summary(experiment)
    for report, value in ((baseline, a), (experiment, b)):
        serial_mode(report)
        validate_graph_evidence(report, value)
    policy_keys = ("finer_second_pass", "gain_coupled_second_pass", "refine_active_input_gain")
    if tuple(a[k] for k in policy_keys) != (False, False, False) or tuple(b[k] for k in policy_keys) != (True, True, True):
        raise ValueError("wrong isolated public IDIR policies")
    if a["reserve_second_pass"] or b["reserve_second_pass"]:
        raise ValueError("unexpected reserved budget in public IDIR A/B")
    keys = ("sample_rate_hz", "slots", "p2", "amounts", "independent_ceiling_db_tp",
            "fixed_digest", "fixed_target", "fixed_proximity", "caps",
            "bounded_input_gain_hypotheses", "standalone_role_coverage",
            "fixed_headroom_gain_hypotheses", "joint_headroom_gain_hypothesis",
            "robust_tonal_refit", "adaptive_dynamics", "tonal_geometry")
    mismatches = [k for k in keys if a.get(k) != b.get(k)]
    if mismatches:
        return dict(status="incomparable-fixed-or-budget", mismatches=mismatches, authorizes_product_apply=False)
    if a["status"] == b["status"] == "fixed-already-satisfies":
        return dict(status="inconclusive-fixed-already-satisfies", authorizes_product_apply=False)
    if (a.get("seed_families") != b.get("seed_families")
            or graph_rows(baseline, "seed graph", ("sha256",)) != graph_rows(experiment, "seed graph", ("sha256",))
            or normalized_rows(baseline, "seed trial") != normalized_rows(experiment, "seed trial")
            or a.get("idir_start") != b.get("idir_start")):
        return dict(status="incomparable-seed-screen", authorizes_product_apply=False)
    for kind in ("observation", "trial domain"):
        left = [r for r in normalized_rows(baseline, kind) if r.get("phase") == "seed"]
        right = [r for r in normalized_rows(experiment, kind) if r.get("phase") == "seed"]
        if left != right:
            return dict(status="incomparable-seed-measurement", authorizes_product_apply=False)
    return comparison_outcome(a, b)


def comparison_outcome(a, b):
    """Report actual coupling, not merely an enabled policy or an apparent percentage gain."""
    if a.get("status") == "fixed-already-satisfies" or b.get("status") == "fixed-already-satisfies":
        return dict(status="inconclusive-fixed-already-satisfies", authorizes_product_apply=False)
    attempts = b["trials"]["idir"]
    status = ("inconclusive-no-measured-idir" if not attempts["measured"] else
              "inconclusive-no-coupled-trial" if not attempts["gain_coupled_measured"] else
              "measured-comparison")
    result = dict(status=status, authorizes_product_apply=False, baseline_status=a["status"],
                  experiment_status=b["status"], baseline_attempts=a["attempts"],
                  experiment_attempts=b["attempts"], baseline_idir=a["trials"]["idir"],
                  experiment_idir=attempts, baseline_eligibility=a.get("idir_eligibility"),
                  experiment_eligibility=b.get("idir_eligibility"),
                  experiment_stop=b.get("idir_stop"),
                  equal_actual_attempts=a["attempts"]["total_attempts"] == b["attempts"]["total_attempts"])
    if status == "measured-comparison" and a["status"] == b["status"] == "diagnostic-ready":
        p, q = a["fresh_proximity"], b["fresh_proximity"]
        result["achieved_delta_pp"] = {}
        for name in DOMAIN_NAMES:
            x, y = p["domains"][name], q["domains"][name]
            result["achieved_delta_pp"][name] = (
                y["raw_pct"] - x["raw_pct"] if x["available"] and y["available"] else None)
        x, y = p["complete_total_pct"], q["complete_total_pct"]
        result["achieved_delta_pp"]["Total"] = y - x if x is not None and y is not None else None
        def simultaneous_min(proximity):
            domains = [proximity["domains"][name] for name in DOMAIN_NAMES]
            return min(row["raw_pct"] for row in domains) if all(row["available"] for row in domains) else None
        result["baseline_min_four_pct"] = simultaneous_min(p)
        result["experiment_min_four_pct"] = simultaneous_min(q)
    return result


def run_selected_comparison(exe, corpus, reports, sources, decoder):
    """Run at most two eligible pairs in a separate report directory, preserving baseline evidence."""
    baseline = json.loads((reports / "manifest.json").read_text(encoding="utf-8"))
    pairs, skipped = select_cases(baseline)
    result = dict(schema="rgsml.public-corpus-idir-ab/1", authorizes_product_apply=False,
                  selected=[p[0] for p in pairs], skipped=skipped, comparisons=[])
    if not pairs:
        result["status"] = "inconclusive-no-eligible-baseline"
    else:
        experiment_root = reports / "coupled"
        run_cases(exe, corpus, experiment_root, sources, decoder=decoder, idir_mode="coupled", pairs=pairs)
        experiment = json.loads((experiment_root / "manifest.json").read_text(encoding="utf-8"))
        for case_id, *_ in pairs:
            record = dict(id=case_id)
            try:
                a, b = bind_arm_identity(baseline, experiment, case_id)
                if not a.get("harness_pass") or not b.get("harness_pass"):
                    record.update(status="harness-failed", error=b.get("error", b.get("outcome")))
                else:
                    record.update(compare_reports(load_bound_report(reports, a),
                                                  load_bound_report(experiment_root, b)))
            except (OSError, KeyError, ValueError) as error:
                record.update(status="comparison-evidence-failed", error=str(error))
            result["comparisons"].append(record)
        result["status"] = ("comparison-evidence-failed" if any(c["status"] in
                            ("harness-failed", "comparison-evidence-failed") for c in result["comparisons"])
                            else "diagnostic-completed")
    (reports / "idir-ab.json").write_text(json.dumps(result, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))
    return result["status"] != "comparison-evidence-failed"
