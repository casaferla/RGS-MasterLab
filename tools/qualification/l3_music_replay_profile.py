"""Explicit Music Replay profile routing, without implicit fallback for typos."""
import argparse
import os
import re

PROFILES = {
    "quality": (True, False, False, False),
    "product-only": (False, False, False, False),
    "known-solution-pilot": (False, False, False, False),
    "public-corpus": (False, False, False, False),
    "engine-v2-corpus": (False, False, False, False),
    "engine-v2-domains": (False, False, False, False),
    "engine-v2-loudness-recheck": (False, False, False, False),
    "product-sequential-corpus": (False, False, False, False),
    "product-sequential-v2": (False, False, False, False),
    "product-sequential-v2-loudness-first": (False, False, False, False),
    "legacy-parity": (False, True, True, False),
    "dynamics-order": (False, False, True, True),
    "transition": (True, True, True, True),
    "canonical-parity": (True, False, False, False),
    "canonical-product-parity": (False, False, False, False),
    "historical-quality-recovery": (True, True, False, False),
    "ordinary-topology": (True, False, False, False),
    "legacy-ordinary-apply": (False, False, False, False),
    "mixed-ordinary-endpoints": (False, False, False, False),
    "engine-ab-serial": (False, False, False, False),
    "engine-ab-parallel": (False, False, False, False),
    "engine-v2-ab": (False, False, False, False),
    "canonical-endpoints": (False, False, False, False),
    "canonical-actual-endpoints": (False, False, False, False),
    "canonical-recovery": (True, False, False, False),
    "canonical-coverage": (True, False, False, False),
    "canonical-complement": (True, False, False, False),
    "canonical-headroom": (True, False, False, False),
    "canonical-headroom-complement": (True, False, False, False),
    "canonical-headroom-idir": (True, False, False, False),
    "canonical-idir": (True, False, False, False),
    "canonical-idir-reserved": (True, False, False, False),
    "canonical-peak-repair": (True, False, False, False),
    "canonical-peak-repair-idir": (True, False, False, False),
    "canonical-tonal-refit": (True, False, False, False),
    "canonical-adaptive-dynamics": (True, False, False, False),
    "canonical-tonal-geometry": (True, False, False, False),
    "canonical-live-repair": (True, False, False, False),
    "canonical-quality-suite": (True, False, False, False),
    "canonical-live-owner": (True, False, False, False),
    "canonical-native-rates": (True, False, False, False),
    "canonical-live-quality": (True, False, False, False),
}


def resolve(event, dispatch_profile="", head_message=""):
    if event == "workflow_dispatch":
        if dispatch_profile not in PROFILES:
            raise ValueError("unknown dispatch music profile")
        return dispatch_profile
    if event != "push":
        raise ValueError("unsupported event for music replay")
    # Explicit, case-sensitive marker on the head commit only. A
    # merge-body discussion or earlier commit cannot silently select it.
    first_line = head_message.splitlines()[0] if head_message.splitlines() else ""
    tokens = re.findall(r"\[music=([^\]]*)\]", first_line)
    if not tokens:
        if "[music=" in first_line:
            raise ValueError("unterminated music profile marker")
        return "quality"
    if len(tokens) != 1 or tokens[0] not in PROFILES:
        raise ValueError("unknown or conflicting music profile marker")
    return tokens[0]


