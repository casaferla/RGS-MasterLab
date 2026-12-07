"""Independent V2 parallel corpus replay; no historical V1 parser or Apply claim."""
import argparse
import json
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import time

from l3_public_music_corpus import PAIRS, ENDPOINT_PAIRS, RATE, SECONDS, HISTORICAL_EXCLUSIONS, digest, prepare, pair_pcm_evidence
from l3_public_music_endpoints import summarize

ARM = "V2-16-parallel"
DOMAINS = ("0", "1", "2", "3", "total")
TERMINALS = {"verified_candidate", "fresh_rejected", "no_improvement",
             "no_admissible_candidate", "no_proposal"}


def rows(report, marker):
    return [dict(re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)", line.split(marker, 1)[1]))
            for line in report.splitlines() if marker in line]


def one(report, marker):
    result = rows(report, marker)
    if len(result) != 1:
        raise ValueError("missing or duplicate " + marker)
    return result[0]


def sha(value):
    return isinstance(value, str) and re.fullmatch(r"[a-f0-9]{64}", value) is not None


def scores(report, role):
    result = {}
    for marker in ("Canonical music proximity ", "Canonical music total "):
        for row in rows(report, marker):
            if row.get("role") != role:
                continue
            key = row.get("domain", "total")
            if key not in DOMAINS or key in result:
                raise ValueError("unexpected or duplicate score coordinate")
            value = float(row["raw_pct"])
            result[key] = value if math.isfinite(value) else None
    if set(result) != set(DOMAINS):
        raise ValueError("incomplete score witness: " + role)
    return result


def seed_safety_by_family(report, seed_rows, coverage):
    """Count observed native safety flags, never infer an exclusive rejection cause."""
    safety = rows(report, "V2 AB trial safety ")
    memberships = rows(report, "V2 AB trial family ")
    if not safety and not memberships:
        return None  # pre-instrumentation report
    trials = {int(t["index"]): t for t in seed_rows}
    by_index = {}
    for r in safety:
        i = int(r["index"])
        if (r.get("arm") != ARM or i in by_index or i not in trials
                or trials[i]["measured"] != "1"
                or any(r.get(k) not in ("0", "1") for k in ("peak_pass", "protected_pass", "stereo_pass"))):
            raise ValueError("invalid native seed safety witness")
        by_index[i] = r
    family_sets = {r["family"]: set() for r in coverage}
    for r in memberships:
        i, family = int(r["index"]), r["family"]
        if (r.get("arm") != ARM or family not in family_sets or i < 0
                or i in family_sets[family]):
            raise ValueError("invalid seed family membership")
        family_sets[family].add(i)
    result = {}
    for c in coverage:
        family = c["family"]
        members = family_sets[family]
        measured = {i for i in members if i in trials and trials[i]["measured"] == "1"}
        admitted = {i for i in measured if trials[i]["admissible"] == "1"}
        if (len(members), len(measured), len(admitted)) != tuple(int(c[k]) for k in ("generated", "measured", "admitted")):
            raise ValueError("seed safety family coverage does not reconcile")
        observed = measured & by_index.keys()
        rejected = observed - admitted
        result[family] = dict(
            measured=len(measured), safety_observed=len(observed),
            missing_safety=len(measured - observed),
            rejected_observed=len(rejected),
            peak_failed=sum(by_index[i]["peak_pass"] == "0" for i in rejected),
            protected_failed=sum(by_index[i]["protected_pass"] == "0" for i in rejected),
            stereo_failed=sum(by_index[i]["stereo_pass"] == "0" for i in rejected),
            rejected_all_three_passed=sum(all(by_index[i][k] == "1" for k in
                ("peak_pass", "protected_pass", "stereo_pass")) for i in rejected))
    return result


