#!/usr/bin/env python3
"""Local-only V3/V2 matched refinement corpus runner; no network or publication."""
import argparse
import array
import hashlib
import json
import math
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import wave

PROFILES = {
    "wide": (59257119, "all-domain-eight-axis-private-music-wide-v2", 10),
    "selective": (126365983, "all-domain-six-probe-private-music-wide-v2", 8),
}
REFERENCES = ("ORIGINAL", "BANDLAB_A", "BANDLAB_B")
PARTITIONS = {"development": ("01", "02", "03"), "holdout": ("04", "05")}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def rows(report, marker, case):
    pattern = re.compile(r"\b" + marker + r" case=" + str(case) + r" (.*)")
    return [dict(re.findall(r"(\w+)=([^\s]+)", m[1]))
            for line in report.splitlines() if (m := pattern.search(line))]


def finite(row, field):
    n = float(row[field])
    require(math.isfinite(n), "nonfinite verified value")
    return n


def parse_v3_trace(report, case, cap):
    """Read only the existing matched no-recovery native witness, never rank it."""
    def one(marker):
        data = rows(report, marker, case)
        require(len(data) == 1, "missing or duplicate trace record")
        return data[0]

    def indexed(marker, count):
        data = rows(report, marker, case)
        by_index = {int(r["trial"]): r for r in data}
        require(len(data) == len(by_index) == count
                and set(by_index) == set(range(count)), "incomplete trial trace")
        return by_index

    def flag(row, key):
        value = int(row[key])
        require(value in (0, 1), "invalid trace flag")
        return bool(value)

    def optional(row, key):
        value = float(row[key])
        return value if math.isfinite(value) else None

    outcome = one("V3_STEREO_ACTUATOR")
    if outcome.get("unavailable") == "fixed":
        return {"status": "fixed_unavailable"}
    claims, receipts = int(outcome["claims"]), int(outcome["receipts"])
    require(cap in (8, 10) and 1 <= claims <= cap and 0 <= receipts <= claims,
            "trace budget mismatch")
    anchor = one("V3_STEREO_ANCHOR")
    require(int(anchor["cap"]) == cap and int(anchor["attempts"]) == 1,
            "trace outside matched single-anchor scope")
    reflection = one("V3_STEREO_REFLECTION")
    require(int(reflection["attempts"]) == 0, "trace outside no-recovery scope")
    trials = indexed("V3_STEREO_ACTUATOR_TRIAL", claims)
    safety = indexed("V3_STEREO_ACTUATOR_SAFETY", claims)
    tonal = indexed("V3_ALL_DOMAIN_TONAL", claims)
    domain = indexed("V3_STEREO_DOMAIN_LOSS", claims)
    trace, best = [], None
    for i in range(claims):
        measured, admitted = flag(trials[i], "measured"), flag(trials[i], "admitted")
        require(not admitted or measured, "admitted unmeasured trial")
        cost = optional(trials[i], "Jbalanced") if measured else None
        losses = {k: optional(tonal[i] if k == "T" else domain[i], k) for k in "TDSL"}
        if admitted and cost is not None:
            best = cost if best is None else min(best, cost)
        trace.append({"trial": i, "measured": measured, "admitted": admitted,
                      "balanced": cost, "domain_losses": losses,
                      "best_admitted_balanced_so_far": best,
                      "safety": {k: flag(safety[i], k) for k in
                                 ("available", "peak", "protected", "stereo")}})
    selected = int(outcome["selected"])
    require(selected == -1 or (0 <= selected < claims and trace[selected]["admitted"]),
            "invalid trace selection")
    require(not flag(outcome, "verified") or selected >= 0, "verified without selection")
    model = rows(report, "V3_STEREO_ACTUATOR_MODEL", case)
    projected = rows(report, "V3_PROJECTED_DOMAINS", case)
    nominated = flag(outcome, "nominated")
    require(len(model) == len(projected) == int(nominated), "nomination evidence mismatch")
    nomination = None
    if nominated:
        # The matched fixture explicitly asserts 1 anchor + all planned probes
        # + 1 nomination, without reflection, recovery, or diagnostic extra trials.
        require(claims == cap and int(anchor["index"]) == 0,
                "nomination not in expected matched final trial")
        m, p, actual = model[0], projected[0], trace[-1]
        prediction = finite(m, "predicted")
        projected_domains = {k: finite(p, k) for k in "TDSL"}
        fixed_domains = {k: finite(p, "fixed" + k) for k in "TDSL"}
        nomination = {"trial": claims - 1, "predicted_balanced": prediction,
                      "best_observed_before_nomination": finite(m, "best"),
                      "projected_domain_losses": projected_domains,
                      "fixed_domain_losses": fixed_domains,
                      "model_projections": int(m["projections"]),
                      "model_refusals": int(m["refused"]),
                      "measured_balanced": actual["balanced"],
                      "admitted": actual["admitted"],
                      "selected": selected == claims - 1}
        if actual["measured"] and actual["balanced"] is not None:
            nomination["prediction_minus_measured"] = prediction - actual["balanced"]
            nomination["domain_prediction_minus_measured"] = {
                k: projected_domains[k] - actual["domain_losses"][k]
                if actual["domain_losses"][k] is not None else None for k in "TDSL"}
    return {"status": "trace_available", "schema": "rgsml.v3.matched-trace/1",
            "anchor_index": int(anchor["index"]), "selected_index": selected,
            "verified": flag(outcome, "verified"), "trials": trace,
            "nomination": nomination,
            "envelope_scope": "diagnostic_minimum_not_host_selection"}


def parse_v2_trace(report, case, cap):
    outcomes = rows(report, "V3_STEREO_ACTUATOR", case)
    require(len(outcomes) == 1, "missing matched outcome")
    if outcomes[0].get("unavailable") == "fixed":
        return {"status": "fixed_unavailable"}
    matches = [r for r in rows(report, "V3_V2_MATCHED_REFINEMENT", case)
               if r.get("engine") == "V2"]
    ends = rows(report, "V3_V2_NATIVE_TRACE_END", case)
    require(len(matches) == len(ends) == 1, "missing V2 trace terminal")
    match, end = matches[0], ends[0]
    count = int(match["claims"])
    require(int(match["cap"]) == cap and 1 <= count <= cap
            and int(end["claims"]) == count, "V2 trace cap mismatch")
    require(all(int(match[k]) == int(end[k]) for k in ("fresh", "verified")),
            "V2 trace terminal mismatch")
    source = rows(report, "V3_V2_NATIVE_TRIAL", case)
    require(len(source) == count and [int(r["trial"]) for r in source] == list(range(count)),
            "V2 trace trial order mismatch")
    trace, best = [], None
    def flag(row, key):
        value = int(row[key])
        require(value in (0, 1), "invalid V2 trace flag")
        return bool(value)
    def optional(row, key):
        value = float(row[key])
        return value if math.isfinite(value) else None
    for i, row in enumerate(source):
        phase, slot, pass_index = (int(row[k]) for k in ("phase", "slot", "pass"))
        require((i == 0 and phase == 0 and slot == pass_index == -1)
                or (i > 0 and phase == 1 and pass_index in (0, 1)),
                "V2 trace phase mismatch")
        measured, admitted, accepted, observed = (flag(row, k) for k in
                                                   ("measured", "admitted", "accepted", "observed"))
        require((not accepted or admitted) and (not admitted or measured)
                and (not measured or observed), "V2 trace evidence mismatch")
        balanced = finite(row, "Jbalanced") if admitted else None
        if balanced is not None:
            best = balanced if best is None else min(best, balanced)
        elapsed = int(row["elapsed_us"])
        require(elapsed >= 0, "negative V2 trace elapsed")
        trace.append({"trial": i, "phase": "seed" if phase == 0 else "idir",
                      "slot": slot, "pass": pass_index, "measured": measured,
                      "admitted": admitted, "accepted": accepted,
                      "observation_available": observed, "elapsed_us": elapsed,
                      "balanced": balanced, "measured_diagnostic_balanced": optional(row, "Jbalanced"),
                      "raw_target": optional(row, "raw"),
                      "domain_losses": {k: optional(row, k) for k in "TDSL"},
                      "best_admitted_balanced_so_far": best,
                      "safety": {k: flag(row, k) if observed else None
                                 for k in ("peak", "protected", "stereo")}})
    choice = int(end["choice"])
    require(choice in (-1, 0, 1), "invalid V2 terminal choice")
    verified = flag(end, "verified")
    if verified:
        require(choice >= 0 and int(end["fresh"]) == 1, "V2 trace lacks verified choice")
        selected = trace[0] if choice == 0 else next((r for r in reversed(trace)
                                                      if r["phase"] == "idir" and r["accepted"]), trace[0])
        require(selected["admitted"] and math.isclose(selected["balanced"],
                finite(match, "Jbalanced"), rel_tol=1e-8, abs_tol=1e-10),
                "V2 selected trace score mismatch")
        selected_index = selected["trial"]
    else:
        selected_index = None
    return {"status": "trace_available", "schema": "rgsml.v2.matched-trace/1",
            "trials": trace, "verified": verified, "selected_index": selected_index,
            "terminal_choice": {-1: "none", 0: "seed", 1: "refined"}[choice],
            "envelope_scope": "diagnostic_minimum_not_host_selection"}


