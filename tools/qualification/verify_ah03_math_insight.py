#!/usr/bin/env python3
"""Verify AH-03 60 native diagnostic carriers, QML binding rules and assets."""
import csv
import hashlib
import json
import re
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ARCHIVE = ROOT / 'AutoHeal_Visual_Library_v2.0_COMPLETE_RETTIFICA_1(1).zip'


def require(condition, message):
    if not condition:
        raise SystemExit('AH03_VERIFY=FAIL ' + message)


def main():
    header = (ROOT / 'app/src/internal/ah_math_insight_presentation.hpp').read_text(encoding='utf-8')
    block = header.split('inline constexpr std::array<DiagnosticBinding, 60> kDiagnosticBindings{{')[1].split('}};')[0]
    entries = re.findall(
        r'\{"([A-Z]{2}-\d{2})", InsightState::(\w+), "([^"]*)",\s*'
        r'\{\{((?:\{"[^"]*", ParameterUnit::\w+\},?\s*)+)\}\}, (\d+)\}',
        block, re.S)
    require(len(entries) == 60, '60 diagnostic bindings')
    ids = [e[0] for e in entries]
    require(len(set(ids)) == 60, '60 unique diagnostic IDs')
    unitmap = {'normalized_fs': 'FS', 'hertz': 'Hz', 'fs2_per_hz': 'FS^2/Hz',
               'frames': 'frames', 'dimensionless': '1', 'percent': '%',
               'bits': 'bits', 'decibel': 'dB', 'energy': '2^-2148',
               'count': 'count', 'flag': 'flag'}
    qml = (ROOT / 'ui/qml/MathInsightTape.qml').read_text(encoding='utf-8')
    cmake = (ROOT / 'ui/CMakeLists.txt').read_text(encoding='utf-8')
    matrix = list(csv.DictReader((ROOT / 'docs/architecture/AH02_MATH_INSIGHT_MATRIX_20261222.csv').open(encoding='utf-8')))
    require(len(matrix) == 80 and len({r['id'] for r in matrix}) == 80, 'matrix 80 unique')
    by_id = {r['id']: r for r in matrix}
    with zipfile.ZipFile(ARCHIVE) as z:
        manifest = json.loads(z.read('manifest.json'))
        man = {e['key']: e for e in manifest['entries']}
        for sid, state, source, params, cnt in entries:
            ps = re.findall(r'\{"([^"]*)", ParameterUnit::(\w+)\}', params)[:int(cnt)]
            require(by_id[sid]['classification'] == 'IMPLEMENTABLE', sid + ' classification')
            require(by_id[sid]['ah03_implementation_status'] == 'IMPLEMENTED_NATIVE_DIAGNOSTIC', sid + ' matrix implementation')
            require(by_id[sid]['ah03_native_test_status'] == 'PASS_NATIVE', sid + ' matrix test')
            require('NOT_RUN' in by_id[sid]['ah03_qt_windows_integration_status'], sid + ' Qt NOT_RUN')
            require('NOT_ADMITTED' in by_id[sid]['ah03_productive_admission'], sid + ' no admission')
            require(by_id[sid]['ah03_runtime_state'] == state, sid + ' matrix state')
            require(by_id[sid]['ah03_source_symbol'] == source, sid + ' matrix source')
            params_js = ', '.join(f'"{n}": "{unitmap[u]}"' for n, u in ps)
            require(f'"{sid}": {{ state: "{state}", params: {{{params_js}}} }}' in qml,
                    sid + ' QML schemaRules exact')
            for size in ('413x168', '511x326'):
                rel = f'ui/resources/autoheal/v2/{sid}_{size}.svg'; cmake_rel = f'resources/autoheal/v2/{sid}_{size}.svg'
                require(cmake_rel in cmake, sid + size + ' qrc registered')
                data = (ROOT / rel).read_bytes()
                entry = man[sid]['assets'][size]
                require(hashlib.sha256(data).hexdigest() == entry['static_sha256'],
                        sid + size + ' asset SHA')
                require(data == z.read(entry['static']), sid + size + ' byte-identical archive')
    for token in ('diagnostic_hypothesis', 'diagnostic_simulation', 'schemaRules',
                  'DIAGNOSTIC HYPOTHESIS', 'DIAGNOSTIC SIMULATION', 'assetFor(schema)',
                  'schemaRules[schema] !== undefined'):
        require(token in qml, 'QML token ' + token)
    editor = (ROOT / 'ui/qml/AutoHealEditor.qml').read_text(encoding='utf-8')
    for token in ('diagnosticModel', 'validDiagnosticProjection', 'diagnosticInsightProjection'):
        require(token in editor, 'AutoHealEditor token ' + token)
    vm = (ROOT / 'app/src/rp_math_insight_diagnostic_view_model.hpp').read_text(encoding='utf-8')
    for token in ('diagnosticCatalog', 'selectSchema', 'bindOwner', 'beginWorker',
                  'publishSnapshot', 'invalidateProject', 'revoke', 'cancel'):
        require(token in vm, 'ViewModel token ' + token)
    require('QThread::currentThread() == thread()' in vm, 'ViewModel owner-thread guard')
    require((ROOT / 'app/src/internal/ah_math_insight_diagnostic_runner.hpp').exists(),
            'off-UI runner header')
    test = (ROOT / 'tests/unit/app/test_ah_math_insight_diagnostic.cpp').read_text(encoding='utf-8')
    for token in ('missing_parameters', 'parameter_unit_mismatch', 'invalid_parameter',
                  'invalid_channel', 'invalid_interval', 'invalid_owner',
                  'applied_requires_committed_receipt', 'revoked', 'stale not live',
                  'AH03R_DIAGNOSTIC_TESTS=PASS'):
        require(token in test, 'diagnostic test token ' + token)
    counts = {}
    for r in matrix:
        key = (r['ah03_implementation_status'], r['ah03_native_test_status'],
               r['ah03_qt_windows_integration_status'], r['ah03_productive_admission'])
        counts[key] = counts.get(key, 0) + 1
    require(sum(v for k, v in counts.items() if k[0] == 'IMPLEMENTED_NATIVE_DIAGNOSTIC') == 60,
            '60 matrix diagnostic implementations')
    print('AH03_VERIFY=PASS schemas=80 diagnostic_bindings=60 assets=120 '
          'matrix_rows=80 qt_windows=NOT_RUN')


if __name__ == '__main__':
    main()
