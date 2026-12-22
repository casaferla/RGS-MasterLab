"""Validate one canonical diagnostic replay and publish explicit quality status.

No dependency on legacy replay. No candidate and incomplete proximity are
valid negative outcomes, never a successful Product M12/M13 publication.
"""
import argparse
import json
import math
import re
from pathlib import Path
from l3_music_replay_provenance import EXPECTED
from l3_measured_candidate_pool import collect as collect_measured_pool
from l3_same_pool_policy import compare_same_pool
from l3_m11_shadow_report import summarize as summarize_m11_shadow
from compare_l3_canonical_music import (
    PREFIX, DOMAIN_NAMES, entries, one, domains, fingerprint,
    finite, optional_number, read_report,
)


def flag(row, key):
    value = row[key]
    if value not in ("0", "1"):
        raise ValueError(f"{key}: not a boolean flag")
    return value == "1"


def count(row, key):
    value = int(row[key])
    if value < 0:
        raise ValueError(f"{key}: negative count")
    return value


def inline_record(report, key):
    rows = []
    for line in report.splitlines():
        marker = PREFIX + key + "="
        if marker in line:
            rows.append(dict(re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)",
                                       key + "=" + line.split(marker, 1)[1])))
    return one(rows, key)


def proximity(report, role):
    rows = domains(report, "proximity", role)
    result = {}
    for d, name in enumerate(DOMAIN_NAMES):
        row = rows[d]
        requested, available = flag(row, "requested"), flag(row, "available")
        raw, coverage = optional_number(row, "raw_pct"), optional_number(row, "coverage")
        if available != (raw is not None) or (available and not requested):
            raise ValueError(f"{role}: inconsistent domain proximity")
        if coverage is not None and not 0 <= coverage <= 1:
            raise ValueError(f"{role}: invalid coverage")
        if available and (coverage is None or coverage < .60):
            raise ValueError(f"{role}: insufficient comparable coverage")
        result[name] = dict(requested=requested, available=available, raw_pct=raw,
                            coverage=coverage, reason=count(row, "reason"))
    total = one(entries(report, "total", role), role + " total")
    completeness = count(total, "completeness")
    raw = optional_number(total, "raw_pct")
    coverage = finite(total, "structural_coverage")
    if not 0 <= coverage <= 1 or completeness not in range(5):
        raise ValueError(f"{role}: invalid global completeness/coverage")
    requested = [v for v in result.values() if v["requested"]]
    available = [v for v in requested if v["available"]]
    if completeness == 0:
        if not requested or len(available) != len(requested) or raw is None:
            raise ValueError(f"{role}: incomplete population labelled complete")
        expected = sum(v["raw_pct"] for v in available) / len(available)
        if not math.isclose(raw, expected, rel_tol=1e-8, abs_tol=1e-8):
            raise ValueError(f"{role}: global proximity does not reconcile")
    return dict(domains=result, completeness=completeness,
                complete_total_pct=raw if completeness == 0 else None,
                conditional_pct=raw, structural_coverage=coverage)


def target(report, role):
    row = one(entries(report, "target", role), role + " target")
    raw = optional_number(row, "raw")
    measured = flag(row, "measured")
    if measured != (raw is not None) or (raw is not None and raw < 0):
        raise ValueError(f"{role}: invalid measured target")
    losses = domains(report, "loss", role)
    by_domain = {}
    for i, name in enumerate(DOMAIN_NAMES):
        value = optional_number(losses[i], "raw")
        coverage = optional_number(losses[i], "coverage")
        if (value is not None and value < 0) or (coverage is not None and not 0 <= coverage <= 1):
            raise ValueError(f"{role}: invalid loss or target coverage")
        by_domain[name] = dict(loss=value, coverage=coverage)
    return dict(measured=measured, raw=raw, domains=by_domain)


def trial_accounting(report, attempts):
    result = {}
    for kind, phase, key in (("seed trial", "seed", "seed_trials"), ("complement trial", "complement", "complement_trials"), ("repair trial", "repair", "repair_trials"), ("tonal gain trial", "tonal_gain", "tonal_gain_trials"), ("IDIR trial", "idir", "idir_trials")):
        rows = entries(report, kind)
        if len(rows) != attempts[key]:
            raise ValueError(f"{phase}: trial count does not reconcile")
        observed = {count(row, "index"): row for row in entries(report, "observation") if row["phase"] == phase}
        if len(observed) != len([r for r in entries(report, "observation") if r["phase"] == phase]):
            raise ValueError(f"{phase}: duplicate observation")
        seen = set()
        totals = dict(attempted=len(rows), measured=0, admissible=0, accepted=0,
                      unavailable=0, peak_fail=0, protected_fail=0, stereo_fail=0, elapsed_us=0)
        for row in rows:
            index = count(row, "index")
            if index in seen:
                raise ValueError(f"{phase}: duplicate trial")
            seen.add(index)
            measured, admissible = flag(row, "measured"), flag(row, "admissible")
            accepted = flag(row, "accepted") if phase == "idir" else (flag(row, "chosen") if phase in ("complement", "repair", "tonal_gain") else False)
            if (admissible and not measured) or (accepted and not admissible):
                raise ValueError(f"{phase}: impossible admission state")
            totals["elapsed_us"] += count(row, "elapsed_us")
            totals["measured"] += measured
            totals["admissible"] += admissible
            totals["accepted"] += accepted
            if index not in observed:
                if measured:
                    raise ValueError(f"{phase}: measured trial missing observation")
                totals["unavailable"] += 1
                continue
            obs = observed[index]
            peak, protected, stereo = (flag(obs, k) for k in ("peak_pass", "protected_pass", "stereo_pass"))
            if admissible and not (peak and protected and stereo):
                raise ValueError(f"{phase}: unsafe trial admitted")
            totals["peak_fail"] += not peak
            totals["protected_fail"] += not protected
            totals["stereo_fail"] += not stereo
        if phase == "idir":
            coupled = [row for row in rows if "gain_coupled" in row and flag(row, "gain_coupled")]
            if any(count(row, "slot") in (0, 6) for row in coupled):
                raise ValueError("invalid gain-coupled IDIR slot")
            totals["gain_coupled_attempts"] = len(coupled)
            totals["gain_coupled_measured"] = sum(flag(row, "measured") for row in coupled)
            totals["gain_coupled_admissible"] = sum(flag(row, "admissible") for row in coupled)
            totals["gain_coupled_elapsed_us"] = sum(count(row, "elapsed_us") for row in coupled)
            totals["gain_coupled_accepted"] = sum(flag(row, "accepted") for row in coupled)
        if not set(observed).issubset(seen):
            raise ValueError(f"{phase}: orphan observation")
        result[phase] = totals
    return result


