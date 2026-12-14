"""Read native QTest receipts; diagnose matched-budget comparisons, not ranking policy."""
import json
import math
import re
import sys
from pathlib import Path
from run_private_music_corpus import (parse_v3_trace, parse_v2_trace, parse_external, parse_level_matched,
                                      reconcile_common_anchor, parse_controlled_replay, rows as native_rows)

PAIRS = ((12703, 29599), (13727, 30623), (46495, 63391))
EIGHT_AXIS_PAIRS = ((536991, 553887), (538015, 554911))
RETAINED_P2_PAIRS = ((3682719, 3699615),)
P2_DRIVE_PAIRS = ((7352735, 7369631),)
MARKERS = {
    "V3_STEREO_ACTUATOR": "outcome",
    "V3_STEREO_ACTUATOR_TRIAL": "trial",
    "V3_ALL_DOMAIN_TONAL": "tonal",
    "V3_STEREO_DOMAIN_LOSS": "domain",
    "V3_STEREO_ACTUATOR_MODEL": "model",
    "V3_PROJECTED_DOMAINS": "projection",
    "V3_RECALIBRATION": "recalibration",
}
PATTERN = re.compile(r"\b(" + "|".join(sorted(MARKERS, key=len, reverse=True)) + r") case=(\d+) (.*)")
DOMAINS = ("T", "D", "S", "L")

def require(condition, message):
    if not condition:
        raise ValueError(message)

def parse(report):
    rows = {case: {} for pair in PAIRS + EIGHT_AXIS_PAIRS + RETAINED_P2_PAIRS + P2_DRIVE_PAIRS for case in pair}
    rows[1585567] = {}
    rows[112031] = {}
    rows[243103] = {}
    for case in (274847,275871,308639):
        rows[case] = {}
    for line in report.splitlines():
        match = PATTERN.search(line)
        if not match:
            continue
        marker, case, payload = match.groups()
        case = int(case)
        if case not in rows:
            continue
        fields = dict(re.findall(r"(\w+)=([^\s]+)", payload))
        kind = MARKERS[marker]
        key = (kind, int(fields["trial"])) if "trial" in fields else (kind, None)
        require(key not in rows[case], f"duplicate receipt {case} {key}")
        rows[case][key] = fields
    return rows

def number(fields, key):
    value = float(fields[key])
    require(math.isfinite(value), f"nonfinite admitted receipt {key}")
    return value

def selected_costs(rows, trial):
    tonal = rows["tonal", trial]
    domain = rows["domain", trial]
    return {key: number(tonal if key == "T" else domain, key) for key in DOMAINS}

def outcome(rows):
    return rows["outcome", None]

