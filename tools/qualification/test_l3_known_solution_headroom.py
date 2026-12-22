"""Fast report-contract tests for A-H; no fabricated DSP qualification."""
import unittest
from l3_known_solution_headroom import attest, CASES, HEADROOM

def witness():
    lines = ["Headroom preflight source: pcm="+"a"*64+" true_peak_db=-0.2 ceiling_db=0",
             "Headroom preflight complete: cases=3 conditions=4 diagnostic_only=1"]
    for case in CASES:
        for h in HEADROOM:
            rows = [("before_recovery",0.,-.2-h)]
            if h:
                rows += [("full_recovery",h,-.2),("bounded_recovery",h,-.2)]
            for stage,recovery,tp in rows:
                lines.append(f"Headroom preflight: case={case} attenuation={h} recovery={recovery} stage={stage} rendered=1 legal_pcm=1 sample_peak=0.8 true_peak_db={tp}")
    return lines

class HeadroomTests(unittest.TestCase):
    def test_complete_comparison(self):
        result=attest("\n".join(witness()))
        self.assertEqual(len(result["rows"]),12)
        self.assertFalse(result["authorizes_apply"])
        self.assertFalse(result["blind_search_executed"])

    def test_duplicate_and_missing_rows(self):
        lines=witness()
        with self.assertRaises(ValueError):
            attest("\n".join(lines+[lines[-1]]))
        with self.assertRaises((ValueError,KeyError)):
            attest("\n".join(lines[:-1]))

    def test_wrong_ceiling_and_recovery(self):
        lines=witness()
        with self.assertRaises(ValueError):
            attest("\n".join(lines).replace("ceiling_db=0","ceiling_db=-4"))
        with self.assertRaises(ValueError):
            attest("\n".join(lines).replace("attenuation=3.0 recovery=3.0 stage=bounded_recovery","attenuation=3.0 recovery=2.0 stage=bounded_recovery"))
        with self.assertRaises(ValueError):
            attest("\n".join(lines).replace("rendered=1 legal_pcm=1","rendered=0 legal_pcm=1"))

    def test_no_blind_search_claim(self):
        with self.assertRaises(ValueError):
            attest("\n".join(witness()+["V2 AB arm=V1-16"]))

if __name__=="__main__":
    unittest.main()
