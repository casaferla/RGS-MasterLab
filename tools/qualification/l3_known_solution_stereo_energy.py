"""Mission C: bounded native M/S energy comparison, no solver or Apply."""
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
from l3_public_music_v2 import rows, one, sha, scores
from l3_independent_stereo_report import reconcile

ROLES = ("C-symmetric", "C-neutral")


def attest(report, generation, spectral=False):
    fixed = matched_pcm(report, generation)
    if "V2 AB arm=" in report or "V2 AB budget " in report:
        raise ValueError("Mission C must never execute search")
    if "Known solution blocked complete:" in report:
        return dict(fixed=fixed, terminal="objective_unavailable",
                    blocked=attest_blocked_objective(report), alternatives=[])
    completion = ("Mission D complete: one spectral alternative, unchanged Fixed, no search"
                  if spectral else "Mission C complete: two alternatives, unchanged Fixed, no search")
    roles = ("D-spectral",) if spectral else ROLES
    if report.count(completion) != 1:
        raise ValueError("missing isolation witness")
    baseline = {k: float(v) for k, v in one(report, "Mission C baseline: ").items()}
    if set(baseline) != {"width", "target_width", "energy", "target_energy"} or not all(
            math.isfinite(v) and v >= 0 for v in baseline.values()) or min(
            baseline["energy"], baseline["target_energy"]) <= 0:
        raise ValueError("invalid physical baseline")
    records = rows(report, "Mission C result: ")
    if [r.get("role") for r in records] != list(roles):
        raise ValueError("missing or duplicate alternatives")
    seeds = rows(report, "Mission C seed: ")
    if len({s["role"] for s in seeds}) != len(seeds) or not all(s["role"] in roles for s in seeds):
        raise ValueError("invalid seed records")
    by_role = {s["role"]: s for s in seeds}
    result = []
    for r in records:
        role, terminal = r["role"], r["terminal"]
        if terminal not in ("unreachable", "unavailable", "admissible", "rejected"):
            raise ValueError("unknown terminal")
        seed = by_role.get(role)
        if (seed is None) != (terminal == "unreachable"):
            raise ValueError("seed/terminal mismatch")
        item = dict(role=role, terminal=terminal)
        if seed:
            if spectral:
                shape = one(report, "Mission D spectral: ")
                item["spectral"] = {k: float(shape[k]) for k in ("center_hz", "shelf_db", "high_residual_db")}
                item["spectral"]["cells"] = int(shape["cells"])
                if (not all(math.isfinite(v) for v in item["spectral"].values()) or
                        item["spectral"]["center_hz"] < 800 or not -3 <= item["spectral"]["shelf_db"] < 0 or
                        item["spectral"]["high_residual_db"] <= 0 or item["spectral"]["cells"] < 3):
                    raise ValueError("invalid spectral proposal witness")
            for k in ("mute", "limited"):
                if seed[k] not in ("0", "1"):
                    raise ValueError("invalid seed flag")
            mid, side = float(seed["mid_db"]), float(seed["side_db"])
            if not (-12 <= mid <= 12 and -3 <= side <= 1.5):
                raise ValueError("illegal typed parameters")
            gm = 10 ** (mid / 20)
            gs = 0 if seed["mute"] == "1" else 10 ** (side / 20)
            w = baseline["width"]
            predicted_ratio = (gm * gm + w * w * gs * gs) / (1 + w * w)
            item["seed"] = dict(mid_db=mid, side_db=side, mute=seed["mute"] == "1",
                                limited=seed["limited"] == "1",
                                predicted_width=w * gs / gm,
                                predicted_energy_delta_db=10 * math.log10(predicted_ratio))
        if terminal == "unavailable":
            matches = [x for x in report.splitlines() if f"Mission C refusal: role={role} " in x]
            if len(matches) != 1:
                raise ValueError("missing refusal")
            item["refusal"] = matches[0].split("reason=", 1)[-1]
        if terminal in ("admissible", "rejected"):
            flags = ("peak_pass", "protected_pass", "stereo_pass")
            if not sha(r.get("pcm")) or any(r.get(k) not in ("0", "1") for k in flags):
                raise ValueError("missing native PCM/guard evidence")
            if (terminal == "admissible") != all(r[k] == "1" for k in flags):
                raise ValueError("native guard mismatch")
            actual = {k: float(r[k]) for k in ("width", "energy", "energy_delta_db")}
            if not all(math.isfinite(x) for x in actual.values()) or actual["width"] < 0 or actual["energy"] <= 0:
                raise ValueError("invalid measured energy")
            if not math.isclose(actual["energy_delta_db"], 10 * math.log10(actual["energy"] / baseline["energy"]), abs_tol=1e-10):
                raise ValueError("inconsistent energy measurement")
            def select(marker):
                return [x for x in rows(report, marker) if x.get("phase") == role and x.get("index") == "0"]
            headers = select("Canonical music stereo safety ")
            if len(headers) != 1:
                raise ValueError("missing native stereo header")
            raw = reconcile(headers[0], select("Canonical music stereo broadband "),
                            select("Canonical music stereo cutoff "))
            if raw is not None and (raw["reason"] == 0) != (r["stereo_pass"] == "1"):
                raise ValueError("independent stereo verdict mismatch")
            item.update(actual=actual, pcm=r["pcm"],
                        guards={k: r[k] == "1" for k in flags}, stereo=raw,
                        scores=scores(report, role),
                        metric=distance_recovery(frozen_distances(report, "AB-fixed"),
                                                 frozen_distances(report, role)))
        result.append(item)
    return dict(fixed=fixed, terminal="measured_or_classified", baseline=baseline, alternatives=result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--source", required=True, action="append", type=Path)
    parser.add_argument("--reports", required=True, type=Path)
    parser.add_argument("--spectral", action="store_true")
    args = parser.parse_args()
    exe, reports = args.exe.resolve(), args.reports.resolve()
    reports.mkdir(parents=True, exist_ok=False)
    result = dict(schema="rgsml.mission-d-spectral/1" if args.spectral else "rgsml.mission-c-energy/1", commit=os.environ.get("GITHUB_SHA"),
                  executable_sha256=sha256_file(exe), cases=[], authorizes_apply=False)
    with tempfile.TemporaryDirectory(prefix="rgsml-mission-c-") as work:
        for i, original in enumerate(args.source):
            original = original.resolve()
            narrowed = Path(work) / f"{i}.wav"
            original_hash = sha256_file(original)
            generation = attest_generation(run(exe, env_for("generate", original, narrowed, "stereo"),
                                                reports / f"{i}-generation.txt"), "stereo")
            narrowed_hash = sha256_file(narrowed)
            for direction, source, reference, witness in (
                ("narrow", original, narrowed, generation),
                ("widen", narrowed, original, dict(generation, source=generation["reference"],
                                                   reference=generation["source"])),
            ):
                if args.spectral and direction != "widen":
                    continue
                env = env_for("oracle", source, reference, "stereo")
                env["RGSML_L3_KNOWN_SOLUTION_STEREO_ENERGY"] = "1"
                if args.spectral:
                    env["RGSML_L3_KNOWN_SOLUTION_SPECTRAL_STEREO"] = "1"
                evidence = attest(run(exe, env, reports / f"{i}-{direction}.txt"), witness, args.spectral)
                if sha256_file(original) != original_hash or sha256_file(narrowed) != narrowed_hash:
                    raise ValueError("source or reference mutated")
                result["cases"].append(dict(source_name=original.stem, direction=direction,
                    original_sha256=original_hash, narrowed_sha256=narrowed_hash,
                    generation=generation, **evidence))
                (reports / "manifest.json").write_text(json.dumps(result, indent=2, allow_nan=False),
                                                        encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
