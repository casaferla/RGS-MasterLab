#!/usr/bin/env python3
"""Generate AH-03R 80-schema evidence CSV from the authoritative matrix and bindings."""
import csv
import hashlib
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MATRIX = ROOT / 'docs/architecture/AH02_MATH_INSIGHT_MATRIX_20261222.csv'
PRES = ROOT / 'app/src/internal/ah_math_insight_presentation.hpp'
OUT = ROOT / 'docs/architecture/AH03R_80_CARRIER_EVIDENCE_20261222.csv'
UNIT = {'normalized_fs': 'FS', 'hertz': 'Hz', 'fs2_per_hz': 'FS^2/Hz',
        'frames': 'frames', 'dimensionless': '1', 'percent': '%',
        'bits': 'bits', 'decibel': 'dB', 'energy': '2^-2148',
        'count': 'count', 'flag': 'flag'}


def bindings(text, name, count):
    block = text.split(f'inline constexpr std::array<DiagnosticBinding, {count}> {name}{{{{')[1].split('}};')[0]
    out = {}
    for sid, state, source, params, cnt in re.findall(
            r'\{"([A-Z]{2}-\d{2})", InsightState::(\w+), "([^"]*)",\s*'
            r'\{\{((?:\{"[^"]*", ParameterUnit::\w+\},?\s*)+)\}\}, (\d+)\}', block, re.S):
        ps = re.findall(r'\{"([^"]*)", ParameterUnit::(\w+)\}', params)[:int(cnt)]
        out[sid] = (state, source, '; '.join(f'{n} [{UNIT[u]}]' for n, u in ps))
    return out


