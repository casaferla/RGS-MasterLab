"""Independent raw stereo diagnostic verification, not an artistic policy."""
import math
from compare_l3_canonical_music import optional_number


def raw_value(row, k):
    value = float(row[k])
    return value if math.isfinite(value) else None


def flag(row, k):
    if row[k] not in ("0", "1"):
        raise ValueError("invalid stereo flag")
    return row[k] == "1"


def raw_stereo_verdict(broadband, cutoffs):
    # Mirror the ordered first failure of NativeStereoSafetyReason.
    if not flag(broadband, "current") or not flag(broadband, "stereo"):
        return 1, -1
    if not flag(broadband, "no_haas"):
        return 3, -1
    p, c, pn, cn = (raw_value(broadband, k) for k in (
        "prepared_p10", "candidate_p10", "prepared_negative", "candidate_negative"))
    def valid(v, low, high):
        return v is not None and low <= v <= high
    if not (valid(p, -1., 1.) and valid(c, -1., 1.) and
            valid(pn, 0., 1.) and valid(cn, 0., 1.)):
        return 2, -1
    if (p >= 0. and c < -1e-9) or (p < 0. and c < p-.02):
        return 4, -1
    if cn > pn+.02:
        return 5, -1
    for i, row in enumerate(cutoffs):
        pw, cw, pr, cr = (raw_value(row, k) for k in (
            "prepared_width", "candidate_width", "prepared_rho", "candidate_rho"))
        if pw is None or cw is None or min(pw, cw) < 0 or not (
                valid(pr, -1., 1.) and valid(cr, -1., 1.)):
            return 2, i
        slack = max(1e-9, min(.003, .02*pw))
        if cw-pw > slack or (flag(row, "zero_side") and cw != 0.):
            return 6, i
        if cr < pr-.02:
            return 7, i
    return 0, -1


def reconcile(header, broadband, cutoff_rows):
    if not flag(header, "available"):
        if broadband or cutoff_rows or int(header["reason"]) != -1 or int(header["cutoff"]) != -1:
            raise ValueError("unavailable raw stereo has measurements or verdict")
        return None
    if len(broadband) != 1 or len(cutoff_rows) != 3 or not flag(header, "required"):
        raise ValueError("incomplete raw stereo population")
    ordered = sorted(cutoff_rows, key=lambda row: int(row["ordinal"]))
    if [int(r["ordinal"]) for r in ordered] != [0, 1, 2]:
        raise ValueError("invalid raw stereo cutoff population")
    br = broadband[0]
    reason, ordinal = raw_stereo_verdict(br, ordered)
    if (reason, ordinal) != (int(header["reason"]), int(header["cutoff"])):
        raise ValueError("raw stereo gate does not reconcile")
    return dict(reason=reason, cutoff_hz=(80, 120, 200)[ordinal] if ordinal >= 0 else None,
                broadband={k:raw_value(br,k) for k in (
                    "prepared_p10", "candidate_p10", "prepared_negative", "candidate_negative")},
                cutoffs=[dict(hz=hz, zero_side=flag(row,"zero_side"), **{
                    k:raw_value(row,k) for k in ("prepared_width","candidate_width","prepared_rho","candidate_rho")})
                    for hz,row in zip((80,120,200), ordered)])