def attest_mbeq(report, seed_rows, counts, verified, repair_summary, repair_trials):
    proposals = rows(report, "V2 AB MBEQ proposal ")
    coverage = rows(report, "V2 AB MBEQ coverage ")
    memberships = rows(report, "V2 AB MBEQ seed ")
    if not proposals and not coverage and not memberships and not repair_summary:
        return None  # pre-MBEQ report, not evidence of absence
    if len(proposals) != 1 or len(coverage) != 1 or len(repair_summary) != 1:
        raise ValueError("incomplete MBEQ witness")
    p, c = proposals[0], coverage[0]
    if p.get("arm") != ARM or c.get("arm") != ARM:
        raise ValueError("wrong MBEQ arm")
    by_index = {int(t["index"]): t for t in seed_rows}
    members = [int(r["index"]) for r in memberships]
    if (any(r.get("arm") != ARM for r in memberships) or len(set(members)) != len(members)
            or any(i < 0 or i >= counts["seeds"] for i in members)):
        raise ValueError("ambiguous MBEQ seed membership")
    measured = sum(i in by_index and by_index[i]["measured"] == "1" for i in members)
    admitted = sum(i in by_index and by_index[i]["admissible"] == "1" for i in members)
    if (len(members), measured, admitted) != tuple(int(c[k]) for k in ("generated", "measured", "admitted")):
        raise ValueError("MBEQ coverage does not reconcile")
    if c["verified_winner"] not in ("0", "1") or (c["verified_winner"] == "1" and not verified):
        raise ValueError("unverified MBEQ winner")
    index, capacity, active, free = (int(p[k]) for k in ("index", "capacity", "active", "free"))
    strength, zero, proxy = (float(p[k]) for k in ("strength", "zero", "proxy"))
    if not all(math.isfinite(x) for x in (strength, zero, proxy)) or not 0 <= free <= 32 or p["reused"] not in ("0", "1"):
        raise ValueError("invalid MBEQ prediction audit")
    if index >= 0:
        if index not in members or not 1 <= active <= capacity <= 32 or not 0 < strength <= 1 or not 0 <= proxy < zero:
            raise ValueError("invalid scheduled MBEQ prediction")
        if p["reused"] == "1" and capacity > free:
            raise ValueError("MBEQ fit exceeds retained free capacity")
    elif index != -1 or active or capacity or members or repair_trials:
        raise ValueError("unscheduled MBEQ claimed trial evidence")
    if any(int(r["parent"]) not in members for r in repair_trials):
        raise ValueError("repair parent is not an MBEQ seed")
    return dict(proposal=p, coverage=c, repair=repair_summary[0], repair_trials=repair_trials)


