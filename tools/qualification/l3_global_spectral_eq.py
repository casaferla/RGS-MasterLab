"""D2 bounded cascade experiment: more bands only if native evidence helps."""
import argparse
import json
import math
import os
from pathlib import Path
import tempfile

from l3_known_solution_pilot import (
    env_for, run, attest_generation, matched_pcm, frozen_distances,
    distance_recovery, attest_blocked_objective,
)
from l3_music_replay_provenance import sha256_file
from l3_public_music_v2 import rows, sha, scores, one
from l3_independent_stereo_report import reconcile

CAPS = (6, 12, 24, 32)
ROLES = tuple(f"D2-{c}" for c in CAPS)


def attest(report, generation):
    fixed = matched_pcm(report, generation)
    if "V2 AB arm=" in report or "V2 AB budget " in report:
        raise ValueError("unexpected solver search")
    if "Known solution blocked complete:" in report:
        return dict(fixed=fixed, terminal="objective_unavailable",
                    blocked=attest_blocked_objective(report), alternatives=[])
    if report.count("Mission D2 complete: four band caps, unchanged Fixed, no search") != 1:
        raise ValueError("missing isolation witness")
    results = rows(report, "Mission D2 result: ")
    fits = rows(report, "Mission D2 fit: ")
    by_role = {r["role"]: r for r in fits}
    if [r["role"] for r in results] != list(ROLES) or len(by_role) != len(fits) or not set(by_role) <= set(ROLES):
        raise ValueError("missing, duplicate or wrong cap")
    out = []
    baseline = frozen_distances(report, "AB-fixed")
    for cap, row in zip(CAPS, results):
        role, terminal = row["role"], row["terminal"]
        item = dict(cap=cap, terminal=terminal)
        fit = by_role.get(role)
        if (fit is None) != (terminal == "prediction_unavailable"):
            raise ValueError("fit witness mismatch")
        if fit is not None:
            v = {k: int(fit[k]) for k in ("cap", "active", "blocks", "evaluations", "elapsed_ms")}
            v.update({k: float(fit[k]) for k in ("zero_loss", "loss", "penalty", "guard_excess", "energy_db", "trim_db")})
            if (not all(math.isfinite(x) for x in v.values()) or v["cap"] != cap or
                    not 0 <= v["active"] <= cap or v["blocks"] != (v["active"] + 5) // 6 or
                    not 0 <= v["evaluations"] <= 18 * cap or v["elapsed_ms"] < 0 or
                    min(v["zero_loss"], v["loss"], v["guard_excess"]) < 0 or v["penalty"] < -1e-10 or
                    v["loss"] + v["penalty"] > v["zero_loss"] + 1e-9 or
                    fit["trim_available"] not in ("0", "1") or not -3 <= v["trim_db"] <= 3):
                raise ValueError("invalid fitting evidence")
            v["trim_available"] = fit["trim_available"] == "1"
            item["fit"] = v
            if (terminal == "no_nonzero_filter") != (v["active"] == 0):
                raise ValueError("incorrect zero-filter terminal")
        if terminal in ("admissible", "rejected"):
            flags = ("peak_pass", "protected_pass", "stereo_pass")
            peak = float(row["peak_linear"])
            if not sha(row.get("pcm")) or not math.isfinite(peak) or peak < 0 or any(row.get(k) not in ("0", "1") for k in flags):
                raise ValueError("missing native evidence")
            if (terminal == "admissible") != all(row[k] == "1" for k in flags):
                raise ValueError("native guard mismatch")
            def select(marker):
                return [x for x in rows(report, marker) if x.get("phase") == role and x.get("index") == "0"]
            headers = select("Canonical music stereo safety ")
            if len(headers) != 1:
                raise ValueError("missing Stereo evidence")
            raw = reconcile(headers[0], select("Canonical music stereo broadband "),
                            select("Canonical music stereo cutoff "))
            if raw is not None and (raw["reason"] == 0) != (row["stereo_pass"] == "1"):
                raise ValueError("independent stereo verdict mismatch")
            distances = frozen_distances(report, role)
            item.update(pcm=row["pcm"], exact_reference_pcm=row["pcm"] == generation["reference"],
                        peak_linear=peak, guards={k: row[k] == "1" for k in flags},
                        stereo=raw, scores=scores(report, role), distances=distances,
                        metric=distance_recovery(baseline, distances))
        elif terminal == "unavailable":
            matches = [line for line in report.splitlines() if f"Mission D2 refusal: role={role} " in line]
            if len(matches) != 1:
                raise ValueError("missing native refusal")
            item["refusal"] = matches[0].split("reason=", 1)[-1]
        elif terminal not in ("graph_refused", "prediction_unavailable", "no_nonzero_filter"):
            raise ValueError("unknown terminal")
        out.append(item)
    return dict(fixed=fixed, terminal="measured_or_classified", fixed_distances=baseline, alternatives=out)


