#!/usr/bin/env python3
"""Verify AH-02 80-schema inventory against the immutable v2 archive and source."""
import argparse
import csv
import hashlib
import json
import re
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from import_ah_visual_v2 import verify, require  # noqa: E402

EXPECTED_COUNTS = {
    'VERIFIED': 5, 'IMPLEMENTABLE': 60, 'BLOCKED': 4, 'NOT_APPLICABLE': 11,
}
REQUIRED_NONEMPTY = [
    'id','family','module','phase','meaning','limit','detector','native_operation',
    'observation_repair_state','parameter_source_file_symbol','selection_conditions',
    'asset_compact','asset_compact_sha256','asset_extended','asset_extended_sha256',
    'classification','rationale','schema_test','seven_module_scope','runtime_availability',
    'runtime_source_file_symbol','runtime_parameters_units','runtime_state','runtime_asset',
    'runtime_test','residual_impediment_category_and_prerequisite',
]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument('--archive', type=Path)
    args = parser.parse_args()
    root = args.root
    archive = args.archive or root / 'AutoHeal_Visual_Library_v2.0_COMPLETE_RETTIFICA_1(1).zip'
    receipt = verify(archive)
    require(receipt['diagram_ids'] == 80 and receipt['verified_svg'] == 400,
            'archive verification counts')
    catalog = json.loads(__import__('zipfile').ZipFile(archive).read('originals/catalog.json'))
    manifest = json.loads(__import__('zipfile').ZipFile(archive).read('manifest.json'))
    cat_ids = {e['key'] for e in catalog['entries']}
    man = {e['key']: e for e in manifest['entries']}
    require(len(cat_ids) == 80, 'catalog 80')
    matrix = root / 'docs/architecture/AH02_MATH_INSIGHT_MATRIX_20261222.csv'
    with matrix.open(encoding='utf-8') as f:
        rows = list(csv.DictReader(f))
    require(len(rows) == 80, 'matrix 80 rows')
    ids = [r['id'] for r in rows]
    require(len(set(ids)) == 80 and set(ids) == cat_ids, 'matrix unique/exact archive IDs')
    counts = {}
    for row in rows:
        require(row['classification'] in EXPECTED_COUNTS, row['id'] + ' classification')
        counts[row['classification']] = counts.get(row['classification'], 0) + 1
        for column in REQUIRED_NONEMPTY:
            require(row.get(column, '').strip() != '', f"{row['id']} empty {column}")
        entry = man[row['id']]
        require(row['asset_compact'] == entry['assets']['413x168']['static'], row['id'] + ' compact asset')
        require(row['asset_extended'] == entry['assets']['511x326']['static'], row['id'] + ' extended asset')
        require(row['asset_compact_sha256'] == entry['assets']['413x168']['static_sha256'],
                row['id'] + ' compact sha')
        require(row['asset_extended_sha256'] == entry['assets']['511x326']['static_sha256'],
                row['id'] + ' extended sha')
    require(counts == EXPECTED_COUNTS, f'classification counts {counts}')
    header = (root / 'app/src/internal/ah_math_insight_registry.hpp').read_text(encoding='utf-8')
    header_ids = re.findall(r'^\s*\{"((?:DC|DH|CL|NO|IM|CA)-\d{2})",', header, re.M)
    require(len(header_ids) == 80 and len(set(header_ids)) == 80 and set(header_ids) == cat_ids,
            'registry header exact 80 IDs')
    for cls, enum in (('VERIFIED', 'SchemaClassification::verified'),
                      ('IMPLEMENTABLE', 'SchemaClassification::implementable'),
                      ('BLOCKED', 'SchemaClassification::blocked'),
                      ('NOT_APPLICABLE', 'SchemaClassification::not_applicable')):
        require(header.count(enum) == EXPECTED_COUNTS[cls] + 1,  # + enum switch/declaration uses
                f'header count {cls}')
    tape = (root / 'ui/qml/MathInsightTape.qml').read_text(encoding='utf-8')
    for token in ('autoHealMathInsightMeta', 'autoHealMathInsightStateBadge',
                  'autoHealMathInsightParameters', 'projectionParametersValid',
                  'invalid native parameter', 'No measured value', 'clip: true',
                  'nativeRequired', 'projectionSeen', 'projectionProblem',
                  'validOwnerKey', 'isPositiveDecimal', 'STALE · WITHHELD',
                  'REVOKED · WITHHELD', 'DC-02', 'CL-01', 'IM-01',
                  'Layout.preferredHeight: visible ? 18 : 0'):
        require(token in tape, 'MathInsightTape token ' + token)
    highlight = (root / 'ui/qml/AutoHealOverviewHighlight.qml').read_text(encoding='utf-8')
    for token in ('extendedSpan', 'autoHealOverviewAffectedRegion',
                  'autoHealOverviewBoundaryStart', 'autoHealOverviewBoundaryEnd', 'showInteriorFill'):
        require(token in highlight, 'OverviewHighlight token ' + token)
    editor = (root / 'ui/qml/AutoHealEditor.qml').read_text(encoding='utf-8')
    for token in ('activeInsightProjection', 'projection: editor.activeInsightProjection',
                  'nativeRequired: editor.hasNativeModels', 'validNativeObservation',
                  'validAppliedDcProjection', 'appliedDcSummary',
                  'autoHealOfflineInsightAsset'):
        require(token in editor, 'AutoHealEditor token ' + token)
    ribbon = (root / 'ui/qml/AutoHealEventRibbon.qml').read_text(encoding='utf-8')
    for token in ('schemaId==="DC-02"', 'nativeDcSnapshot.state==="applied"',
                  'nativeDcSnapshot.repairApplied===true', 'validNativeDcParameters',
                  'validOwnerValue'):
        require(token in ribbon, 'AutoHealEventRibbon token ' + token)
    # Runtime observation projection adapters and DC-02 summary identity.
    presentation = (root / 'app/src/internal/ah_math_insight_presentation.hpp').read_text(encoding='utf-8')
    for token in ('make_declip_plateau_observation', 'make_impulse_curvature_observation',
                  'ShapePlateauObservationInput', 'ShapeCurvatureObservationInput',
                  'RpRawShapeObservation::equal_runs', 'RpRawShapeObservation::curvature_peaks',
                  'out.diagram_asset = snapshot.schema_id'):
        require(token in presentation, 'presentation token ' + token)
    for source in ('app/src/rp_offline_scan_view_model.hpp',
                   'app/src/internal/rp_dc_applied_review_projection.hpp',
                   'app/src/internal/rp_offline_diagnostic_scan.hpp'):
        text = (root / source).read_text(encoding='utf-8')
        if source.endswith('rp_offline_scan_view_model.hpp'):
            for token in ('row_insight_projection', 'insightSchemaId', 'insightProjection', 'insightAsset'):
                require(token in text, source + ' token ' + token)
        if source.endswith('rp_dc_applied_review_projection.hpp'):
            for token in ('insight_snapshot', 'DC-02', 'committedRepair'):
                require(token in text, source + ' token ' + token)
        if source.endswith('rp_offline_diagnostic_scan.hpp'):
            require('observation_request()' in text, source + ' observation_request')
    # Saved v2 reference plates for CL-01/IM-01 must be byte-identical archive members.
    import zipfile
    with zipfile.ZipFile(archive) as z:
        for key, size in (('CL-01','413x168'),('CL-01','511x326'),('IM-01','413x168'),('IM-01','511x326')):
            entry = man[key]['assets'][size]
            saved = root / 'ui/resources/autoheal/v2' / f'{key}_{size}.svg'
            require(saved.exists() and saved.read_bytes() == z.read(entry['static']),
                    f'{key}_{size} immutable runtime reference asset')
            require(hashlib.sha256(saved.read_bytes()).hexdigest() == entry['static_sha256'],
                    f'{key}_{size} asset sha')
    cmake_ui = (root / 'ui/CMakeLists.txt').read_text(encoding='utf-8')
    for token in ('CL-01_413x168.svg', 'CL-01_511x326.svg', 'IM-01_413x168.svg',
                  'IM-01_511x326.svg', 'rgsml_ah_v2_insight'):
        require(token in cmake_ui, 'ui/CMakeLists.txt token ' + token)
    # Verify the pure C++ test source includes required boundary/negative cases.
    test = (root / 'tests/unit/app/test_ah_math_insight_registry.cpp').read_text(encoding='utf-8')
    for token in ('inventory_and_classification', 'dc01_observation_association',
                  'dh01_observation_association', 'dc02_applied_association',
                  'shape_observation_associations', 'blocked_mappings_rejected',
                  'stage_mapping_and_selection', 'projection_review_distinction',
                  'summary_has_no_fake_data'):
        require(token in test, 'registry test token ' + token)
    print('AH02_VERIFY=PASS schemas=80 uniques=80 '
          f"verified={counts['VERIFIED']} implementable={counts['IMPLEMENTABLE']} "
          f"blocked={counts['BLOCKED']} not_applicable={counts['NOT_APPLICABLE']} "
          f"archive_sha256={receipt['archive_sha256']}")


if __name__ == '__main__':
    main()
