#!/usr/bin/env python3
"""Verify AH-03R-GFX dynamic Math Insight v2.0 catalog, renderer and wiring.

Checks all 80 schemas / 160 reference variants / 640 derived layers against the
immutable corrected archive, deterministic catalog generation, palette, Glow B,
dynamic renderer tokens, shell/ribbon/tape wiring, typed native projection and
CI714 coverage output. No Qt/MSVC/QML runtime is claimed here.
"""
import argparse
import collections
import csv
import hashlib
import json
import re
import sys
import zipfile
from pathlib import Path
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).resolve().parent))
from import_ah_visual_v2 import verify, require  # noqa: E402
from generate_ah_v2_scene_catalog import build_catalog, render_js, GLOW  # noqa: E402

SHAPES = {'rect', 'line', 'circle', 'polyline', 'polygon', 'path', 'text'}
ALLOWED_COLORS = {
    '#67CFFF', '#FFB54D', '#66E5AD', '#FF657C', '#B49BFA', '#8194A8',
    '#E5EDF5', '#354653', '#17232D', '#14232E', '#A3B4C4', '#0C131B',
    '#E47E79',
}
REQUIRED_TOKENS = {
    'ui/qml/AutoHealV2Scene.qml': (
        'import "AutoHealV2SceneData.js" as SceneData', 'Canvas {',
        'autoHealV2Under', 'autoHealV2Weak', 'autoHealV2GlowB', 'autoHealV2Over',
        'effectiveGlowOpacity', 'reducedMotion ? 0.12',
        'bezierCurveTo', 'quadraticCurveTo', 'fillText', 'paintLayer',
        'weakVisible', 'glowBVisible', 'verifyScene',
    ),
    'ui/qml/AutoHealDiagram.qml': (
        'SceneData.has', 'AutoHealV2Scene', 'v2Scene', 'glowOpacity',
        'reducedMotion', 'diagramState', 'codeText', '#17232D', '#0C131B',
    ),
    'ui/qml/MathInsightTape.qml': (
        'AutoHealV2SceneData.js', 'dynamicV2Schema', 'AutoHealDiagram',
        'dynamicActive', 'reducedMotion', 'primaryOnScreen', 'dynamicTitle',
        'autoHealMathInsightDiagram',
    ),
    'ui/qml/AutoHealEventRibbon.qml': (
        'AutoHealDiagram', 't*t*t', 't<=0.35', 'duration: 350',
        'expelConfirmed', 'restoreConfirmed', 'diagramState',
    ),
    'ui/qml/AutoHealEditor.qml': (
        'AutoHealV2SceneData.js', 'diagnosticProjectionLive',
        'dynamicActive: editor.diagnosticProjectionLive', 'autoHealOfflineInsightAsset',
        'AutoHealDiagram',
    ),
    'ui/qml/Main.qml': (
        'appRpMathInsightDiagnostic && appRpMathInsightDiagnostic.busy',
        'autoHealBreathing',
    ),
    'app/src/rp_math_insight_diagnostic_view_model.hpp': (
        'diagnosticProjection', 'diagnostic_projection', 'beginProjectionObservation',
        'completeProjectionObservation', 'observation_started',
        'observation_significant', 'observation_discarded', 'projection_.ingest',
        'projection_.visible', 'projection_.trace',
    ),
    'tools/qualification/generate_ah_v2_scene_catalog.py': (
        'from prepare_ah_v2_layers import layers', 'for name in (\'under\', \'weak\', \'glowB\', \'over\')',
        'GLOW', 'reference_svg_untouched',
    ),
}
FORBIDDEN_DYNAMIC_V2 = (
    'Image.PreserveAspectFit',
)


def color_counts(root):
    counts = collections.Counter()
    for element in root.iter():
        for key in ('fill', 'stroke'):
            value = element.get(key)
            if value and value != 'none':
                counts[value.upper()] += 1
    return counts


def shape_count(root):
    return sum(1 for element in root.iter()
               if element.tag.split('}')[-1] in SHAPES)


