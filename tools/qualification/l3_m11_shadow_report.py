"""Verify same-render M11 shadow evidence. Never changes the ranking or Apply."""
import math
from collections import Counter
from compare_l3_canonical_music import entries, finite, optional_number, same
from l3_independent_stereo_report import reconcile as reconcile_raw_stereo


BINDINGS = tuple([f"T{i:02}" for i in range(1, 7)] +
                 [f"D{i:02}" for i in range(1, 13)] +
                 [f"S{i:02}" for i in range(1, 7)] +
                 [f"L{i:02}" for i in range(1, 4)])


def flag(row, key):
    if row[key] not in ("0", "1"):
        raise ValueError(f"invalid shadow flag: {key}")
    return row[key] == "1"


def unique(rows, key):
    out = {}
    for row in rows:
        k = key(row)
        if k in out:
            raise ValueError("duplicate shadow evidence")
        out[k] = row
    return out


def key(row):
    return row["phase"], int(row["index"])


def check_component(row):
    binding, component = int(row["binding"]), int(row["component"])
    if binding not in range(len(BINDINGS)) or component < 0:
        raise ValueError("invalid binding/component")
    p, g, f, c, dead, slack, margin, support, mass, scale = (
        finite(row, k) for k in ("p", "g", "f", "c", "deadband", "slack", "margin",
                                 "support", "mass", "scale"))
    if min(dead, slack, margin) < 0 or not 0 < support <= 1 or mass <= 0 or scale <= 0:
        raise ValueError("invalid component policy or support")
    protected = flag(row, "protected")
    if flag(row, "selector_available") != bool(row.get("selector")):
        raise ValueError("inconsistent native selector availability")
    delta = g-p
    distance = c-g
    allowance = dead+slack
    if not all(math.isfinite(x) for x in (delta, distance, allowance, f-g)):
        raise ValueError("nonfinite component arithmetic")
    e = None
    free = True
    if protected:
        if abs(delta) <= dead:
            free = abs(distance) <= allowance
            e = max(0., abs(distance)-allowance)
        else:
            sign = 1. if delta > 0 else -1.
            floor = min(sign*f, sign*g)-allowance
            remaining = abs(f-g)+allowance
            free = sign*c >= floor and abs(distance) <= remaining
            e = max(0., floor-sign*c, abs(distance)-remaining)
    observed = optional_number(row, "excess")
    if (e is None) != (observed is None) or e is not None and not same(e, observed):
        raise ValueError("native V1 excess does not reconcile")
    name = BINDINGS[binding]
    rho = optional_number(row, "delta_rho_gold")
    expected = math.tanh(c)-math.tanh(g) if name in ("D12", "S02", "S04", "S06") else None
    if (rho is None) != (expected is None) or expected is not None and not same(rho, expected):
        raise ValueError("raw correlation delta does not reconcile")
    return dict(binding=name, binding_index=binding, component=component,
                protected=protected, support=support, mass=mass, scale=scale,
                margin=margin, excess=e, free=free, delta_rho_gold=rho)



def summarize_d12_risk(checked, strict_vetoes):
    """Match the native diagnostic; absence is not measured zero pressure."""
    rows = [r for r in checked if r["binding"] == "D12"]
    if not rows:
        return None
    protected = [r for r in rows if r["protected"]]
    ratios = [(r, r["excess"]/r["margin"]) for r in protected if r["margin"] > 0]
    risk = dict(measured=len(rows), protected_count=len(protected),
                strict_vetoes=strict_vetoes.get("D12", 0),
                zero_margin_excess=sum(r["margin"] == 0 and r["excess"] > 0 for r in protected),
                maximum_margin_ratio=max((u for _, u in ratios), default=0.),
                weighted_square=sum(r["mass"]*u*u for r, u in ratios),
                max_absolute_raw_rho_delta=max(abs(r["delta_rho_gold"]) for r in rows))
    if not all(math.isfinite(risk[k]) for k in ("maximum_margin_ratio", "weighted_square",
                                                "max_absolute_raw_rho_delta")):
        raise ValueError("nonfinite D12 pressure")
    return risk


def summarize_components(rows):
    checked = [check_component(r) for r in rows]
    ordered = [(r["binding_index"], r["component"]) for r in checked]
    if ordered != sorted(set(ordered)) or not ordered:
        raise ValueError("empty, unordered or duplicate protection population")
    vetoes = Counter()
    passes = dict(strict=True, moderate=True, flexible=True, d12_only_3x=True)
    maxima = [0.]*4
    cumulative = [0.]*4
    first_veto = -1
    for pos, r in enumerate(checked):
        if not r["protected"]:
            continue
        e, m, binding = r["excess"], r["margin"], r["binding"]
        d = "TDSL".index(binding[0])
        u = e/(m if m > 0 else r["scale"])
        maxima[d] = max(maxima[d], u)
        cumulative[d] += r["mass"]*u*u
        if not (r['free'] or (m > 0 and e <= m)):
            vetoes[binding] += 1
            if first_veto < 0:
                first_veto = pos
        for policy, factor in (("strict", 1), ("moderate", 2), ("flexible", 4),
            ("d12_only_3x", 3 if binding == "D12" and r["support"] >= .8 else 1)):
            passes[policy] &= r['free'] or (m > 0 and e <= factor*m)
    if not all(math.isfinite(v) for v in maxima+cumulative):
        raise ValueError("nonfinite protection cost")
    return dict(passes=passes, strict_vetoes=dict(vetoes), max_ratio=maxima,
                weighted_square=cumulative, rows=len(checked), first_veto=first_veto,
                protected_count=sum(r["protected"] for r in checked),
                d12_coordinates=[r for r in checked if r["binding"] == "D12" and r["protected"]],
                d12_risk=summarize_d12_risk(checked, vetoes))



