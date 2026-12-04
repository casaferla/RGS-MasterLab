"""PE4 deterministic native witness. Instrument only the frozen test TU.

The pinned source and algorithms stay unchanged. Compare actual ordered
trial graphs/observations and final selected/fresh receipts, not timings.
This is not a normalized cross-process musical graph proof or a receipt
list for every exploratory trial.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess

PINNED = "f209c081f2c5666d61feffa53f8758fcb34f81da"
TEST = Path("tests/unit/app/test_l3_m10_p2_real_native_product_job.cpp")
HEADER = TEST.with_name("l3_engine_fixture_trace.hpp")
INCLUDE = '#include "internal/l3_canonical_numeric_population_digest.hpp"'
ANCHOR = "        QVERIFY(integrated&&integrated->diagnostic_candidate_ready()&&!integrated->authorizes_apply());"
CALL = "        QVERIFY(rgsml::tests::engine_fixture_trace::emit_witness(*base,stream,*integrated));"
PREFIX = "PE4 exact fixture: "


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def instrument(root, trace_header):
    actual = subprocess.check_output(["git", "-C", str(root), "rev-parse", "HEAD"], text=True).strip()
    if actual != PINNED:
        raise ValueError("wrong frozen checkout")
    if subprocess.check_output(["git", "-C", str(root), "status", "--porcelain"], text=True).strip():
        raise ValueError("frozen test checkout not clean")
    p = root / TEST
    text = p.read_text(encoding="utf-8")
    if text.count(INCLUDE) != 1 or text.count(ANCHOR) != 1 or CALL in text or (root / HEADER).exists():
        raise ValueError("unexpected frozen fixture source")
    text = text.replace(INCLUDE, INCLUDE+'\n#include "l3_engine_fixture_trace.hpp"')
    text = text.replace(ANCHOR, ANCHOR+"\n"+CALL)
    p.write_text(text, encoding="utf-8", newline="\n")
    shutil.copyfile(trace_header, root / HEADER)
    return dict(pinned_commit=actual, fixture_sha256=sha(p), trace_header_sha256=sha(root / HEADER))


def extract(report):
    if not re.search(r"PASS\s+:.*::canonicalNativeIdirRunsRealGainFixture\(absent-P2\)", report):
        raise ValueError("missing successful absent-P2 native fixture")
    lines = [line.split(PREFIX, 1)[1].strip() for line in report.splitlines() if PREFIX in line]
    if len(lines) < 7 or lines[-1] != "end":
        raise ValueError("incomplete exact fixture witness")
    begin = re.fullmatch(r"begin baseline=([0-9a-f]{64}) attempts=(\d+) fresh=(\d+)", lines[0])
    if not begin or begin[3] != "1":
        raise ValueError("bad exact fixture header")
    trials = lines[1:-4]
    if len(trials) != int(begin[2]) or not all(line.startswith(("seed ", "idir ")) for line in trials):
        raise ValueError("ordered trial witness does not reconcile")
    if not any(line.startswith("seed ") for line in trials) or not any(line.startswith("idir ") for line in trials):
        raise ValueError("missing seed or IDIR witness")
    if not re.fullmatch(r"stop=\d+ passes=\d+ choice=\d+ graph=[0-9a-f]{64}", lines[-4]):
        raise ValueError("invalid terminal graph witness")
    selected = re.fullmatch(r"selected ticket=(\S+) population=([0-9a-f]{64}) raw=\d+", lines[-3])
    fresh = re.fullmatch(r"fresh ticket=(\S+) population=([0-9a-f]{64}) pcm=([0-9a-f]{64})", lines[-2])
    if not selected or not fresh or selected[1] == fresh[1]:
        raise ValueError("missing distinct authentic receipt identities")
    return lines


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    patch = sub.add_parser("instrument")
    patch.add_argument("--root", required=True, type=Path)
    patch.add_argument("--header", required=True, type=Path)
    patch.add_argument("--output", required=True, type=Path)
    compare = sub.add_parser("compare")
    compare.add_argument("--baseline", required=True, type=Path)
    compare.add_argument("--candidate", required=True, type=Path)
    compare.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    if args.action == "instrument":
        result = instrument(args.root, args.header)
    else:
        left = extract(args.baseline.read_text(encoding="utf-8-sig"))
        right = extract(args.candidate.read_text(encoding="utf-8-sig"))
        result = dict(schema="rgsml.pe4-deterministic-native-witness/1",
                      exact=left == right, baseline_report_sha256=sha(args.baseline),
                      candidate_report_sha256=sha(args.candidate),
                      baseline=left, candidate=right,
                      musical_normalized_graph_qualified=False,
                      every_exploratory_receipt_identity_qualified=False)
    args.output.write_text(json.dumps(result, indent=2)+"\n", encoding="utf-8")
    if args.action == "compare" and not result["exact"]:
        raise SystemExit("PE4 deterministic fixture witness mismatch")


if __name__ == "__main__":
    main()