def assess(p, c, pred, control, expected_claims=9):
    final_trial = expected_claims - 1
    a, b = outcome(pred), outcome(control)
    result = {"predictive_case": p, "control_case": c}
    if "unavailable" in a or "unavailable" in b:
        return dict(result, status="fixed_unavailable", predictive=a, control=b)
    for x in (a, b):
        for key in ("claims", "receipts", "selected", "fresh", "verified"):
            int(x[key])
    # Only a complete admitted anchor/axis prefix and one final trial qualify.
    if any(int(x["claims"]) != expected_claims or int(x["receipts"]) != expected_claims or
           int(x["selected"]) < 0 or int(x["fresh"]) != 1 or int(x["verified"]) != 1
           for x in (a, b)):
        return dict(result, status="not_full_matched_budget", predictive=a, control=b)
    for i in range(final_trial):
        pa, cb = pred["trial", i], control["trial", i]
        require(pa["measured"] == cb["measured"] == "1" and
                pa["admitted"] == cb["admitted"] == "1",
                f"matched prefix admission mismatch {p}/{c} {i}")
        require(math.isclose(number(pa, "Jbalanced"), number(cb, "Jbalanced"),
                             rel_tol=1e-10, abs_tol=1e-12),
                f"matched prefix aggregate mismatch {p}/{c} {i}")
        da, db = selected_costs(pred, i), selected_costs(control, i)
        for key in DOMAINS:
            require(math.isclose(da[key], db[key], rel_tol=1e-10, abs_tol=1e-12),
                    f"matched prefix domain mismatch {p}/{c} {i} {key}")
    ia, ib = int(a["selected"]), int(b["selected"])
    require(0 <= ia < expected_claims and 0 <= ib < expected_claims, "selection outside budget")
    ja, jb = number(a, "Jbalanced"), number(b, "Jbalanced")
    for rows, selected, total in ((pred, ia, ja), (control, ib, jb)):
        trial = rows["trial", selected]
        require(trial["admitted"] == "1" and trial["measured"] == "1", "invalid selected receipt")
        require(math.isclose(number(trial, "Jbalanced"), total, rel_tol=1e-10, abs_tol=1e-12),
                "selected aggregate mismatch")
    da, db = selected_costs(pred, ia), selected_costs(control, ib)
    anchor = selected_costs(pred, 0)
    # Loss values, not dB. Positive delta is worse; never change the objective.
    delta = {key: da[key] - db[key] for key in DOMAINS}
    relative = {key: 100.0 * delta[key] / db[key] if db[key] != 0.0 else None for key in DOMAINS}
    loudness_probes = [selected_costs(pred, i)["L"] for i in range(final_trial)]
    model = pred.get(("model", None))
    error = (100.0 * abs(number(model, "predicted") - number(pred["trial", final_trial], "Jbalanced")) /
             abs(number(pred["trial", final_trial], "Jbalanced"))
             if model and number(pred["trial", final_trial], "Jbalanced") != 0.0 else None)
    projection_diagnostic = None
    if model:
        projected = pred["projection", None]
        pd = {key: number(projected, key) for key in DOMAINS}
        fixed = {key: number(projected, "fixed" + key) for key in DOMAINS}
        actual_nomination = selected_costs(pred, final_trial)
        scales = {key: max(1.0, fixed[key]) for key in DOMAINS}
        mean_scale = sum(scales.values()) / 4.0
        contribution = {key: (pd[key] - actual_nomination[key]) / scales[key] * mean_scale / 4.0
                        for key in DOMAINS}
        projected_total = sum(pd[key] / scales[key] for key in DOMAINS) * mean_scale / 4.0
        measured_total = sum(actual_nomination[key] / scales[key] for key in DOMAINS) * mean_scale / 4.0
        require(math.isclose(projected_total, number(model, "predicted"), rel_tol=1e-8, abs_tol=1e-10),
                "projected domain aggregate mismatch")
        require(math.isclose(measured_total, number(pred["trial", final_trial], "Jbalanced"), rel_tol=1e-8, abs_tol=1e-10),
                "measured nomination domain aggregate mismatch")
        projection_diagnostic = dict(projected_domains=pd, measured_nomination_domains=actual_nomination,
                                     fixed_domains=fixed, signed_aggregate_error_contribution=contribution,
                                     dominant_error_domain=max(DOMAINS, key=lambda key: abs(contribution[key])))
    return dict(result, status="matched", claims=expected_claims, fresh=1,
                projection_diagnostic=projection_diagnostic,
                predictive_cost=ja, control_cost=jb,
                improvement_percent=100.0 * (jb-ja)/jb if jb != 0.0 else None,
                prediction_error_percent=error, predictive_domains=da, control_domains=db,
                delta_domains=delta, relative_delta_percent=relative,
                loudness_anchor=anchor["L"], loudness_best_shared_probe=min(loudness_probes),
                loudness_shared_probe_losses=loudness_probes,
                predictive_loudness_regression=delta["L"] > 0.0,
                predictive_pareto_dominated=all(delta[k] >= 0.0 for k in DOMAINS) and any(delta[k] > 0.0 for k in DOMAINS))