def parse_external(report, case, expected):
    data = rows(report, "V3_EXTERNAL_MASTER", case)
    if not expected:
        require(not data, "unexpected external observation")
        return {"status": "not_applicable"}
    outcomes = rows(report, "V3_STEREO_ACTUATOR", case)
    require(len(outcomes) == 1, "missing external diagnostic context")
    if outcomes[0].get("unavailable") == "fixed":
        require(not data, "external observation without eligible Fixed")
        return {"status": "fixed_unavailable"}
    require(len(data) == 1, "missing or duplicate external diagnostic")
    r = data[0]
    if "unavailable" in r:
        require(r["unavailable"] in ("analysis", "definitions", "source", "bindings",
                                     "features", "population", "cost"),
                "unknown external refusal")
        return {"status": "unavailable", "reason": r["unavailable"]}
    require(r.get("status") == "measured", "unknown external diagnostic status")
    frames = int(r["frames"])
    require(144000 <= frames <= 28800000, "invalid external frame count")
    losses = {k: finite(r, k) for k in "TDSL"}
    balanced, peak = finite(r, "Jbalanced"), finite(r, "linear_peak")
    require(min(*losses.values(), balanced, peak) >= 0, "negative external metric")
    return {"status": "measured", "frames": frames, "balanced": balanced,
            "domains": losses, "linear_peak": peak,
            "scope": "diagnostic_only_no_host_admission"}


def parse_level_matched(report, case, external_expected):
    expected = {"V2", "V3"} | ({"external"} if external_expected else set())
    data = rows(report, "V3_LEVEL_MATCHED", case)
    outcomes = rows(report, "V3_STEREO_ACTUATOR", case)
    require(len(outcomes) == 1, "missing compensated diagnostic context")
    if outcomes[0].get("unavailable") == "fixed":
        require(not data, "compensated diagnostic without eligible Fixed")
        return {k: {"status": "fixed_unavailable"} for k in sorted(expected)}
    require(len(data) == len(expected) and {r.get("engine") for r in data} == expected,
            "incomplete or duplicate compensated diagnostics")
    result = {}
    for r in data:
        engine = r["engine"]
        if "unavailable" in r:
            require(r["unavailable"] in ("analysis", "definitions", "source", "bindings", "features",
                    "population", "cost", "level_mismatch", "loudness", "gain",
                    "not_verified", "identity", "pcm_digest"),
                    "unknown compensated refusal")
            result[engine] = {"status": "unavailable", "reason": r["unavailable"]}
            continue
        require(r.get("status") == "measured", "unknown compensated status")
        frames = int(r["frames"])
        gain, target, measured = (finite(r, k) for k in ("gain_db", "reference_lufs", "actual_lufs"))
        domains = {k: finite(r, k) for k in "TDSL"}
        balanced, peak = finite(r, "Jbalanced"), finite(r, "linear_peak")
        require(144000 <= frames <= 28800000 and abs(gain) <= 24.0
                and abs(measured-target) <= 0.05 + 1e-10
                and min(*domains.values(), balanced, peak) >= 0, "invalid compensated evidence")
        result[engine] = {"status": "measured", "frames": frames, "gain_db": gain,
                          "reference_lufs": target, "actual_lufs": measured,
                          "domains": domains, "balanced": balanced, "linear_peak": peak,
                          "scope": "diagnostic_gain_only_no_host_admission"}
    levels = [v["reference_lufs"] for v in result.values() if v["status"] == "measured"]
    require(not levels or max(levels)-min(levels) <= 1e-10, "compensated reference mismatch")
    return result


def reconcile_common_anchor(report, case, v2_trace, v3_trace):
    records = rows(report, "V3_MATCHED_COMMON_ANCHOR", case)
    require(len(records) == 1, "missing or duplicate common anchor")
    record = records[0]
    a, b = v2_trace["trials"][0], v3_trace["trials"][0]
    for field in ("measured", "admitted"):
        flag = int(record[field])
        require(flag in (0, 1) and bool(flag) == a[field] == b[field],
                "common anchor admission mismatch")
    observed = int(record["observed"])
    require(observed in (0, 1) and bool(observed) == a["observation_available"]
            == b["safety"]["available"], "common anchor observation mismatch")
    for field in ("peak", "protected", "stereo"):
        flag = int(record[field])
        require(flag in (0, 1) and bool(flag) == b["safety"][field]
                and (not observed or bool(flag) == a["safety"][field]),
                "common anchor protection mismatch")
    cost = float(record["Jbalanced"])
    cost = cost if math.isfinite(cost) else None
    for value in (a["measured_diagnostic_balanced"], b["balanced"]):
        require((cost is None and value is None) or
                (cost is not None and value is not None and
                 math.isclose(cost, value, rel_tol=1e-8, abs_tol=1e-10)),
                "common anchor measured cost mismatch")
    if not a["admitted"]:
        require(len(v2_trace["trials"]) == len(v3_trace["trials"]) == 1
                and not v2_trace["verified"] and not v3_trace["verified"]
                and v2_trace["selected_index"] is None
                and v3_trace["selected_index"] == -1 and v3_trace["nomination"] is None,
                "refused anchor advanced the search")
    return {"status": "admitted" if a["admitted"] else
            "measured_refused" if a["measured"] else "unavailable",
            "balanced_diagnostic": cost, "observation_available": bool(observed),
            "safety": {k: bool(int(record[k])) if observed else None
                       for k in ("peak", "protected", "stereo")},
            "reasons": {k: int(record[k+"_reason"]) for k in
                        ("peak", "protected", "stereo")} if observed else None}


def selftest_common_anchor():
    case = PROFILES["wide"][0]
    r = (f"V3_MATCHED_COMMON_ANCHOR case={case} measured=1 admitted=0 observed=1 "
         "peak=1 protected=0 stereo=1 peak_reason=0 protected_reason=2 stereo_reason=0 Jbalanced=3.25")
    a = {"trials": [{"measured": True, "admitted": False, "observation_available": True,
                     "measured_diagnostic_balanced": 3.25, "balanced": None,
                     "safety": {"peak": True, "protected": False, "stereo": True}}],
         "verified": False, "selected_index": None}
    b = {"trials": [{"measured": True, "admitted": False, "balanced": 3.25,
                     "safety": {"available": True, "peak": True, "protected": False, "stereo": True}}],
         "verified": False, "selected_index": -1, "nomination": None}
    require(reconcile_common_anchor(r, case, a, b)["status"] == "measured_refused",
            "measured veto was not preserved")
    for bad in (r.replace("Jbalanced=3.25", "Jbalanced=4"),
                r.replace("admitted=0", "admitted=1"), r.replace("protected=0", "protected=1")):
        try:
            reconcile_common_anchor(bad, case, a, b)
        except ValueError:
            pass
        else:
            raise ValueError("inconsistent anchor accepted")
    print("V3_COMMON_ANCHOR_SELFTEST_OK")


def parse_near_neutral_init(report, case):
    data = rows(report, "V3_NEAR_NEUTRAL_INIT", case)
    require(len(data) == 1, "missing or duplicate near-neutral initialization")
    r = data[0]
    expected = {"gain_db": 0.0, "ratio": 1.0, "side_db": 0.0,
                "peq_db": 0.0, "deq_range_db": -0.01,
                "ts_attack_db": 0.0, "ts_sustain_db": 0.0}
    require(r.get("policy") == "near_neutral_v1" and
            all(finite(r, k) == v for k, v in expected.items()),
            "unexpected near-neutral initialization policy")
    return {"policy": r["policy"], **expected,
            "scope": "shared_fixed_and_anchor_feasibility_not_full_automatch"}


def domain_contributions(fixed, losses):
    """Exact Fixed-weighted decomposition, not a new objective or admission."""
    require(all(math.isfinite(fixed[k]) and fixed[k] >= 0 and
                math.isfinite(losses[k]) and losses[k] >= 0 for k in "TDSL"),
            "invalid domain contribution")
    scale = {k: max(1.0, fixed[k]) for k in "TDSL"}
    factor = sum(scale.values()) / 16.0
    return {k: factor * losses[k] / scale[k] for k in "TDSL"}


def paired_contributions(fixed, engines, level_matched):
    out = {}
    for scope, source in (("raw", engines), ("level_matched", level_matched)):
        a, b = source.get("V2", {}), source.get("V3", {})
        if scope == "raw":
            if not (a.get("verified") and b.get("verified")):
                continue
        elif a.get("status") != "measured" or b.get("status") != "measured":
            continue
        ca, cb = (domain_contributions(fixed, x["domains"]) for x in (a, b))
        for c, x in ((ca, a), (cb, b)):
            require(math.isclose(sum(c.values()), x["balanced"],
                                 rel_tol=1e-9, abs_tol=1e-9),
                    "domain contributions do not reconcile")
        delta = {k: cb[k] - ca[k] for k in "TDSL"}
        out[scope] = {"V2": ca, "V3": cb, "delta": delta,
                      "tds_delta": sum(delta[k] for k in "TDS"),
                      "loudness_delta": delta["L"],
                      "scope": "diagnostic_decomposition_not_ranking"}
    return out


