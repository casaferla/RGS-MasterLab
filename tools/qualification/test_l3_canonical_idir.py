import unittest
from compare_l3_canonical_idir import compare
from test_l3_canonical_seed_parity import arm, graph, complement_arm
from test_l3_canonical_gain_recovery import MANIFEST as BASE_MANIFEST


MANIFEST = dict(BASE_MANIFEST, profile="canonical-idir")


def variant(mode="standard", changed=False):
    flags = {"standard": "0 0 0", "fine": "1 0 0", "coupled": "1 1 1"}[mode].split()
    text = arm().replace("standalone_role_coverage=0",
        "standalone_role_coverage=0 finer_second_pass="+flags[0]+
        " gain_coupled_second_pass="+flags[1]+" refine_active_input_gain="+flags[2])
    if changed:
        text = text.replace(f"IDIR graph index=5 center={graph(2)} trial={graph(14)}",
                            f"IDIR graph index=5 center={graph(2)} trial={graph(60)}")
    if mode == "coupled" and changed:
        text = text.replace("IDIR trial index=5 slot=0", "IDIR trial index=5 slot=3 gain_coupled=1")
    return text


class IDIRTests(unittest.TestCase):
    def test_equal_budget_fine_arm(self):
        value = compare(variant(), variant("fine", True), MANIFEST, "fine")
        self.assertEqual(value["status"], "measured-comparison")
        self.assertFalse(value["authorizes_product_apply"])

    def test_coupled_requires_actual_joint_work(self):
        value = compare(variant(), variant("coupled"), MANIFEST, "coupled")
        self.assertEqual(value["status"], "inconclusive-no-coupled-trial")
        self.assertEqual(compare(variant(), variant("coupled", True), MANIFEST, "coupled")["status"],
                         "measured-comparison")

    def test_unmeasured_coupled_dispatch_is_inconclusive(self):
        other = variant("coupled", True).replace(
            "slot=3 gain_coupled=1 measured=1 admissible=1",
            "slot=3 gain_coupled=1 measured=0 admissible=0")
        other = "\n".join(line for line in other.splitlines()
            if "observation phase=idir index=5 " not in line and "trial domain phase=idir index=5 " not in line)
        self.assertEqual(compare(variant(), other, MANIFEST, "coupled")["status"],
                         "inconclusive-no-coupled-trial")

    def test_unchanged_probes_not_evidence(self):
        self.assertEqual(compare(variant(), variant("fine"), MANIFEST, "fine")["status"],
                         "inconclusive-no-changed-probes")

    def test_different_seed_is_incomparable(self):
        other = variant("fine", True).replace("phase=seed index=2 domain=0 loss=1 raw_pct=2",
                                              "phase=seed index=2 domain=0 loss=1 raw_pct=3")
        self.assertEqual(compare(variant(), other, MANIFEST, "fine")["status"], "incomparable-seed-screen")

    def test_reserved_coupled_direct_comparison(self):
        manifest = dict(MANIFEST, profile="canonical-idir-reserved")
        def indexed(text, reserved):
            rows = []
            for line in text.splitlines():
                if "Canonical music IDIR trial index=" in line:
                    i = int(line.split("index=", 1)[1].split()[0])
                    line += " pass_index=" + str(int(i >= (2 if reserved else 4)))
                rows.append(line)
            return "\n".join(rows) + "\nCanonical music IDIR summary passes=2 stop=2 accepted=1"
        control = indexed(variant("coupled").replace("finer_second_pass=1",
                          "finer_second_pass=1 reserve_second_pass=0"), False)
        reserved = indexed(variant("coupled", True).replace("finer_second_pass=1",
                           "finer_second_pass=1 reserve_second_pass=1"), True)
        value = compare(control, reserved, manifest, "coupled-reserved")
        self.assertEqual(value["status"], "measured-comparison")
        self.assertEqual(value["baseline_idir"]["gain_coupled_measured"], 0)
        self.assertEqual(value["experiment_idir"]["gain_coupled_measured"], 1)
        self.assertEqual(value["experiment_pass_attempts"], [2, 4])
        combined = dict(manifest, profile="canonical-live-quality")
        self.assertEqual(compare(control, reserved, combined, "coupled-reserved")["status"],
                         "measured-comparison")
        self.assertFalse(value["authorizes_product_apply"])
        with self.assertRaises(ValueError):
            compare(control, reserved, MANIFEST, "coupled-reserved")
        with self.assertRaises(ValueError):
            compare(control, reserved.replace("reserve_second_pass=1", "reserve_second_pass=0"),
                    manifest, "coupled-reserved")
        other = reserved.replace("phase=seed index=2 domain=0 loss=1 raw_pct=2",
                                 "phase=seed index=2 domain=0 loss=1 raw_pct=3")
        self.assertEqual(compare(control, other, manifest, "coupled-reserved")["status"],
                         "incomparable-seed-screen")
        no_joint = indexed(variant("coupled").replace("finer_second_pass=1",
                           "finer_second_pass=1 reserve_second_pass=1"), True)
        self.assertEqual(compare(control, no_joint, manifest, "coupled-reserved")["status"],
                         "inconclusive-no-coupled-trial")
        with self.assertRaises(ValueError):
            compare(control, control.replace("reserve_second_pass=0", "reserve_second_pass=1"),
                    manifest, "coupled-reserved")

    def test_headroom_complement_coupled_requires_identical_measured_center(self):
        manifest = dict(MANIFEST, profile="canonical-headroom-idir")
        def combined(coupled):
            flags = int(coupled)
            text = complement_arm().replace(
                "standalone_role_coverage=0",
                f"standalone_role_coverage=0 fixed_headroom_gain_hypotheses=1 joint_headroom_gain_hypothesis=0 finer_second_pass={flags} gain_coupled_second_pass={flags} refine_active_input_gain={flags} reserve_second_pass={flags}")
            if coupled:
                text = text.replace(f"IDIR graph index=5 center={graph(50)} trial={graph(14)}",
                                    f"IDIR graph index=5 center={graph(50)} trial={graph(60)}")
                text = text.replace("IDIR trial index=5 slot=0", "IDIR trial index=5 slot=3 gain_coupled=1")
            rows = []
            for line in text.splitlines():
                if "Canonical music IDIR trial index=" in line:
                    i = int(line.split("index=", 1)[1].split()[0])
                    line += " pass_index=" + str(int(i >= (2 if coupled else 4)))
                rows.append(line)
            return "\n".join(rows) + "\nCanonical music IDIR summary passes=2 stop=2 accepted=1\nCanonical music gain context fixed_peak=0.5 residual_db=4 prior_gain_db=0" + f"\nCanonical music IDIR start role=complement sha256={graph(50)} active_mask=9 input_gain_db=1.5"
        control, coupled = combined(False), combined(True)
        mode = "headroom-complement-coupled"
        result = compare(control, coupled, manifest, mode)
        self.assertEqual(result["status"], "measured-comparison")
        self.assertEqual(result["experiment_idir"]["gain_coupled_measured"], 1)
        self.assertTrue(result["experiment_start"]["input_gain_active"])
        self.assertEqual(result["experiment_start"]["other_active_slots"], [3])
        self.assertEqual(compare(control, coupled.replace("active_mask=9", "active_mask=8"), manifest, mode)["status"], "incomparable-refinement-start")
        self.assertFalse(result["authorizes_product_apply"])
        altered = coupled.replace("phase=complement index=0 domain=0 loss=0.5 raw_pct=4",
                                  "phase=complement index=0 domain=0 loss=0.5 raw_pct=5")
        self.assertEqual(compare(control, altered, manifest, mode)["status"], "incomparable-complement-round")
        with self.assertRaises(ValueError):
            compare(control, coupled, MANIFEST, mode)

    def test_peak_repair_coupled_uses_same_admitted_repair_and_budget(self):
        from test_l3_canonical_peak_repair import repaired
        manifest = dict(MANIFEST, profile="canonical-peak-repair-idir")
        def combined(coupled):
            flags = int(coupled)
            text = repaired().replace(
                "standalone_role_coverage=0",
                f"standalone_role_coverage=0 finer_second_pass={flags} gain_coupled_second_pass={flags} refine_active_input_gain={flags} reserve_second_pass={flags}")
            if coupled:
                text = text.replace(f"IDIR graph index=5 center={graph(60)} trial={graph(14)}",
                                    f"IDIR graph index=5 center={graph(60)} trial={graph(70)}")
                text = text.replace("IDIR trial index=5 slot=0", "IDIR trial index=5 slot=3 gain_coupled=1")
            rows = []
            for line in text.splitlines():
                if "Canonical music IDIR trial index=" in line:
                    i = int(line.split("index=", 1)[1].split()[0])
                    line += " pass_index=" + str(int(i >= (2 if coupled else 4)))
                rows.append(line)
            return "\n".join(rows) + "\nCanonical music IDIR summary passes=2 stop=2 accepted=1" + f"\nCanonical music IDIR start role=repair sha256={graph(60)} active_mask=9 input_gain_db=1.5"
        control, coupled = combined(False), combined(True)
        mode = "peak-repair-coupled"
        result = compare(control, coupled, manifest, mode)
        self.assertEqual(result["status"], "measured-comparison")
        self.assertEqual(result["experiment_start"]["role"], "repair")
        self.assertFalse(result["authorizes_product_apply"])
        altered = coupled.replace("phase=repair index=0 domain=0 loss=0.5 raw_pct=4",
                                  "phase=repair index=0 domain=0 loss=0.5 raw_pct=5")
        self.assertEqual(compare(control, altered, manifest, mode)["status"], "incomparable-repair-round")
        with self.assertRaises(ValueError):
            compare(control, coupled, MANIFEST, mode)

    def test_invalid_mode_is_refused(self):
        with self.assertRaises(ValueError):
            compare(variant(), variant("coupled"), MANIFEST, "fine")


if __name__ == "__main__":
    unittest.main()