def verify_catalog(root, archive, receipt):
    js_path = root / 'ui/qml/AutoHealV2SceneData.js'
    require(js_path.exists(), 'dynamic scene catalog missing')
    js_text = js_path.read_text(encoding='utf-8')
    catalog = build_catalog(archive)
    require(js_text == render_js(catalog), 'catalog is not deterministic from verified layers')
    require(catalog['archive_sha256'] == receipt['archive_sha256'], 'catalog archive SHA')
    require(catalog['manifest_sha256'] == receipt['manifest_sha256'], 'catalog manifest SHA')
    require(catalog['diagram_ids'] == 80 and catalog['derived_layers'] == 640,
            'catalog 80/640')
    require(len(catalog['schemas']) == 80, 'catalog 80 schemas')
    ids = set(catalog['schemas'])
    manifest_ids = set()
    with zipfile.ZipFile(archive) as z:
        manifest = json.loads(z.read('manifest.json'))
        manifest_ids = {entry['key'] for entry in manifest['entries']}
        require(ids == manifest_ids, 'catalog schema IDs')
        for key, schema in catalog['schemas'].items():
            require(schema['title'] and schema['code'], key + ' metadata')
            require(schema['native_event_mapping'] == 'unverified; no authority implied',
                    key + ' mapping authority')
            require(set(schema['variants']) == {'413x168', '511x326'}, key + ' variants')
            for size, variant in schema['variants'].items():
                entry = next(e for e in manifest['entries'] if e['key'] == key)
                asset = entry['assets'][size]
                plate = z.read(asset['static'])
                overlay = z.read(asset['focus_overlay'])
                root_static = ET.fromstring(plate)
                body = [g for g in root_static if g.get('data-body') == 'true'][0]
                root_overlay = ET.fromstring(overlay)
                focus = [g for g in root_overlay if g.get('data-focus') == 'true'][0]
                direct_shapes = shape_count(body) + shape_count(focus)
                catalog_shapes = sum(variant['layerCounts'].values())
                require(direct_shapes == catalog_shapes, key + size + ' shape count')
                direct_colors = color_counts(body) + color_counts(focus)
                catalog_colors = collections.Counter()
                for layer in variant['layers'].values():
                    for element in layer:
                        for attr in ('f', 's'):
                            if attr in element and element[attr] != 'none':
                                catalog_colors[element[attr].upper()] += 1
                require(direct_colors == catalog_colors, key + size + ' palette counts')
                require(set(catalog_colors) <= ALLOWED_COLORS,
                        key + size + ' unexpected palette')
                weak = variant['layers']['weak']
                glow = variant['layers']['glowB']
                require(len(weak) == 2 and
                        [(e['sw'], e['o']) for e in weak] ==
                        [(9, 0.055), (5, 0.13)], key + size + ' weak glow')
                require(len(glow) == 6 and
                        [(e['sw'], e['o']) for e in glow] == GLOW,
                        key + size + ' Glow B')
                require(all(e['t'] != 'x' for e in glow), key + size + ' Glow B shapes')
                require(variant['body'] == [10, 40, int(size.split('x')[0]) - 20,
                                             int(size.split('x')[1]) - 50],
                        key + size + ' body geometry')
                require(variant['layerCounts']['weak'] > 0
                        and variant['layerCounts']['glowB'] == 6
                        and variant['layerCounts']['under'] + variant['layerCounts']['over'] > 0,
                        key + size + ' derived layers populated')
    return catalog


def verify_existing_assets(root, archive):
    saved = sorted((root / 'ui/resources/autoheal/v2').glob('*.svg'))
    require(len(saved) == 154, '154 existing v2 reference SVGs preserved')
    with zipfile.ZipFile(archive) as z:
        manifest = json.loads(z.read('manifest.json'))
        by_name = {}
        for entry in manifest['entries']:
            for size, asset in entry['assets'].items():
                by_name[f'{entry["key"]}_{size}.svg'] = z.read(asset['static'])
        for path in saved:
            require(path.name in by_name, path.name + ' archive membership')
            require(path.read_bytes() == by_name[path.name],
                    path.name + ' byte-identical archive preserved')