def parse_controlled_replay(report, case, fixed, expected_receipts):
    """Separate measured common-level replay bank; never host selection."""
    policy = rows(report, "V3_CONTROLLED_POLICY", case)
    banks = rows(report, "V3_CONTROLLED_BANK", case)
    trials = rows(report, "V3_CONTROLLED_TRIAL", case)
    end = rows(report, "V3_CONTROLLED_END", case)
    if not policy:
        require(not banks and not trials and not end, "unbound controlled replay")
        return {"status": "not_requested"}
    require(len(policy) == 1, "duplicate controlled policy")
    pol = policy[0]
    if "unavailable" in pol:
        require(pol["unavailable"] == "loudness" and not banks and not trials and not end,
                "invalid controlled policy refusal")
        return {"status": "unavailable", "reason": "loudness"}
    target, prep, ref = (finite(pol, k) for k in ("target_lufs", "prepared_lufs", "reference_lufs"))
    require(pol.get("policy") == "source_reference_min_v1" and
            target == min(prep, ref) and finite(pol, "ceiling_db_tp") == 0.0,
            "invalid controlled target")
    require(len(banks) == 2 and {r.get("engine") for r in banks} == {"V2", "V3"}
            and len(end) == 1 and int(end[0]["elapsed_us"]) >= 0,
            "incomplete controlled banks")
    require(all(r.get("engine") in ("V2", "V3") for r in trials), "unknown controlled engine")
    engines = {}
    for bank in banks:
        engine, count = bank["engine"], int(bank["count"])
        require(count == expected_receipts[engine] and 0 <= count <= 10,
                "controlled bank is not the admitted raw bank")
        subset = [r for r in trials if r["engine"] == engine]
        require(len(subset) == count and [int(r["index"]) for r in subset] == list(range(count)),
                "controlled replay index mismatch")
        parsed = []
        for i, r in enumerate(subset):
            if "unavailable" in r:
                require(r["unavailable"] in ("identity", "render", "loudness", "gain",
                        "analysis", "level_mismatch", "definitions", "source",
                        "bindings", "features", "population", "cost"), "unknown replay refusal")
                parsed.append({"index": i, "status": "unavailable", "reason": r["unavailable"]})
                continue
            require(r.get("status") == "measured", "unknown controlled status")
            gain, wanted, measured, peak, tds, total = (finite(r, k) for k in
                ("gain_db", "target_lufs", "actual_lufs", "linear_peak", "Jtds", "Jbalanced"))
            domains = {k: finite(r, k) for k in "TDSL"}
            flags = {k: int(r[k]) for k in ("peak", "protected", "stereo", "eligible")}
            require(all(v in (0, 1) for v in flags.values()) and
                    flags["eligible"] == int(all(flags[k] for k in ("peak", "protected", "stereo"))) and
                    (not flags["peak"] or peak <= 1.0) and peak >= 0 and
                    abs(gain) <= 24.0 and wanted == target and abs(measured-target) <= 0.05+1e-10,
                    "invalid controlled level or safety evidence")
            c = domain_contributions(fixed, domains)
            require(math.isclose(sum(c.values()), total, rel_tol=1e-9, abs_tol=1e-9) and
                    math.isclose(sum(c[k] for k in "TDS"), tds, rel_tol=1e-9, abs_tol=1e-9),
                    "controlled contribution mismatch")
            parsed.append({"index": i, "status": "measured", "gain_db": gain,
                           "actual_lufs": measured, "linear_peak": peak, "domains": domains,
                           "tds": tds, "balanced": total, "safety": flags})
        eligible = [r for r in parsed if r.get("safety", {}).get("eligible")]
        best = min(eligible, key=lambda r: (r["tds"], r["index"])) if eligible else None
        engines[engine] = {"raw_admitted_count": count,
                           "measured_count": sum(r["status"] == "measured" for r in parsed),
                           "controlled_eligible_count": len(eligible), "best_tds_candidate": best,
                           "trials": parsed}
    a, b = (engines[k]["best_tds_candidate"] for k in ("V2", "V3"))
    return {"status": "paired_eligible" if a is not None and b is not None else "not_both_eligible",
            "policy": pol["policy"], "target_lufs": target, "prepared_lufs": prep,
            "reference_lufs": ref, "elapsed_us": int(end[0]["elapsed_us"]),
            "scope": "raw_admitted_bank_scaled_copy_safety_diagnostic_not_host_admission",
            "tds_v3_minus_v2": b["tds"] - a["tds"] if a is not None and b is not None else None,
            "engines": engines}


def selftest_controlled_replay():
    case = 123
    fixed = dict.fromkeys("TDSL", 1.0)
    prefix = f"V3_CONTROLLED_POLICY case={case} policy=source_reference_min_v1 target_lufs=-15 prepared_lufs=-15 reference_lufs=-12 ceiling_db_tp=0"
    row = (f"V3_CONTROLLED_TRIAL case={case} engine=V2 index=0 status=measured gain_db=-1 "
           "target_lufs=-15 actual_lufs=-15 Jtds=0.75 Jbalanced=1 T=1 D=1 S=1 L=1 "
           "linear_peak=0.9 peak=1 protected=1 stereo=1 eligible=1")
    report = "\n".join((prefix, f"V3_CONTROLLED_BANK case={case} engine=V2 count=1",
        f"V3_CONTROLLED_BANK case={case} engine=V3 count=1", row,
        row.replace("engine=V2", "engine=V3").replace("Jtds=0.75 Jbalanced=1 T=1",
                    "Jtds=0.5 Jbalanced=0.75 T=0"),
        f"V3_CONTROLLED_END case={case} elapsed_us=100"))
    counts = {"V2": 1, "V3": 1}
    require(parse_controlled_replay(report, case, fixed, counts)["tds_v3_minus_v2"] == -0.25,
            "controlled replay comparison")
    refused = report.replace("linear_peak=0.9 peak=1 protected=1 stereo=1 eligible=1",
                             "linear_peak=1.1 peak=0 protected=1 stereo=1 eligible=0")
    require(parse_controlled_replay(refused, case, fixed, counts)["status"] == "not_both_eligible",
            "controlled replay peak veto")
    for bad in (report.replace("target_lufs=-15", "target_lufs=-14", 1),
                report.replace("linear_peak=0.9", "linear_peak=1.1"),
                report.replace("count=1", "count=2", 1),
                report.replace("Jtds=0.75", "Jtds=0.76")):
        try:
            parse_controlled_replay(bad, case, fixed, counts)
        except ValueError:
            pass
        else:
            raise ValueError("invalid controlled replay accepted")
    print("V3_CONTROLLED_REPLAY_SELFTEST_OK")


# Shared with the CI synthetic audit, and shipped inside the local runner.
native_rows = rows


def iso_cost_from_row(report, case, row):
    fixed = rows(report, "V3_NEAR_NEUTRAL_FIXED", case)
    require(len(fixed)==1,"missing iso Fixed scale")
    scales={k:max(1.0,finite(fixed[0],k)) for k in "TDSL"}
    domains={k:finite(row,k) for k in "TDSL"}
    require(min(domains.values())>=0,"negative iso domain loss")
    return sum(domains[k]/scales[k] for k in "TDS")*sum(scales.values())/16.0


def iso_fresh_domains(report,case,arm,verified,tds):
    evidence=[r for r in rows(report,"V3_ISO_FRESH_DOMAINS",case) if r.get("arm")==arm]
    require(len(evidence)==int(verified),"iso fresh domain availability")
    if not verified:
        return None
    require(math.isclose(iso_cost_from_row(report,case,evidence[0]),tds,rel_tol=1e-10,abs_tol=1e-10),
            "iso fresh TDS arithmetic")
    return {k:finite(evidence[0],k) for k in "TDSL"}


def verify_iso_gain_radius(report,case):
    evidence=rows(report,"V3_ISO_GAIN_RADIUS",case)
    require(len(evidence)==4 and {r.get("arm") for r in evidence}==
            {"predictive","control","iterative","guided"},"missing matched headroom policy")
    reference=None
    for row in evidence:
        original,peak,ceiling,radius=(finite(row,k) for k in
            ("original_db","anchor_peak","ceiling_db","radius_db"))
        require(original>0 and peak>0,"invalid headroom inputs")
        expected=min(original,max(0.05,0.5*(ceiling-20*math.log10(peak))))
        require(math.isclose(radius,expected,rel_tol=1e-12,abs_tol=1e-12),
                "headroom radius arithmetic")
        measured=(original,peak,ceiling,radius)
        require(reference is None or measured==reference,"different headroom policies across arms")
        reference=measured
    return dict(zip(("original_db","anchor_peak","ceiling_db","radius_db"),reference))


def verify_iso_research(report, case, cap):
    def one(marker):
        records = native_rows(report, marker, case)
        require(len(records) == 1, "missing or duplicate iso record")
        return records[0]
    policy, end = one("V3_ISO_POLICY"), one("V3_ISO_END")
    headroom=verify_iso_gain_radius(report,case)
    target, anchor, tolerance = (finite(policy, k) for k in ("target_lufs", "anchor_tds", "tolerance_lu"))
    require(tolerance == 0.05 and anchor >= 0.0, "iso policy")
    native = parse_v3_trace(report, case, cap)
    trials = native_rows(report, "V3_ISO_TRIAL", case)
    require(len(trials) == len(native["trials"]) and
            [int(r["trial"]) for r in trials] == list(range(len(trials))), "iso trial accounting")
    eligible = []
    for r, observation in zip(trials, native["trials"]):
        admitted, in_level = (int(r[k]) for k in ("native_admitted", "in_level"))
        level, tds = float(r["actual_lufs"]), float(r["tds"])
        require(admitted in (0, 1) and in_level in (0, 1) and
                bool(admitted) == observation["admitted"] and
                bool(in_level) == (math.isfinite(level) and abs(level-target) <= tolerance),
                "iso native admission or level mismatch")
        if admitted:
            require(all(int(r[k])==1 and observation["safety"][k] for k in ("peak","protected","stereo")),
                    "iso native protections")
            require(math.isclose(iso_cost_from_row(report,case,r),tds,rel_tol=1e-10,abs_tol=1e-10),
                    "iso predictive measured TDS arithmetic")
        if admitted and in_level:
            require(math.isfinite(tds) and tds >= 0.0, "iso candidate cost")
            eligible.append((tds, int(r["trial"])))
    require(eligible and eligible[0] == (anchor, 0), "iso anchor mismatch")
    best_tds, best_index = min(eligible)
    selected, verified = int(end["selected"]), int(end["verified"])
    require(selected == native["selected_index"] and bool(verified) == native["verified"]
            and verified in (0, 1), "iso terminal mismatch")
    if best_tds+1e-12 < anchor:
        require(selected >= 0 and any(i == selected and math.isclose(t, best_tds, rel_tol=1e-10, abs_tol=1e-10)
                                      for t, i in eligible), "iso selection not minimum eligible TDS")
    else:
        require(selected == -1 and not verified, "iso selection without TDS improvement")
    if verified:
        require(abs(finite(end, "fresh_lufs")-target) <= tolerance and
                finite(end, "fresh_tds") < anchor, "iso fresh verification")
    nomination = native_rows(report, "V3_ISO_NOMINATION", case)
    require(len(nomination) == int(native["nomination"] is not None), "iso nomination count")
    if nomination:
        n = nomination[0]
        require(abs(finite(n,"predicted_lufs")-target) <= tolerance and
                finite(n,"predicted_tds") < finite(n,"best_tds"), "iso projected constraint")
    return {"case":case,"target_lufs":target,"anchor_tds":anchor,"eligible":len(eligible),
            "claims":len(trials),"selected":selected,"verified":bool(verified),
            "best_measured_tds":best_tds,
            "fresh_lufs":finite(end,"fresh_lufs") if verified else None,
            "fresh_tds":finite(end,"fresh_tds") if verified else None,
            "fresh_domains":iso_fresh_domains(report,case,"predictive",verified,
                                               finite(end,"fresh_tds") if verified else None),
            "headroom":headroom,
            "scope":"iso_anchor_predictive_research_v2_baseline_unconstrained"}