REPAIR_ROLES = tuple(f"D2R-{cap}-{stage}" for cap in (24, 32)
                     for stage in ("full", "stereo", "backoff", "backoff-stereo"))


def attest_repair(report, generation, predictive=False, finishing=False):
    fixed = matched_pcm(report, generation)
    if "V2 AB arm=" in report or "V2 AB budget " in report:
        raise ValueError("unexpected solver search")
    if "Known solution blocked complete:" in report:
        return dict(fixed=fixed, terminal="objective_unavailable",
                    blocked=attest_blocked_objective(report), alternatives=[])
    import re
    completion = re.findall(r"Mission D2R complete: calls=(\d+) unchanged Fixed, no search", report)
    if len(completion) != 1 or not 0 <= int(completion[0]) <= (2 if finishing else 3 if predictive else 8):
        raise ValueError("missing bounded repair completion")
    results = rows(report, "Mission D2R result: ")
    proposals = rows(report, "Mission D2R proposal: ")
    by_role = {r["role"]: r for r in proposals}
    expected = tuple(f"D2R-{cap}-{stage}" for cap in ((24, 32) if finishing else (6, 24, 32))
                     for stage in ("full", "stereo", "backoff", "backoff-stereo")) if predictive else REPAIR_ROLES
    if ([r["role"] for r in results] != list(expected)
            or len(by_role) != len(proposals) or not set(by_role) <= set(expected)):
        raise ValueError("missing or duplicate repair stage")
    baseline = frozen_distances(report, "AB-fixed")
    out = []
    actual_calls = 0
    selections = rows(report, "Mission D2P selection: ") if predictive else []
    projected_rows = rows(report, "Mission D2P D10: ") if predictive else []
    selected = {r["role"]: r for r in selections}
    if predictive and (len(selected) != len(selections) or not set(selected) <= set(expected)
                       or len({r.split("-")[1] for r in selected}) != len(selected)
                       or any(r.endswith("-stereo") for r in selected)
                       or any(r["role"] not in selected for r in projected_rows)):
        raise ValueError("invalid predictive selection inventory")
    for row in results:
        role, terminal = row["role"], row["terminal"]
        cap = int(role.split("-")[1])
        item = dict(role=role, cap=cap, terminal=terminal)
        proposal = by_role.get(role)
        if predictive:
            selection = selected.get(role)
            if (proposal is not None or terminal in ("admissible", "rejected", "unavailable")) and selection is None:
                raise ValueError("native proposal without predictive selection")
            if selection is not None:
                pred = {k: float(selection[k]) for k in ("strength", "loss", "zero_loss", "tonal_excess", "d10_excess")}
                pred["protected_count"] = int(selection["protected_count"])
                cells = [p for p in projected_rows if p["role"] == role]
                values = {int(p["component"]): float(p["predicted"]) for p in cells}
                if (not all(math.isfinite(x) for x in pred.values()) or not 0.1 <= pred["strength"] <= 1
                        or not 0 <= pred["loss"] < pred["zero_loss"]
                        or not 0 <= pred["tonal_excess"] <= 1e-9 or not 0 <= pred["d10_excess"] <= 1e-9
                        or len(cells) != len(values) or len(values) != pred["protected_count"]
                        or not all(math.isfinite(x) for x in values.values())):
                    raise ValueError("invalid predictive guard witness")
                item["prediction"] = dict(**pred, protected_values=values)
        if proposal is not None:
            v = {k: int(proposal[k]) for k in ("cap", "active", "trim_available", "stereo")}
            v.update({k: float(proposal[k]) for k in ("strength", "energy_db", "trim_db", "cutoff", "width")})
            stereo_stage = role.endswith("-stereo")
            reduced_stage = "-backoff" in role
            if (not all(math.isfinite(x) for x in v.values()) or v["cap"] != cap
                    or not 1 <= v["active"] <= cap
                    or not 0.05 <= v["strength"] <= 1.0
                    or (v["strength"] < 1.0) != reduced_stage
                    or v["trim_available"] not in (0, 1) or not -3 <= v["trim_db"] <= 3
                    or v["stereo"] != int(stereo_stage)
                    or (stereo_stage and (v["cutoff"] not in (120, 200, 300) or not 0 <= v["width"] < 100))
                    or (not stereo_stage and (v["cutoff"] != 0 or v["width"] != 100))):
                raise ValueError("invalid bounded repair proposal")
            if predictive and v["strength"] != item["prediction"]["strength"]:
                raise ValueError("proposal and prediction strength mismatch")
            item["proposal"] = v
        if terminal in ("admissible", "rejected"):
            actual_calls += 1
            if proposal is None:
                raise ValueError("missing measured proposal")
            flags = ("peak_pass", "protected_pass", "stereo_pass")
            peak = float(row["peak_linear"])
            if not sha(row.get("pcm")) or not math.isfinite(peak) or peak < 0 or any(row.get(k) not in ("0", "1") for k in flags):
                raise ValueError("missing native evidence")
            if (terminal == "admissible") != all(row[k] == "1" for k in flags):
                raise ValueError("native guard mismatch")
            def select(marker):
                return [x for x in rows(report, marker) if x.get("phase") == role and x.get("index") == "0"]
            headers = select("Canonical music stereo safety ")
            if len(headers) != 1:
                raise ValueError("missing Stereo evidence")
            raw = reconcile(headers[0], select("Canonical music stereo broadband "),
                            select("Canonical music stereo cutoff "))
            if raw is not None and (raw["reason"] == 0) != (row["stereo_pass"] == "1"):
                raise ValueError("independent stereo verdict mismatch")
            shadows = select("Canonical music protection shadow ")
            if len(shadows) != 1 or shadows[0].get("available") != "1":
                raise ValueError("missing protected ledger")
            protected_rows = select("Canonical music protection row ")
            if len(protected_rows) != int(shadows[0]["rows"]):
                raise ValueError("incomplete protected ledger")
            vetoes = []
            for p in protected_rows:
                if p.get("protected") != "1":
                    continue
                excess, margin = float(p["excess"]), float(p["margin"])
                if not math.isfinite(excess) or not math.isfinite(margin):
                    raise ValueError("invalid protected ledger")
                if excess > margin:
                    vetoes.append(dict(binding=int(p["binding"]), selector=p["selector"],
                                       fixed=float(p["f"]), candidate=float(p["c"]),
                                       gold=float(p["g"]), excess=excess, margin=margin))
            if bool(vetoes) == (row["protected_pass"] == "1"):
                raise ValueError("protected ledger verdict mismatch")
            if predictive:
                actual = {int(p["component"]): float(p["c"]) for p in protected_rows
                          if p["binding"] == "15" and p["protected"] == "1"}
                predicted_values = item["prediction"]["protected_values"]
                if set(actual) != set(predicted_values) or not all(math.isfinite(v) for v in actual.values()):
                    raise ValueError("D10 population changed")
                item["d10_actual"] = actual
                item["d10_max_error_db"] = max((abs(actual[k]-predicted_values[k]) for k in actual), default=0.0)
            distances = frozen_distances(report, role)
            item.update(pcm=row["pcm"], peak_linear=peak,
                        guards={k: row[k] == "1" for k in flags},
                        stereo=raw, scores=scores(report, role), distances=distances,
                        protected_vetoes=vetoes, metric=distance_recovery(baseline, distances))
        elif terminal == "unavailable":
            actual_calls += 1
            matches = [line for line in report.splitlines() if f"Mission D2R refusal: role={role} " in line]
            if len(matches) != 1 or proposal is None:
                raise ValueError("missing native refusal")
            item["refusal"] = matches[0].split("reason=", 1)[-1]
        elif terminal not in ("graph_refused", "prediction_unavailable", "parent_unavailable", "not_applicable", "not_needed"):
            raise ValueError("unknown repair terminal")
        out.append(item)
    if actual_calls != int(completion[0]):
        raise ValueError("repair call count mismatch")
    return dict(fixed=fixed, terminal="measured_or_classified", fixed_distances=baseline,
                native_calls=actual_calls, alternatives=out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--source", required=True, type=Path)
    parser.add_argument("--reports", required=True, type=Path)
    parser.add_argument("--reference", type=Path, help="independent different-song reference, no generator")
    parser.add_argument("--repair", action="store_true", help="bounded measured D2-R, requires distinct-song reference")
    parser.add_argument("--predictive", action="store_true", help="D2-P constrained predictive finalists, requires --repair")
    parser.add_argument("--finish", action="store_true", help="two fixed-pair residual repairs from CI280")
    args = parser.parse_args()
    if args.finish and not args.predictive:
        parser.error("--finish requires --predictive")
    if args.predictive and not args.repair:
        parser.error('--predictive requires --repair')
    if args.repair and args.reference is None:
        parser.error('--repair requires --reference')
    exe, source, reports = (p.resolve() for p in (args.exe, args.source, args.reports))
    reports.mkdir(parents=True, exist_ok=False)
    identity = sha256_file(source)
    result = dict(schema="rgsml.mission-d2-global-spectral/1", commit=os.environ.get("GITHUB_SHA"),
                  executable_sha256=sha256_file(exe), source_sha256=identity,
                  authorizes_apply=False, band_caps=CAPS, cases=[])
    if args.reference is not None:
        reference = args.reference.resolve()
        ref_hash = sha256_file(reference)
        env = env_for("blind", source, reference)
        env["RGSML_L3_GLOBAL_SPECTRAL_EQ"] = "1"
        if args.repair:
            env["RGSML_L3_GLOBAL_SPECTRAL_REPAIR"] = "1"
            result["schema"] = "rgsml.mission-d2-repair/1"
            result["band_caps"] = (24, 32)
        if args.predictive:
            env["RGSML_L3_GLOBAL_SPECTRAL_PREDICTIVE"] = "1"
            result["schema"] = "rgsml.mission-d2-predictive/1"
            result["band_caps"] = (6, 24, 32)
        if args.finish:
            if identity != "b27db4a2975d48463635f8df33e90f3cc2f15ca26ea1740c9c4a7513e7032890" or ref_hash != "c8520edf3ff08c757f964ebf8470df2dddede1b1d4f13383a7c9c399f211a262":
                raise ValueError("CI280 fixture identity mismatch")
            env["RGSML_L3_GLOBAL_SPECTRAL_FINISH"] = "1"
            result["schema"] = "rgsml.mission-d2-final-repair/1"
            result["band_caps"] = (24, 32)
        report = run(exe, env, reports / "different-song-fit.txt")
        pcm = one(report, "Known solution replay PCM: ")
        if set(pcm) != {"source", "fixed", "reference"} or not all(sha(x) for x in pcm.values()) or pcm["source"] != pcm["fixed"] or pcm["source"] == pcm["reference"]:
            raise ValueError("invalid distinct-song native PCM witness")
        generation = dict(source=pcm["source"], reference=pcm["reference"])
        evidence = attest_repair(report, generation, args.predictive, args.finish) if args.repair else attest(report, generation)
        if args.finish:
            if pcm["source"] != "6d4490adaa782047d0939e8b662818174b6623f9a3c10a6b2fdc75d520dfdfac" or pcm["reference"] != "1799b3ee7d4df9ecf46c3dc079ee5abcb2997ab51f7965406ef6c09624c14084":
                raise ValueError("CI280 PCM mismatch")
            for item in evidence.get("alternatives", []):
                if "proposal" not in item:
                    continue
                p = item["proposal"]
                if item["cap"] == 24 and abs(p["strength"] - .95) > 1e-12:
                    raise ValueError("unexpected T01 repair")
                if item["cap"] == 32 and (p["strength"] != 1 or abs(p["trim_db"] - (-1.6219149701464162 - .35)) > 1e-8 or p["active"] != 31):
                    raise ValueError("unexpected peak repair")
        if sha256_file(source) != identity or sha256_file(reference) != ref_hash:
            raise ValueError("input mutation")
        result["cases"].append(dict(case="different-song", native_pcm=pcm, reference_sha256=ref_hash, **evidence))
        (reports / "manifest.json").write_text(json.dumps(result, indent=2, allow_nan=False), encoding="utf-8")
        print(json.dumps(result, indent=2, allow_nan=False))
        return 0
    with tempfile.TemporaryDirectory(prefix="rgsml-d2-") as work:
        for i, case in enumerate(("peq-cut", "peq-multi-cut")):
            reference = Path(work) / f"{i}.wav"
            generation = attest_generation(run(exe, env_for("generate", source, reference, case),
                                               reports / f"{case}-generation.txt"), case)
            ref_hash = sha256_file(reference)
            env = env_for("oracle", source, reference, case)
            env["RGSML_L3_GLOBAL_SPECTRAL_EQ"] = "1"
            evidence = attest(run(exe, env, reports / f"{case}-fit.txt"), generation)
            if sha256_file(source) != identity or sha256_file(reference) != ref_hash:
                raise ValueError("input mutation")
            result["cases"].append(dict(case=case, generation=generation, reference_sha256=ref_hash, **evidence))
            (reports / "manifest.json").write_text(json.dumps(result, indent=2, allow_nan=False), encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
