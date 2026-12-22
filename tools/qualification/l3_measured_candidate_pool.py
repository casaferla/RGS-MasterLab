"""Comparable compact measured archive; no candidate reconstruction or Apply."""
import math
import re
from compare_l3_canonical_music import DOMAIN_NAMES, entries, optional_number


PHASES = (
    ("seed", "seed trial", "seed graph", "sha256"),
    ("complement", "complement trial", "complement graph", "sha256"),
    ("repair", "repair trial", "repair graph", "sha256"),
    ("tonal_gain", "tonal gain trial", "tonal gain graph", "sha256"),
    ("idir", "IDIR trial", "IDIR graph", "trial"),
)


def collect(report, fixed, domain_values):
    requested = [n for n in DOMAIN_NAMES if fixed["domains"][n]["requested"]]
    result, identities = [], set()
    for phase, trial_kind, graph_kind, graph_key in PHASES:
        graph_rows = entries(report, graph_kind)
        graphs = {int(row["index"]): row[graph_key] for row in graph_rows}
        if len(graphs) != len(graph_rows):
            raise ValueError("duplicate graph index")
        obs_rows = [r for r in entries(report, "observation") if r["phase"] == phase]
        obs = {int(r["index"]): r for r in obs_rows}
        if len(obs) != len(obs_rows):
            raise ValueError("duplicate observation")
        for t in entries(report, trial_kind):
            if t["measured"] != "1" or t["admissible"] != "1":
                continue
            index = int(t["index"])
            if index not in graphs:
                raise ValueError("admitted trial lacks exact graph identity")
            identity = graphs[index]
            if re.fullmatch(r"[a-f0-9]{64}", identity) is None or identity in identities:
                raise ValueError("invalid or duplicate admitted graph")
            identities.add(identity)
            observation = obs[index]
            if any(observation[k] != "1" for k in ("peak_pass", "protected_pass", "stereo_pass")):
                raise ValueError("unsafe trial labelled admitted")
            values = domain_values[(phase, index)]
            if any(values[n]["raw_pct"] is None for n in requested):
                continue
            raw = {n: values[n]["raw_pct"] for n in requested}
            if not all(math.isfinite(x) for x in raw.values()):
                raise ValueError("nonfinite admitted proximity")
            loss = optional_number(observation, "raw")
            if loss is None or loss < 0:
                raise ValueError("invalid measured target")
            result.append(dict(phase=phase, index=index, sha256=identity,
                               raw_pct=raw, raw_target=loss))
    return result