def verify_iso_control(report, case, cap, predictive):
    rows = native_rows(report, "V3_ISO_CONTROL_TRIAL", case)
    ends = native_rows(report, "V3_ISO_CONTROL_END", case)
    v3 = native_rows(report, "V3_ISO_TRIAL", case)
    require(len(ends) == 1, "missing or duplicate iso control end")
    end = ends[0]
    prefix, claims, attempted, selected, verified = (int(end[k]) for k in
        ("prefix", "claims", "attempted", "selected", "verified"))
    require(prefix == cap-1 and attempted in (0,1) and verified in (0,1)
            and claims == prefix+attempted == len(rows) and len(v3) >= prefix
            and [int(r["trial"]) for r in rows] == list(range(claims)),
            "iso control budget or trace")
    target, anchor = predictive["target_lufs"], predictive["anchor_tds"]
    eligible = []
    for i, row in enumerate(rows):
        if i < prefix:
            for k in ("native_admitted","actual_lufs","tds","peak","protected","stereo","T","D","S","L"):
                require(row[k] == v3[i][k], "iso control shared prefix mismatch")
        admitted, flag = int(row["native_admitted"]), int(row["eligible"])
        level, tds = float(row["actual_lufs"]), float(row["tds"])
        require(admitted in (0,1) and flag in (0,1) and
                bool(flag) == (bool(admitted) and math.isfinite(level) and abs(level-target)<=0.05),
                "iso control eligibility")
        if admitted:
            require(all(int(row[k])==1 for k in ("peak","protected","stereo")) and
                    math.isclose(iso_cost_from_row(report,case,row),tds,rel_tol=1e-10,abs_tol=1e-10),
                    "iso control protections or TDS arithmetic")
        if flag:
            require(math.isfinite(tds) and tds>=0.0, "iso control cost")
            eligible.append((tds,i))
    require(eligible and eligible[0] == (anchor,0), "iso control anchor mismatch")
    best, _ = min(eligible)
    if best+1e-12 < anchor:
        require(selected >= 0 and any(i == selected and math.isclose(t,best,rel_tol=1e-10,abs_tol=1e-10)
                                      for t,i in eligible), "iso control selection")
    else:
        require(selected == -1 and not verified, "iso control nonimproving selection")
    if verified:
        require(abs(finite(end,"fresh_lufs")-target)<=0.05 and
                finite(end,"fresh_tds")<anchor, "iso control independent replay")
    require(math.isclose(finite(end,"selected_tds"),best,rel_tol=1e-10,abs_tol=1e-10),
            "iso control minimum TDS")
    elapsed = {k:int(end[k]) for k in ("v3_elapsed_us","control_elapsed_us")}
    require(min(elapsed.values())>=0, "iso control elapsed")
    return {"case":case,"scope":"shared_prefix_measured_tds_control_not_canonical_v2",
            "prefix":prefix,"cap":cap,"control_claims":claims,"control_attempted":bool(attempted),
            "control_eligible":len(eligible),"control_selected":selected,"control_verified":bool(verified),
            "control_best_measured_tds":best,"v3_best_measured_tds":predictive["best_measured_tds"],
            "control_fresh_tds":finite(end,"fresh_tds") if verified else None,
            "control_fresh_lufs":finite(end,"fresh_lufs") if verified else None,
            "control_fresh_domains":iso_fresh_domains(report,case,"control",verified,
                                                        finite(end,"fresh_tds") if verified else None),
            "v3_fresh_tds":predictive["fresh_tds"],
            "paired_fresh_delta":predictive["fresh_tds"]-finite(end,"fresh_tds")
                if verified and predictive["verified"] else None,**elapsed}


def verify_iso_iterative(report, case, cap, predictive, residual_priority=False):
    marker = "V3_ISO_ITER_PRIORITY" if residual_priority else "V3_ISO_ITER"
    rows = native_rows(report, marker + "_TRIAL", case)
    ends = native_rows(report, marker + "_END", case)
    require(len(ends)==1 and 1<=len(rows)<=cap, "iterative trace missing or over cap")
    end = ends[0]
    require(int(end["cap"])==cap and int(end["claims"])==len(rows) and
            [int(r["trial"]) for r in rows]==list(range(len(rows))), "iterative claim accounting")
    target, anchor = predictive["target_lufs"], predictive["anchor_tds"]
    best, index, admitted_count, corrections = anchor, 0, 0, 0
    for i, row in enumerate(rows):
        flags = {k:int(row[k]) for k in ("correction","measured","admitted","eligible","accepted","peak","protected","stereo")}
        require(all(v in (0,1) for v in flags.values()), "iterative invalid flags")
        level, tds = float(row["actual_lufs"]), float(row["tds"])
        admitted = bool(flags["admitted"])
        if admitted:
            admitted_count += 1
            require(all(flags[k] for k in ("measured","peak","protected","stereo")),
                    "iterative admitted without protections")
            require(math.isclose(iso_cost_from_row(report,case,row),tds,rel_tol=1e-10,abs_tol=1e-10),
                    "iterative measured TDS arithmetic")
        eligible = admitted and math.isfinite(tds) and tds>=0 and math.isfinite(level) and abs(level-target)<=0.05
        require(bool(flags["eligible"])==eligible, "iterative eligibility")
        if i==0:
            require(eligible and level==target and tds==anchor and not flags["correction"],
                    "iterative common anchor")
        accepted = i>0 and eligible and tds+1e-12<best
        require(bool(flags["accepted"])==accepted, "iterative incumbent update")
        if accepted:
            best, index = tds, i
        if flags["correction"]:
            corrections += 1
            require(i>1 and int(rows[i-1]["correction"])==0 and int(rows[i-1]["admitted"])==1
                    and row["axis"]==rows[i-1]["axis"]
                    and abs(float(rows[i-1]["actual_lufs"])-target)>0.05,
                    "iterative correction without charged precursor")
    selected, fresh, verified = (int(end[k]) for k in ("selected","fresh","verified"))
    require(int(end["receipts"])==admitted_count and selected==(index if index else -1)
            and fresh==int(index!=0) and verified in (0,1) and verified<=fresh,
            "iterative terminal accounting")
    require(math.isclose(finite(end,"selected_tds"),best,rel_tol=1e-10,abs_tol=1e-10),
            "iterative terminal TDS")
    if verified:
        require(abs(finite(end,"fresh_lufs")-target)<=0.05 and finite(end,"fresh_tds")<anchor,
                "iterative fresh constraint")
        require(math.isclose(iso_cost_from_row(report,case,end),finite(end,"fresh_tds"),
                             rel_tol=1e-10,abs_tol=1e-10), "iterative fresh TDS arithmetic")
    elapsed = int(end["elapsed_us"])
    require(elapsed>=0,"iterative elapsed")
    fresh_tds = finite(end,"fresh_tds") if verified else None
    return {"case":case,"scope":"v2_style_iterative_research_not_canonical_idir",
            "residual_priority":residual_priority,
            "cap":cap,"claims":len(rows),"receipts":admitted_count,"corrections":corrections,
            "selected":selected,"verified":bool(verified),"best_tds":best,
            "fresh_tds":fresh_tds,"fresh_lufs":finite(end,"fresh_lufs") if verified else None,
            "fresh_domains":{k:finite(end,k) for k in "TDSL"} if verified else None,
            "elapsed_us":elapsed,
            "v3_minus_iterative":predictive["fresh_tds"]-fresh_tds
                if verified and predictive["verified"] else None}



