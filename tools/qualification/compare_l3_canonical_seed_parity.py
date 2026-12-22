"""Same-run canonical seed serial/parallel qualification, not Product Apply.

Dependent IDIR and independent fresh verification remain serial in both arms.
The result is inconclusive unless a companion actually completed work.
"""
import argparse
import json
import re
from pathlib import Path
from compare_l3_canonical_music import entries, one, fingerprint, read_report
from l3_canonical_quality_report import summary, count, flag


def digest(value):
    if re.fullmatch(r"[a-fA-F0-9]{64}", value) is None:
        raise ValueError("invalid graph fingerprint")
    return value.lower()


def graph_rows(report, kind, expected_fields):
    result = []
    seen = set()
    for row in entries(report, kind):
        index = count(row, "index")
        if index in seen:
            raise ValueError(f"{kind}: duplicate graph index")
        seen.add(index)
        result.append((index, *(digest(row[field]) for field in expected_fields)))
    return result


def normalized_rows(report, kind):
    """Exclude only timing. Preserve full measured and rejected trial records."""
    rows = entries(report, kind)
    if kind == "seed":
        rows = [row for row in rows if "disposition" in row]
    return [{k: v for k, v in row.items() if k != "elapsed_us"} for row in rows]


def validate_graph_evidence(report, value):
    seeds = graph_rows(report, "seed graph", ("sha256",))
    complements = graph_rows(report, "complement graph", ("sha256",))
    repairs = graph_rows(report, "repair graph", ("sha256",))
    tonal_gain = graph_rows(report, "tonal gain graph", ("sha256",))
    idir = graph_rows(report, "IDIR graph", ("center", "trial"))
    for rows, kind in ((seeds, "seed trial"), (complements, "complement trial"), (repairs, "repair trial"), (tonal_gain, "tonal gain trial"), (idir, "IDIR trial")):
        if [row[0] for row in rows] != [count(row, "index") for row in entries(report, kind)]:
            raise ValueError(f"{kind}: graph ledger does not reconcile")
    if len({row[1] for row in seeds}) != len(seeds):
        raise ValueError("duplicate exact seed graph")
    attempted = {row[1] for row in seeds}
    for _, graph in complements + repairs + tonal_gain:
        if graph in attempted:
            raise ValueError("duplicate complement graph")
        attempted.add(graph)
    for _, center, trial in idir:
        if center not in attempted or trial in attempted or center == trial:
            raise ValueError("IDIR graph is not a new trial from an attempted center")
        attempted.add(trial)
    winners = {}
    for row in entries(report, "winner graph"):
        role = row["role"]
        if role not in ("seed", "complement", "repair", "tonal_gain", "selected", "fresh") or role in winners:
            raise ValueError("invalid or duplicate winner role")
        winners[role] = digest(row["sha256"])
    if "seed" in winners and winners["seed"] not in {row[1] for row in seeds}:
        raise ValueError("seed winner absent from seed graph ledger")
    # A rejected trial cannot become a subsequent center. The accepted
    # member of a same-center group becomes the next incumbent only after
    # the whole group; the final selection may retain the original seed.
    seed_trials = {count(row, "index"): row for row in entries(report, "seed trial")}
    idir_trials = {count(row, "index"): row for row in entries(report, "IDIR trial")}
    admitted_seeds = {sha for index, sha in seeds if flag(seed_trials[index], "admissible")}
    incumbent = winners.get("seed")
    if admitted_seeds and incumbent is None:
        raise ValueError("admitted seed screen has no winner")
    if incumbent is not None and incumbent not in admitted_seeds:
        raise ValueError("seed winner was not admitted")
    if "complement" in winners:
        if incumbent is None or winners["complement"] not in {row[1] for row in complements}:
            raise ValueError("complement winner absent from admitted graph ledger")
        incumbent = winners["complement"]
    if "repair" in winners:
        if winners["repair"] not in {row["sha256"] for row in value.get("repair_evidence", [])
                                    if row["admissible"] and row["chosen"]}:
            raise ValueError("repair winner absent from independently admitted graph ledger")
        incumbent = winners["repair"]
    if "tonal_gain" in winners:
        if winners["tonal_gain"] not in {row["sha256"] for row in value.get("tonal_gain_evidence", [])
                                        if row["admissible"] and row["chosen"]}:
            raise ValueError("tonal gain winner absent from independently admitted graph ledger")
        incumbent = winners["tonal_gain"]
    refinement_start = incumbent
    if idir and incumbent is None:
        raise ValueError("IDIR has no admitted initial seed")
    accepted = None
    for index, center, trial in idir:
        if center != incumbent:
            if accepted is None or center != accepted:
                raise ValueError("IDIR center did not follow accepted incumbent")
            incumbent, accepted = accepted, None
        if flag(idir_trials[index], "accepted"):
            if accepted is not None:
                raise ValueError("multiple accepted trials from one incumbent")
            accepted = trial
    incumbent = accepted or incumbent
    if "selected" in winners and winners["selected"] not in (refinement_start, incumbent):
        raise ValueError("selected winner is not the seed or final accepted incumbent")
    if "fresh" in winners and winners["fresh"] != winners.get("selected"):
        raise ValueError("fresh replay graph differs from selected graph")
    if value["status"] == "diagnostic-ready":
        expected = {"selected", "fresh"}
        if "seed" in winners:
            expected.add("seed")
        for role in ("complement", "repair", "tonal_gain"):
            if role in winners:
                expected.add(role)
        if not ({"seed", "repair"} & expected):
            raise ValueError("ready graph has no admitted initial candidate")
        if set(winners) != expected:
            raise ValueError("ready parity report lacks complete winner graph evidence")
        for role in ("selected", "fresh"):
            fingerprint(report, role)
    return seeds, complements, idir