def verify_wiring(root):
    for relative, tokens in REQUIRED_TOKENS.items():
        text = (root / relative).read_text(encoding='utf-8')
        for token in tokens:
            require(token in text, f'{relative} missing {token}')
    scene = (root / 'ui/qml/AutoHealV2Scene.qml').read_text(encoding='utf-8')
    for forbidden in FORBIDDEN_DYNAMIC_V2:
        require(forbidden not in scene, 'dynamic renderer must not use ' + forbidden)
    require('<Image' not in scene, 'dynamic renderer must be vector Canvas')
    tape = (root / 'ui/qml/MathInsightTape.qml').read_text(encoding='utf-8')
    dynamic_block = tape.split('id: dynamicDiagram', 1)[1].split('reviewEligible: false', 1)[0]
    require('AutoHealDiagram' in tape.split('id: dynamicDiagram', 1)[0],
            'MathInsightTape dynamic scene shell')
    require('AutoHealV2Scene' not in dynamic_block, 'shell owns dynamic scene')
    require('AutoHealDiagram' in tape.split('dynamicV2Schema', 1)[1].split('id: dynamicDiagram', 1)[0],
            'dynamic schema path selects AutoHealDiagram')
    cmake_ui = (root / 'ui/CMakeLists.txt').read_text(encoding='utf-8')
    require('qml/AutoHealV2Scene.qml' in cmake_ui, 'AutoHealV2Scene QML registration')
    require('qml/AutoHealV2SceneData.js' in cmake_ui, 'AutoHealV2SceneData JS registration')
    require('qml/AutoHealV2Scene.qml' in cmake_ui.split('qml/AutoHealV2SceneData.js')[0],
            'scene QML order')
    dc02_cmake = (root / 'cmake/RgsmlAhDc02Assets.cmake').read_text(encoding='utf-8')
    for token in ('5c447a8f1cef23e3e22804cf263aa17d037aea85627990c5cc1667a41a41e4a6',
                  'DC-02_413x168.svg', 'DC-02_511x326.svg', 'rgsml_prepare_ah_dc02_assets'):
        require(token in dc02_cmake, 'RgsmlAhDc02Assets token ' + token)
    vm = (root / 'app/src/rp_math_insight_diagnostic_view_model.hpp').read_text(encoding='utf-8')
    require('Stage::observation_started' in vm and
            'Stage::observation_significant' in vm and
            'Stage::observation_discarded' in vm, 'real observation stages')
    projection_block = vm.split('void beginProjectionObservation', 1)[1] \
        .split('void discardProjectionInstance', 1)[0]
    require('Stage::observation_started' in projection_block
            and 'Stage::observation_significant' in projection_block
            and 'Stage::observation_discarded' in projection_block,
            'typed projection observations')
    require('Stage::intervention_applied' not in projection_block
            and 'Stage::candidate_started' not in projection_block
            and 'Stage::review_veto_committed' not in projection_block,
            'no fabricated intervention event')
    require('prepare_ah_v2_layers.py' in (root / 'tools/qualification/generate_ah_v2_scene_catalog.py')
            .read_text(encoding='utf-8'), 'layer pipeline recovered')
    architecture = (root / 'docs/architecture/AH03R_GFX_MATH_INSIGHT_V2_20261222.md')
    require(architecture.exists(), 'GFX architecture document missing')
    checklist = (root / 'docs/architecture/QT_WINDOWS_CHECKLIST_CI714_AH03R_GFX_20261222.md')
    require(checklist.exists(), 'CI714 GFX checklist missing')
    checklist_text = checklist.read_text(encoding='utf-8')
    for token in ('AutoHealV2Scene.qml', 'autoHealV2DynamicSceneCoversAll80SchemasAndRealEvents',
                  'diagnosticProjection', 'NOT_RUN', 'Swipe C 350 ms', '640 layer'):
        require(token in checklist_text, 'CI714 checklist token ' + token)