def parse_private_iso(report, case, cap, result, expected):
    mode = rows(report, "V3_PRIVATE_ISO_MODE", case)
    require(len(mode)==int(expected), "private iso mode mismatch")
    if not expected:
        return None
    require(mode[0].get("policy")=="anchor_tds_headroom_v2" and mode[0].get("development_only")=="1",
            "unknown private iso policy")
    out = {"policy":"anchor_tds_headroom_v2", "scope":"development_only_matched_refinement",
           "canonical_v2":"unconstrained_baseline_not_equal_loudness"}
    refused = rows(report,"V3_ISO_COHORT_REFUSAL",case)
    if refused:
        require(len(refused)==1 and refused[0]["reason"] in ("fixed","anchor"),
                "invalid private iso refusal")
        for marker in ("V3_ISO_POLICY","V3_ISO_END","V3_ISO_CONTROL_END",
                       "V3_ISO_ITER_END","V3_ISO_ITER_PRIORITY_END"):
            require(not rows(report,marker,case), "refusal cannot carry a selected iso result")
        reason=refused[0]["reason"]
        if reason=="fixed":
            require(result["status"]=="fixed_unavailable", "iso Fixed refusal mismatch")
        else:
            require(result["status"]=="not_both_verified" and
                    result["engines"]["V3"]["claims"]==result["engines"]["V2"]["claims"]==1 and
                    result["engines"]["V3"]["receipts"]==result["engines"]["V2"]["receipts"]==0 and
                    int(refused[0]["claims"])==1 and
                    all(int(refused[0][k]) in (0,1) for k in ("measured","peak","protected","stereo")),
                    "iso anchor refusal mismatch")
        return {**out,"status":"unavailable_"+reason}
    require(result["status"]!="fixed_unavailable", "missing iso Fixed refusal")
    predictive=verify_iso_research(report,case,cap)
    control=verify_iso_control(report,case,cap,predictive)
    iterative=verify_iso_iterative(report,case,cap,predictive)
    guided=verify_iso_iterative(report,case,cap,predictive,residual_priority=True)
    require(predictive["verified"]==bool(result["engines"]["V3"]["verified"]),
            "private predictive terminal mismatch")
    predictive["elapsed_us"]=control["v3_elapsed_us"]
    return {**out,"status":"measured","predictive":predictive,"shared_prefix_control":control,
            "iterative":iterative,"residual_guided":guided}


def verify_terminal_host(report,case,predictive):
    fixed=rows(report,"V3_NEAR_NEUTRAL_FIXED",case)
    expanded=rows(report,"V3_TERMINAL_HOST_FIXED",case)
    require(len(fixed)==len(expanded)==1 and expanded[0]["equivalent"]=="1",
            "terminal host Fixed identity witness")
    for k in "TDSL":
        require(math.isclose(finite(fixed[0],k),finite(expanded[0],k),
                    rel_tol=1e-10,abs_tol=1e-10),"terminal host Fixed numerical drift")
    outcomes=rows(report,"V3_TERMINAL_HOST_END",case)
    require(len(outcomes)==4,"terminal host comparison incomplete")
    arms={}
    for row in outcomes:
        mode,engine=row["placement"],row["engine"]
        require(mode in ("upstream","terminal") and engine in ("predictive","iterative"),
                "unknown terminal host arm")
        key=mode+"_"+engine
        require(key not in arms,"duplicate terminal host arm")
        claims,receipts,fresh,verified=(int(row[k]) for k in ("claims","receipts","fresh","verified"))
        require(int(row["cap"])==8 and 1<=claims<=8 and 1<=receipts<=claims and
                0<=fresh<=1 and verified in (0,1) and verified<=fresh,"terminal host accounting")
        anchor,target=finite(row,"anchor_tds"),finite(row,"target_lufs")
        require(math.isclose(anchor,predictive["anchor_tds"],rel_tol=0,abs_tol=1e-10) and
                math.isclose(target,predictive["target_lufs"],rel_tol=0,abs_tol=1e-10),
                "terminal host anchor drift")
        tds,lufs=finite(row,"final_tds"),finite(row,"final_lufs")
        require((verified and 0<=tds<anchor-1e-12 and abs(lufs-target)<=0.05) or
                (not verified and tds==-1.0),"terminal host final evidence")
        elapsed=int(row["elapsed_us"])
        require(elapsed>=0,"terminal host elapsed accounting")
        arms[key]={"claims":claims,"receipts":receipts,"fresh":fresh,"verified":bool(verified),"elapsed_us":elapsed,
                   "tds":tds if verified else None,"lufs":lufs if verified else None}
    return {"case":case,"anchor_tds":predictive["anchor_tds"],"target_lufs":predictive["target_lufs"],
            "scope":"native_host_expanded_neutral_fixture_not_apply","arms":arms}



def parse_private_terminal(report,case,cap,iso,expected):
    mode=rows(report,"V3_PRIVATE_TERMINAL_MODE",case)
    require(len(mode)==int(expected),"private terminal mode mismatch")
    if not expected:
        require(not rows(report,"V3_TERMINAL_HOST_END",case) and
                not rows(report,"V3_TERMINAL_HOST_FIXED",case),"unexpected terminal evidence")
        return None
    require(cap==8 and iso is not None and mode[0].get("policy")=="neutral_terminal_v1"
            and mode[0].get("development_only")=="1","unknown private terminal policy")
    if iso["status"]!="measured":
        require(not rows(report,"V3_TERMINAL_HOST_END",case) and
                not rows(report,"V3_TERMINAL_HOST_FIXED",case),"terminal results on refused anchor")
        return {"policy":"neutral_terminal_v1","status":iso["status"]}
    return {"policy":"neutral_terminal_v1","status":"measured",
            **verify_terminal_host(report,case,iso["predictive"])}


def parse_report(report, profile, external_expected=False, iso_online=None, terminal_online=None):
    if iso_online is None:
        iso_online=os.environ.get("RGS_V3_ISO_ONLINE")=="1"
    if terminal_online is None:
        terminal_online=os.environ.get("RGS_V3_TERMINAL_ONLINE")=="1"
    require(not terminal_online or (iso_online and profile=="selective"),"terminal pilot requires online iso Selective")
    case, selector, cap = PROFILES[profile]
    require("Maximum amount of warnings exceeded" not in report, "truncated report")
    require("FAIL!" not in report and "QFATAL" not in report, "native test failed")
    require(re.search(r"\bPASS\s*:.*v3NativeJointKnownGainCompressor\(" +
                      re.escape(selector) + r"\)", report), "selected case did not pass")
    intake = rows(report, "V3_PRIVATE_MUSIC_INPUT", case)
    require(len(intake) == 1, "missing or duplicate WAV intake")
    frames = {name: int(intake[0][name]) for name in ("prepared_frames", "reference_frames")}
    require(all(144000 <= n <= 28800000 for n in frames.values()), "invalid decoded frames")
    outcome = rows(report, "V3_STEREO_ACTUATOR", case)
    require(len(outcome) == 1, "missing or duplicate native outcome")
    gate = rows(report, "V3_STEREO_ACTUATOR_GATE", case)
    tonal_gate = rows(report, "V3_ALL_DOMAIN_GATE", case)
    require(len(gate) == len(tonal_gate) == 1, "missing or duplicate Fixed gate")
    corrective = {"T": int(tonal_gate[0]["tonal"]),
                  **{k: int(gate[0][name]) for k, name in
                     (("D", "dynamics"), ("S", "stereo"), ("L", "loudness"))}}
    require(all(v in (0, 1) for v in corrective.values()), "invalid Fixed domain flag")
    cost_status = int(gate[0]["cost_status"])
    require(cost_status >= 0, "invalid Fixed cost status")
    cost_valid = int(gate[0]["cost_valid"])
    require(cost_valid in (0, 1), "invalid Fixed cost validity flag")
    eligible = bool(cost_valid and all(corrective.values()))
    init = parse_near_neutral_init(report, case)
    fixed_cost = rows(report, "V3_NEAR_NEUTRAL_FIXED", case)
    require(len(fixed_cost) == int(eligible), "near-neutral Fixed diagnostic count")
    result = {"profile": profile, "cap": cap, **frames, "initialization": init,
              "fixed": {"corrective": corrective, "cost_status": cost_status,
                        "cost_valid": bool(cost_valid)},
              "external_observation": parse_external(report, case, external_expected),
              "level_matched": parse_level_matched(report, case, external_expected)}
    matches = rows(report, "V3_V2_MATCHED_REFINEMENT", case)
    domains = rows(report, "V3_V2_MATCHED_DOMAINS", case)
    if outcome[0].get("unavailable") == "fixed":
        require(not eligible and not matches and not domains, "inconsistent Fixed refusal")
        result["status"]="fixed_unavailable"
        result["iso_online"]=parse_private_iso(report,case,cap,result,iso_online)
        result["terminal_online"]=parse_private_terminal(report,case,cap,result["iso_online"],terminal_online)
        return result
    require(eligible, "comparison without eligible Fixed")
    policy = rows(report, "V3_SIGNED_PROBE_POLICY", case)
    require(len(policy) == 1 and policy[0].get("policy") == "signed_neutral_v1"
            and finite(policy[0], "ratio_radius") == 0.05
            and int(policy[0]["side_sign"]) == int(policy[0]["deq_sign"]) == -1
            and int(policy[0]["selective"]) == int(profile == "selective"),
            "missing or inconsistent signed probe policy")
    result["probe_policy"] = {"policy": "signed_neutral_v1", "ratio_radius": 0.05,
                              "side_sign": -1, "deq_sign": -1,
                              "axes": [0, 2, 3, 4, 5, 6] if profile == "selective" else list(range(8))}
    result["fixed"]["balanced"] = finite(fixed_cost[0], "Jbalanced")
    result["fixed"]["domains"] = {k: finite(fixed_cost[0], k) for k in "TDSL"}
    require(len(matches) == 2 and {r["engine"] for r in matches} == {"V2", "V3"},
            "missing or duplicate comparison")
    engines = {}
    for row in matches:
        engine = row["engine"]
        counts = {k: int(row[k]) for k in ("claims", "receipts", "fresh", "verified", "elapsed_us")}
        require(int(row["cap"]) == cap and 0 <= counts["receipts"] <= counts["claims"] <= cap
                and counts["fresh"] in (0, 1) and counts["verified"] in (0, 1)
                and counts["elapsed_us"] >= 0, "native budget accounting")
        d = [v for v in domains if v.get("engine") == engine]
        if counts["verified"]:
            require(counts["fresh"] == 1 and len(d) == 1, "missing verified native domains")
            counts.update(balanced=finite(row, "Jbalanced"), diagnostic=finite(row, "Jdiagnostic"),
                          domains={k: finite(d[0], k) for k in "TDSL"})
        else:
            require(not d, "unverified engine with verified domains")
            counts.update(balanced=None, diagnostic=None, domains=None)
        engines[engine] = counts
    require(all(d.get("engine") in engines for d in domains), "unknown domain record")
    v2, v3 = engines["V2"], engines["V3"]
    for k in ("claims", "receipts", "fresh", "verified"):
        require(int(outcome[0][k]) == v3[k], "V3 outcome mismatch")
    if v3["verified"]:
        require(math.isclose(finite(outcome[0], "Jbalanced"), v3["balanced"],
                             rel_tol=1e-10, abs_tol=1e-12), "V3 selected score mismatch")
    result.update(status="verified_pair" if v2["verified"] and v3["verified"] else "not_both_verified",
                  engines=engines, v3_trace=parse_v3_trace(report, case, cap),
                  v2_trace=parse_v2_trace(report, case, cap))
    result["common_anchor"] = reconcile_common_anchor(report, case, result["v2_trace"], result["v3_trace"])
    result["domain_contributions"] = paired_contributions(result["fixed"]["domains"], engines,
                                                            result["level_matched"])
    result["controlled_replay"] = parse_controlled_replay(report, case, result["fixed"]["domains"],
                                    {k: engines[k]["receipts"] for k in ("V2", "V3")})
    result["iso_online"]=parse_private_iso(report,case,cap,result,iso_online)
    result["terminal_online"]=parse_private_terminal(report,case,cap,result["iso_online"],terminal_online)
    return result