def trial_domain_evidence(report):
    """Preserve measured per-trial domain outcomes without imputing zeros."""
    phases = ("seed", "complement", "repair", "tonal_gain", "idir", "selected", "fresh")
    observations = {}
    for row in entries(report, "observation"):
        key = (row["phase"], count(row, "index"))
        if key[0] not in phases or key in observations:
            raise ValueError("invalid or duplicate trial observation")
        observations[key] = {}
    for row in entries(report, "trial domain"):
        key = (row["phase"], count(row, "index"))
        domain = count(row, "domain")
        if key not in observations or domain not in range(4):
            raise ValueError("orphan or invalid trial domain")
        values = observations[key]
        name = DOMAIN_NAMES[domain]
        if name in values:
            raise ValueError("duplicate trial domain")
        loss = optional_number(row, "loss")
        raw = optional_number(row, "raw_pct")
        if loss is not None and loss < 0:
            raise ValueError("negative domain target loss")
        values[name] = dict(loss=loss, raw_pct=raw)
    if any(set(values) != set(DOMAIN_NAMES) for values in observations.values()):
        raise ValueError("incomplete trial domain population")
    return observations



def domain_opportunity_evidence(report, fixed, fresh=None):
    """Measured feasible search opportunities; never combine independent winners."""
    values = trial_domain_evidence(report)
    eligible = []
    for phase, kind in (("seed", "seed trial"), ("complement", "complement trial"),
                        ("repair", "repair trial"), ("tonal_gain", "tonal gain trial"), ("idir", "IDIR trial")):
        for row in entries(report, kind):
            if flag(row, "measured") and flag(row, "admissible"):
                index = count(row, "index")
                eligible.append((phase, index, values[(phase, index)]))
    result = {}
    for name in DOMAIN_NAMES:
        fixed_domain = fixed["domains"][name]
        if not fixed_domain["requested"]:
            continue
        baseline = fixed_domain["raw_pct"]
        final = fresh["domains"][name]["raw_pct"] if fresh is not None else None
        measured = [(phase, index, domains[name]["raw_pct"])
                    for phase, index, domains in eligible
                    if domains[name]["raw_pct"] is not None]
        best = max(measured, key=lambda x: x[2], default=None)
        result[name] = dict(
            comparable_admissible=len(measured),
            improving_over_fixed=sum(v > baseline for _, _, v in measured) if baseline is not None else None,
            fixed_raw_pct=baseline,
            final_raw_pct=final,
            best_measured=dict(phase=best[0], index=best[1], raw_pct=best[2]) if best else None,
            best_minus_final_pp=best[2] - final if best is not None and final is not None else None)
    return dict(domains=result, authorizes_product_apply=False)


def seed_family_evidence(report):
    """Reconcile the ordered seed stream with physically attempted graphs."""
    rows = [row for row in entries(report, "seed") if "disposition" in row]
    trials = {count(row, "index"): row for row in entries(report, "seed trial")}
    observations = {count(row, "index"): row for row in entries(report, "observation")
                    if row["phase"] == "seed"}
    domains_by_trial = trial_domain_evidence(report)
    result = []
    ready = set()
    for i, row in enumerate(rows):
        if count(row, "index") != i:
            raise ValueError("seed stream indices not contiguous")
        disposition = count(row, "disposition")
        if disposition not in range(4):
            raise ValueError("unknown seed disposition")
        family = {k: count(row, k) for k in ("tonal", "spectral", "comp", "transient",
                                            "side", "stereo", "loudness", "gain_destination")}
        fraction = finite(row, "gain_fraction") if "gain_fraction" in row else 1.0
        if not 0 < fraction <= 1:
            raise ValueError("invalid seed gain fraction")
        item = dict(index=i, disposition=("ready", "not-available", "duplicate",
                                        "budget-excluded")[disposition],
                    family=family, gain_fraction=fraction)
        if disposition == 0:
            ready.add(i)
            if i not in trials:
                raise ValueError("ready seed absent from completed trial ledger")
            trial = trials[i]
            item.update(measured=flag(trial, "measured"), admissible=flag(trial, "admissible"),
                        balanced_target=optional_number(trial, "balanced"))
            if item["admissible"] != (item["balanced_target"] is not None):
                raise ValueError("seed admission contradicts balanced target")
            if i in observations:
                obs = observations[i]
                item.update(raw_target=optional_number(obs, "raw"),
                            peak_linear=optional_number(obs, "peak"),
                            peak_pass=flag(obs, "peak_pass"),
                            protected_pass=flag(obs, "protected_pass"),
                            stereo_pass=flag(obs, "stereo_pass"),
                            domains=domains_by_trial[("seed", i)])
        result.append(item)
    if ready != set(trials):
        raise ValueError("seed disposition and actual trial ledger differ")
    return result


def seed_role_coverage(families):
    """Descriptive counts; overlapping roles are not causal DSP effects."""
    roles = ("tonal", "spectral", "comp", "transient", "side", "stereo",
             "input_gain", "p2_drive", "terminal_limiter")
    totals = {role: dict(proposed=0, unavailable=0, duplicate=0, budget_excluded=0,
                         attempted=0, measured=0, admissible=0, standalone_measured=0,
                         standalone_admissible=0) for role in roles}
    for item in families:
        f = item["family"]
        if not (0 <= f["tonal"] <= 6 and 0 <= f["spectral"] <= 3 and
                0 <= f["comp"] <= 2 and 0 <= f["transient"] <= 3 and
                0 <= f["side"] <= 3 and 0 <= f["stereo"] <= 7 and
                0 <= f["loudness"] <= 3 and 0 <= f["gain_destination"] <= 1):
            raise ValueError("invalid abstract seed role")
        used = [role for role in roles[:6] if f[role]]
        if f["loudness"] in (1, 2):
            used.append("p2_drive" if f["gain_destination"] else "input_gain")
        if f["loudness"] in (2, 3):
            used.append("terminal_limiter")
        for role in used:
            counts = totals[role]
            counts["proposed"] += 1
            if item["disposition"] != "ready":
                key = {"not-available": "unavailable", "duplicate": "duplicate",
                       "budget-excluded": "budget_excluded"}[item["disposition"]]
                counts[key] += 1
                continue
            counts["attempted"] += 1
            counts["measured"] += item["measured"]
            counts["admissible"] += item["admissible"]
            if len(used) == 1:
                counts["standalone_measured"] += item["measured"]
                counts["standalone_admissible"] += item["admissible"]
    return totals


