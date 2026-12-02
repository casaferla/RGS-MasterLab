"""Verify geometry-only physical payload differences on the same prefix."""
import hashlib
import json
import math
import re


def peq_payloads(report):
    result = {}
    marker = "Canonical music graph payload seed="
    for line in report.splitlines():
        if marker not in line:
            continue
        match = re.fullmatch(r"(\d+) slot=(\d+) (.+)", line.split(marker,1)[1])
        if match is None:
            raise ValueError("invalid graph payload record")
        seed, slot = map(int, match.groups()[:2])
        if slot != 1:
            continue
        if seed in result:
            raise ValueError("duplicate PEQ payload")
        raw = match.group(3)
        result[seed] = (hashlib.sha256(raw.encode("utf-8")).hexdigest(), json.loads(raw))
    return result


def compare_geometry(before, after, rate):
    if set(before) != set(after) or set(before) != {"bands"}:
        raise ValueError("unexpected PEQ payload shape")
    left, right = before["bands"], after["bands"]
    if len(left) != len(right) or not left:
        raise ValueError("geometry changed band count")
    changes = []
    for a,b in zip(left,right):
        if a == b:
            continue
        if a.get("routing") != "STEREO" or not a.get("enabled"):
            raise ValueError("geometry moved non-Tonal or disabled band")
        keys = {"frequencyHz"} | ({"q"} if a["filterType"] == "BELL" else set())
        if set(a) != set(b) or any(a[k] != b[k] for k in a.keys()-keys):
            raise ValueError("geometry changed gain, identity, route or filter type")
        old, new = a["frequencyHz"], b["frequencyHz"]
        if not (math.isfinite(old) and math.isfinite(new) and
                max(20.,old/math.sqrt(2.)) <= new <= min(20000.,.45*rate,old*math.sqrt(2.))):
            raise ValueError("frequency outside bounded local geometry")
        if "q" in keys:
            q0,q1 = a["q"],b["q"]
            if not (math.isfinite(q0) and math.isfinite(q1) and
                    (q1 == q0 or max(.1,q0/2.) <= q1 <= min(1.5,q0*2.))):
                raise ValueError("Q outside bounded local geometry")
        changes.append(dict(band_id=a["bandId"], frequency_before=old, frequency_after=new,
                            q_before=a.get("q"), q_after=b.get("q")))
    if not changes:
        raise ValueError("different graph has no changed PEQ geometry")
    return changes