def reconcile_d12_risk(row, expected):
    if flag(row, "available") != (expected is not None):
        raise ValueError("native D12 availability contradicts protection rows")
    counts = ("measured", "protected_count", "strict_vetoes", "zero_margin_excess")
    metrics = ("maximum_margin_ratio", "weighted_square", "max_absolute_raw_rho_delta")
    for k in counts:
        if int(row[k]) != (expected[k] if expected else 0):
            raise ValueError("native D12 count mismatch: " + k)
    for k in metrics:
        value = optional_number(row, k)
        if expected is None:
            if value is not None:
                raise ValueError("unavailable D12 contains fabricated pressure")
        elif value is None or not same(value, expected[k]):
            raise ValueError("native D12 pressure mismatch: " + k)


def summarize(report, requested=None):
    records = entries(report, "protection shadow")
    if not records:
        return None  # historical report, not evidence of no vetoes
    observations = unique(entries(report, "observation"), key)
    headers = unique(records, key)
    stereo = unique(entries(report, "stereo safety"), key)
    native_d12 = unique(entries(report, "d12 risk"), key)
    if native_d12 and set(native_d12) != set(headers):
        raise ValueError("incomplete native D12 risk ledger")
    if set(headers) != set(observations) or set(stereo) != set(observations):
        raise ValueError("incomplete protection or independent stereo ledger")
    by_key, costs, broadband, cutoff = {}, {}, {}, {}
    for row in entries(report, "protection row"):
        by_key.setdefault(key(row), []).append(row)
    for row in entries(report, "protection cost"):
        costs.setdefault(key(row), []).append(row)
    for row in entries(report, "stereo broadband"):
        broadband.setdefault(key(row), []).append(row)
    for row in entries(report, "stereo cutoff"):
        cutoff.setdefault(key(row), []).append(row)
    if (set(by_key) | set(costs) | set(broadband) | set(cutoff))-set(headers):
        raise ValueError("orphan component/cost rows")
    domains = {}
    for row in entries(report, "trial domain"):
        k = key(row)
        d = int(row["domain"])
        if d in domains.setdefault(k, {}) or d not in range(4):
            raise ValueError("invalid trial domain ledger")
        domains[k][d] = optional_number(row, "raw_pct")
    if requested is None:
        requested = range(4)
    requested = tuple(requested)
    result = []
    for k, row in headers.items():
        obs, st = observations[k], stereo[k]
        strict = flag(obs, "protected_pass")
        if flag(st, "required") != flag(obs, "stereo_required"):
            raise ValueError("stereo required flag mismatch")
        if flag(st, "required") and ((int(st["reason"]) == 0) != flag(obs, "stereo_pass")):
            raise ValueError("stereo reason contradicts independent gate")
        comparable = all(domains.get(k, {}).get(d) is not None for d in requested)
        hard = (flag(obs, "peak_pass") and flag(obs, "stereo_pass") and comparable
                and optional_number(obs, "raw") is not None and flag(row, "available"))
        out = dict(phase=k[0], index=k[1], available=flag(row, "available"),
                   strict_reason=int(row["strict_reason"]), first_bad=int(row["first_bad"]),
                   independent_stereo_reason=int(st["reason"]), independent_stereo_cutoff=int(st["cutoff"]),
                   peak_pass=flag(obs, "peak_pass"), stereo_pass=flag(obs, "stereo_pass"),
                   comparable=comparable, hard_eligible=hard,
                   independent_stereo=reconcile_raw_stereo(st, broadband.get(k, []), cutoff.get(k, [])))
        if not out["available"]:
            if int(row["rows"]) or k in by_key or k in costs:
                raise ValueError("unavailable shadow contains fabricated evidence")
            if native_d12:
                reconcile_d12_risk(native_d12[k], None)
            result.append(out)
            continue
        verified = summarize_components(by_key.get(k, []))
        if verified["rows"] != int(row["rows"]) or verified["passes"]["strict"] != strict:
            raise ValueError("shadow does not reconcile with native Strict")
        if out["strict_reason"] != (0 if strict else 4) or out["first_bad"] != verified["first_veto"]:
            raise ValueError("strict reason or first veto contradicts admission")
        for policy, decision in verified["passes"].items():
            if flag(row, policy) != decision:
                raise ValueError("shadow cap decision mismatch")
        by_domain = unique(costs.get(k, []), lambda r: int(r["domain"]))
        if set(by_domain) != set(range(4)):
            raise ValueError("incomplete domain cost")
        for d, cr in by_domain.items():
            if not same(finite(cr, "max_ratio"), verified["max_ratio"][d]) or not same(
                    finite(cr, "weighted_square"), verified["weighted_square"][d]):
                raise ValueError("shadow domain cost mismatch")
        if native_d12:
            reconcile_d12_risk(native_d12[k], verified["d12_risk"])
        out.update(verified)
        out["counterfactual_eligible"] = {p: hard and v for p, v in verified["passes"].items()}
        out["counterfactual_eligible"]["exploratory_envelope"] = hard
        result.append(out)
    return dict(schema="rgsml.m11-shadow/1", authorizes_product_apply=False, native_d12_crosschecked=bool(native_d12), observations=result)