def seed_domain_frontier(families, fixed_proximity, ceiling_db_tp):
    """Describe actual safe seed tradeoffs, never predict a combined result.

    Only compare candidates with the same complete requested-domain
    proximity population. Negative proximity is evidence, not zero.
    Peak headroom is a measurement at the independent ceiling, not a
    permission to amplify a nonlinear graph without requalification.
    """
    requested = [name for name in DOMAIN_NAMES
                 if fixed_proximity["domains"][name]["requested"]]
    if not requested:
        raise ValueError("empty requested domain population")
    eligible = []
    rejected = []
    ceiling = 10.0 ** (ceiling_db_tp / 20.0)
    for item in families:
        if item["disposition"] != "ready" or not item["measured"]:
            continue
        peak = item.get("peak_linear")
        if peak is not None and peak < 0:
            raise ValueError("negative measured peak")
        headroom = 20 * math.log10(ceiling / peak) if peak is not None and peak > 0 else None
        if not item["admissible"]:
            rejected.append(dict(index=item["index"], peak_headroom_db=headroom,
                                 peak_pass=item.get("peak_pass"),
                                 protected_pass=item.get("protected_pass"),
                                 stereo_pass=item.get("stereo_pass")))
            continue
        if not all(name in item.get("domains", {}) and
                   item["domains"][name]["raw_pct"] is not None for name in requested):
            continue
        eligible.append(dict(index=item["index"], peak_headroom_db=headroom,
                             balanced_target=item["balanced_target"],
                             raw_pct={name: item["domains"][name]["raw_pct"] for name in requested}))
    def dominates(a, b):
        return (all(a["raw_pct"][name] >= b["raw_pct"][name] for name in requested)
                and any(a["raw_pct"][name] > b["raw_pct"][name] for name in requested))
    frontier = [a for a in eligible if not any(dominates(b, a) for b in eligible)]
    best = {}
    for name in requested:
        available = [a for a in eligible]
        # Deterministic tie break in stream order, not elapsed time.
        winner = max(available, key=lambda a: a["raw_pct"][name], default=None)
        best[name] = dict(index=winner["index"], raw_pct=winner["raw_pct"][name]) if winner else None
    return dict(requested=requested, comparable_admissible=len(eligible),
                frontier=frontier, best_measured_seed_by_domain=best,
                rejected_measurements=rejected, authorizes_product_apply=False)


def complement_evidence(report, families):
    """A distinct physical round; the seed winner is the common parent."""
    rows = entries(report, "complement trial")
    graphs = entries(report, "complement graph")
    winner_rows = entries(report, "winner graph", "complement")
    if not rows:
        if graphs or winner_rows:
            raise ValueError("orphan complement graph or winner")
        return []
    seeds = {row["index"]: row for row in families if row.get("admissible")}
    if not seeds:
        raise ValueError("complement round without admitted seeds")
    parent = min(seeds.values(), key=lambda x: (x["balanced_target"], x["index"]))
    seed_graphs = {count(row, "index"): row["sha256"] for row in entries(report, "seed graph")}
    if len(seed_graphs) != len(entries(report, "seed graph")):
        raise ValueError("duplicate seed graph index")
    parent_graph = one(entries(report, "winner graph", "seed"), "seed winner")["sha256"]
    if seed_graphs.get(parent["index"]) != parent_graph:
        raise ValueError("complement parent is not measured seed winner")
    if len(graphs) != len(rows):
        raise ValueError("complement graph count mismatch")
    attempted = set(seed_graphs.values())
    donors, result = set(), []
    best, chosen = parent["balanced_target"], None
    observation_domains = trial_domain_evidence(report)
    for index, (row, graph) in enumerate(zip(rows, graphs)):
        if count(row, "index") != index or count(graph, "index") != index:
            raise ValueError("noncontiguous complement trial/graph index")
        source, donor = count(row, "parent"), count(row, "donor")
        advantage = finite(row, "advantage_pp")
        if source != parent["index"] or donor not in seeds or donor == source or donor in donors or advantage <= 0:
            raise ValueError("invalid complement parent/donor evidence")
        parent_domains, donor_domains = parent.get("domains", {}), seeds[donor].get("domains", {})
        deltas = []
        for name in DOMAIN_NAMES:
            x = parent_domains.get(name, {}).get("raw_pct")
            y = donor_domains.get(name, {}).get("raw_pct")
            if x is not None and y is not None:
                deltas.append(y - x)
        # The corrective subset can be narrower than requested domains;
        # require a real matching positive delta, not the overall maximum.
        if not any(d > 0 and math.isclose(d, advantage, rel_tol=1e-8, abs_tol=1e-8) for d in deltas):
            raise ValueError("complement advantage lacks measured domain evidence")
        donors.add(donor)
        identity = graph["sha256"]
        if re.fullmatch(r"[a-fA-F0-9]{64}", identity) is None or identity in attempted:
            raise ValueError("invalid or duplicate complement graph")
        attempted.add(identity)
        admitted, measured = flag(row, "admissible"), flag(row, "measured")
        balanced = optional_number(row, "balanced")
        if admitted != (balanced is not None) or (balanced is not None and balanced < 0):
            raise ValueError("complement score contradicts admission")
        if admitted and balanced < best:
            best, chosen = balanced, index
        result.append(dict(index=index, parent=source, donor=donor, advantage_pp=advantage,
                           sha256=identity, measured=measured, admissible=admitted,
                           balanced_target=balanced, chosen=flag(row, "chosen"),
                           domains=observation_domains.get(("complement", index))))
    if [x["index"] for x in result if x["chosen"]] != ([] if chosen is None else [chosen]):
        raise ValueError("complement choice did not strictly improve measured incumbent")
    if chosen is None:
        if winner_rows:
            raise ValueError("unselected complement has winner graph")
    elif one(winner_rows, "complement winner")["sha256"] != result[chosen]["sha256"]:
        raise ValueError("complement winner graph does not reconcile")
    return result


