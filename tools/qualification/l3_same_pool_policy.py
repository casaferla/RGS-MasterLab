"""Diagnostic comparison of selection policies on a single native seed ledger.

No graph synthesis, score rescaling, new native ranking or Apply authority.
Only explicitly corrective domains enter the objective; requested noncorrective domains
must still remain comparable and are checked against the no-regression floor.
"""
import math
from compare_l3_canonical_music import DOMAIN_NAMES


def compare_same_pool(quality, useful_floor_pp=0.1, near_regression_pp=0.0):
    if not math.isfinite(useful_floor_pp) or useful_floor_pp < 0:
        raise ValueError("invalid useful floor")
    if not math.isfinite(near_regression_pp) or near_regression_pp < 0:
        raise ValueError("invalid near regression allowance")
    fixed = quality["fixed_proximity"]["domains"]
    requested = [name for name in DOMAIN_NAMES if fixed[name]["requested"]]
    if not requested or any(not fixed[name]["available"] for name in requested):
        return dict(status="incomparable-fixed", authorizes_product_apply=False)
    if "corrective_domains" not in quality or "measured_candidate_pool" not in quality:
        return dict(status="incomparable-missing-native-archive", authorizes_product_apply=False)
    corrective = quality["corrective_domains"]
    if len(set(corrective)) != len(corrective) or not set(corrective) <= set(requested):
        raise ValueError("invalid native corrective selection")
    near = [name for name in requested if name not in corrective]
    if not corrective:
        return dict(status="no-observed-corrective-domain", authorizes_product_apply=False)
    baseline = {name: fixed[name]["raw_pct"] for name in requested}
    pool, eligible, seen = [], [], set()
    for position, item in enumerate(quality["measured_candidate_pool"]):
        index = item["index"]
        identity = item["sha256"]
        if identity in seen or set(item["raw_pct"]) != set(requested):
            raise ValueError("invalid comparable frontier")
        seen.add(identity)
        delta = {name: item["raw_pct"][name]-baseline[name] for name in requested}
        if not all(math.isfinite(v) for v in delta.values()):
            raise ValueError("invalid domain improvement")
        row = dict(index=index, phase=item["phase"], sha256=identity, order=position, raw_pct=item["raw_pct"], delta_pp=delta,
                   mean_delta_pp=sum(delta[n] for n in corrective)/len(corrective),
                   weakest_delta_pp=min(delta[n] for n in corrective),
                   raw_target=item["raw_target"])
        pool.append(row)
        if all(delta[n] >= useful_floor_pp for n in corrective) and all(
                delta[n] >= -near_regression_pp for n in near):
            eligible.append(row)
    # Both policies see exactly the same eligible measured archive.
    # Tie-break lower measured raw target cost, then stable ledger order.
    mean = max(eligible, key=lambda x: (x["mean_delta_pp"], x["weakest_delta_pp"],
                                        -x["raw_target"], -x["order"]), default=None)
    weakest = max(eligible, key=lambda x: (x["weakest_delta_pp"], x["mean_delta_pp"],
                                           -x["balanced_target"], -x["index"]), default=None)
    return dict(status="measured-comparison" if eligible else "no-useful-joint-candidate",
                requested=requested, corrective=corrective, near=near,
                useful_floor_pp=useful_floor_pp, near_regression_pp=near_regression_pp,
                compared_candidate_count=len(pool), eligible_count=len(eligible),
                mean_choice=mean, weakest_choice=weakest,
                authorizes_product_apply=False)