def verify_pair_arm(rows, case=112031, extra_cap=6):
    baseline, diagnostic = rows[46495], rows[case]
    a, b = outcome(baseline), outcome(diagnostic)
    if "unavailable" in a or "unavailable" in b:
        require("unavailable" in a and "unavailable" in b, "pair arm availability mismatch")
        return {"status": "fixed_unavailable"}
    base_claims, extra_claims = int(a["claims"]), int(b["claims"]) - int(a["claims"])
    require(0 <= extra_claims <= extra_cap, "pair arm budget mismatch")
    for key in ("selected", "fresh", "verified", "nominated"):
        require(a[key] == b[key], f"pair arm selection mismatch {key}")
    require(math.isclose(float(a["Jbalanced"]), float(b["Jbalanced"]), rel_tol=1e-10, abs_tol=1e-12)
            or (int(a["selected"]) < 0 and int(b["selected"]) < 0), "pair arm selected cost mismatch")
    for i in range(base_claims):
        pa, pb = baseline["trial", i], diagnostic["trial", i]
        for key in ("measured", "admitted"):
            require(pa[key] == pb[key], "pair arm shared prefix mismatch")
        if pa["measured"] == "1":
            require(math.isclose(number(pa, "Jbalanced"), number(pb, "Jbalanced"), rel_tol=1e-10, abs_tol=1e-12),
                    "pair arm shared score mismatch")
        if pa["admitted"] == "1":
            da, db = selected_costs(baseline, i), selected_costs(diagnostic, i)
            for key in DOMAINS:
                require(math.isclose(da[key], db[key], rel_tol=1e-10, abs_tol=1e-12), "pair arm shared domain mismatch")
    return {"status": "selection_preserved", "base_claims": base_claims, "extra_claims": extra_claims}

def verify_recalibration(rows, base_case, case):
    baseline, refined = rows[base_case], rows[case]
    a, b = outcome(baseline), outcome(refined)
    if "unavailable" in a or "unavailable" in b:
        require("unavailable" in a and "unavailable" in b, "recalibrated availability mismatch")
        return {"case": case, "status": "fixed_unavailable"}
    base_claims = int(a["claims"])
    extra = int(b["claims"]) - base_claims
    require(0 <= extra <= 1, "recalibration budget mismatch")
    for i in range(base_claims):
        pa, pb = baseline["trial", i], refined["trial", i]
        for key in ("measured", "admitted"):
            require(pa[key] == pb[key], "recalibration prefix mismatch")
        if pa["measured"] == "1":
            require(math.isclose(number(pa, "Jbalanced"), number(pb, "Jbalanced"), rel_tol=1e-10, abs_tol=1e-12),
                    "recalibration shared score mismatch")
        if pa["admitted"] == "1":
            da, db = selected_costs(baseline, i), selected_costs(refined, i)
            for key in DOMAINS:
                require(math.isclose(da[key], db[key], rel_tol=1e-10, abs_tol=1e-12), "recalibration shared domain mismatch")
    marker = refined["recalibration", None]
    require(int(marker["attempted"]) == extra, "recalibration attempt accounting")
    if int(a["selected"]) < 0:
        return {"case": case, "status": "baseline_unselected", "extra_claims": extra}
    require(int(b["selected"]) >= 0 and b["fresh"] == b["verified"] == "1", "recalibration lost baseline selection")
    before, after = number(a, "Jbalanced"), number(b, "Jbalanced")
    # Host ranks by the full existing diagnostic, not a new scalar-only rule.
    result = {"case": case, "status": "measured", "base_claims": base_claims,
              "extra_claims": extra, "base_cost": before, "selected_cost": after,
              "selected_index": int(b["selected"]), "admitted": int(marker["admitted"])}
    if extra and marker["admitted"] == "1":
        actual = number(refined["trial", base_claims], "Jbalanced")
        predicted = number(marker, "predicted")
        result.update(extra_measured=actual, extra_predicted=predicted,
                      extra_prediction_error_percent=100.0*abs(predicted-actual)/actual if actual else None)
    return result

