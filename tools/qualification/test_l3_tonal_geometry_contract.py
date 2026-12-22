import copy
import hashlib
import json
import unittest
from l3_tonal_geometry_contract import compare_geometry, peq_payloads
from compare_l3_canonical_tonal_refit import compare
from test_l3_canonical_tonal_refit import variant, graph, MANIFEST


def payload(frequency=1000., q=.7, gain=2.):
    return {"bands":[{"bandId":"band-1","enabled":True,"routing":"STEREO",
                      "filterType":"BELL","frequencyHz":frequency,"q":q,"gainDb":gain}]}


def arm(geometry=False):
    value = variant(True).replace("global=0.8 tonal=0.9 dynamics=0.85 stereo=0.95 loudness=0.9",
                                  "global=1 tonal=1 dynamics=1 stereo=1 loudness=1")
    value = value.replace("robust_tonal_refit=1",f"robust_tonal_refit=1 tonal_geometry={int(geometry)}")
    value = value.replace("prefix=1 moves=0 initial_proxy=1 final_proxy=1 changed=0",
                          "prefix=1 moves=0 initial_proxy=1 final_proxy=1 changed=0 geometry_moves=0 gain_only_proxy=1")
    value = value.replace("prefix=2 moves=1 initial_proxy=2 final_proxy=1 changed=1",
                          f"prefix=2 moves=1 initial_proxy=2 final_proxy={.8 if geometry else 1} changed=1 geometry_moves={int(geometry)} gain_only_proxy=1")
    if geometry:
        value = value.replace(graph(60), graph(61))
    raw = json.dumps(payload(1200.,.9) if geometry else payload(), separators=(",",":"))
    value = value.replace(f"params_sha256={graph(500)}",
                          "params_sha256="+hashlib.sha256(raw.encode()).hexdigest())
    value += "\nCanonical music graph payload seed=1 slot=1 "+raw
    return value


class TonalGeometryTests(unittest.TestCase):
    def test_only_frequency_and_q_may_move(self):
        changes = compare_geometry(payload(),payload(1300.,1.0),44100)
        self.assertEqual(changes[0]["frequency_after"],1300.)
        for bad in (payload(2000.,.7),payload(1100.,3.0),payload(1100.,.7,3.)):
            with self.assertRaises(ValueError):
                compare_geometry(payload(),bad,44100)
        side = payload()
        side["bands"][0]["routing"]="SIDE"
        changed=copy.deepcopy(side)
        changed["bands"][0]["frequencyHz"]=1100.
        with self.assertRaises(ValueError):
            compare_geometry(side,changed,44100)

    def test_geometry_comparator_binds_exact_anchor(self):
        manifest = dict(MANIFEST,profile="canonical-tonal-geometry")
        value = compare(arm(),arm(True),manifest)
        self.assertEqual(value["status"],"measured-comparison")
        self.assertEqual(value["paired_tonal_trials"][0]["geometry_edits"][0]["frequency_after"],1200.)
        self.assertFalse(value["authorizes_product_apply"])
        with self.assertRaises(ValueError):
            compare(arm(),arm(True).replace("geometry_moves=1 gain_only_proxy=1",
                                            "geometry_moves=1 gain_only_proxy=1.1"),manifest)
        with self.assertRaises(ValueError):
            compare(arm(),arm(True).replace('"frequencyHz":1200.0','"frequencyHz":1250.0'),manifest)

    def test_duplicate_payload_rejected(self):
        text = arm()
        line = next(r for r in text.splitlines() if "graph payload" in r)
        with self.assertRaises(ValueError):
            peq_payloads(text+"\n"+line)


if __name__ == "__main__":
    unittest.main()
