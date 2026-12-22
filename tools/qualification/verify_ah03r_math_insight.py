#!/usr/bin/env python3
"""Verify AH-03R 80-schema coverage, 60+4+11 carriers, QML/Product wiring and assets."""
import csv
import hashlib
import json
import re
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ARCHIVE = ROOT / 'AutoHeal_Visual_Library_v2.0_COMPLETE_RETTIFICA_1(1).zip'
UNIT = {'normalized_fs': 'FS', 'hertz': 'Hz', 'fs2_per_hz': 'FS^2/Hz',
        'frames': 'frames', 'dimensionless': '1', 'percent': '%',
        'bits': 'bits', 'decibel': 'dB', 'energy': '2^-2148',
        'count': 'count', 'flag': 'flag'}


def require(condition, message):
    if not condition:
        raise SystemExit('AH03R_VERIFY=FAIL ' + message)


def parse_bindings(text, name, count):
    marker = f'inline constexpr std::array<DiagnosticBinding, {count}> {name}{{{{'
    block = text.split(marker)[1].split('}};')[0]
    entries = re.findall(
        r'\{"([A-Z]{2}-\d{2})", InsightState::(\w+), "([^"]*)",\s*'
        r'\{\{((?:\{"[^"]*", ParameterUnit::\w+\},?\s*)+)\}\}, (\d+)\}', block, re.S)
    require(len(entries) == count, f'{name} entries {count}')
    out = []
    for sid, state, source, params, cnt in entries:
        ps = re.findall(r'\{"([^"]*)", ParameterUnit::(\w+)\}', params)[:int(cnt)]
        out.append((sid, state, source, ps))
    return out