def compare(serial, parallel):
    a, b = summary(serial), summary(parallel)
    left_mode = one([row for row in entries(serial, "concurrency") if "requested_seed_lanes" in row], "serial concurrency")
    right_mode = one([row for row in entries(parallel, "concurrency") if "requested_seed_lanes" in row], "parallel concurrency")
    if (count(left_mode, "requested_seed_lanes") != 1 or count(right_mode, "requested_seed_lanes") != 2 or
            count(left_mode, "dependent_idir_lanes") != 1 or count(right_mode, "dependent_idir_lanes") != 1):
        raise ValueError("incorrect parity arm lane mode")
    checks = ("sample_rate_hz", "slots", "p2", "amounts", "independent_ceiling_db_tp",
              "fixed_digest", "fixed_target", "fixed_proximity", "caps", "bounded_input_gain_hypotheses", "standalone_role_coverage",
              "finer_second_pass", "gain_coupled_second_pass", "refine_active_input_gain", "fixed_headroom_gain_hypotheses", "joint_headroom_gain_hypothesis", "reserve_second_pass", "robust_tonal_refit", "adaptive_dynamics", "corrective_domains", "gain_context")
    mismatches = [k for k in checks if a.get(k) != b.get(k)]
    if mismatches:
        return {"status": "incomparable-fixed-or-policy", "mismatches": mismatches}
    if a["status"] == b["status"] == "fixed-already-satisfies":
        return {"status": "inconclusive-fixed-already-satisfies"}
    validate_graph_evidence(serial, a)
    validate_graph_evidence(parallel, b)
    left = one(entries(serial, "concurrency outcome"), "serial outcome")
    right = one(entries(parallel, "concurrency outcome"), "parallel outcome")
    companions = count(right, "companion_completed")
    fallbacks = count(right, "serial_fallbacks")
    if flag(left, "parallel_requested") or count(left, "companion_completed") or count(left, "serial_fallbacks"):
        raise ValueError("serial arm reports concurrent execution")
    if not flag(right, "parallel_requested") or companions + fallbacks != b["attempts"]["seed_trials"] // 2:
        raise ValueError("parallel arm has impossible companion accounting")
    if not companions:
        return {"status": "inconclusive-no-companion", "serial_fallbacks": fallbacks}
    differences = [k for k in ("status", "attempts", "fresh_target", "fresh_proximity", "diagnostic_cost")
                   if a.get(k) != b.get(k)]
    for kind, fields in (("seed graph", ("sha256",)), ("complement graph", ("sha256",)),
                         ("repair graph", ("sha256",)), ("tonal gain graph", ("sha256",)), ("IDIR graph", ("center", "trial"))):
        if graph_rows(serial, kind, fields) != graph_rows(parallel, kind, fields):
            differences.append(kind)
    for kind in ("seed", "seed trial", "complement trial", "repair trial", "tonal gain trial", "IDIR trial", "observation", "trial domain", "IDIR summary",
                 "winner graph", "fresh conformance"):
        if normalized_rows(serial, kind) != normalized_rows(parallel, kind):
            differences.append(kind)
    for role in ("selected", "fresh"):
        left_digest = entries(serial, "fingerprint", role)
        right_digest = entries(parallel, "fingerprint", role)
        if bool(left_digest) != bool(right_digest) or (left_digest and
                fingerprint(serial, role) != fingerprint(parallel, role)):
            differences.append(f"{role} numerical population")
    if not a["trials"]["seed"]["measured"] or not b["trials"]["seed"]["measured"]:
        return {"status": "inconclusive-no-measured-seed", "companion_completed": companions}
    if differences:
        return {"status": "mismatch", "differences": differences,
                "companion_completed": companions, "serial_fallbacks": fallbacks}
    return {"status": "qualified-parity" if a["status"] == "diagnostic-ready" else "matched-negative-outcome",
            "companion_completed": companions, "serial_fallbacks": fallbacks,
            "serial_timing_ms": a["timing_ms"], "parallel_timing_ms": b["timing_ms"],
            "serial_process_memory_bytes": a["process_memory_bytes"],
            "parallel_process_memory_bytes": b["process_memory_bytes"],
            "memory_scope": "process lifetime high-water marks; not isolated per-candidate bounds",
            "quality_status": a["status"], "authorizes_product_apply": False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--serial", required=True)
    parser.add_argument("--parallel", required=True)
    parser.add_argument("--output", required=True)
    args = parser.parse_args()
    result = compare(read_report(args.serial), read_report(args.parallel))
    Path(args.output).write_text(json.dumps(result, indent=2, allow_nan=False)+"\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))
    if result["status"] not in ("qualified-parity", "matched-negative-outcome"):
        raise SystemExit(2)


if __name__ == "__main__":
    main()