def repair_evidence(report, families, ceiling):
    rows = entries(report, "repair trial")
    graphs = entries(report, "repair graph")
    winners = entries(report, "winner graph", "repair")
    if not rows:
        if graphs or winners:
            raise ValueError("orphan repair graph or winner")
        return []
    seeds = {row["index"]: row for row in families}
    seed_graphs = entries(report, "seed graph")
    attempted = {row["sha256"] for row in seed_graphs}
    seed_ids = {count(row, "index") for row in seed_graphs}
    if (len(attempted) != len(seed_graphs) or len(seed_ids) != len(seed_graphs)
            or len(graphs) != len(rows)):
        raise ValueError("repair graph ledger mismatch")
    obs = {count(row, "index"): row for row in entries(report, "observation")
           if row["phase"] == "seed"}
    domains = trial_domain_evidence(report)
    best = min((row["balanced_target"] for row in families if row.get("admissible")),
               default=math.inf)
    chosen = None
    parents, result = set(), []
    for i, (row, graph) in enumerate(zip(rows, graphs)):
        if count(row, "index") != i or count(graph, "index") != i:
            raise ValueError("noncontiguous repair ledger")
        parent = count(row, "parent")
        p, o = seeds.get(parent), obs.get(parent)
        if (parent in parents or parent not in seed_ids or not p or not o or not p.get("measured") or p.get("admissible")
                or p.get("peak_pass") is not False or not p.get("protected_pass")
                or not p.get("stereo_pass") or count(o, "peak_reason") != 3
                or finite(o, "ceiling_db_tp") != ceiling):
            raise ValueError("repair parent is not an exclusively peak-rejected measured seed")
        peak, attenuation = finite(row, "parent_peak"), finite(row, "attenuation_db")
        if (peak <= 10.0 ** (ceiling / 20.0) or peak != p.get("peak_linear") or not 0 < attenuation <= 6
                or not math.isclose(attenuation, 20 * math.log10(peak) - ceiling + .1,
                                    rel_tol=1e-10, abs_tol=1e-10)):
            raise ValueError("repair attenuation does not reconcile with measured parent peak")
        prior, original, repaired = (finite(row, k) for k in
            ("prior_gain_db", "parent_gain_db", "repaired_gain_db"))
        if not (prior < repaired < original and math.isclose(original - repaired, attenuation,
                                                              rel_tol=1e-10, abs_tol=1e-10)):
            raise ValueError("repair changed direction or gain does not match attenuation")
        identity = graph["sha256"]
        if re.fullmatch(r"[a-fA-F0-9]{64}", identity) is None or identity in attempted:
            raise ValueError("invalid or duplicate repair graph")
        parents.add(parent)
        attempted.add(identity)
        measured, admitted = flag(row, "measured"), flag(row, "admissible")
        balanced = optional_number(row, "balanced")
        if admitted != (balanced is not None) or (balanced is not None and balanced < 0):
            raise ValueError("repair score contradicts admission")
        if admitted and balanced < best:
            best, chosen = balanced, i
        result.append(dict(index=i, parent=parent, parent_peak=peak, attenuation_db=attenuation,
                           prior_gain_db=prior, parent_gain_db=original, repaired_gain_db=repaired,
                           sha256=identity, measured=measured, admissible=admitted,
                           balanced_target=balanced, chosen=flag(row, "chosen"),
                           domains=domains.get(("repair", i))))
    if [x["index"] for x in result if x["chosen"]] != ([] if chosen is None else [chosen]):
        raise ValueError("repair winner did not strictly improve measured incumbent")
    if chosen is None:
        if winners:
            raise ValueError("unselected repair has winner graph")
    elif one(winners, "repair winner")["sha256"] != result[chosen]["sha256"]:
        raise ValueError("repair winner graph mismatch")
    return result


def tonal_gain_evidence(report, families, ceiling, context):
    rows = entries(report, "tonal gain trial")
    graphs = entries(report, "tonal gain graph")
    winners = entries(report, "winner graph", "tonal_gain")
    if not rows:
        if graphs or winners:
            raise ValueError("orphan tonal gain evidence")
        return []
    if not context or len(rows) != len(graphs):
        raise ValueError("missing tonal gain context or graph ledger")
    seed_graphs = {count(row, "index"): row["sha256"] for row in entries(report, "seed graph")}
    seen = set(seed_graphs.values())
    observations = {count(row, "index"): row for row in entries(report, "observation") if row["phase"] == "seed"}
    domains = trial_domain_evidence(report)
    best = min((row["balanced_target"] for row in families if row.get("admissible")), default=math.inf)
    chosen, result, parents = None, [], set()
    prior = context["prior_gain_db"]
    for i, (row, graph) in enumerate(zip(rows, graphs)):
        if count(row, "index") != i or count(graph, "index") != i:
            raise ValueError("noncontiguous tonal gain ledger")
        parent = count(row, "parent")
        if parent in parents or parent not in seed_graphs or parent >= len(families) or parent not in observations:
            raise ValueError("invalid measured tonal gain parent")
        p, o = families[parent], observations[parent]
        f = p["family"]
        if (not p.get("measured") or not p.get("admissible") or not p.get("peak_pass") or
                not p.get("protected_pass") or not p.get("stereo_pass") or not f["tonal"] or
                any(f[k] for k in ("spectral", "comp", "transient", "side", "stereo", "loudness"))):
            raise ValueError("tonal gain parent must be an admitted standalone PEQ seed")
        current, desired, peak, gain = (finite(row, k) for k in
            ("parent_l01_db", "target_l01_db", "parent_peak", "gain_db"))
        if (peak <= 0 or peak != p["peak_linear"] or
                current != finite(o, "measured_l01_db") or finite(o, "ceiling_db_tp") != ceiling):
            raise ValueError("tonal gain parent measurements differ from ledger")
        delta = min(desired-current, ceiling-20*math.log10(peak)-.1, 6, 6-prior)
        if delta <= 0 or not math.isclose(gain, prior+delta, rel_tol=1e-10, abs_tol=1e-10):
            raise ValueError("tonal gain proposal violates measured headroom")
        identity = graph["sha256"]
        if identity in seen or re.fullmatch(r"[a-fA-F0-9]{64}", identity) is None:
            raise ValueError("invalid or duplicate tonal gain graph")
        seen.add(identity); parents.add(parent)
        measured, admitted, selected = (flag(row, k) for k in ("measured", "admissible", "chosen"))
        balanced = optional_number(row, "balanced")
        if admitted != (balanced is not None) or (balanced is not None and balanced < 0):
            raise ValueError("tonal gain admission contradicts score")
        if admitted and balanced < best:
            best, chosen = balanced, i
        result.append(dict(index=i, parent=parent, sha256=identity, parent_l01_db=current,
                           target_l01_db=desired, parent_peak=peak, gain_db=gain,
                           measured=measured, admissible=admitted, balanced_target=balanced,
                           chosen=selected, domains=domains.get(("tonal_gain", i))))
    if len({r["target_l01_db"] for r in result}) != 1:
        raise ValueError("tonal gain targets differ within same search")
    if [r["index"] for r in result if r["chosen"]] != ([] if chosen is None else [chosen]):
        raise ValueError("tonal gain winner does not strictly improve incumbent")
    if chosen is None:
        if winners:
            raise ValueError("unselected tonal gain has winner graph")
    elif one(winners, "tonal gain winner")["sha256"] != result[chosen]["sha256"]:
        raise ValueError("tonal gain winner graph mismatch")
    return result


