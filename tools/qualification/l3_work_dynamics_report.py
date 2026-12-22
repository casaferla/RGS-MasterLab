"""Native witness evidence, never automatic Product Apply authorization."""
import argparse
import json
import math
import re
from pathlib import Path
from compare_l3_canonical_music import entries, finite, one, optional_number, read_report, DOMAIN_NAMES
from l3_canonical_quality_report import count, flag, summary, bind_provenance
from l3_music_replay_provenance import EXPECTED


def work_rows(report, kind):
    marker = "Work Dynamics " + kind + " "
    return [dict(re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)", line.split(marker, 1)[1]))
            for line in report.splitlines() if marker in line]


def digest(value):
    if re.fullmatch(r"[a-f0-9]{64}", value) is None:
        raise ValueError("invalid digest")
    return value


def summarize(report, manifest):
    if manifest.get("schema") != "rgsml.music-replay-provenance/1" or manifest.get("wav_sha256") != EXPECTED:
        raise ValueError("wrong input provenance")
    digest(manifest.get("executable_sha256", ""))
    if re.fullmatch(r"[a-f0-9]{40}", manifest.get("commit", "")) is None or any(
            type(manifest.get(k)) is not int or manifest[k] <= 0 for k in ("run_id", "run_attempt")):
        raise ValueError("invalid native replay provenance")
    if manifest.get("profile") != "canonical-tonal-refit":
        raise ValueError("wrong profile for Work witness")
    if report.count("Work Dynamics completed: diagnostic only, live project unchanged") != 1:
        raise ValueError("missing unique nonpublishing completion")
    fixed = one(work_rows(report, "fixed"), "Work Fixed")
    if finite(fixed, "amount") != 1 or finite(fixed, "ceiling") != 0:
        raise ValueError("wrong Amount or ceiling")
    trials = work_rows(report, "trial")
    obs = [r for r in entries(report, "observation") if r["phase"] == "work_dynamics"]
    domains = [r for r in entries(report, "trial domain") if r["phase"] == "work_dynamics"]
    if len(trials) != 3 or len(obs) != 3 or len(domains) != 12:
        raise ValueError("incomplete Work trial ledger")
    result, graphs, attempts = [], set(), 3
    for i, (row, ob, gain) in enumerate(zip(trials, obs, (0.0, 1.0, 1.5))):
        if count(row, "index") != i or count(ob, "index") != i or finite(row, "gain") != gain:
            raise ValueError("wrong ordered gain trial")
        graph = digest(row["sha256"])
        if graph in graphs:
            raise ValueError("duplicate graph")
        graphs.add(graph)
        peak = finite(ob, "peak")
        if peak <= 0 or finite(ob, "ceiling_db_tp") != 0:
            raise ValueError("invalid native peak")
        gates = {k: flag(ob, k) for k in ("peak_pass", "protected_pass", "stereo_pass")}
        admitted, fresh = flag(row, "admitted"), flag(row, "fresh")
        if admitted != all(gates.values()) or admitted != fresh:
            raise ValueError("inconsistent native admission or fresh replay")
        if fresh:
            pcm = digest(row["pcm"])
            attempts += 1
        else:
            pcm = None
        values = {}
        for d in range(4):
            dr = one([r for r in domains if count(r, "index") == i and count(r, "domain") == d], "Work domain")
            values[DOMAIN_NAMES[d]] = optional_number(dr, "raw_pct")
        result.append(dict(gain_db=gain, graph_sha256=graph, achieved=values,
                           peak_db_tp=20*math.log10(peak), admitted=admitted,
                           fresh_conforming=fresh, fresh_pcm_sha256=pcm, gates=gates))
    if attempts != count(fixed, "attempts"):
        raise ValueError("Work attempt count mismatch")
    return dict(schema="rgsml.work-dynamics-native-replay/1",
                status="measured-comparison", fixed_digest=digest(fixed["sha256"]),
                provenance=manifest, attempts=attempts, trials=result,
                authorizes_product_apply=False)


def compare_control(witness, control, manifest):
    """Same input/Amount/ceiling; not an equal-budget solver comparison."""
    control = bind_provenance(summary(control), manifest)
    if any(control["amounts"].get(k) != 1 for k in ("global", "tonal", "dynamics", "stereo", "loudness")):
        raise ValueError("control does not use full Amount")
    if (control["fixed_digest"] != witness["fixed_digest"] or
            control["independent_ceiling_db_tp"] != 0 or control["p2"] != "absent" or
            control["sample_rate_hz"] != 44100 or control["slots"] != 6):
        raise ValueError("control and Work witness do not share Fixed context")
    baseline = control.get("fresh_proximity", {}).get("domains", {})
    for row in witness["trials"]:
        row["delta_vs_control_pp"] = {
            k: v-baseline[k]["raw_pct"] if v is not None and
            baseline.get(k, {}).get("available") else None
            for k, v in row["achieved"].items()}
    witness["comparison_scope"] = "same native context; different search effort; fixed hypotheses vs automatic solver"
    witness["control"] = dict(status=control["status"], attempts=control.get("attempts"),
                              fresh_proximity=control.get("fresh_proximity"))
    return witness


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("report", "provenance", "control", "output"):
        parser.add_argument("--"+key, required=True)
    args = parser.parse_args()
    manifest = json.loads(Path(args.provenance).read_text(encoding="utf-8-sig"))
    result = compare_control(summarize(read_report(args.report), manifest), read_report(args.control), manifest)
    Path(args.output).write_text(json.dumps(result, indent=2, allow_nan=False)+"\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
