import math
import unittest
from l3_m11_shadow_report import summarize, summarize_components
from l3_independent_stereo_report import raw_stereo_verdict, reconcile


def component(binding=17, c=.115, support=.9, margin=.02):
    return dict(binding=str(binding), component="0", p="0", g="0", f="0", c=str(c),
                deadband=".05", slack=".01", margin=str(margin), support=str(support),
                mass=".04", scale=".25", protected="1",
                excess=repr(max(0, abs(c)-(.05+.01))),
                delta_rho_gold=repr(math.tanh(c)) if binding == 17 else "nan",
                selector_available="1", selector="band0")


def stereo():
    br = dict(current="1", stereo="1", no_haas="1", prepared_p10=".4",
              candidate_p10=".4", prepared_negative=".1", candidate_negative=".1")
    cut = [dict(ordinal=str(i), prepared_width=".1", candidate_width=".1",
                prepared_rho=".8", candidate_rho=".8", zero_side="0") for i in range(3)]
    return br, cut


def report(stereo_fails=False, shadow=True):
    phase = dict(phase="seed", index="0")
    def record(kind, **row):
        return "Canonical music "+kind+" "+" ".join(f"{k}={v}" for k,v in {**phase,**row}.items())
    br, cut = stereo()
    if stereo_fails:
        cut[1]["candidate_width"] = ".11"
    lines = [
        record("observation", raw=1, peak_pass=1, protected_pass=0, stereo_required=1, stereo_pass=int(not stereo_fails)),
        record("stereo safety", required=1, available=1, reason=6 if stereo_fails else 0, cutoff=1 if stereo_fails else -1),
        record("stereo broadband", **br),
        *[record("stereo cutoff", **r) for r in cut],
        *[record("trial domain", domain=i, raw_pct=1) for i in range(4)],
    ]
    if shadow:
        row = component()
        v = summarize_components([row])
        lines.append(record("protection shadow", available=1, rows=1, strict=0,
                            moderate=0, flexible=1, d12_only_3x=1, strict_reason=4, first_bad=0))
        lines.append(record("protection row", **row))
        lines.extend(record("protection cost", domain=i, max_ratio=v["max_ratio"][i],
                            weighted_square=v["weighted_square"][i]) for i in range(4))
    else:
        lines.append(record("protection shadow", available=0, rows=0, strict=0,
                            moderate=0, flexible=0, d12_only_3x=0, strict_reason=1, first_bad=-1))
    return "\n".join(lines)


class ShadowTests(unittest.TestCase):
    def test_only_qualitative_caps_change(self):
        r = summarize(report())["observations"][0]
        self.assertEqual(r["strict_vetoes"], {"D12":1})
        self.assertFalse(r["counterfactual_eligible"]["strict"])
        self.assertTrue(r["counterfactual_eligible"]["d12_only_3x"])
        self.assertTrue(r["counterfactual_eligible"]["exploratory_envelope"])

    def test_hard_veto_always_wins(self):
        r = summarize(report(True))["observations"][0]
        self.assertEqual(r["independent_stereo"]["cutoff_hz"], 120)
        self.assertTrue(r["passes"]["flexible"])
        self.assertFalse(any(r["counterfactual_eligible"].values()))

    def test_unavailable_never_becomes_exploratory(self):
        r = summarize(report(shadow=False))["observations"][0]
        self.assertFalse(r["hard_eligible"])
        self.assertNotIn("counterfactual_eligible", r)
        self.assertIsNone(summarize("historical report"))

    def test_d12_cap_requires_support_and_others_stay_strict(self):
        self.assertFalse(summarize_components([component(support=.79)])["passes"]["d12_only_3x"])
        tonal = component(0,c=.095)
        r = summarize_components([tonal,component()])
        self.assertFalse(r["passes"]["d12_only_3x"])
        self.assertTrue(r["passes"]["flexible"])

    def test_d12_risk_is_not_general_dynamics_cost(self):
        r = summarize_components([component(6,c=.095), component()])
        d = r["d12_risk"]
        self.assertEqual((d["measured"], d["protected_count"], d["strict_vetoes"]), (1,1,1))
        self.assertAlmostEqual(d["maximum_margin_ratio"], 2.75)
        self.assertAlmostEqual(d["weighted_square"], .04*2.75**2)
        self.assertAlmostEqual(d["max_absolute_raw_rho_delta"], math.tanh(.115))
        self.assertIsNone(summarize_components([component(6)])["d12_risk"])

    def test_d12_zero_margin_and_unprotected_are_distinct(self):
        zero = summarize_components([component(margin=0)])["d12_risk"]
        self.assertEqual(zero["zero_margin_excess"], 1)
        self.assertEqual(zero["strict_vetoes"], 1)
        self.assertEqual(zero["maximum_margin_ratio"], 0)
        row = component()
        row.update(protected="0", excess="nan")
        d = summarize_components([row])["d12_risk"]
        self.assertEqual((d["measured"], d["protected_count"], d["strict_vetoes"]), (1,0,0))
        self.assertGreater(d["max_absolute_raw_rho_delta"], 0)

    def test_native_d12_crosscheck_and_legacy_report(self):
        old = summarize(report())
        self.assertFalse(old["native_d12_crosschecked"])
        risk = old["observations"][0]["d12_risk"]
        line = "Canonical music d12 risk phase=seed index=0 available=1 " + " ".join(
            f"{k}={v}" for k,v in risk.items())
        new = report() + "\n" + line
        self.assertTrue(summarize(new)["native_d12_crosschecked"])
        with self.assertRaises(ValueError):
            summarize(new.replace("strict_vetoes=1", "strict_vetoes=2"))
        with self.assertRaises(ValueError):
            summarize(new.replace("available=1 measured=1", "available=0 measured=1"))
        with self.assertRaises(ValueError):
            summarize(new + "\n" + line)

    def test_unavailable_native_d12_uses_nan_not_zero(self):
        line = ("Canonical music d12 risk phase=seed index=0 available=0 measured=0 "
                "protected_count=0 strict_vetoes=0 zero_margin_excess=0 maximum_margin_ratio=nan "
                "weighted_square=nan max_absolute_raw_rho_delta=nan")
        value = report(shadow=False) + "\n" + line
        self.assertTrue(summarize(value)["native_d12_crosschecked"])
        with self.assertRaises(ValueError):
            summarize(value.replace("weighted_square=nan", "weighted_square=0"))

    def test_reject_inconsistent_logs(self):
        for changed in (
            report().replace("excess=0.055", "excess=0.255"),
            report().replace("flexible=1", "flexible=0"),
            report().replace("rows=1", "rows=2"),
            report(True).replace("reason=6 cutoff=1", "reason=7 cutoff=1"),
        ):
            with self.assertRaises(ValueError):
                summarize(changed)

    def test_raw_endpoint_and_first_veto_order(self):
        br, cut = stereo()
        cut[0].update(prepared_width="0", candidate_width="1e-12", zero_side="1")
        self.assertEqual(raw_stereo_verdict(br,cut),(6,0))
        br["candidate_p10"]="-.01"
        self.assertEqual(raw_stereo_verdict(br,cut),(4,-1))
        br["current"]="0"
        self.assertEqual(raw_stereo_verdict(br,cut),(1,-1))


if __name__ == "__main__":
    unittest.main()