def gain_context(report):
    rows = entries(report, "gain context")
    if not rows:
        return None
    row = one(rows, "fixed gain context")
    peak, residual = optional_number(row, "fixed_peak"), optional_number(row, "residual_db")
    prior = finite(row, "prior_gain_db")
    if peak is not None and peak < 0:
        raise ValueError("negative Fixed peak")
    if residual is not None and abs(residual) > 6:
        raise ValueError("out-of-policy gain residual")
    return dict(fixed_peak=peak, residual_db=residual, prior_gain_db=prior)


def diagnostic_cost(report):
    row = one(entries(report, "cost"), "diagnostic cost")
    cost = {k: finite(row, k) for k in ("raw", "balanced", "R", "C", "total")}
    if any(v < 0 for v in cost.values()):
        raise ValueError("negative diagnostic cost")
    cost["modules"] = count(row, "modules")
    cost["bands"] = count(row, "bands")
    if not 1 <= cost["modules"] <= 7:
        raise ValueError("invalid changed module count")
    rows = entries(report, "margin")
    margin = {}
    for item in rows:
        index = count(item, "domain")
        if index not in range(4) or index in margin:
            raise ValueError("invalid margin domain")
        value = finite(item, "penalty")
        if value < 0:
            raise ValueError("negative margin penalty")
        margin[index] = value
    if len(margin) != 4:
        raise ValueError("incomplete diagnostic margin population")
    cost["margin_penalty"] = {name: margin[i] for i, name in enumerate(DOMAIN_NAMES)}
    return cost


def process_memory(report):
    rows = entries(report, "process_memory")
    if not rows:
        return None  # Older quality reports did not record process memory.
    row = one(rows, "process memory")
    if not flag(row, "available"):
        return None
    values = {k: count(row, k) for k in ("working_set", "peak_working_set", "private_commit", "peak_pagefile")}
    if values["peak_working_set"] < values["working_set"]:
        raise ValueError("invalid process working-set peak")
    return values


def split_live_owner_history_trace(rows):
    """Keep the original certificate closed; validate its added history trace separately."""
    certificate, trace = [], []
    for row in rows:
        if row.startswith(("history render ", "history handoff:")):
            trace.append(row)
        else:
            certificate.append(row)
    if not trace:
        return certificate, False  # Historical six-record reports remain readable.

    # A trace-bearing report must account for both native history renders,
    # including the exact stopped-sink handoff. No generic prefix filtering:
    # unknown, malformed, missing, duplicated or out-of-order rows fail closed.
    detail = r"preview=([A-Z_]+); generation=([0-9]+); exact_bindings=(yes|no); error=(.*)"
    cursor = 0

    def consume(pattern):
        nonlocal cursor
        match = re.fullmatch(pattern, trace[cursor]) if cursor < len(trace) else None
        if not match:
            raise ValueError("incomplete or contradictory live owner history trace")
        cursor += 1
        return match

    for redo in (0, 1):
        consume(rf"history render begin: redo={redo} revision=[0-9]+ " + detail)
        terminal = consume(rf"history render dispatch: redo={redo} " + detail)
        while cursor < len(trace) and trace[cursor].startswith("history render transition:"):
            if terminal.group(1) != "RENDERING" or terminal.group(4):
                raise ValueError("live owner history transition after terminal state")
            transition = consume(rf"history render transition: redo={redo} elapsed_ms=[0-9]+ " + detail)
            if transition.groups() == terminal.groups():
                raise ValueError("duplicate live owner history transition")
            terminal = transition
        if terminal.group(1) != "READY" or terminal.group(3) != "yes" or terminal.group(4):
            raise ValueError("live owner history render did not reach exact READY")
        consume(rf"history handoff: redo={redo} exact PCM owner and cue retained")
    if cursor != len(trace):
        raise ValueError("unexpected live owner history trace record")
    return certificate, True


def live_owner_evidence(report):
    prefix = "Canonical live-owner "
    all_rows = [line.split(prefix, 1)[1].strip()
                for line in report.splitlines() if prefix in line]
    rows, has_history_trace = split_live_owner_history_trace(all_rows)
    numerical = report.count("Canonical actual numerical: 27 bindings, proximity, M16, protected and stereo PASS; provisional only")
    if not rows:
        if numerical or has_history_trace:
            raise ValueError("actual numerical or history trace without live owner evidence")
        return None
    registry = "registry: exact original Product authority"
    staged = "checkpoint: staged, exact, nonpublishing"
    inconclusive = "checkpoint: inconclusive-no-qualified-candidate"
    if rows.count(registry) != 1:
        raise ValueError("missing or duplicate live registry authority")
    if rows.count(inconclusive) == 1 and len(rows) == 2:
        if numerical or has_history_trace:
            raise ValueError("actual numerical or history trace contradicts inconclusive checkpoint")
        return dict(status="inconclusive-no-qualified-candidate",
                    authorizes_product_apply=False, authorizes_verified=False)
    if rows.count(staged) != 1:
        raise ValueError("missing or duplicate live checkpoint")
    publication = one([re.fullmatch(r"publication: actual PCM bit-identical, NOT_VERIFIED, samples=([1-9][0-9]*)", r)
                       for r in rows if r.startswith("publication:")], "live publication")
    digest = one([re.fullmatch(r"fresh PCM SHA256: ([a-f0-9]{64})", r)
                  for r in rows if r.startswith("fresh PCM SHA256:")], "live fresh PCM digest")
    if not publication or not digest or len(rows) != 6 or rows.count(
            "history: actual Undo Redo PCM bit-identical, stable ordinary IDs") != 1 or rows.count(
            "persistence: real .rgsml SaveAs and Open, PCM bit-identical, old history retired") != 1:
        raise ValueError("incomplete or contradictory live owner evidence")
    if numerical != 1:
        raise ValueError("missing or duplicate actual Product numerical conformance")
    return dict(status="provisional-product-transaction-qualified",
                actual_native_numerical_passed=True,
                samples=int(publication.group(1)), pcm_sha256=digest.group(1),
                undo_redo_bit_identical=True, persistence_bit_identical=True,
                authorizes_product_apply=False, authorizes_verified=False)