def attest(report, domain=None):
    fixed = one(report, "V2 AB fixed ")
    if not sha(fixed.get("sha256")) or not sha(fixed.get("graph")) or (
            fixed.get("total_cap"), fixed.get("amount"), fixed.get("ceiling")) != ("32", "1", "0"):
        raise ValueError("wrong Fixed policy or identity")
    scopes = rows(report, "V2 endpoint scope ")
    if domain is None:
        if scopes:
            raise ValueError("unexpected single-domain run in joint corpus")
    elif domain not in range(4) or scopes != [dict(domain=str(domain), requested_mask=str(1 << domain))]:
        raise ValueError("wrong endpoint scope")
    fixed_global = scores(report, "AB-fixed-global") if domain is not None else None
    satisfied = rows(report, "V2 endpoint ")
    early = [r for r in satisfied if "terminal" in r]
    if early:
        terminal = early[0].get("terminal")
        if (domain is None or terminal not in ("fixed_already_satisfies", "objective_unavailable")
                or early != [dict(terminal=terminal, domain=str(domain), calls="0")]
                or rows(report, "V2 AB arm=") or rows(report, "V2 AB verified ")
                or rows(report, "V2 AB search stage ") or rows(report, "V2 AB trial ")
                or rows(report, "Canonical music total role=" + ARM)):
            raise ValueError("invalid early endpoint")
        blocked = None
        if terminal == "objective_unavailable":
            gate = one(report, "V2 endpoint M11 fixed gate ")
            objective = [r for r in rows(report, "V2 endpoint Fixed objective ") if "status" in r]
            evidence = one(report, "V2 endpoint blocked evidence ")
            if (gate != dict(all_met="0", corrective_mask=str(1 << domain))
                    or len(objective) != 1 or objective[0].get("status") != "1"
                    or objective[0].get("measured") != "0"
                    or evidence.get("domain") != str(domain)
                    or evidence.get("unchanged_owner") != "1"):
                raise ValueError("unproven unavailable objective")
            missing, met, residual = (int(evidence[k]) for k in ("missing", "met", "residual"))
            coverage = float(evidence["coverage"])
            if missing < 1 or met < 1 or residual != 0 or not 0.60 <= coverage <= 1.0:
                raise ValueError("invalid unavailable objective evidence")
            blocked = dict(missing=missing, met=met, residual=residual, coverage=coverage,
                           unchanged_owner=True, quality_qualified=False)
        elif rows(report, "V2 endpoint blocked evidence "):
            raise ValueError("blocked objective cannot satisfy Fixed")
        return dict(outcome=terminal, candidate_ready=False, scores={},
                    fixed_scores=scores(report, "AB-fixed"), fixed_global_scores=fixed_global,
                    terminal=terminal, fixed_digest=fixed["sha256"],
                    fixed_graph=fixed["graph"], blocked_objective=blocked,
                    attempt_accounting={"calls": 0, "fresh": 0})
    modes = [line.split("V2 AB mode=", 1)[1].strip()
             for line in report.splitlines() if "V2 AB mode=" in line]
    if modes != ["parallel-only"]:
        raise ValueError("not a focused V2 parallel replay")
    if report.count("V2 AB complete: matched original and Fixed populations, no Product publication") != 1:
        raise ValueError("missing unchanged owner witness")
    budget = one(report, "V2 AB budget ")
    if any(budget.get(k) != v for k, v in
           dict(arm=ARM, total="32", seed="16", idir="12", fresh_reserved="1").items()):
        raise ValueError("wrong engine budget")
    arm = one(report, "V2 AB arm=")
    # arm= is part of the marker, so parse it separately.
    arm_lines = [line.split("V2 AB arm=", 1)[1] for line in report.splitlines()
                 if "V2 AB arm=" in line]
    if len(arm_lines) != 1 or not arm_lines[0].startswith(ARM + " "):
        raise ValueError("unexpected extra or non-V2 arm")
    terminal = arm["terminal"]
    if terminal not in TERMINALS or arm["seed_cap"] != "16":
        raise ValueError("invalid native terminal")
    counts = {k: int(arm[k]) for k in ("seeds", "existing", "additive", "calls", "receipts", "fresh", "wall_ms")}
    if (any(v < 0 for v in counts.values()) or counts["seeds"] > 16 or
            counts["existing"] + counts["additive"] != counts["seeds"] or
            counts["calls"] > 32 or counts["fresh"] > 1 or
            counts["receipts"] > counts["calls"] - counts["fresh"]):
        raise ValueError("native budget does not reconcile")
    trials = rows(report, "V2 AB trial ")
    if any(t.get("arm") != ARM for t in trials):
        raise ValueError("unexpected trial arm")
    seed_rows = [t for t in trials if "measured" in t]
    indices = [int(t["index"]) for t in seed_rows]
    if not indices or len(set(indices)) != len(indices) or any(i < 0 or i >= counts["seeds"] for i in indices):
        raise ValueError("ambiguous seed ledger")
    if any(t["measured"] not in ("0", "1") or t["admissible"] not in ("0", "1")
           or int(t["admissible"]) > int(t["measured"]) for t in seed_rows):
        raise ValueError("invalid admission ledger")
    complement = one(report, "V2 AB complement arm=")
    comp, idir = int(complement["attempts"]), int(complement["idir_attempts"])
    repair_rows = rows(report, "V2 AB MBEQ repair ")
    # The trial marker is a longer prefix; exclude its rows from the summary.
    repair_summary = [r for r in repair_rows if "attempts" in r]
    repair_trials = rows(report, "V2 AB MBEQ repair trial ")
    repair = 0
    if repair_summary:
        if len(repair_summary) != 1 or repair_summary[0].get("arm") != ARM:
            raise ValueError("ambiguous MBEQ repair summary")
        repair = int(repair_summary[0]["attempts"])
        if not 0 <= repair <= 2 or repair != len(repair_trials):
            raise ValueError("MBEQ repair calls do not reconcile")
        if repair_summary[0].get("winner") not in ("0", "1"):
            raise ValueError("invalid MBEQ repair winner")
        for r in repair_trials:
            if (r.get("arm") != ARM or int(r["parent"]) not in indices or
                    float(r["strength"]) not in (0.25, 0.5) or
                    r["measured"] not in ("0", "1") or r["admitted"] not in ("0", "1") or
                    int(r["admitted"]) > int(r["measured"])):
                raise ValueError("invalid MBEQ repair trial")
        if repair_summary[0]["winner"] == "1" and not any(r["admitted"] == "1" for r in repair_trials):
            raise ValueError("unadmitted MBEQ repair winner")
    elif repair_trials:
        raise ValueError("missing MBEQ repair summary")
    if not 0 <= comp <= 3 or not 0 <= idir <= 12 or counts["calls"] != len(indices) + comp + repair + idir + counts["fresh"]:
        raise ValueError("candidate attempts do not reconcile")
    counts.update(seed_trials=len(indices), complement_trials=comp, idir_trials=idir, mbeq_repair_trials=repair)
    verified = rows(report, "V2 AB verified ")
    fresh = {}
    if terminal == "verified_candidate":
        if counts["fresh"] != 1 or len(verified) != 1 or verified[0].get("arm") != ARM or not (
                sha(verified[0].get("pcm")) and sha(verified[0].get("graph"))):
            raise ValueError("missing fresh native verification")
        fresh = scores(report, ARM)
    elif verified or rows(report, "Canonical music total role=" + ARM):
        raise ValueError("unverified candidate claimed as a fresh score")
    if terminal == "fresh_rejected" and counts["fresh"] != 1:
        raise ValueError("missing rejected fresh attempt")
    if terminal != "verified_candidate" and terminal != "fresh_rejected" and counts["fresh"]:
        raise ValueError("unexpected fresh attempt")
    runtime = one(report, "V2 AB parallel only ")
    if runtime.get("runtime_clean") != "1":
        raise ValueError("parallel runtime not reconciled")
    coverage = rows(report, "V2 AB DSP coverage ")
    if len(coverage) != 7 or len({c.get("family") for c in coverage}) != 7:
        raise ValueError("incomplete DSP family evidence")
    for row in coverage:
        generated, measured, admitted, winner = (int(row[k]) for k in
            ("generated", "measured", "admitted", "verified_winner"))
        if row.get("arm") != ARM or not 0 <= admitted <= measured <= generated <= counts["seeds"] or winner not in (0, 1):
            raise ValueError("invalid DSP family evidence")
        if winner and not verified:
            raise ValueError("unverified DSP winner")
    safety_by_family = seed_safety_by_family(report, seed_rows, coverage)
    if domain is not None and comp:
        raise ValueError("single-domain run entered Joint complement search")
    global_fresh = scores(report, "AB-fresh-global") if verified and domain is not None else None
    if domain is not None and verified and fresh[str(domain)] is None:
        raise ValueError("requested endpoint has no comparable fresh score")
    outcome = "qualified_diagnostic_candidate" if verified else terminal
    return dict(fixed_global_scores=fixed_global, fresh_global_scores=global_fresh,outcome=outcome, candidate_ready=bool(verified), scores={"fresh": fresh} if verified else {},
                fixed_scores=scores(report, "AB-fixed"), terminal=terminal,
                fixed_digest=fixed["sha256"], fixed_graph=fixed["graph"],
                fresh_identity=verified[0] if verified else None,
                attempt_accounting=counts, runtime=runtime, dsp_coverage=coverage, seed_safety_by_family=safety_by_family,
                mbeq=attest_mbeq(report, seed_rows, counts, bool(verified), repair_summary, repair_trials))