def coverage_rows(catalog):
    rows = []
    for key in sorted(catalog['schemas']):
        schema = catalog['schemas'][key]
        compact = schema['variants']['413x168']
        extended = schema['variants']['511x326']
        focus_color = compact['layers']['glowB'][0]['s']
        rows.append({
            'id': key,
            'family': schema['family'],
            'title': schema['title'],
            'display_code': schema['code'],
            'phase': schema['phase'],
            'focus': schema['focus'],
            'modules': ' / '.join(schema['modules']),
            'description_en': schema['description_en'],
            'compact_layers': 'under=1;weak=1;glowB=1;over=1',
            'extended_layers': 'under=1;weak=1;glowB=1;over=1',
            'compact_elements': '/'.join(str(compact['layerCounts'][n])
                                         for n in ('under', 'weak', 'glowB', 'over')),
            'extended_elements': '/'.join(str(extended['layerCounts'][n])
                                          for n in ('under', 'weak', 'glowB', 'over')),
            'glowB_strokes': '26/.035;20/.065;15/.115;10/.20;6/.34;3.5/.48',
            'static_glow_strokes': '9/.055;5/.13',
            'focus_color': focus_color,
            'palette': 'cyan #67CFFF; amber #FFB54D; green #66E5AD; red #FF657C; purple #B49BFA; grey #8194A8; white #E5EDF5',
            'dynamic_renderer': 'AutoHealV2Scene.qml 4-layer Canvas (native vectors, fixed type/strokes)',
            'static_svg_status': 'immutable archive reference byte-preserved; not used as scaled image for dynamic v2 path',
            'event_wiring': 'projection schema/state/owner/revision + shared Main breath + real diagnostic busy/typed observation projection; active visible only',
            'ribbon_wiring': 'AutoHealEventRibbon->AutoHealDiagram->AutoHealV2Scene; Swipe C 350ms expel/restore preserved',
            'qt_windows_status': 'NOT_RUN_TOOLCHAIN_UNAVAILABLE; CI714 native fixture prepared',
            'notes': 'No DSP/math/Product admission change; mapping unverified; reference-only geometry',
        })
    require(len(rows) == 80, 'coverage rows 80')
    return rows


def write_coverage(path, rows):
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open('w', encoding='utf-8', newline='') as handle:
        writer = csv.DictWriter(handle, fieldnames=list(rows[0].keys()),
                                lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=ROOT)
    parser.add_argument('--archive', type=Path)
    parser.add_argument('--coverage', type=Path,
                        default=ROOT / 'docs/architecture/AH03R_GFX_80_SCHEMA_COVERAGE_20261222.csv')
    parser.add_argument('--write-coverage', action='store_true')
    args = parser.parse_args()
    archive = args.archive or args.root / 'AutoHeal_Visual_Library_v2.0_COMPLETE_RETTIFICA_1(1).zip'
    receipt = verify(archive)
    catalog = verify_catalog(args.root, archive, receipt)
    verify_existing_assets(args.root, archive)
    verify_wiring(args.root)
    rows = coverage_rows(catalog)
    if args.write_coverage:
        write_coverage(args.coverage, rows)
    else:
        require(args.coverage.exists(), 'coverage CSV missing')
        existing = list(csv.DictReader(args.coverage.open(encoding='utf-8')))
        require(existing == [{k: str(v) for k, v in row.items()} for row in rows],
                'coverage CSV not synchronized with catalog')
    total_elements = sum(v['layerCounts'][name]
                         for s in catalog['schemas'].values()
                         for v in s['variants'].values()
                         for name in ('under', 'weak', 'glowB', 'over'))
    print(f'AH03R_GFX_VERIFY=PASS schemas=80 variants=160 layers=640 '
          f'elements={total_elements} coverage_rows=80 qt_windows=NOT_RUN '
          f'archive_sha256={receipt["archive_sha256"]}')


if __name__ == '__main__':
    main()