def execute(exe, prepared, reference, profile, timeout, log, external=None, iso_online=None, terminal_online=None):
    _, selector, _ = PROFILES[profile]
    env = os.environ.copy()
    if iso_online is not None:
        env.pop("RGS_V3_ISO_ONLINE",None)
        if iso_online:
            env["RGS_V3_ISO_ONLINE"]="1"
    if terminal_online is not None:
        env.pop("RGS_V3_TERMINAL_ONLINE",None)
        if terminal_online:
            env["RGS_V3_TERMINAL_ONLINE"]="1"
    require(env.get("RGS_V3_TERMINAL_ONLINE")!="1" or
            (env.get("RGS_V3_ISO_ONLINE")=="1" and profile=="selective"),
            "terminal pilot requires online iso Selective")
    if env.get("RGS_V3_ISO_ONLINE")=="1":
        require(env.get("RGS_V3_CONTROLLED_LEVEL")!="1",
                "choose online iso OR retrospective controlled replay")
    env.update(RGS_V3_MUSIC_PREPARED=str(prepared.resolve()),
               RGS_V3_MUSIC_REFERENCE=str(reference.resolve()))
    env.pop("RGS_V3_MUSIC_EXTERNAL", None)
    if external is not None:
        env["RGS_V3_MUSIC_EXTERNAL"] = str(external.resolve())
    env.setdefault("QT_QPA_PLATFORM", "offscreen")
    # Keep an explicit operator override, otherwise let the subprocess
    # timeout govern full-length music rather than Qt's five-minute default.
    env.setdefault("QTEST_FUNCTION_TIMEOUT", str(min(2147483647, max(1, timeout * 1000))))
    with tempfile.TemporaryDirectory(prefix="rgs-v3-local-") as work:
        cmd = [str(exe), "v3NativeJointKnownGainCompressor:" + selector,
               "-maxwarnings", "0", "-o", "report.txt,txt"]
        proc = subprocess.run(cmd, cwd=work, env=env, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, timeout=timeout, check=False)
        report = Path(work) / "report.txt"
        data = report.read_text(encoding="utf-8-sig", errors="replace") if report.exists() else ""
        log.write_text(data, encoding="utf-8")
        return proc.returncode, data


def write_json(path, data):
    temporary = path.with_suffix(".tmp")
    temporary.write_text(json.dumps(data, indent=2, sort_keys=True, allow_nan=False) + "\n",
                         encoding="utf-8")
    temporary.replace(path)