def run_cases(exe, corpus, reports, sources, errors, decoder, pairs, domain=None):
    reports.mkdir(parents=True, exist_ok=True)
    manifest = dict(schema="rgsml.public-corpus/1", engine="V2", parallel=True,
                    commit=os.environ.get("GITHUB_SHA"), executable_sha256=digest(exe),
                    rate=RATE, seconds=SECONDS, sources=sources, acquisition_errors=errors,
                    decoder=decoder, amount=[1] + [int(domain is None or i == domain) for i in range(4)],
                    requested_domain=domain, policy="Strict",
                    diagnostic_only=True, idir_mode="v2-parallel",
                    historical_exclusions=list(HISTORICAL_EXCLUSIONS), cases=[])
    for case, source, reference, category in pairs:
        record = dict(id=case, source=source, reference=reference, category=category)
        manifest["cases"].append(record)
        started = time.monotonic()
        missing = [n for n in (source, reference) if n not in sources]
        if missing:
            record.update(harness_pass=False, outcome="acquisition_failed", missing_sources=missing, scores={})
        else:
            log = reports / (case + ".txt")
            env = {k: v for k, v in os.environ.items()
                   if not k.startswith(("RGSML_L3_", "RGSML_AM_"))}
            env.update(RGSML_L3_BENCH_SOURCE_WAV=str(corpus / (source + ".wav")),
                       RGSML_L3_BENCH_REFERENCE_WAV=str(corpus / (reference + ".wav")),
                       RGSML_L3_E2E_RATE=str(RATE), QTEST_FUNCTION_TIMEOUT="4200000",
                       RGSML_AM_PAR_REPLAY_MODE="serial",
                       RGSML_L3_CANONICAL_MUSIC_DIAGNOSTIC="1",
                       RGSML_L3_FULL_AMOUNT_CONTROL="1",
                       RGSML_L3_V2_RESEARCH_AB="1", RGSML_L3_V2_PARALLEL_ONLY="1")
            if domain is not None:
                env["RGSML_L3_V2_DOMAIN"] = str(domain)
            try:
                record["pair_pcm"] = pair_pcm_evidence(corpus, sources, source, reference)
                log.unlink(missing_ok=True)
                run = subprocess.run([str(exe), "nativeMeasuredWinnerUsesRealQtM12AndM13:44k1",
                                      "-maxwarnings", "0", "-o", str(log) + ",txt"],
                                     env=env, timeout=4200)
                record["exit_code"] = run.returncode
                report = log.read_text(encoding="utf-8", errors="replace") if log.exists() else ""
                record["report_sha256"] = digest(log) if log.is_file() else None
                if run.returncode:
                    raise ValueError("native V2 harness exit " + str(run.returncode))
                record.update(attest(report, domain), harness_pass=True)
            except (OSError, EOFError, subprocess.TimeoutExpired, ValueError, KeyError) as error:
                record.update(harness_pass=False, outcome="native_v2_harness_failed", error=str(error), scores={})
        record["elapsed_seconds"] = round(time.monotonic() - started, 3)
        (reports / "manifest.json").write_text(json.dumps(manifest, indent=2, allow_nan=False), encoding="utf-8")
    (reports / "endpoints.json").write_text(json.dumps(summarize(manifest), indent=2, allow_nan=False), encoding="utf-8")
    print(json.dumps(manifest, indent=2, allow_nan=False))
    return not errors and all(c["harness_pass"] for c in manifest["cases"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("cache", "corpus", "reports", "exe"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--ffmpeg", required=True)
    parser.add_argument("--both-directions", action="store_true")
    parser.add_argument("--domain", type=int, choices=range(4), help="isolate one endpoint on fresh owners")
    parser.add_argument("--case", choices=sorted({p[0] for p in ENDPOINT_PAIRS}), help="explicit focused corpus pair")
    args = parser.parse_args()
    decoder = shutil.which(args.ffmpeg)
    if decoder is None:
        raise ValueError("lossless decoder unavailable")
    decoder = Path(decoder).resolve()
    version = subprocess.run([str(decoder), "-version"], check=True,
                             capture_output=True, text=True).stdout.splitlines()[0]
    sources, errors = prepare(args.cache.resolve(), args.corpus.resolve(), str(decoder))
    pairs = ENDPOINT_PAIRS if args.both_directions else PAIRS
    if args.case is not None:
        pairs = [p for p in pairs if p[0] == args.case]
        if not pairs:
            parser.error("case not in selected corpus direction")
    return 0 if run_cases(args.exe.resolve(), args.corpus.resolve(), args.reports.resolve(),
                          sources, errors, dict(version=version, sha256=digest(decoder)),
                          pairs, args.domain) else 1


if __name__ == "__main__":
    raise SystemExit(main())