def main():
    presentation = (ROOT / 'app/src/internal/ah_math_insight_presentation.hpp').read_text(encoding='utf-8')
    diag = parse_bindings(presentation, 'kDiagnosticBindings', 60)
    rec = parse_bindings(presentation, 'kRecoveryDiagnosticBindings', 4)
    ctx_ids = [x.strip('"') for x in re.findall(r'"(?:DC-03|CA-\d{2})"',
        presentation.split('kContextualBindingIds{{')[1].split('}};')[0])]
    require(len(ctx_ids) == 11 and len(set(ctx_ids)) == 11, '11 contextual bindings')
    qml = (ROOT / 'ui/qml/MathInsightTape.qml').read_text(encoding='utf-8')
    cmake = (ROOT / 'ui/CMakeLists.txt').read_text(encoding='utf-8')
    matrix = list(csv.DictReader((ROOT / 'docs/architecture/AH02_MATH_INSIGHT_MATRIX_20261222.csv').open(encoding='utf-8')))
    require(len(matrix) == 80 and len({r['id'] for r in matrix}) == 80, 'matrix 80 unique')
    by_id = {r['id']: r for r in matrix}
    counts = {}
    for r in matrix:
        counts[r['classification']] = counts.get(r['classification'], 0) + 1
    require(counts == {'VERIFIED': 5, 'IMPLEMENTABLE': 60, 'BLOCKED': 4, 'NOT_APPLICABLE': 11},
            'original classification counts preserved')
    for r in matrix:
        for col in ('ah03r_coverage_kind', 'ah03r_implementation_status',
                    'ah03r_native_test_status', 'ah03r_formula_audit_evidence',
                    'ah03r_product_wiring_status', 'ah03r_qt_windows_test_status',
                    'ah03r_productive_admission', 'ah03r_asset_status', 'ah03r_residual'):
            require(r.get(col, '').strip() != '', r['id'] + ' empty ' + col)
        require('NOT_RUN' in r['ah03r_qt_windows_test_status'], r['id'] + ' Qt tests not falsely PASS')
        require('ADMITTED' not in r['ah03r_productive_admission'].replace('NOT_ADMITTED', ''),
                r['id'] + ' no productive admission claimed')
    with zipfile.ZipFile(ARCHIVE) as z:
        manifest = json.loads(z.read('manifest.json'))
        man = {e['key']: e for e in manifest['entries']}
        def check_asset(sid):
            for size in ('413x168', '511x326'):
                rel = f'ui/resources/autoheal/v2/{sid}_{size}.svg'
                cmake_rel = f'resources/autoheal/v2/{sid}_{size}.svg'
                require(cmake_rel in cmake, sid + size + ' qrc registered')
                data = (ROOT / rel).read_bytes()
                entry = man[sid]['assets'][size]
                require(hashlib.sha256(data).hexdigest() == entry['static_sha256'],
                        sid + size + ' asset SHA')
                require(data == z.read(entry['static']), sid + size + ' byte-identical archive')
        for sid, state, source, params in diag:
            r = by_id[sid]
            require(r['classification'] == 'IMPLEMENTABLE', sid + ' classification')
            require(r['ah03_implementation_status'] == 'IMPLEMENTED_NATIVE_DIAGNOSTIC', sid + ' AH03 impl')
            require(r['ah03_native_test_status'] == 'PASS_NATIVE', sid + ' AH03 native')
            require(r['ah03_runtime_state'] == state, sid + ' state')
            require(r['ah03_source_symbol'] == source, sid + ' source')
            params_js = ', '.join(f'"{n}": "{UNIT[u]}"' for n, u in params)
            require(f'"{sid}": {{ state: "{state}", params: {{{params_js}}} }}' in qml,
                    sid + ' QML schemaRules exact')
            require(r['ah03r_coverage_kind'] == 'native_diagnostic', sid + ' ah03r kind')
            check_asset(sid)
        for sid, state, source, params in rec:
            r = by_id[sid]
            require(r['classification'] == 'BLOCKED', sid + ' recovery classification preserved')
            require(r['ah03r_coverage_kind'] == 'isolated_recovery_diagnostic', sid + ' recovery kind')
            require(r['ah03_implementation_status'] == 'RECOVERED_ISOLATED_DIAGNOSTIC', sid + ' recovery impl')
            require(r['ah03_runtime_state'] == state, sid + ' recovery matrix state')
            require(r['ah03_source_symbol'] == source, sid + ' recovery matrix source')
            params_js = ', '.join(f'"{n}": "{UNIT[u]}"' for n, u in params)
            require(f'"{sid}": {{ state: "{state}", params: {{{params_js}}} }}' in qml,
                    sid + ' recovery QML schemaRules exact')
            check_asset(sid)
        for sid in ctx_ids:
            r = by_id[sid]
            require(r['classification'] == 'NOT_APPLICABLE', sid + ' context classification preserved')
            require(r['ah03r_coverage_kind'] == 'contextual_only', sid + ' context kind')
            require(r['ah03_implementation_status'] == 'CONTEXTUAL_ONLY_CARRIER', sid + ' context impl')
            require(r['ah03_runtime_state'] == 'contextual', sid + ' context state')
            require(r['ah03_source_symbol'] == 'AH-03R explicit contextual contract (no event/detector/repair)',
                    sid + ' context source')
            require(f'"{sid}": {{ state: "contextual", params: {{}} }}' in qml,
                    sid + ' contextual QML schemaRules exact')
            check_asset(sid)
        for sid in ('CL-01', 'IM-01'):
            check_asset(sid)
    # Product wiring and real-path tests exist at source/static level.
    vm = (ROOT / 'app/src/rp_math_insight_diagnostic_view_model.hpp').read_text(encoding='utf-8')
    for token in ('diagnosticCatalog', 'selectSchema', 'bindOwner', 'beginWorker',
                  'publishSnapshot', 'invalidateProject', 'revoke', 'cancel',
                  'set_product_source', 'runSelected', 'refreshOwner', 'completeProduct',
                  'ProductDiagnosticCapture', 'build_product_diagnostic',
                  'kRecoveryDiagnosticBindings', 'kContextualBindingIds'):
        require(token in vm, 'ViewModel token ' + token)
    main = (ROOT / 'app/src/main.cpp').read_text(encoding='utf-8')
    for token in ('rpMathInsightDiagnosticViewModel', 'set_product_source',
                  'raw_source_snapshot', 'capture_raw_dc_product_request',
                  'refreshOwner', 'rpMathInsightOwnerTimer'):
        require(token in main, 'main Product wiring token ' + token)
    main_qml = (ROOT / 'ui/qml/Main.qml').read_text(encoding='utf-8')
    for token in ('appRpMathInsightDiagnostic', 'diagnosticModel: root.appRpMathInsightDiagnostic'):
        require(token in main_qml, 'Main.qml wiring token ' + token)
    editor = (ROOT / 'ui/qml/AutoHealEditor.qml').read_text(encoding='utf-8')
    for token in ('diagnosticSchemaIds', 'autoHealDiagnosticSchemaSelector',
                  'autoHealDiagnosticRun', 'runSelected()', 'validDiagnosticProjection',
                  'map.state !== "contextual"'):
        require(token in editor, 'AutoHealEditor wiring token ' + token)
    for token in ('CONTEXT · NOT AN EVENT', 'contextual', 'DC-10', 'DC-11', 'CL-08', 'CL-16', 'CA-10'):
        require(token in qml, 'MathInsightTape token ' + token)
    product = (ROOT / 'app/src/internal/ah_math_insight_diagnostic_product.hpp').read_text(encoding='utf-8')
    for token in ('ProductDiagnosticCapture', 'build_product_diagnostic',
                  'Diagnostic cancelled', 'explicit study premises', 'ProductDiagnosticCompletionQueue'):
        require(token in product, 'Product header token ' + token)
    recovery = (ROOT / 'app/src/internal/ah_math_insight_diagnostic_recovery.hpp').read_text(encoding='utf-8')
    for token in ('make_dc10_diagnostic', 'make_dc11_diagnostic', 'make_cl08_diagnostic',
                  'make_cl16_diagnostic', 'declip_frame_budget_reference', 'make_contextual_diagnostic'):
        require(token in recovery, 'recovery header token ' + token)
    test = (ROOT / 'tests/unit/app/test_ah_math_insight_diagnostic.cpp').read_text(encoding='utf-8')
    for token in ('independent_expected_checks', 'dc09_and_dh13_independent_contracts',
                  'recovery_and_context_contracts', 'all 80 schemas have an explicit carrier',
                  'AH03R_DIAGNOSTIC_TESTS=PASS', 'DC-09 mean square independent of length',
                  'DH-13 mean square divided by actual window length'):
        require(token in test, 'native diagnostic audit token ' + token)
    product_test = (ROOT / 'tests/unit/app/test_ah_math_insight_product_path.cpp').read_text(encoding='utf-8')
    for token in ('ProductDiagnosticJob', 'build_product_diagnostic', 'Product DC-04 real snapshot', 'AH03R_PRODUCT_PATH_TESTS=PASS'):
        require(token in product_test, 'product path test token ' + token)
    qt_test = (ROOT / 'tests/integration/app/test_ah03r_math_insight_product_wiring.cpp').read_text(encoding='utf-8')
    for token in ('RpMathInsightDiagnosticViewModel', 'QTEST_MAIN', 'runSelected', 'refreshOwner'):
        require(token in qt_test, 'Qt product wiring test token ' + token)
    tests_cmake = (ROOT / 'tests/CMakeLists.txt').read_text(encoding='utf-8')
    for token in ('rgsml_ah03r_math_insight_product_path_tests',
                  'rgsml_ah03r_math_insight_product_tests'):
        require(token in tests_cmake, 'CMake target ' + token)
    evidence = list(csv.DictReader((ROOT / 'docs/architecture/AH03R_80_CARRIER_EVIDENCE_20261222.csv').open(encoding='utf-8')))
    require(len(evidence) == 80 and len({r['id'] for r in evidence}) == 80, 'evidence 80 rows')
    for r in evidence:
        require(r['formula_and_parameter_audit'].strip() != '' and
                r['independent_test_evidence'].strip() != '', r['id'] + ' evidence detail')
    print('AH03R_VERIFY=PASS schemas=80 diagnostic=60 recovery=4 contextual=11 '
          'assets=154 qml_rules=75 product_wiring=STATIC_AUDIT qt_windows=NOT_RUN')


if __name__ == '__main__':
    main()
