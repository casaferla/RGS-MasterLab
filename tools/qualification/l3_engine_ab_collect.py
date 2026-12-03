"""Opt-in PE3 matched serial or idle-qualified parallel collection.

Build the pinned V1 and candidate separately on the same Windows runner.
Use the identical QTest case, pinned WAVs, Qt runtime and explicit serial
or idle-only companion profile. The build hashes bind each sample; the operator must attest
checkout/build provenance. This does not yet verify equal native trial
caps, normalized graphs, receipt order or peak memory after process exit.
"""
import argparse
import ctypes
from ctypes import wintypes
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import statistics
import subprocess
import time

from l3_music_replay_provenance import manifest, sha256_file
from l3_mixed_ordinary_endpoint_evidence import parse_report, attach_graph_evidence
from l3_engine_v1_musical_parity import compare
from l3_engine_historical_ledger import parse_action_ledgers, compare_action_ledgers

PINNED_V1 = "f209c081f2c5666d61feffa53f8758fcb34f81da"
CASE = "nativeMeasuredWinnerUsesRealQtM12AndM13:44k1"
PROFILE = {
    "RGSML_L3_E2E_RATE": "44100",
    "QTEST_FUNCTION_TIMEOUT": "4500000",
    "RGSML_AM_PAR_REPLAY_MODE": "serial",
    "RGSML_L3_CANONICAL_MUSIC_DIAGNOSTIC": "1",
    "RGSML_L3_CANONICAL_VIEWMODEL": "1",
    "RGSML_L3_FULL_AMOUNT_CONTROL": "1",
    "RGSML_L3_LEGACY_ORDINARY_RECOVERY": "0",
    "RGSML_AM_ENDPOINT_DIRECT_TEST": "0",
    "RGSML_L3_MIXED_ORDINARY_SEARCH": "1",
}


def tree_digest(root):
    root = Path(root)
    files = sorted((p for p in root.rglob("*") if p.is_file()),
                   key=lambda p: p.relative_to(root).as_posix())
    if not files:
        raise ValueError("empty FIR root")
    records = [(p.relative_to(root).as_posix(), sha256_file(p)) for p in files]
    return hashlib.sha256(json.dumps(records, separators=(",", ":")).encode("utf-8")).hexdigest()