def outputs(profile):
    quality, serial, parallel, dynamics = PROFILES[profile]
    return {
        "profile": profile,
        "quality": str(quality).lower(),
        "canonical_live_owner": str(profile in ("canonical-live-owner", "canonical-live-quality", "canonical-live-repair", "canonical-peak-repair-idir", "canonical-native-rates")).lower(),
        "canonical_native_rates": str(profile == "canonical-native-rates").lower(),
        "canonical_parallel": str(profile == "canonical-parity").lower(),
        "canonical_product_parity": str(profile == "canonical-product-parity").lower(),
        "historical_quality_recovery": str(profile == "historical-quality-recovery").lower(),
        "ordinary_topology": str(profile == "ordinary-topology").lower(),
        "legacy_ordinary_apply": str(profile == "legacy-ordinary-apply").lower(),
        "mixed_ordinary_endpoints": str(profile in ("mixed-ordinary-endpoints", "engine-ab-serial", "engine-ab-parallel")).lower(),
        "engine_ab_serial": str(profile == "engine-ab-serial").lower(),
        "engine_ab_parallel": str(profile == "engine-ab-parallel").lower(),
        "engine_v2_ab": str(profile == "engine-v2-ab").lower(),
        "canonical_endpoints": str(profile == "canonical-endpoints").lower(),
        "canonical_actual_endpoints": str(profile == "canonical-actual-endpoints").lower(),
        "canonical_recovery": str(profile in ("canonical-recovery", "canonical-quality-suite")).lower(),
        "canonical_coverage": str(profile in ("canonical-coverage", "canonical-quality-suite")).lower(),
        "canonical_complement": str(profile in ("canonical-complement", "canonical-quality-suite")).lower(),
        "canonical_headroom": str(profile in ("canonical-headroom", "canonical-headroom-complement", "canonical-live-quality")).lower(),
        "canonical_headroom_complement": str(profile in ("canonical-headroom-complement", "canonical-live-quality", "canonical-headroom-idir")).lower(),
        "canonical_headroom_idir": str(profile == "canonical-headroom-idir").lower(),
        "canonical_idir": str(profile in ("canonical-idir", "canonical-quality-suite", "canonical-live-quality")).lower(),
        "canonical_idir_reserved": str(profile in ("canonical-idir-reserved", "canonical-live-quality")).lower(),
        "canonical_peak_repair": str(profile in ("canonical-peak-repair", "canonical-live-repair", "canonical-peak-repair-idir")).lower(),
        "canonical_tonal_refit": str(profile == "canonical-tonal-refit").lower(),
        "canonical_adaptive_dynamics": str(profile == "canonical-adaptive-dynamics").lower(),
        "canonical_tonal_geometry": str(profile == "canonical-tonal-geometry").lower(),
        "canonical_peak_repair_idir": str(profile == "canonical-peak-repair-idir").lower(),
        "canonical_suite": str(profile == "canonical-quality-suite").lower(),
        "legacy_serial": str(serial).lower(),
        "legacy_parallel": str(parallel).lower(),
        "dynamics_order": str(dynamics).lower(),
        "legacy_compare": str(serial and parallel).lower(),
        "transition_compare": str(quality and parallel).lower(),
    }


def routing(profile):
    """Select expensive jobs once, before allocating any Windows runner."""
    if profile not in PROFILES:
        raise ValueError("unknown CI profile")
    public = profile in ("known-solution-pilot", "public-corpus", "canonical-endpoints", "canonical-actual-endpoints", "engine-v2-corpus", "engine-v2-domains", "engine-v2-loudness-recheck", "product-sequential-corpus", "product-sequential-v2", "product-sequential-v2-loudness-first")
    return {
        "profile": profile,
        "run_music": str(profile != "product-only" and not public).lower(),
        "run_public": str(public).lower(),
        "run_rates": str(profile == "canonical-native-rates").lower(),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--event", default=os.environ.get("GITHUB_EVENT_NAME", ""))
    parser.add_argument("--dispatch-profile", default=os.environ.get("RGSML_MUSIC_DISPATCH_PROFILE", ""))
    parser.add_argument("--head-message", default=os.environ.get("RGSML_MUSIC_HEAD_MESSAGE", ""))
    parser.add_argument("--routing", action="store_true")
    args = parser.parse_args()
    profile = resolve(args.event, args.dispatch_profile, args.head_message)
    selected = routing(profile) if args.routing else outputs(profile)
    for k, v in selected.items():
        print(f"{k}={v}")


if __name__ == "__main__":
    main()