def sha256_file(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def summarize_level_matched(records):
    """Report only paired measured diagnostics, never infer missing values."""
    out = {"paired_measured": 0, "unavailable": 0, "deltas": []}
    by_track = {}
    for r in records:
        level = r.get("level_matched", {})
        a, b = level.get("V2", {}), level.get("V3", {})
        if a.get("status") != "measured" or b.get("status") != "measured":
            out["unavailable"] += 1
            continue
        out["paired_measured"] += 1
        delta = {k: b["domains"][k]-a["domains"][k] for k in "TDSL"}
        out["deltas"].append({"track": r["track"], "reference": r["reference"],
                              "domain_v3_minus_v2": delta,
                              "balanced_v3_minus_v2": b["balanced"]-a["balanced"]})
        by_track.setdefault(r["track"], []).append(delta)
    # Track-macro average, not 21 independent pieces of musical evidence.
    out["measured_tracks"] = len(by_track)
    out["track_macro_mean_domain_delta"] = {
        k: sum(sum(row[k] for row in group)/len(group) for group in by_track.values())/len(by_track)
        for k in "TDSL"} if by_track else None
    return out


def summarize(records, profiles, expected_pairs):
    result = {}
    for profile in profiles:
        subset = [r for r in records if r["profile"] == profile]
        counts = {s: sum(r["status"] == s for r in subset) for s in
                  ("verified_pair", "fixed_unavailable", "not_both_verified", "execution_error")}
        require(sum(counts.values()) == len(subset), "unknown record status")
        verified = [r for r in subset if r["status"] == "verified_pair"]
        deltas = []
        for r in verified:
            v2, v3 = r["engines"]["V2"], r["engines"]["V3"]
            delta = {k: v3["domains"][k] - v2["domains"][k] for k in "TDSL"}
            tds = [delta[k] for k in "TDS"]
            relation = ("equal" if all(v == 0 for v in tds) else
                        "v3_lower_without_regression" if all(v <= 0 for v in tds) else
                        "v2_lower_without_regression" if all(v >= 0 for v in tds) else "mixed")
            deltas.append({"track": r["track"], "reference": r["reference"],
                           "balanced_v3_minus_v2": v3["balanced"] - v2["balanced"],
                           "domain_v3_minus_v2": delta,
                           "tds_relation": relation,
                           "elapsed_us_v3_minus_v2": v3["elapsed_us"] - v2["elapsed_us"],
                           "claims_v3_minus_v2": v3["claims"] - v2["claims"]})
        values = [r["balanced_v3_minus_v2"] for r in deltas]
        result[profile] = {
            "expected_pairs": expected_pairs, "attempted_pairs": len(subset),
            "complete": len(subset) == expected_pairs, "status_counts": counts,
            "verified_balanced_lower_v3": sum(v < 0 for v in values),
            "verified_balanced_equal": sum(v == 0 for v in values),
            "verified_balanced_lower_v2": sum(v > 0 for v in values),
            "verified_domain_lower_counts": {
                k: {"v3": sum(r["domain_v3_minus_v2"][k] < 0 for r in deltas),
                    "equal": sum(r["domain_v3_minus_v2"][k] == 0 for r in deltas),
                    "v2": sum(r["domain_v3_minus_v2"][k] > 0 for r in deltas)}
                for k in "TDSL"},
            "verified_tds_relation_counts": {
                k: sum(r["tds_relation"] == k for r in deltas) for k in
                ("equal", "v3_lower_without_regression", "v2_lower_without_regression", "mixed")},
            "fixed_unavailable_noncorrective_counts": {
                k: sum(r["status"] == "fixed_unavailable" and not r["fixed"]["corrective"][k]
                       for r in subset) for k in "TDSL"},
            "fixed_unavailable_invalid_cost_count": sum(
                r["status"] == "fixed_unavailable" and not r["fixed"]["cost_valid"]
                for r in subset),
            "common_anchor_status_counts": {
                k: sum(r.get("common_anchor", {}).get("status") == k for r in subset)
                for k in ("admitted", "measured_refused", "unavailable")},
            "verified_pair_deltas": deltas,
            "level_matched_diagnostic": summarize_level_matched(subset)}
    return result


def selftest_level_matched():
    case = PROFILES["wide"][0]
    terminal = f"V3_STEREO_ACTUATOR case={case} selected=9"
    measured = (f"V3_LEVEL_MATCHED case={case} engine=V2 status=measured frames=864000 "
                "gain_db=-3 reference_lufs=-15 actual_lufs=-15.01 Jbalanced=0.5 "
                "T=1 D=2 S=3 L=0.01 linear_peak=0.9")
    other = f"V3_LEVEL_MATCHED case={case} engine=V3 unavailable=pcm_digest"
    report = "\n".join((terminal, measured, other))
    parsed = parse_level_matched(report, case, False)
    require(parsed["V2"]["gain_db"] == -3 and parsed["V3"]["reason"] == "pcm_digest",
            "compensated parser selftest")
    for bad in (report + "\n" + measured, report.replace("-15.01", "-14.9"),
                report.replace("gain_db=-3", "gain_db=25"),
                report.replace("pcm_digest", "unexpected")):
        try:
            parse_level_matched(bad, case, False)
        except ValueError:
            pass
        else:
            raise ValueError("invalid level match accepted")
    fixed = f"V3_STEREO_ACTUATOR case={case} unavailable=fixed"
    require(all(v["status"] == "fixed_unavailable"
                for v in parse_level_matched(fixed, case, True).values()),
            "compensated fixed refusal selftest")
    v2, v3 = {"status": "measured", "domains": dict.fromkeys("TDSL", 2.0), "balanced": 2.0}, {
        "status": "measured", "domains": dict.fromkeys("TDSL", 1.0), "balanced": 1.0}
    records = [{"track": "01", "reference": "A", "level_matched": {"V2": v2, "V3": v3}},
               {"track": "01", "reference": "B", "level_matched": {"V2": v2, "V3": v3}},
               {"track": "02", "reference": "A", "level_matched": {"V2": v3, "V3": v2}},
               {"track": "03", "reference": "A", "level_matched": parsed}]
    agg = summarize_level_matched(records)
    require(agg["paired_measured"] == 3 and agg["unavailable"] == 1
            and agg["measured_tracks"] == 2 and not any(agg["track_macro_mean_domain_delta"].values()),
            "track macro diagnostic selftest")
    print("V3_LEVEL_MATCHED_SELFTEST_OK")


def selftest_summary():
    v2 = {"balanced": 2.0, "domains": dict.fromkeys("TDSL", 1.0), "elapsed_us": 10, "claims": 7}
    v3 = {"balanced": 1.0, "domains": dict.fromkeys("TDSL", 0.5), "elapsed_us": 13, "claims": 8}
    records = [
        {"profile": "wide", "track": "01", "reference": "ORIGINAL",
         "status": "verified_pair", "engines": {"V2": v2, "V3": v3}},
        {"profile": "wide", "track": "01", "reference": "BANDLAB_A",
         "status": "fixed_unavailable", "fixed": {"corrective": {"T": 0, "D": 1, "S": 0, "L": 1},
                                                    "cost_valid": True}},
        {"profile": "wide", "track": "01", "reference": "BANDLAB_B", "status": "execution_error"}]
    a = summarize(records, ("wide", "selective"), 3)
    w = a["wide"]
    require(w["complete"] and w["verified_balanced_lower_v3"] == 1
            and w["status_counts"]["fixed_unavailable"] == 1
            and w["status_counts"]["execution_error"] == 1
            and w["fixed_unavailable_noncorrective_counts"] == {"T": 1, "D": 0, "S": 1, "L": 0}
            and w["verified_pair_deltas"][0]["balanced_v3_minus_v2"] == -1
            and w["verified_pair_deltas"][0]["elapsed_us_v3_minus_v2"] == 3
            and w["verified_tds_relation_counts"]["v3_lower_without_regression"] == 1
            and w["verified_domain_lower_counts"]["L"]["v3"] == 1
            and not a["selective"]["complete"], "summary selftest failed")
    invalid = {"profile": "wide", "track": "02", "reference": "ORIGINAL",
               "status": "fixed_unavailable",
               "fixed": {"corrective": dict.fromkeys("TDSL", 1), "cost_valid": False}}
    b = summarize([invalid], ("wide",), 1)["wide"]
    require(b["fixed_unavailable_invalid_cost_count"] == 1
            and not any(b["fixed_unavailable_noncorrective_counts"].values()),
            "invalid-cost refusal accounting")
    for profile, (case, selector, cap) in PROFILES.items():
        def fake(valid, tonal):
            return "\n".join([
                f"PASS : v3NativeJointKnownGainCompressor({selector})",
                f"V3_PRIVATE_MUSIC_INPUT case={case} prepared_frames=864000 reference_frames=864000",
                f"V3_NEAR_NEUTRAL_INIT case={case} policy=near_neutral_v1 gain_db=0 ratio=1 side_db=0 peq_db=0 deq_range_db=-0.01 ts_attack_db=0 ts_sustain_db=0",
                *([f"V3_NEAR_NEUTRAL_FIXED case={case} Jbalanced=1 T=1 D=1 S=1 L=1"] if valid and tonal else []),
                f"V3_STEREO_ACTUATOR_GATE case={case} dynamics=1 stereo=1 loudness=1 cost_status=2 cost_valid={valid}",
                f"V3_ALL_DOMAIN_GATE case={case} tonal={tonal}",
                f"V3_STEREO_ACTUATOR case={case} unavailable=fixed"])
        for valid, tonal in ((0, 1), (1, 0), (0, 0)):
            require(parse_report(fake(valid, tonal), profile, iso_online=False)["status"] == "fixed_unavailable",
                    "valid refusal parser selftest")
        for bad in (fake(0, 1).replace("ratio=1 side_db", "ratio=1.5 side_db"),
                    fake(0, 1).replace("V3_NEAR_NEUTRAL_INIT", "OLD_INIT")):
            try:
                parse_report(bad, profile, iso_online=False)
            except ValueError:
                pass
            else:
                raise ValueError("unattested or inconsistent initialization accepted")
        try:
            parse_report(fake(1, 1), profile, iso_online=False)
        except ValueError as exc:
            require(str(exc) == "inconsistent Fixed refusal", "wrong refusal rejection")
        else:
            raise ValueError("eligible Fixed falsely refused")
    fixed = dict(zip("TDSL", (4.0, 2.0, 1.0, 0.5)))
    a, b = dict(zip("TDSL", (2.0, 1.0, 0.5, 0.4))), dict(zip("TDSL", (2.1, 1.1, 0.6, 0.0)))
    def engine(loss):
        return {"verified": 1, "domains": loss,
                "balanced": sum(domain_contributions(fixed, loss).values())}
    pair = paired_contributions(fixed, {"V2": engine(a), "V3": engine(b)}, {})["raw"]
    require(pair["tds_delta"] > 0 and pair["loudness_delta"] < 0 and
            sum(pair["delta"].values()) < 0, "Loudness trade-off selftest")
    print("V3_PRIVATE_CORPUS_SUMMARY_SELFTEST_OK")


def manifest_pairs(root, manifest):
    # Explicit, complete plan declared before either partition is analyzed.
    root = root.resolve()
    try:
        plan = json.loads(manifest.read_text(encoding="utf-8-sig"))
    except (OSError, ValueError):
        raise ValueError("unreadable corpus manifest") from None
    require(isinstance(plan, dict) and set(plan) == {"schema", "tracks"}
            and plan["schema"] == "rgsml.v3.corpus-plan/1"
            and isinstance(plan["tracks"], list), "invalid corpus manifest schema")
    require(2 <= len(plan["tracks"]) <= 100, "manifest requires 2–100 tracks")
    result = {"development": [], "holdout": []}
    seen_tracks, seen_paths = set(), set()
    def file_for(relative):
        require(isinstance(relative, str) and relative and not Path(relative).is_absolute()
                and not Path(relative).drive, "expected relative WAV path")
        p = (root / relative).resolve()
        require(p.is_relative_to(root) and p.suffix.lower() == ".wav" and p.is_file(),
                "invalid or absent local WAV")
        require(p not in seen_paths, "WAV path reused in corpus plan")
        seen_paths.add(p)
        return p
    for track in plan["tracks"]:
        require(isinstance(track, dict) and set(track) ==
                {"id", "partition", "prepared", "references"}, "invalid track record")
        tid, part, refs = track["id"], track["partition"], track["references"]
        require(isinstance(tid, str) and re.fullmatch(r"[0-9]{2,3}", tid)
                and tid not in seen_tracks, "invalid or repeated anonymous track ID")
        require(isinstance(part, str) and part in result, "invalid track partition")
        require(isinstance(refs, list) and 1 <= len(refs) <= 20, "invalid reference count")
        seen_tracks.add(tid)
        p = file_for(track["prepared"])
        seen_refs = set()
        for ref in refs:
            require(isinstance(ref, dict) and set(ref) == {"id", "file"}, "invalid reference record")
            rid = ref["id"]
            require(isinstance(rid, str)
                    and re.fullmatch(r"(?:ORIGINAL|BANDLAB|MATCHERING|SONGMASTR|OTHER)(?:_[A-Z0-9]{1,8})?", rid)
                    and rid not in seen_refs, "invalid or repeated anonymous reference ID")
            seen_refs.add(rid)
            r = file_for(ref["file"])
            require(not p.samefile(r), "prepared/reference must be distinct files")
            result[part].append((tid, rid, p, r))
    require(all(result.values()), "both partitions require at least one track")
    # Reject aliases (hard links) and byte-identical assets across distinct file
    # entries before execution. Digests and paths remain strictly local.
    digests = set()
    for p in sorted(seen_paths):
        digest = sha256_file(p)
        require(digest not in digests, "duplicate WAV bytes in corpus plan")
        digests.add(digest)
    return result


def selftest_manifest():
    with tempfile.TemporaryDirectory(prefix="rgs-v3-plan-") as directory:
        root = Path(directory)
        for i in range(5):
            (root / f"{i}.wav").write_bytes(bytes([i]))
        tracks = [
            {"id": "01", "partition": "development", "prepared": "0.wav",
             "references": [{"id": "BANDLAB", "file": "1.wav"},
                            {"id": "MATCHERING", "file": "2.wav"}]},
            {"id": "02", "partition": "holdout", "prepared": "3.wav",
             "references": [{"id": "SONGMASTR", "file": "4.wav"}]}]
        plan = root / "plan.json"
        def load():
            write_json(plan, {"schema": "rgsml.v3.corpus-plan/1", "tracks": tracks})
            return manifest_pairs(root, plan)
        result = load()
        require(len(result["development"]) == 2 and len(result["holdout"]) == 1,
                "variable corpus plan selftest failed")
        def refuses(reason):
            try:
                load()
            except ValueError as exc:
                require(str(exc) == reason, "unexpected manifest refusal")
            else:
                raise ValueError("invalid manifest accepted")
        tracks[1]["id"] = "01"
        refuses("invalid or repeated anonymous track ID")
        tracks[1]["id"] = "02"
        tracks[1]["references"][0]["file"] = "1.wav"
        refuses("WAV path reused in corpus plan")
        tracks[1]["references"][0]["file"] = "4.wav"
        (root / "4.wav").write_bytes(b"\x01")
        refuses("duplicate WAV bytes in corpus plan")
        (root / "4.wav").write_bytes(b"\x04")
        tracks[1]["partition"] = "development"
        refuses("both partitions require at least one track")
    print("V3_PRIVATE_CORPUS_MANIFEST_SELFTEST_OK")


def run_corpus(args):
    iso_online=os.environ.get("RGS_V3_ISO_ONLINE")=="1"
    require(not iso_online or args.partition=="development", "online iso is development only")
    require(os.environ.get("RGS_V3_TERMINAL_ONLINE")!="1" or (iso_online and args.profile=="selective"),
            "terminal pilot requires online iso Selective")
    profiles = tuple(PROFILES) if args.profile == "both" else (args.profile,)
    require(args.partition != "holdout" or args.profile != "both",
            "choose one frozen profile before evaluating holdout")
    require(args.partition != "holdout" or args.policy_id,
            "holdout requires an explicit frozen policy identifier")
    require(re.fullmatch(r"[A-Za-z0-9._-]{1,80}", args.policy_id) is not None
            if args.policy_id else True, "invalid anonymous policy identifier")
    if args.manifest:
        plan = manifest_pairs(args.corpus, args.manifest)
        pairs = plan[args.partition]
        anonymous_plan = {part: [[track, ref] for track, ref, _, _ in rows]
                          for part, rows in plan.items()}
    else:
        pairs = []
        for track in PARTITIONS[args.partition]:
            p = args.corpus / (track + "_PREPARED.wav")
            require(p.is_file(), "missing " + track + "_PREPARED.wav")
            for ref in REFERENCES:
                r = args.corpus / (track + "_REF_" + ref + ".wav")
                require(r.is_file(), "missing " + track + "_REF_" + ref + ".wav")
                require(not p.samefile(r), "prepared/reference must be distinct files")
                pairs.append((track, ref, p, r))
        anonymous_plan = {part: [[track, ref] for track in tracks for ref in REFERENCES]
                          for part, tracks in PARTITIONS.items()}
    args.output.mkdir(parents=True, exist_ok=False)
    summary = {"schema": "rgsml.v3.private-corpus/2", "partition": args.partition,
               "policy_id": args.policy_id, "scope": ("online_iso_development_not_full_automatch"
                    if iso_online else "matched_refinement_not_full_automatch"),
               "provenance": {"executable_sha256": sha256_file(args.exe),
                              "runner_sha256": sha256_file(Path(__file__))},
               "anonymous_plan": anonymous_plan, "records": []}
    failed = False
    for track, ref, p, r in pairs:
        for profile in profiles:
            label = track + "_" + ref + "_" + profile
            try:
                code, report = execute(args.exe, p, r, profile, args.timeout,
                                       args.output / (label + ".txt"))
                require(code == 0, "native test exit nonzero")
                row = parse_report(report, profile)
            except (ValueError, KeyError, OSError, subprocess.TimeoutExpired) as exc:
                # Do not expose paths, subprocess arguments or exception details
                # in the anonymous shareable summary.
                failed = True
                row = {"profile": profile, "status": "execution_error",
                       "reason": type(exc).__name__}
            summary["records"].append({"track": track, "reference": ref, **row})
            summary["comparison"] = summarize(summary["records"], profiles, len(pairs))
            write_json(args.output / "summary.json", summary)
            print(label + " " + row["status"], flush=True)
    return 1 if failed else 0


def write_synthetic_wav(path, rate=48000, seconds=18):
    # Artificial deterministic transport witness, not a musical corpus.
    frames = array.array("h")
    for i in range(rate * seconds):
        t = i / rate
        envelope = 0.42 + 0.22 * math.sin(2 * math.pi * 0.31 * t)
        mid = envelope * (0.32 * math.sin(2 * math.pi * 181 * t) +
                          0.16 * math.sin(2 * math.pi * 1103 * t))
        side = 0.08 * math.sin(2 * math.pi * 413 * t)
        frames.extend((round(32767 * (mid + side)), round(32767 * (mid - side))))
    if sys.byteorder != "little":
        frames.byteswap()
    with wave.open(str(path), "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(frames.tobytes())


def smoke(args):
    selftest_common_anchor()
    selftest_summary()
    selftest_level_matched()
    selftest_controlled_replay()
    selftest_manifest()
    args.output.mkdir(parents=True, exist_ok=False)
    with tempfile.TemporaryDirectory(prefix="rgs-v3-synthetic-") as directory:
        p = Path(directory) / "prepared.wav"
        r = Path(directory) / "reference.wav"
        write_synthetic_wav(p)
        r.write_bytes(p.read_bytes())
        for profile in PROFILES:
            code, report = execute(args.exe, p, r, profile, args.timeout,
                                   args.output / (profile + ".txt"))
            require(code == 0, "synthetic WAV transport test failed")
            row = parse_report(report, profile)
            require(row["prepared_frames"] == row["reference_frames"] == 864000,
                    "synthetic transport frame count mismatch")
            require(row["status"] == "fixed_unavailable", "identical WAV should not qualify all domains")
            require(not row["fixed"]["cost_valid"] or not all(row["fixed"]["corrective"].values()),
                    "identical WAV Fixed eligibility gate")
            print("V3_PRIVATE_WAV_SMOKE " + json.dumps(row, sort_keys=True, allow_nan=False))
        code, report = execute(args.exe, p, Path(directory) / "absent.wav", "wide",
                               args.timeout, args.output / "missing-reference.txt")
        require(code != 0 and "Private WAV pair must be readable full 48 kHz stereo" in report
                and not rows(report, "V3_PRIVATE_MUSIC_INPUT", PROFILES["wide"][0]),
                "missing reference was not explicitly refused")
        print("V3_PRIVATE_WAV_MISSING_REFERENCE_REFUSED")
        code, report = execute(args.exe, p, r, "wide", args.timeout,
                               args.output / "missing-external.txt", external=Path(directory) / "absent.wav")
        require(code != 0 and "External diagnostic WAV must be readable full 48 kHz stereo" in report
                and not rows(report, "V3_PRIVATE_MUSIC_INPUT", PROFILES["wide"][0]),
                "missing external was not explicitly refused")
        print("V3_PRIVATE_WAV_MISSING_EXTERNAL_REFUSED")
        # A supplied third resource cannot be silently ignored even when
        # Fixed legitimately refuses the original identical pair.
        code, report = execute(args.exe, p, r, "wide", args.timeout,
                               args.output / "external-fixed-refusal.txt", external=r)
        require(code == 0, "external intake Fixed refusal transport failed")
        parsed = parse_report(report, "wide", external_expected=True)
        require(parsed["external_observation"]["status"] == "fixed_unavailable"
                and all(v["status"] == "fixed_unavailable" for v in parsed["level_matched"].values()),
                "external Fixed refusal was not preserved")
        print("V3_PRIVATE_WAV_EXTERNAL_FIXED_REFUSAL_OK")
        code, report = execute(args.exe,p,r,"wide",args.timeout,
                               args.output / "iso-fixed-refusal.txt",iso_online=True)
        require(code==0,"online iso synthetic transport failed")
        parsed=parse_report(report,"wide",iso_online=True)
        require(parsed["iso_online"]["status"]=="unavailable_fixed",
                "online iso Fixed refusal not preserved")
        print("V3_PRIVATE_WAV_ISO_FIXED_REFUSAL_OK")
        code, report = execute(args.exe,p,r,"selective",args.timeout,
                               args.output / "terminal-fixed-refusal.txt",iso_online=True,terminal_online=True)
        require(code==0,"terminal pilot synthetic transport failed")
        parsed=parse_report(report,"selective",iso_online=True,terminal_online=True)
        require(parsed["terminal_online"]["status"]=="unavailable_fixed",
                "terminal pilot Fixed refusal not preserved")
        print("V3_PRIVATE_WAV_TERMINAL_FIXED_REFUSAL_OK")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="mode", required=True)
    for name in ("run", "smoke"):
        mode = modes.add_parser(name)
        mode.add_argument("--exe", required=True, type=Path)
        mode.add_argument("--output", required=True, type=Path)
        mode.add_argument("--timeout", type=int, default=3600)
        if name == "run":
            mode.add_argument("--corpus", required=True, type=Path)
            mode.add_argument("--manifest", type=Path, help="optional explicit local corpus plan")
            mode.add_argument("--partition", choices=tuple(PARTITIONS), required=True)
            mode.add_argument("--profile", choices=(*PROFILES, "both"), default="both")
            mode.add_argument("--policy-id", default="")
    args = parser.parse_args()
    args.exe = args.exe.resolve()
    try:
        require(args.exe.is_file() and args.timeout > 0, "invalid executable or timeout")
        return run_corpus(args) if args.mode == "run" else smoke(args)
    except (ValueError, KeyError, OSError, subprocess.TimeoutExpired) as exc:
        # Only controlled ValueError messages are safe for console display.
        print(str(exc) if isinstance(exc, ValueError) else type(exc).__name__, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