def summary(report):
    if report.count(PREFIX + "completed: diagnostic only, live project unchanged") != 1:
        raise ValueError("missing or repeated no-publication completion marker")
    begin = one(entries(report, "begin"), "begin")
    phase = inline_record(report, "phase")
    configuration = one(entries(report, "configuration"), "configuration")
    amounts = {k: finite(configuration, k) for k in ("global", "tonal", "dynamics", "stereo", "loudness")}
    if any(not 0 <= v <= 1 for v in amounts.values()):
        raise ValueError("invalid Amount policy")
    ceiling = finite(configuration, "ceiling_db_tp")
    if ceiling > 0:
        raise ValueError("invalid independent ceiling")
    if count(phase, "phase") != 4:
        raise ValueError("canonical worker did not complete")
    out = {
        "schema": "rgsml.canonical-music-quality/1",
        "authorizes_product_apply": False,
        "sample_rate_hz": count(begin, "Fs"),
        "slots": count(begin, "slots"),
        "p2": begin["P2"],
        "amounts": amounts,
        "independent_ceiling_db_tp": ceiling,
        "timing_ms": {k: count(phase, k) for k in ("originals_ms", "fixed_ms", "search_ms")},
        "fixed_digest": fingerprint(report, "fixed"),
        "process_memory_bytes": process_memory(report),
        "fixed_target": target(report, "fixed"),
        "fixed_proximity": proximity(report, "fixed"),
    }
    owner_bridge = live_owner_evidence(report)
    if owner_bridge is not None:
        out["live_owner_bridge"] = owner_bridge
    policies = entries(report, "policy")
    policy = one(policies, "search policy") if policies else {}
    for key in ("bounded_input_gain_hypotheses", "standalone_role_coverage", "finer_second_pass",
                "gain_coupled_second_pass", "refine_active_input_gain", "fixed_headroom_gain_hypotheses",
                "joint_headroom_gain_hypothesis", "reserve_second_pass", "robust_tonal_refit", "adaptive_dynamics", "tonal_geometry"):
        out[key] = flag(policy, key) if key in policy else None
    if out["fixed_headroom_gain_hypotheses"] and out["bounded_input_gain_hypotheses"]:
        raise ValueError("overlapping gain hypothesis policies")
    if out["joint_headroom_gain_hypothesis"] and not out["fixed_headroom_gain_hypotheses"]:
        raise ValueError("joint headroom without Fixed headroom policy")
    if out["reserve_second_pass"] and not out["finer_second_pass"]:
        raise ValueError("reserved second pass without finer-pass policy")
    if out["gain_coupled_second_pass"] and not out["finer_second_pass"]:
        raise ValueError("coupled second pass without finer-pass policy")
    matched = re.findall(r"Canonical music fixed already satisfies=([01])(?=\s|$)", report)
    if len(matched) != 1:
        raise ValueError("missing or repeated Fixed-satisfied marker")
    results = entries(report, "result")
    if matched[0] == "1":
        if results:
            raise ValueError("already-matched Fixed cannot also have search result")
        out["status"] = "fixed-already-satisfies"
        out["attempts"] = dict(seed=0, idir=0, fresh=0, total=0)
        return out
    if not out["fixed_target"]["measured"]:
        raise ValueError("unmeasured Fixed for corrective search")
    result_row = one(results, "result")
    attempts = {k: count(result_row, k) for k in (
        "seed_trials", "idir_trials", "qualification_attempts", "fresh_attempts", "total_attempts")}
    attempts["complement_trials"] = count(result_row, "complement_trials") if "complement_trials" in result_row else 0
    attempts["repair_trials"] = count(result_row, "repair_trials") if "repair_trials" in result_row else 0
    attempts["tonal_gain_trials"] = count(result_row, "tonal_gain_trials") if "tonal_gain_trials" in result_row else 0
    caps = {k: count(begin, k) for k in ("seed_cap", "refinement_cap", "fresh_cap", "total_cap")}
    caps["complement_cap"] = count(begin, "complement_cap") if "complement_cap" in begin else 0
    caps["repair_cap"] = count(begin, "repair_cap") if "repair_cap" in begin else 0
    caps["tonal_gain_cap"] = count(begin, "tonal_gain_cap") if "tonal_gain_cap" in begin else 0
    if not (attempts["repair_trials"] <= caps["repair_cap"] <= 2
            and attempts["tonal_gain_trials"] <= caps["tonal_gain_cap"] <= 2
            and sum(bool(caps[k]) for k in ("repair_cap", "complement_cap", "tonal_gain_cap")) <= 1
            and attempts["seed_trials"] <= caps["seed_cap"] and attempts["idir_trials"] <= caps["refinement_cap"]
            and attempts["fresh_attempts"] <= caps["fresh_cap"] == 1
            and attempts["complement_trials"] <= caps["complement_cap"] <= 2
            and attempts["qualification_attempts"] == attempts["seed_trials"] + attempts["complement_trials"] + attempts["repair_trials"] + attempts["tonal_gain_trials"] + attempts["idir_trials"]
            and attempts["qualification_attempts"] <= caps["total_cap"] - caps["fresh_cap"]
            and attempts["total_attempts"] == attempts["qualification_attempts"] + attempts["fresh_attempts"] <= caps["total_cap"]):
        raise ValueError("inconsistent attempt budget")
    if flag(result_row, "cancelled"):
        raise ValueError("completed report contains cancelled search")
    out["gain_context"] = gain_context(report)
    if out["fixed_headroom_gain_hypotheses"] and out["gain_context"] is None:
        raise ValueError("headroom gain experiment lacks Fixed peak context")
    out["attempts"] = attempts
    out["caps"] = caps
    out["trials"] = trial_accounting(report, attempts)
    idir_rows = entries(report, "IDIR summary")
    out["idir_stop"] = None
    if idir_rows:
        idir_summary = one(idir_rows, "IDIR termination")
        passes, stop, accepted = (count(idir_summary, k) for k in ("passes", "stop", "accepted"))
        if passes not in (1, 2) or stop not in (1, 2, 3) or accepted != out["trials"]["idir"]["accepted"]:
            raise ValueError("IDIR stop or accepted-trial count does not reconcile")
        out["idir_stop"] = dict(passes=passes,
            reason={1:"converged",2:"pass-limit",3:"budget-exhausted"}[stop], accepted=accepted)
    eligibility_rows = entries(report, "IDIR eligibility")
    out["idir_eligibility"] = None
    if eligibility_rows:
        e = one(eligibility_rows, "IDIR eligibility")
        mask, proposed, dispatched = (count(e, k) for k in ("slot_mask", "coupled_proposed", "coupled_dispatched"))
        joint_attempts = out["trials"]["idir"]["gain_coupled_attempts"]
        if (not 0 < mask <= 127 or dispatched > proposed or (proposed and not mask & 1)
                or (joint_attempts and not dispatched) or joint_attempts > 4 * dispatched
                or any(not mask & (1 << count(row, "slot")) for row in entries(report, "IDIR trial"))):
            raise ValueError("IDIR eligibility or coupled dispatch count does not reconcile")
        out["idir_eligibility"] = dict(slot_mask=mask, input_gain_eligible=bool(mask & 1),
                                       coupled_proposed=proposed, coupled_dispatched=dispatched)
    start_rows = entries(report, "IDIR start")
    out["idir_start"] = None
    if start_rows:
        start = one(start_rows, "IDIR starting graph")
        role, digest = start["role"], start["sha256"]
        if role not in ("seed", "complement", "repair", "tonal_gain") or re.fullmatch(r"[a-fA-F0-9]{64}", digest) is None:
            raise ValueError("invalid IDIR starting graph identity")
        winners = {r["role"]: r["sha256"] for r in entries(report, "winner graph")}
        expected_role = "tonal_gain" if "tonal_gain" in winners else "repair" if "repair" in winners else "complement" if "complement" in winners else "seed"
        if role != expected_role or winners.get(role) != digest:
            raise ValueError("IDIR starting graph differs from measured winner")
        active = count(start, "active_mask")
        if out["slots"] not in (6, 7) or active >= 1 << out["slots"]:
            raise ValueError("invalid IDIR active slot mask")
        eligibility = out["idir_eligibility"]
        if eligibility is not None and eligibility["slot_mask"] & ~active:
            raise ValueError("IDIR coordinate assigned to inactive DSP")
        graphs = entries(report, "IDIR graph")
        if graphs and graphs[0]["center"] != digest:
            raise ValueError("IDIR first graph differs from measured starting graph")
        out["idir_start"] = dict(role=role, sha256=digest, active_mask=active,
            input_gain_active=bool(active & 1), input_gain_stored_db=finite(start, "input_gain_db"),
            other_active_slots=[slot for slot in range(1, out["slots"]) if active & (1 << slot)])
    rows = entries(report, "IDIR trial")
    indexed = [row for row in rows if "pass_index" in row]
    out["idir_pass_attempts"] = None
    if indexed:
        if len(indexed) != len(rows) or out["idir_stop"] is None:
            raise ValueError("incomplete IDIR pass-index evidence")
        passes = out["idir_stop"]["passes"]
        indices = [count(row, "pass_index") for row in indexed]
        if indices != sorted(indices) or any(p >= passes for p in indices):
            raise ValueError("invalid or nonmonotone IDIR pass index")
        if any(flag(row, "gain_coupled") and p != 1
               for row, p in zip(indexed, indices) if "gain_coupled" in row):
            raise ValueError("coupled trial outside second IDIR sweep")
        counts = [indices.count(p) for p in range(passes)]
        out["idir_pass_attempts"] = counts
        if out["reserve_second_pass"]:
            limit = min(caps["refinement_cap"], caps["total_cap"] - caps["fresh_cap"] -
                        attempts["seed_trials"] - attempts["complement_trials"] - attempts["repair_trials"] - attempts["tonal_gain_trials"])
            reserve = (4 if out["gain_coupled_second_pass"] else 2) if limit >= 4 else 0
            if counts[0] > limit - reserve:
                raise ValueError("first IDIR sweep consumed reserved second-pass allowance")
    elif rows and out["reserve_second_pass"]:
        raise ValueError("reserved IDIR search lacks actual pass-index evidence")
    if out["gain_coupled_second_pass"] is False and out["trials"]["idir"]["gain_coupled_attempts"]:
        raise ValueError("coupled trial outside explicit policy")
    refit_rows = []
    for row in entries(report, "tonal refit"):
        prefix, moves = count(row, "prefix"), count(row, "moves")
        initial, final = finite(row, "initial_proxy"), finite(row, "final_proxy")
        changed = flag(row, "changed")
        geometry_moves = count(row, "geometry_moves") if "geometry_moves" in row else 0
        gain_only = finite(row, "gain_only_proxy") if "gain_only_proxy" in row else final
        if geometry_moves and out["tonal_geometry"] is not True:
            raise ValueError("geometry movements without explicit policy")
        if out["tonal_geometry"] is True and ("geometry_moves" not in row or "gain_only_proxy" not in row):
            raise ValueError("geometry arm lacks gain-only anchor")
        if (prefix != len(refit_rows) + 1 or prefix > 6 or moves > 3 * prefix or
                geometry_moves > 4 * prefix or initial < 0 or final < 0 or
                not final <= gain_only <= initial or (moves > 0) != (gain_only < initial) or
                (geometry_moves > 0) != (final < gain_only) or
                changed != (moves + geometry_moves > 0) or changed != (final < initial)):
            raise ValueError("invalid bounded tonal refit audit")
        refit_rows.append(dict(prefix=prefix, moves=moves, initial_proxy=initial,
                               final_proxy=final, changed=changed, geometry_moves=geometry_moves,
                               gain_only_proxy=gain_only))
    if refit_rows and out["robust_tonal_refit"] is not True:
        raise ValueError("tonal refit evidence outside explicit policy")
    out["tonal_refit_audit"] = refit_rows
    out["seed_families"] = seed_family_evidence(report)
    centers = {}
    seed_graphs = {count(row, "index"): row["sha256"] for row in entries(report, "seed graph")}
    for row in entries(report, "archive center"):
        role, index = row["role"], count(row, "index")
        if role not in ("overall", "tonal", "dynamics", "active_gain_joint") or role in centers:
            raise ValueError("invalid or duplicate archive role")
        if index >= len(out["seed_families"]):
            raise ValueError("archive index outside seed stream")
        candidate = out["seed_families"][index]
        if (not candidate.get("measured") or not candidate.get("admissible") or
                not candidate.get("peak_pass") or not candidate.get("protected_pass") or
                not candidate.get("stereo_pass") or seed_graphs.get(index) != row["sha256"] or
                re.fullmatch(r"[a-fA-F0-9]{64}", row["sha256"]) is None):
            raise ValueError("archive center is not an admitted measured graph")
        for name in DOMAIN_NAMES:
            if out["fixed_proximity"]["domains"][name]["requested"]:
                observed = candidate.get("domains", {}).get(name, {})
                if observed.get("loss") is None or observed.get("raw_pct") is None:
                    raise ValueError("archive center has incomplete requested evidence")
        if role == "active_gain_joint":
            slots = {count(item, "slot"): item for item in entries(report, "graph slot")
                     if count(item, "seed") == index}
            if (set(slots) != set(range(out["slots"])) or flag(slots[0], "bypass") or
                    not any(not flag(slots[i], "bypass") for i in range(1, 6))):
                raise ValueError("archive joint center lacks active Gain and DSP")
        centers[role] = dict(index=index, sha256=row["sha256"])
    out["archive_nominations"] = centers
    out["seed_role_coverage"] = seed_role_coverage(out["seed_families"])
    out["seed_domain_frontier"] = seed_domain_frontier(out["seed_families"], out["fixed_proximity"], ceiling)
    out["complement_evidence"] = complement_evidence(report, out["seed_families"])
    out["repair_evidence"] = repair_evidence(report, out["seed_families"], ceiling)
    out["tonal_gain_evidence"] = tonal_gain_evidence(report, out["seed_families"], ceiling, out["gain_context"])
    out["trial_domain_evidence"] = [dict(phase=phase, index=index, domains=values)
                                    for (phase, index), values in trial_domain_evidence(report).items()]
    performance = one(entries(report, "performance"), "performance")
    first = int(performance["first_seed_admissible_us"])
    fresh_us = count(performance, "fresh_us")
    if first < -1 or (first >= 0) != (out["trials"]["seed"]["admissible"] > 0):
        raise ValueError("first admissible seed timing contradicts trial ledger")
    if not attempts["fresh_attempts"] and fresh_us:
        raise ValueError("fresh duration without fresh attempt")
    out["timing_ms"]["first_seed_admissible"] = first / 1000 if first >= 0 else None
    out["timing_ms"]["fresh_replay"] = fresh_us / 1000
    out["timing_ms"]["seed_qualifications"] = out["trials"]["seed"]["elapsed_us"] / 1000
    out["timing_ms"]["complement_qualifications"] = out["trials"]["complement"]["elapsed_us"] / 1000
    out["timing_ms"]["repair_qualifications"] = out["trials"]["repair"]["elapsed_us"] / 1000
    out["timing_ms"]["tonal_gain_qualifications"] = out["trials"]["tonal_gain"]["elapsed_us"] / 1000
    out["timing_ms"]["idir_qualifications"] = out["trials"]["idir"]["elapsed_us"] / 1000
    ready = flag(result_row, "ready")
    no_improvement = flag(result_row, "no_improvement")
    unavailable = flag(result_row, "refinement_unavailable")
    if ready:
        if no_improvement or unavailable or attempts["fresh_attempts"] != 1:
            raise ValueError("ready candidate has invalid replay state")
        gate = one(entries(report, "fresh conformance"), "fresh conformance")
        if not all(flag(gate, k) for k in ("context", "independent_ticket", "safety", "bindings", "proximity")):
            raise ValueError("ready candidate lacks independent full conformance")
        out["diagnostic_cost"] = diagnostic_cost(report)
        out["fresh_target"] = target(report, "fresh")
        out["fresh_proximity"] = proximity(report, "fresh")
        if not out["fresh_target"]["measured"]:
            raise ValueError("ready candidate lacks measured target")
        out["status"] = "diagnostic-ready"
    else:
        out["status"] = ("no-improvement" if no_improvement else
                         "refinement-unavailable" if unavailable else
                         "no-conforming-candidate")
    expansion = entries(report, "adaptive dynamics")
    if expansion:
        out["adaptive_expansion_available"] = flag(one(expansion, "adaptive dynamics"), "available")
        if out["adaptive_expansion_available"] and out["adaptive_dynamics"] is not True:
            raise ValueError("adaptive expansion without explicit research policy")
    masks = entries(report, "corrective")
    if masks:
        mask = one(masks, "native corrective mask")
        out["corrective_domains"] = [name for name in DOMAIN_NAMES if flag(mask, name.lower())]
        if not out["corrective_domains"] or any(
                not out["fixed_proximity"]["domains"][name]["requested"] for name in out["corrective_domains"]):
            raise ValueError("invalid native corrective mask")
    if masks:
        out["measured_candidate_pool"] = collect_measured_pool(
            report, out["fixed_proximity"], trial_domain_evidence(report))
        out["same_pool_policy_comparison"] = compare_same_pool(out)
    shadow = summarize_m11_shadow(report, [i for i, name in enumerate(DOMAIN_NAMES)
        if out["fixed_proximity"]["domains"][name]["requested"]])
    if shadow is not None:
        out["m11_shadow_evidence"] = shadow
    out["domain_opportunity_evidence"] = domain_opportunity_evidence(
        report, out["fixed_proximity"], out.get("fresh_proximity"))
    return out