def compare_radius_arms(report, narrow, wide):
    cases = (narrow, wide)
    records, unavailable = {}, set()
    for line in report.splitlines():
        fixed = re.search(r"\bV3_STEREO_ACTUATOR case=(\d+) unavailable=fixed", line)
        if fixed and int(fixed[1]) in cases:
            unavailable.add(int(fixed[1]))
        match = re.search(r"\bV3_V2_MATCHED_REFINEMENT case=(\d+) engine=(V2|V3) (.*)", line)
        if not match or int(match[1]) not in cases:
            continue
        key = (int(match[1]), match[2])
        require(key not in records, f"duplicate matched refinement {key}")
        row = dict(re.findall(r"(\w+)=([^\s]+)", match[3]))
        require(int(row["cap"]) == 10 and 0 <= int(row["receipts"]) <= int(row["claims"]) <= 10
                and 0 <= int(row["fresh"]) <= 1 and int(row["verified"]) in (0, 1)
                and int(row["elapsed_us"]) >= 0, "matched refinement accounting")
        if row["verified"] == "1":
            require(row["fresh"] == "1", "verified result without fresh replay")
            number(row, "Jbalanced")
            number(row, "Jdiagnostic")
        records[key] = row
    if unavailable:
        require(unavailable == set(cases) and not records, "radius variant changed Fixed availability")
        return {"narrow": narrow, "wide": wide, "status": "fixed_unavailable"}
    require(len(records) == 4, "incomplete radius comparison")
    before, after = records[narrow, "V2"], records[wide, "V2"]
    for key in ("claims", "receipts", "fresh", "verified"):
        require(before[key] == after[key], f"V2 comparator changed {key}")
    if before["verified"] == "1":
        for key in ("Jbalanced", "Jdiagnostic"):
            require(math.isclose(number(before, key), number(after, key), rel_tol=1e-8, abs_tol=1e-10),
                    f"V2 comparator changed {key}")
    def result(row):
        return dict(claims=int(row["claims"]), receipts=int(row["receipts"]),
                    fresh=int(row["fresh"]), verified=int(row["verified"]),
                    balanced=number(row, "Jbalanced") if row["verified"] == "1" else None,
                    diagnostic=number(row, "Jdiagnostic") if row["verified"] == "1" else None,
                    elapsed_us=int(row["elapsed_us"]))
    return {"narrow": narrow, "wide": wide, "status": "measured",
            "v2_narrow": result(before), "v2_wide": result(after),
            "v3_narrow": result(records[narrow, "V3"]), "v3_wide": result(records[wide, "V3"])}

def compare_selective_arm(report, full, selective):
    records, unavailable = {}, set()
    for line in report.splitlines():
        fixed = re.search(r"\bV3_STEREO_ACTUATOR case=(\d+) unavailable=fixed", line)
        if fixed and int(fixed[1]) in (full, selective):
            unavailable.add(int(fixed[1]))
        match = re.search(r"\bV3_V2_MATCHED_REFINEMENT case=(\d+) engine=(V2|V3) (.*)", line)
        if not match or int(match[1]) not in (full, selective):
            continue
        case, engine = int(match[1]), match[2]
        row = dict(re.findall(r"(\w+)=([^\s]+)", match[3]))
        key = (case, engine)
        require(key not in records, "duplicate selective comparison")
        cap = 10 if case == full else 8
        claims, receipts, fresh, verified = (int(row[k]) for k in ("claims","receipts","fresh","verified"))
        require(int(row["cap"]) == cap and 0 <= receipts <= claims <= cap and
                0 <= fresh <= 1 and verified in (0,1) and int(row["elapsed_us"]) >= 0,
                "selective arm accounting")
        require(not verified or fresh == 1, "selective arm verified without fresh")
        records[key] = dict(claims=claims, receipts=receipts, fresh=fresh, verified=verified,
                            balanced=number(row,"Jbalanced") if verified else None,
                            diagnostic=number(row,"Jdiagnostic") if verified else None,
                            elapsed_us=int(row["elapsed_us"]))
    if unavailable:
        require(unavailable == {full, selective} and not records, "selective arm changed Fixed availability")
        return {"full":full,"selective":selective,"status":"fixed_unavailable"}
    require(len(records)==4, "incomplete selective comparison")
    return {"full":full,"selective":selective,"status":"measured",
            "v2_full":records[full,"V2"],"v3_full":records[full,"V3"],
            "v2_selective":records[selective,"V2"],"v3_selective":records[selective,"V3"]}