def balanced_order(repeats):
    if repeats < 2 or repeats % 2:
        raise ValueError("use an even number of repetitions per arm, at least two")
    return [arm for block in range(repeats // 2)
            for arm in (("A", "B", "B", "A") if block % 2 == 0 else ("B", "A", "A", "B"))]


class ProcessMemory(ctypes.Structure):
    _fields_ = [("cb", wintypes.DWORD), ("faults", wintypes.DWORD)] + [
        (name, ctypes.c_size_t) for name in (
            "peak_working_set", "working_set", "peak_paged_pool", "paged_pool",
            "peak_nonpaged_pool", "nonpaged_pool", "pagefile_usage",
            "peak_pagefile_usage", "private_usage")]


def observe_process(process, wall_cap):
    """Sample live Windows process; reported peaks are observed lower bounds."""
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    psapi = ctypes.WinDLL("psapi", use_last_error=True)
    kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    kernel.OpenProcess.restype = wintypes.HANDLE
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    kernel.CloseHandle.restype = wintypes.BOOL
    psapi.GetProcessMemoryInfo.argtypes = [wintypes.HANDLE, ctypes.POINTER(ProcessMemory), wintypes.DWORD]
    psapi.GetProcessMemoryInfo.restype = wintypes.BOOL
    handle = kernel.OpenProcess(0x0400 | 0x0010, False, process.pid)
    started = time.monotonic()
    count = 0
    peak_ws = peak_commit = private_max = 0
    timeout = False
    try:
        while process.poll() is None:
            if time.monotonic() - started >= wall_cap:
                timeout = True
                process.kill()
                break
            if handle:
                info = ProcessMemory()
                info.cb = ctypes.sizeof(info)
                if psapi.GetProcessMemoryInfo(handle, ctypes.byref(info), info.cb):
                    count += 1
                    peak_ws = max(peak_ws, info.peak_working_set)
                    peak_commit = max(peak_commit, info.peak_pagefile_usage)
                    private_max = max(private_max, info.private_usage)
            time.sleep(0.25)
        code = process.wait()
    finally:
        if handle:
            kernel.CloseHandle(handle)
        if process.poll() is None:
            process.kill()
            process.wait()
    return dict(exit_code=code, timed_out=timeout, memory_samples=count,
                observed_peak_working_set_bytes=peak_ws if count else None,
                observed_peak_pagefile_usage_bytes=peak_commit if count else None,
                sampled_private_usage_max_bytes=private_max if count else None)


HOST_SUMMARY = re.compile(
    r"AutoMatch host summary: engine=(\S+) terminal=(\S+) cap=(\d+) reserve=(\d+) "
    r"evaluations=(\d+) receipts=(\d+) fresh=(\d+) parallel=([01])$"
)
TERMINALS = {"failed", "cancelled", "no_admissible_candidate", "no_proposal",
             "no_improvement", "fresh_rejected", "verified_candidate"}


def parse_host_summaries(report):
    """Native accounting, not an inferred render count. Older V1 logs may omit it."""
    summaries = []
    for line in report.splitlines():
        if "AutoMatch host summary:" not in line:
            continue
        match = HOST_SUMMARY.search(line.rstrip())
        if not match:
            raise ValueError("malformed host summary")
        engine, terminal, cap, reserve, evaluations, receipts, fresh, parallel = match.groups()
        cap, reserve, evaluations, receipts, fresh = map(int, (cap, reserve, evaluations, receipts, fresh))
        if (terminal not in TERMINALS or reserve != 1 or cap <= reserve
                or evaluations > cap-reserve or receipts > evaluations or fresh > reserve
                or (terminal == "verified_candidate" and (receipts == 0 or fresh != 1))
                or (terminal == "fresh_rejected" and fresh != 1)):
            raise ValueError("unreconciled host summary")
        summaries.append(dict(engine=engine, terminal=terminal, cap=cap, reserve=reserve,
                              evaluations=evaluations, receipts=receipts, fresh=fresh,
                              parallel_requested=parallel == "1"))
    return summaries


PARALLEL_WITNESS = re.compile(
    r"AM-PAR launch requested: (yes|no); seed execution: (companion used|serial only)"
)


def execution_witness(report, mode):
    """The direct Product path uses idle qualification, not replay mode alone.

    Only actual applied-action verification lines can witness a companion
    on the historical V1 build. A fallback is retained but is not a
    matched parallel sample. Unavailable evidence is not inferred.
    """
    if mode not in ("serial", "parallel"):
        raise ValueError("invalid matched execution mode")
    observed = [dict(requested=requested, execution=execution)
                for requested, execution in PARALLEL_WITNESS.findall(report)]
    requested = "yes" if mode == "parallel" else "no"
    valid = bool(observed) and all(x["requested"] == requested for x in observed)
    if mode == "parallel":
        valid = valid and any(x["execution"] == "companion used" for x in observed)
    else:
        valid = valid and all(x["execution"] == "serial only" for x in observed)
    return dict(mode=mode, observed=observed, witnessed=valid)


def summarize(samples, expected_order):
    if [x["arm"] for x in samples] != expected_order:
        raise ValueError("incomplete or misordered collection")
    valid = all(x.get("evidence") and x["exit_code"] == 0 and not x["timed_out"]
                and x["memory_samples"] > 0 and x["observed_peak_working_set_bytes"] > 0
                and x.get("execution_witness", {}).get("witnessed", False)
                for x in samples)
    baseline = samples[0].get("evidence")
    parity = None
    if valid and baseline:
        parity = all(compare(baseline, x["evidence"], x["evidence"]["provenance"]["commit"])
                     ["functional_witness_exact"] for x in samples)
    by_arm = {}
    for arm in ("A", "B"):
        group = [x for x in samples if x["arm"] == arm]
        by_arm[arm] = {
            "runs": len(group),
            "wall_ms_median": statistics.median(x["wall_ms"] for x in group),
            "wall_ms_all": [x["wall_ms"] for x in group],
            "observed_peak_working_set_bytes_all": [x["observed_peak_working_set_bytes"] for x in group],
            "host_summaries_present_all": [bool(x.get("host_summaries")) for x in group],
            "execution_witnesses_all": [x.get("execution_witness") for x in group],
        }
    return dict(complete_usable_collection=bool(valid), functional_witness_exact=parity,
                arms=by_arm, observed_action_ledger_exact=compare_action_ledgers(samples),
                performance_qualified=False,
                evaluation_cap_verified=False, graph_receipt_parity_qualified=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("baseline-exe", "baseline-fir", "candidate-exe", "candidate-fir", "candidate-commit",
                "prepared", "reference", "qt-bin", "working-directory", "output-dir", "run-id", "run-attempt"):
        parser.add_argument("--" + key, required=True)
    parser.add_argument("--mode", choices=("serial", "parallel"), default="serial")
    parser.add_argument("--repeats", type=int, default=2)
    parser.add_argument("--wall-cap-seconds", type=int, default=900)
    args = parser.parse_args()
    if os.name != "nt":
        raise SystemExit("Windows collector requires a Windows runner")
    if args.wall_cap_seconds <= 0 or args.candidate_commit == PINNED_V1:
        raise ValueError("positive wall cap and distinct candidate commit required")
    order = balanced_order(args.repeats)
    output = Path(args.output_dir).resolve()
    output.mkdir(parents=True, exist_ok=False)
    prepared, reference = Path(args.prepared).resolve(), Path(args.reference).resolve()
    arms = {
        "A": (PINNED_V1, Path(args.baseline_exe).resolve(), Path(args.baseline_fir).resolve()),
        "B": (args.candidate_commit, Path(args.candidate_exe).resolve(), Path(args.candidate_fir).resolve()),
    }
    for commit, exe, fir in arms.values():
        if not exe.is_file() or not fir.is_dir():
            raise ValueError("missing executable or FIR root")
    provenance = {arm: manifest(commit, exe, prepared, reference, "mixed-ordinary-endpoints",
                                args.run_id, args.run_attempt)
                  for arm, (commit, exe, _) in arms.items()}
    if provenance["A"]["executable_sha256"] == provenance["B"]["executable_sha256"]:
        raise ValueError("distinct builds must have distinct executable hashes")
    fir_hashes = {arm: tree_digest(fir) for arm, (_, _, fir) in arms.items()}
    if fir_hashes["A"] != fir_hashes["B"]:
        raise ValueError("FIR coefficients differ across arms")
    qt = Path(args.qt_bin).resolve()
    qt_hashes = {name: sha256_file(qt / name) for name in
                 ("Qt6Core.dll", "Qt6Gui.dll", "Qt6Widgets.dll", "Qt6Test.dll")}
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("RGSML_")}
    profile = dict(PROFILE, RGSML_AM_PAR_REPLAY_MODE=args.mode,
                   RGSML_AM_PAR_IDLE_QUALIFICATION="1" if args.mode == "parallel" else "0")
    env.update(profile)
    env["PATH"] = str(qt) + os.pathsep + env.get("PATH", "")
    env.update(RGSML_L3_BENCH_SOURCE_WAV=str(prepared), RGSML_L3_BENCH_REFERENCE_WAV=str(reference))
    record = dict(schema="rgsml.engine-ab-collection/2", order=order,
                  profile=profile, mode=args.mode, case=CASE, wall_cap_seconds=args.wall_cap_seconds,
                  runner=dict(platform=platform.platform(), cpu=os.environ.get("PROCESSOR_IDENTIFIER"),
                              logical_processors=os.cpu_count(), host=platform.node()),
                  provenance=provenance, fir_tree_sha256=fir_hashes,
                  qt_dll_sha256=qt_hashes, samples=[])
    def save():
        (output / "collection.json").write_text(json.dumps(record, indent=2, allow_nan=False) + "\n",
                                                encoding="utf-8")
    save()
    for i, arm in enumerate(order):
        commit, exe, fir = arms[arm]
        # Recheck the exact input hashes and executable before every run.
        if manifest(commit, exe, prepared, reference, "mixed-ordinary-endpoints",
                    args.run_id, args.run_attempt) != provenance[arm]:
            raise ValueError("benchmark inputs changed during collection")
        if tree_digest(fir) != fir_hashes[arm] or any(sha256_file(qt / name) != digest
                                                    for name, digest in qt_hashes.items()):
            raise ValueError("FIR or Qt runtime changed during collection")
        report = output / f"{i+1:02d}-{arm}.txt"
        run_env = dict(env, RGSML_PLAYBACK_FIR_ROOT=str(fir))
        start = time.monotonic()
        with (output / f"{i+1:02d}-{arm}.console.txt").open("wb") as console:
            process = subprocess.Popen([str(exe), CASE, "-maxwarnings", "0", "-o", str(report)+",txt"],
                                       env=run_env, cwd=Path(args.working_directory).resolve(),
                                       stdout=console, stderr=subprocess.STDOUT)
            sample = observe_process(process, args.wall_cap_seconds)
        sample.update(arm=arm, wall_ms=round((time.monotonic()-start)*1000), evidence=None)
        if report.is_file():
            sample["report_sha256"] = sha256_file(report)
            raw = report.read_text(encoding="utf-8-sig")
            try:
                if sample["exit_code"] or sample["timed_out"] or not re.search(
                    r"PASS\s+:.*::nativeMeasuredWinnerUsesRealQtM12AndM13\(44k1\)", raw):
                    raise ValueError("QTest did not pass")
                if "Maximum amount of warnings exceeded" in raw:
                    raise ValueError("truncated report")
                evidence = attach_graph_evidence(parse_report(raw), raw)
                evidence["provenance"] = provenance[arm]
                sample["host_summaries"] = parse_host_summaries(raw)
                sample["action_ledgers"] = parse_action_ledgers(raw)
                sample["execution_witness"] = execution_witness(raw, args.mode)
                sample["evidence"] = evidence
            except ValueError as exc:
                sample["error"] = str(exc)
        else:
            sample["error"] = "missing QTest report"
        record["samples"].append(sample)
        save()
    record["summary"] = summarize(record["samples"], order)
    save()
    if not record["summary"]["complete_usable_collection"]:
        raise SystemExit("incomplete or failed matched collection")


if __name__ == "__main__":
    main()