def bind_provenance(quality, provenance, arm="baseline"):
    if arm not in ("baseline", "experiment"):
        raise ValueError("unknown replay arm")
    if (provenance.get("schema") != "rgsml.music-replay-provenance/1"
            or provenance.get("wav_sha256") != EXPECTED
            or provenance.get("profile") not in ("quality", "transition", "canonical-parity", "historical-quality-recovery", "ordinary-topology", "canonical-recovery", "canonical-coverage", "canonical-complement", "canonical-idir", "canonical-headroom", "canonical-headroom-complement", "canonical-quality-suite", "canonical-live-owner", "canonical-native-rates", "canonical-live-quality", "canonical-idir-reserved", "canonical-peak-repair", "canonical-live-repair", "canonical-headroom-idir", "canonical-peak-repair-idir", "canonical-tonal-refit", "canonical-adaptive-dynamics", "canonical-tonal-geometry")
            or re.fullmatch(r"[a-f0-9]{40}", provenance.get("commit", "")) is None
            or re.fullmatch(r"[a-f0-9]{64}", provenance.get("executable_sha256", "")) is None
            or not isinstance(provenance.get("run_id"), int) or provenance["run_id"] <= 0
            or not isinstance(provenance.get("run_attempt"), int) or provenance["run_attempt"] <= 0):
        raise ValueError("invalid or wrong-profile replay provenance")
    bridge = quality.get("live_owner_bridge")
    expects_bridge = (provenance["profile"] in ("canonical-live-owner", "canonical-native-rates") or
                      (provenance["profile"] in ("canonical-live-quality", "canonical-live-repair", "canonical-peak-repair-idir") and arm == "baseline"))
    if expects_bridge != (bridge is not None):
        raise ValueError("live owner evidence does not match replay profile")
    if bridge is not None:
        qualified = bridge["status"] == "provisional-product-transaction-qualified"
        if qualified != (quality["status"] == "diagnostic-ready"):
            raise ValueError("live owner result contradicts diagnostic outcome")
    return dict(quality, provenance=provenance)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", required=True)
    parser.add_argument("--json", required=True)
    parser.add_argument("--provenance", required=True)
    parser.add_argument("--arm", choices=("baseline", "experiment"), default="baseline")
    args = parser.parse_args()
    result = bind_provenance(summary(read_report(args.report)), json.loads(Path(args.provenance).read_text(encoding="utf-8")), args.arm)
    Path(args.json).write_text(json.dumps(result, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