def verify_iso_research(report, case, cap):
    def one(marker):
        records = native_rows(report, marker, case)
        require(len(records) == 1, "missing or duplicate iso record")
        return records[0]
    policy, end = one("V3_ISO_POLICY"), one("V3_ISO_END")
    target, anchor, tolerance = (number(policy, k) for k in ("target_lufs", "anchor_tds", "tolerance_lu"))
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
        require(abs(number(end, "fresh_lufs")-target) <= tolerance and
                number(end, "fresh_tds") < anchor, "iso fresh verification")
    nomination = native_rows(report, "V3_ISO_NOMINATION", case)
    require(len(nomination) == int(native["nomination"] is not None), "iso nomination count")
    if nomination:
        n = nomination[0]
        require(abs(number(n,"predicted_lufs")-target) <= tolerance and
                number(n,"predicted_tds") < number(n,"best_tds"), "iso projected constraint")
    return {"case":case,"target_lufs":target,"anchor_tds":anchor,"eligible":len(eligible),
            "claims":len(trials),"selected":selected,"verified":bool(verified),
            "best_measured_tds":best_tds,
            "fresh_lufs":number(end,"fresh_lufs") if verified else None,
            "fresh_tds":number(end,"fresh_tds") if verified else None,
            "scope":"iso_anchor_research_v3_only_v2_unconstrained"}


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
            for k in ("native_admitted","actual_lufs","tds"):
                require(row[k] == v3[i][k], "iso control shared prefix mismatch")
        admitted, flag = int(row["native_admitted"]), int(row["eligible"])
        level, tds = float(row["actual_lufs"]), float(row["tds"])
        require(admitted in (0,1) and flag in (0,1) and
                bool(flag) == (bool(admitted) and math.isfinite(level) and abs(level-target)<=0.05),
                "iso control eligibility")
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
        require(abs(number(end,"fresh_lufs")-target)<=0.05 and
                number(end,"fresh_tds")<anchor, "iso control independent replay")
    require(math.isclose(number(end,"selected_tds"),best,rel_tol=1e-10,abs_tol=1e-10),
            "iso control minimum TDS")
    elapsed = {k:int(end[k]) for k in ("v3_elapsed_us","control_elapsed_us")}
    require(min(elapsed.values())>=0, "iso control elapsed")
    return {"case":case,"scope":"shared_prefix_measured_tds_control_not_canonical_v2",
            "prefix":prefix,"cap":cap,"control_claims":claims,"control_attempted":bool(attempted),
            "control_eligible":len(eligible),"control_selected":selected,"control_verified":bool(verified),
            "control_best_measured_tds":best,"v3_best_measured_tds":predictive["best_measured_tds"],
            "control_fresh_tds":number(end,"fresh_tds") if verified else None,
            "v3_fresh_tds":predictive["fresh_tds"],
            "paired_fresh_delta":predictive["fresh_tds"]-number(end,"fresh_tds")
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
    require(math.isclose(number(end,"selected_tds"),best,rel_tol=1e-10,abs_tol=1e-10),
            "iterative terminal TDS")
    if verified:
        require(abs(number(end,"fresh_lufs")-target)<=0.05 and number(end,"fresh_tds")<anchor,
                "iterative fresh constraint")
        require(all(number(end,k)>=0 for k in DOMAINS), "iterative fresh domain losses")
    elapsed = int(end["elapsed_us"])
    require(elapsed>=0,"iterative elapsed")
    fresh_tds = number(end,"fresh_tds") if verified else None
    return {"case":case,"scope":"v2_style_iterative_research_not_canonical_idir",
            "residual_priority":residual_priority,
            "cap":cap,"claims":len(rows),"receipts":admitted_count,"corrections":corrections,
            "selected":selected,"verified":bool(verified),"best_tds":best,
            "fresh_tds":fresh_tds,"fresh_lufs":number(end,"fresh_lufs") if verified else None,
            "fresh_domains":{k:number(end,k) for k in DOMAINS} if verified else None,
            "elapsed_us":elapsed,
            "v3_minus_iterative":predictive["fresh_tds"]-fresh_tds
                if verified and predictive["verified"] else None}


def main():
    report = Path(sys.argv[1]).read_text(encoding="utf-8-sig")
    rows = parse(report)
    for case, cap in ((42479903,10),(42480927,10),(109588767,8),(109589791,8)):
        trace = parse_v3_trace(report, case, cap)
        print("V3_MATCHED_TRACE_DIAGNOSTIC " + json.dumps(
            {"case": case, **trace}, sort_keys=True, allow_nan=False))
        v2_trace = parse_v2_trace(report, case, cap)
        common = reconcile_common_anchor(report, case, v2_trace, trace)
        print("V3_COMMON_ANCHOR_DIAGNOSTIC " + json.dumps(
            {"case": case, **common}, sort_keys=True, allow_nan=False))
        print("V3_V2_NATIVE_TRACE_DIAGNOSTIC " + json.dumps(
            {"case": case, **v2_trace}, sort_keys=True, allow_nan=False))
    # Three synthetic programme families; Wide/Selective are paired
    # profiles, never six independent programme observations.
    for family, wide, selective in (
        ("a", 982003999, 1049112863),
        ("b", 982005023, 1049113887),
        ("c", 982036767, 1049145631)):
        profiles = {}
        for profile, case, cap in (("wide", wide, 10), ("selective", selective, 8)):
            refused = native_rows(report, "V3_ISO_COHORT_REFUSAL", case)
            if refused:
                require(family != "a" and len(refused) == 1, "unexpected iso refusal")
                row = refused[0]
                reason = row["reason"]
                require(reason in ("fixed", "anchor"), "iso refusal reason")
                for marker in ("V3_ISO_POLICY", "V3_ISO_END", "V3_ISO_CONTROL_END"):
                    require(not native_rows(report, marker, case), "refusal cannot be a verified pair")
                if reason == "anchor":
                    require(int(row["claims"]) == 1 and
                            all(int(row[k]) in (0, 1) for k in ("measured","peak","protected","stereo")),
                            "iso anchor refusal accounting")
                else:
                    require(len(native_rows(report,"V3_STEREO_ACTUATOR_GATE",case)) == 1,
                            "iso Fixed refusal provenance")
                profiles[profile] = {"case":case,"status":"unavailable_"+reason}
                continue
            predictive = verify_iso_research(report, case, cap)
            print("V3_ISO_RESEARCH_DIAGNOSTIC " + json.dumps(
                predictive, sort_keys=True, allow_nan=False))
            control = verify_iso_control(report, case, cap, predictive)
            print("V3_ISO_CONTROL_DIAGNOSTIC " + json.dumps(
                control, sort_keys=True, allow_nan=False))
            iterative = verify_iso_iterative(report, case, cap, predictive)
            print("V3_ISO_ITER_DIAGNOSTIC " + json.dumps(
                iterative, sort_keys=True, allow_nan=False))
            guided = verify_iso_iterative(report, case, cap, predictive, residual_priority=True)
            print("V3_ISO_ITER_PRIORITY_DIAGNOSTIC " + json.dumps(
                guided, sort_keys=True, allow_nan=False))
            delta = control["paired_fresh_delta"]
            profiles[profile] = {
                "case":case,"status":"paired_verified" if delta is not None else "not_both_verified",
                "anchor_tds":predictive["anchor_tds"],"target_lufs":predictive["target_lufs"],
                "v3_fresh_tds":control["v3_fresh_tds"],"control_fresh_tds":control["control_fresh_tds"],
                "paired_fresh_delta":delta,
                "relative_v3_advantage_percent":(-100.0*delta/control["control_fresh_tds"]
                    if delta is not None and control["control_fresh_tds"] > 0 else None),
                "v3_claims":predictive["claims"],"control_claims":control["control_claims"],
                "v3_elapsed_us":control["v3_elapsed_us"],"control_elapsed_us":control["control_elapsed_us"]}
        print("V3_ISO_COHORT_DIAGNOSTIC " + json.dumps(
            {"family":family,"profiles":profiles,
             "scope":"synthetic_programme_family_profiles_correlated_not_canonical_v2"},
            sort_keys=True, allow_nan=False))
    for case in (445133087, 512241951):
        fixed = native_rows(report, "V3_NEAR_NEUTRAL_FIXED", case)
        matches = native_rows(report, "V3_V2_MATCHED_REFINEMENT", case)
        require(len(fixed) == 1 and len(matches) == 2, "controlled synthetic witness missing")
        controlled = parse_controlled_replay(report, case,
            {k: number(fixed[0], k) for k in DOMAINS},
            {r["engine"]: int(r["receipts"]) for r in matches})
        require(controlled["status"] in ("paired_eligible", "not_both_eligible") and
                all(x["measured_count"] > 0 for x in controlled["engines"].values()),
                "controlled synthetic witness not measured")
        print("V3_CONTROLLED_REPLAY_DIAGNOSTIC " + json.dumps(
            {"case": case, **controlled}, sort_keys=True, allow_nan=False))
    external = parse_external(report, 42479903, True)
    require(external["status"] == "measured", "synthetic external observation not measured")
    require(external["balanced"] <= 1e-10 and max(external["domains"].values()) <= 1e-10,
            "oracle self-reference should have zero loss")
    print("V3_EXTERNAL_MASTER_DIAGNOSTIC " + json.dumps(external, sort_keys=True, allow_nan=False))
    compensated = parse_level_matched(report, 42479903, True)
    e = compensated["external"]
    require(e["status"] == "measured" and abs(e["gain_db"]-6.0) <= 0.05
            and e["balanced"] <= 1e-6 and max(e["domains"].values()) <= 1e-6,
            "synthetic gain compensation witness")
    require(all(compensated[k]["status"] == "measured" for k in ("V2", "V3")),
            "synthetic verified render compensation witness")
    print("V3_LEVEL_MATCHED_DIAGNOSTIC " + json.dumps(compensated, sort_keys=True, allow_nan=False))
    for full, selective in ((42479903,109588767),(42480927,109589791)):
        print("V3_SELECTIVE_MATCHED_DIAGNOSTIC " + json.dumps(compare_selective_arm(report, full, selective), sort_keys=True, allow_nan=False))
    for narrow, wide in ((8925471,42479903),(8926495,42480927)):
        print("V3_RADIUS_MATCHED_DIAGNOSTIC " + json.dumps(compare_radius_arms(report, narrow, wide), sort_keys=True, allow_nan=False))
    for p, c in PAIRS:
        result = assess(p, c, rows[p], rows[c])
        print("V3_MATCHED_DOMAIN_DIAGNOSTIC " + json.dumps(result, sort_keys=True, allow_nan=False))
    for p, c in EIGHT_AXIS_PAIRS:
        result = assess(p, c, rows[p], rows[c], expected_claims=10)
        print("V3_EIGHT_AXIS_MATCHED_DIAGNOSTIC " + json.dumps(result, sort_keys=True, allow_nan=False))
    for p, c in RETAINED_P2_PAIRS:
        result = assess(p, c, rows[p], rows[c], expected_claims=10)
        print("V3_RETAINED_P2_MATCHED_DIAGNOSTIC " + json.dumps(result, sort_keys=True, allow_nan=False))
    for p, c in P2_DRIVE_PAIRS:
        result = assess(p, c, rows[p], rows[c], expected_claims=10)
        print("V3_P2_DRIVE_MATCHED_DIAGNOSTIC " + json.dumps(result, sort_keys=True, allow_nan=False))
    print("V3_PAIR_ARM_ISOLATION " + json.dumps(verify_pair_arm(rows), sort_keys=True, allow_nan=False))
    print("V3_MIXED_ARM_ISOLATION " + json.dumps(verify_pair_arm(rows, 243103, 5), sort_keys=True, allow_nan=False))
    for base_case, case in ((12703,274847),(13727,275871),(46495,308639)):
        print("V3_RECALIBRATION_DIAGNOSTIC " + json.dumps(verify_recalibration(rows, base_case, case), sort_keys=True, allow_nan=False))

if __name__ == "__main__":
    main()