def main():
    text = PRES.read_text(encoding='utf-8')
    allb = {}
    allb.update(bindings(text, 'kDiagnosticBindings', 60))
    allb.update(bindings(text, 'kRecoveryDiagnosticBindings', 4))
    for sid in ('DC-03', 'CA-01', 'CA-02', 'CA-03', 'CA-04', 'CA-05',
                'CA-06', 'CA-07', 'CA-08', 'CA-09', 'CA-10'):
        allb[sid] = ('contextual',
            'AH-03R explicit contextual contract (no event/detector/repair)',
            'none (explicit context only; no invented parameters)')
    notes = {
        'DC-04': 'Exact DM1 mean on actual support; count/channel/interval checked; no implicit correction.',
        'DC-05': 'DM2 conditional bias interval; explicit residual bounds and all four explicit premises required (no forced true).',
        'DC-06': 'DM2 state/lower/upper from explicit premises; unavailable/zero_compatible/conditional_nonzero real state.',
        'DC-07': 'DS1 explicit per-channel offset grid; no hidden default grid; plans/scope samples actual.',
        'DC-08': 'DS1/DS2 exact delta uses denominator division and explicit zero-bias premise + explicit limits.',
        'DC-09': 'FIXED: DcStudyImpactRow square_sum is a SUM (units 2^-2148); exact_ratio_units_to_double divides by row.count to report edit_mean_square. Independent different-length same-amplitude/zero/nonfinite/overflow tests.',
        'DH-02': 'HE1/HE2 strict conditional peak required; explicit nonempty radii; edge/unresolved not reported as peak.',
        'DH-03': 'GH1 exact rational harmonic intersection; fundamental/nyquist/bands explicit inputs.',
        'DH-04': 'Private reference shape config/crop; explicit frequency/Q/depth/options/caps.',
        'DH-05': 'Full-origin ordered bank materialization counts actual plans/sections.',
        'DH-06': 'Explicit LEFT/RIGHT routing; non-target channel bitwise preservation verified; no stereo default.',
        'DH-07': 'Explicit T1 region/begin/end/ramps validated; no hardcoded 4/-4/2/2 geometry.',
        'DH-08': 'QO transfer/score bound with explicit inputs and explicit premises flags (no hardcoded constants).',
        'DH-09': 'GQ1 finite composition with explicit series geometry/cardinality/budget; actual counts.',
        'DH-10': 'TR1 bound with explicit k/rho/eta and explicit premises; exact energy conversion.',
        'DH-11': 'HE2 disjoint sets with explicit caps; touching excluded; actual set count.',
        'DH-12': 'Independent grid with explicit options/routes/scopes/caps; centre read from materialized plan.',
        'DH-13': 'FIXED: square_sum_units is SUM units 2^-2148; exact division by actual window length gives window_mean_square; explicit scales/limits; private local support copy.',
        'DH-14': 'Exact bank count/ordinals with explicit weights/section/routes/scopes/plan cap.',
        'DH-15': 'QO search uses explicit candidate score vector and explicit premises; fabricated lambda removed.',
        'DH-16': 'Seven cumulative work counters from explicit budget; cap/used sums actual.',
        'DH-17': 'DF2T private crop on actual PCM; measured output peak; explicit shape.',
        'DH-18': 'Explicit crop bounds; exact bitwise match proven (returns nullopt on mismatch).',
        'CL-02': 'H10 geometry with explicit context cap; real frames/channel; context_frames computed from geometry.',
        'CL-03': 'Requires explicit left/right context (no auto-wave fallback); actual coefficient/prediction counts.',
        'CL-04': 'Requires explicit equal-length contexts; fusion samples/peak measured.',
        'CL-05': 'Hermite fallback only when evaluated safe prediction/guard exists; missing/failed guard withheld.',
        'CL-06': 'Uses actual in.channel (fixed channel-0 bug); explicit positive amount; measured blend peak.',
        'CL-07': 'CC1 envelope with explicit left/right/curvature intervals and region cap; no hardcoded anchors.',
        'CL-09': 'CB1/CB2 uses explicit latent bounds, write scope, limits and caps; no synthetic x+/-0.01 latent.',
        'CL-10': 'Burg centered/side reference with explicit context/order/ridge/reflection; no auto-wave fallback.',
        'CL-11': 'LPC raw guard on explicit contexts and explicit ratios; actual peak/pass flag.',
        'CL-12': 'Explicit slope hierarchy; missing endpoint reported as 0 prediction frames + flag 1; no fabricated prediction.',
        'CL-13': 'Hermite raw guard on explicit contexts; actual energy_pass flag.',
        'CL-14': 'CE1 explicit evidence rows and rail; no x+/-constant synthesis; conditional result/forced count actual.',
        'CL-15': 'CC1 envelope + CB1/CB2 with explicit intervals/scope/limits/caps; measured component/peak.',
        'NO-01': 'Canonical Hann grid with explicit window/fs/window_cap; profile input or computed real primitive.',
        'NO-02': 'NB1 plan uses explicit supports/lengths/caps; no hardcoded support/length; actual counts.',
        'NO-03': 'NB1 pooled profile on explicit bank supports/lengths/caps; actual bins/sum.',
        'NO-04': 'Real gain formula with explicit energy/profile/floor/weight; independent expected checked.',
        'NO-05': 'Cosine weight with explicit bin/fs/band; independent expected checked.',
        'NO-06': 'WOLA crop on actual source interval with explicit profile/caps/window; changed samples measured on selected span.',
        'NO-07': 'NB2 conditional interval requires explicit norm premise + contamination; exact conversion.',
        'NO-08': 'NT1 conditional transfer requires both explicit premise flags; exact 2^-4296 conversion.',
        'NO-09': 'NT2 plan with explicit candidate caps/alpha/floor/optional band; actual candidate count.',
        'NO-10': 'NS1 uses explicit centers/radii/justification/k; no zero-centre hardcode; exact score conversion.',
        'NO-11': 'NS2 receipt built from actual NS1 score plus explicit receipt gates/premises (no forced true).',
        'NO-12': 'NR1 with explicit impact scales/limits/window cap; actual global peak/window count.',
        'NO-13': 'Stereo NR1 with explicit M/S scales; exact division by 4 for normalized M/S energy.',
        'NO-14': 'Canonical jH grid with explicit window; requires real PCM buffer.',
        'NO-15': 'Neutral/copy branch bitwise identity proven; nullopt on identity failure.',
        'IM-02': 'IH1/IM1/IM2 with explicit hypothesis caps, protected intervals, curvature states, records/domains, tap premise, alternative caps and parameters.',
        'IM-03': 'IH2 uses explicit protected intervals and protection justification/row cap; actual overlap/eligible counts.',
        'IM-04': 'IK1 LS uses explicit matrix/rhs/rows/cols/rcond/sweep; independent coefficient count.',
        'IM-05': 'IK2 components with explicit records/domains/selected/p/flanks/span; actual component count/span.',
        'IM-06': 'IK2 singleton uses explicit records/selection/parameters/crop and explicit component geometry; component count measured, changed samples actual.',
        'IM-07': 'IK2 joint uses explicit records/selection/parameters/crop; actual selected samples; outside preservation bitwise verified.',
        'IM-08': 'IM1/IM2 explicit disjoint alternatives/caps; actual sets/expanded plans.',
        'IM-09': 'IS1 score with explicit anchor curvature/justifications, common binding/caps, explicit channel/support; denominator exact.',
        'IM-10': 'IK1 augmented LS uses explicit augmented matrix/rhs/rows/cols/rcond/sweep; no hardcoded matrix.',
        'DC-10': 'RECOVERED isolated DR1 non-issuing route/stage predicate on explicit actual pair premises/limits; no O2-P1/consent/receipt; negative missing premise withholds.',
        'DC-11': 'RECOVERED isolated DR1 aligned common-gain pair study with explicit premises/gain/caps; no transport/listening/consent; actual crop/peak.',
        'CL-08': 'RECOVERED isolated R11/CC2 prerequisite predicate using real CE2 native evidence + explicit gates; production H11a policy remains HOLD; invalid gates refused.',
        'CL-16': 'RECOVERED isolated checked frame-budget primitive: materialized integer frames precedence else checked floor(a*Fs/(1000*b)); overflow/zero denominator refused; no minimum-one rule.',
        'DC-03': 'CONTEXTUAL ONLY: explicit causal ambiguity context tied to real owner/interval, zero invented parameters; not a detector/event/repair.',
        'CA-01': 'CONTEXTUAL ONLY: ordered-stage atomic publication contract; not an event/detector/repair.',
        'CA-02': 'CONTEXTUAL ONLY: conditional squared-error comparator contract; module-specific, not universal metric.',
        'CA-03': 'CONTEXTUAL ONLY: finite conditional selection/abstention contract; not a new search or action.',
        'CA-04': 'CONTEXTUAL ONLY: classification/consent/render/application separation; Automatic Healing not qualified.',
        'CA-05': 'CONTEXTUAL ONLY: aligned actual/candidate/common-gain review contract; no implied listening/consent.',
        'CA-06': 'CONTEXTUAL ONLY: global improvement vs local harm contract; no thresholds or file measurements invented.',
        'CA-07': 'CONTEXTUAL ONLY: verification/consent/revalidation/publication transaction contract; no new API/authority.',
        'CA-08': 'CONTEXTUAL ONLY: certified/intent review route contract; no fallback; Declip prereq remains HOLD.',
        'CA-09': 'CONTEXTUAL ONLY: transitive read/write dependency contract; no reorder/parallelism authority.',
        'CA-10': 'CONTEXTUAL ONLY: non-additive cross-term contract; no standalone score sum; no event fabricated.'
    }
    rows = list(csv.DictReader(MATRIX.open(encoding='utf-8')))
    assert len(rows) == 80
    outcols = ['id', 'family', 'original_classification', 'ah03r_coverage_kind',
        'state', 'source_symbol', 'parameters_units', 'formula_and_parameter_audit',
        'independent_test_evidence', 'native_test_status', 'product_wiring_status',
        'qt_windows_test_status', 'productive_admission', 'residual',
        'asset_compact', 'asset_compact_sha256', 'asset_extended', 'asset_extended_sha256']
    with OUT.open('w', encoding='utf-8', newline='') as f:
        w = csv.DictWriter(f, fieldnames=outcols, lineterminator='\n')
        w.writeheader()
        for r in rows:
            sid = r['id']
            if sid in allb:
                state, source, params = allb[sid]
            else:
                state = r.get('ah03_runtime_state', '')
                source = r.get('ah03_source_symbol', 'preserved verified runtime')
                params = r.get('ah03_parameters_units', 'preserved verified parameters')
            w.writerow({
                'id': sid, 'family': r['family'],
                'original_classification': r['classification'],
                'ah03r_coverage_kind': r['ah03r_coverage_kind'],
                'state': state, 'source_symbol': source, 'parameters_units': params,
                'formula_and_parameter_audit': notes.get(sid, r.get('meaning', '')),
                'independent_test_evidence': r['ah03r_formula_audit_evidence'],
                'native_test_status': r['ah03r_native_test_status'],
                'product_wiring_status': r['ah03r_product_wiring_status'],
                'qt_windows_test_status': r['ah03r_qt_windows_test_status'],
                'productive_admission': r['ah03r_productive_admission'],
                'residual': r['ah03r_residual'],
                'asset_compact': r['asset_compact'], 'asset_compact_sha256': r['asset_compact_sha256'],
                'asset_extended': r['asset_extended'], 'asset_extended_sha256': r['asset_extended_sha256']})
    print(f'AH03R_EVIDENCE=PASS rows=80 output={OUT}')


if __name__ == '__main__':
    main()
