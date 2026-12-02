"""Bounded public-corpus IDIR A/B, diagnostic only; no Product Apply authority."""
import json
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
