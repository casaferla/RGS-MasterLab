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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--source", required=True, type=Path)
    parser.add_argument("--reports", required=True, type=Path)
    parser.add_argument("--reference", type=Path, help="independent different-song reference, no generator")
    args = parser.parse_args()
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
        report = run(exe, env, reports / "different-song-fit.txt")
        pcm = one(report, "Known solution replay PCM: ")
        if set(pcm) != {"source", "fixed", "reference"} or not all(sha(x) for x in pcm.values()) or pcm["source"] != pcm["fixed"] or pcm["source"] == pcm["reference"]:
            raise ValueError("invalid distinct-song native PCM witness")
        evidence = attest(report, dict(source=pcm["source"], reference=pcm["reference"]))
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
