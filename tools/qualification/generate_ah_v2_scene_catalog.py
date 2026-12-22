#!/usr/bin/env python3
"""Generate the dynamic AutoHeal v2.0 scene catalog from the verified archive.

The catalog is derived from the same four layers (under / weak / glowB / over)
produced by prepare_ah_v2_layers.py for all 80 schemas and both reference
viewports. It preserves the original vector primitives, palette, transforms,
text and draw order, and bakes each element transform into absolute coordinates
so the native Canvas renderer draws vectors dynamically instead of scaling a
static SVG image. Reference assets remain immutable and are not modified.
"""
import argparse
import json
import re
import sys
import zipfile
from pathlib import Path
import xml.etree.ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parent))
from import_ah_visual_v2 import verify, require  # noqa: E402
from prepare_ah_v2_layers import layers  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_OUT = ROOT / 'ui/qml/AutoHealV2SceneData.js'
GLOW = [(26, 0.035), (20, 0.065), (15, 0.115), (10, 0.2), (6, 0.34), (3.5, 0.48)]
NUM = re.compile(r'-?(?:\d+\.\d*|\.\d+|\d+)(?:[eE][+-]?\d+)?')


def rounded(value, digits=3):
    result = round(float(value), digits)
    if result == 0:
        return 0
    if result.is_integer():
        return int(result)
    return result


def parse_transform(text):
    """Return (tx, ty, sx, sy). Only translate/scale are used by the archive."""
    tx = ty = 0.0
    sx = sy = 1.0
    if not text:
        return tx, ty, sx, sy
    pos = 0
    stripped = text.rstrip()
    for match in re.finditer(r'([A-Za-z]+)\s*\(([^)]*)\)', stripped):
        require(stripped[pos:match.start()].strip() == '', 'unsupported transform spacing')
        pos = match.end()
        name = match.group(1)
        values = [float(v) for v in NUM.findall(match.group(2))]
        if name == 'translate':
            dx = values[0] if values else 0.0
            dy = values[1] if len(values) > 1 else 0.0
            tx += sx * dx
            ty += sy * dy
        elif name == 'scale':
            fx = values[0] if values else 1.0
            fy = values[1] if len(values) > 1 else fx
            sx *= fx
            sy *= fy
        else:
            raise ValueError('unsupported transform ' + name)
    require(pos == len(stripped), 'trailing transform text')
    return tx, ty, sx, sy


def combine(outer, inner):
    otx, oty, osx, osy = outer
    itx, ity, isx, isy = inner
    return (otx + osx * itx, oty + osy * ity, osx * isx, osy * isy)


def apply_point(matrix, x, y):
    tx, ty, sx, sy = matrix
    return tx + sx * x, ty + sy * y


def parse_path(data, matrix):
    """Parse SVG path commands into absolute M/L/Q/Z commands, baking matrix."""
    tokens = re.findall(r'[A-Za-z]|-?(?:\d+\.\d*|\.\d+|\d+)(?:[eE][+-]?\d+)?', data)
    require(''.join(tokens).replace(' ', '') == re.sub(r'\s+', '', data),
            'path tokenizer lost content')
    out = []
    i = 0
    cmd = None
    lx = ly = 0.0
    start_x = start_y = 0.0
    last_qctrl = None
    previous = None

    def number():
        nonlocal i
        require(i < len(tokens), 'path missing numbers')
        value = float(tokens[i])
        i += 1
        return value

    def emit_point(x, y):
        gx, gy = apply_point(matrix, x, y)
        return rounded(gx), rounded(gy)

    while i < len(tokens):
        token = tokens[i]
        if token.isalpha():
            cmd = token
            i += 1
        else:
            require(cmd is not None, 'path starts without command')
            if cmd == 'M':
                cmd = 'L'
            elif cmd == 'm':
                cmd = 'l'
        require(cmd is not None, 'missing path command')
        upper = cmd.upper()
        relative = cmd.islower()
        if upper == 'Z':
            out.append(['Z'])
            lx, ly = start_x, start_y
            last_qctrl = None
            previous = cmd
            cmd = None
            continue
        if upper == 'M':
            x, y = number(), number()
            if relative:
                lx += x
                ly += y
            else:
                lx, ly = x, y
            start_x, start_y = lx, ly
            gx, gy = emit_point(lx, ly)
            out.append(['M', gx, gy])
            last_qctrl = None
        elif upper == 'L':
            x, y = number(), number()
            if relative:
                lx += x
                ly += y
            else:
                lx, ly = x, y
            gx, gy = emit_point(lx, ly)
            out.append(['L', gx, gy])
            last_qctrl = None
        elif upper == 'H':
            x = number()
            lx = lx + x if relative else x
            gx, gy = emit_point(lx, ly)
            out.append(['L', gx, gy])
            last_qctrl = None
        elif upper == 'V':
            y = number()
            ly = ly + y if relative else y
            gx, gy = emit_point(lx, ly)
            out.append(['L', gx, gy])
            last_qctrl = None
        elif upper == 'Q':
            cx, cy = number(), number()
            x, y = number(), number()
            if relative:
                cx += lx
                cy += ly
                x += lx
                y += ly
            gcx, gcy = emit_point(cx, cy)
            gx, gy = emit_point(x, y)
            out.append(['Q', gcx, gcy, gx, gy])
            lx, ly = x, y
            last_qctrl = (cx, cy)
        elif upper == 'T':
            x, y = number(), number()
            if relative:
                x += lx
                y += ly
            if previous in ('Q', 'q', 'T', 't') and last_qctrl is not None:
                cx = 2 * lx - last_qctrl[0]
                cy = 2 * ly - last_qctrl[1]
            else:
                cx, cy = lx, ly
            gcx, gcy = emit_point(cx, cy)
            gx, gy = emit_point(x, y)
            out.append(['Q', gcx, gcy, gx, gy])
            lx, ly = x, y
            last_qctrl = (cx, cy)
        else:
            raise ValueError('unsupported path command ' + cmd)
        previous = cmd
    return out


def element_style(el):
    def opt(name):
        value = el.get(name)
        return None if value in (None, 'none') else value

    style = {}
    fill = opt('fill')
    stroke = opt('stroke')
    if fill is not None:
        style['f'] = fill
        fo = float(el.get('fill-opacity', '1'))
        if fo != 1.0:
            style['fo'] = rounded(fo, 4)
    if stroke is not None:
        style['s'] = stroke
        style['sw'] = rounded(el.get('stroke-width', '1'), 4)
        so = float(el.get('stroke-opacity', '1'))
        if so != 1.0:
            style['so'] = rounded(so, 4)
        if el.get('stroke-linecap') and el.get('stroke-linecap') != 'butt':
            style['cap'] = el.get('stroke-linecap')
        if el.get('stroke-linejoin') and el.get('stroke-linejoin') != 'miter':
            style['join'] = el.get('stroke-linejoin')
        dash = el.get('stroke-dasharray')
        if dash and dash != 'none':
            style['dash'] = [rounded(v, 3) for v in NUM.findall(dash)]
    opacity = float(el.get('opacity', '1'))
    if opacity != 1.0:
        style['o'] = rounded(opacity, 4)
    return style


def flatten_element(el, matrix, inherited_opacity, out):
    tag = el.tag.split('}')[-1]
    if tag in ('title', 'desc', 'defs'):
        return
    local = parse_transform(el.get('transform'))
    matrix = combine(matrix, local)
    element_opacity = float(el.get('opacity', '1'))
    style = element_style(el)
    total_opacity = inherited_opacity * element_opacity
    if tag == 'g':
        for child in el:
            flatten_element(child, matrix, total_opacity, out)
        return
    if total_opacity != 1.0:
        style['o'] = rounded(element_opacity * inherited_opacity, 4)
    else:
        style.pop('o', None)
    _, _, sx, sy = matrix
    scale_x = abs(sx)
    scale_y = abs(sy)
    if tag == 'rect':
        x = float(el.get('x', '0'))
        y = float(el.get('y', '0'))
        w = float(el.get('width', '0'))
        h = float(el.get('height', '0'))
        gx, gy = apply_point(matrix, x, y)
        row = {'t': 'r', 'x': rounded(gx), 'y': rounded(gy),
               'w': rounded(w * scale_x), 'h': rounded(h * scale_y)}
        rx = float(el.get('rx', '0'))
        if rx:
            row['rx'] = rounded(rx * (scale_x + scale_y) / 2.0)
        row.update(style)
        out.append(row)
    elif tag == 'line':
        x1, y1 = apply_point(matrix, float(el.get('x1', '0')), float(el.get('y1', '0')))
        x2, y2 = apply_point(matrix, float(el.get('x2', '0')), float(el.get('y2', '0')))
        row = {'t': 'l', 'x1': rounded(x1), 'y1': rounded(y1),
               'x2': rounded(x2), 'y2': rounded(y2)}
        row.update(style)
        out.append(row)
    elif tag == 'circle':
        cx, cy = apply_point(matrix, float(el.get('cx', '0')), float(el.get('cy', '0')))
        r = float(el.get('r', '0'))
        row = {'t': 'c', 'cx': rounded(cx), 'cy': rounded(cy),
               'rx': rounded(r * scale_x), 'ry': rounded(r * scale_y)}
        row.update(style)
        out.append(row)
    elif tag in ('polyline', 'polygon'):
        values = [float(v) for v in NUM.findall(el.get('points', ''))]
        require(len(values) % 2 == 0 and values, 'polygon points malformed')
        pts = []
        for idx in range(0, len(values), 2):
            gx, gy = apply_point(matrix, values[idx], values[idx + 1])
            pts.append([rounded(gx), rounded(gy)])
        row = {'t': 'g' if tag == 'polygon' else 'pl', 'pts': pts}
        row.update(style)
        out.append(row)
    elif tag == 'path':
        cmds = parse_path(el.get('d', ''), matrix)
        row = {'t': 'p', 'cmd': cmds}
        row.update(style)
        out.append(row)
    elif tag == 'text':
        x, y = apply_point(matrix, float(el.get('x', '0')), float(el.get('y', '0')))
        row = {'t': 'x', 'x': rounded(x), 'y': rounded(y), 'txt': el.text or '',
               'f': el.get('fill', '#E5EDF5'),
               'anchor': el.get('text-anchor', 'start'),
               'size': rounded(el.get('font-size', '12'), 3),
               'weight': rounded(el.get('font-weight', '400'), 1)}
        if total_opacity != 1.0:
            row['o'] = rounded(total_opacity, 4)
        out.append(row)
    else:
        raise ValueError('unsupported SVG element ' + tag)


def flatten_layer(raw_svg, layer_name):
    root = ET.fromstring(raw_svg)
    out = []
    for child in root:
        tag = child.tag.split('}')[-1]
        if tag == 'g' and child.get('data-body') == 'true':
            for node in child:
                flatten_element(node, (0.0, 0.0, 1.0, 1.0), 1.0, out)
        elif tag == 'g' and child.get('data-focus') == 'true':
            flatten_element(child, (0.0, 0.0, 1.0, 1.0), 1.0, out)
        else:
            flatten_element(child, (0.0, 0.0, 1.0, 1.0), 1.0, out)
    if layer_name == 'glowB':
        require(len(out) == 6 and all(row['t'] != 'x' for row in out),
                'glowB six strokes expected')
        for row, (width, opacity) in zip(out, GLOW):
            require(abs(row.get('sw', 0) - width) < 1e-6 and
                    abs(row.get('o', 1.0) - opacity) < 1e-6,
                    'glowB stroke spec mismatch')
    return out


def header_texts(plate_svg):
    root = ET.fromstring(plate_svg)
    texts = []
    for el in root:
        if el.tag.split('}')[-1] == 'text':
            texts.append(el.text or '')
        if len(texts) == 2:
            break
    require(len(texts) == 2, 'plate header missing')
    return texts[0], texts[1]


def build_catalog(archive):
    receipt = verify(archive)
    with zipfile.ZipFile(archive) as z:
        manifest = json.loads(z.read('manifest.json'))
        schemas = {}
        for entry in manifest['entries']:
            key = entry['key']
            variants = {}
            title = code = None
            for size in ('413x168', '511x326'):
                asset = entry['assets'][size]
                plate = z.read(asset['static'])
                overlay = z.read(asset['focus_overlay'])
                title, code = header_texts(plate)
                w, h = (int(v) for v in size.split('x'))
                layer_svgs = layers(plate, overlay, size)
                require(set(layer_svgs) == {'under', 'weak', 'glowB', 'over'},
                        key + size + ' layer set')
                parsed = {}
                counts = {}
                for name in ('under', 'weak', 'glowB', 'over'):
                    parsed[name] = flatten_layer(layer_svgs[name], name)
                    counts[name] = len(parsed[name])
                require(counts['weak'] >= 1 and counts['glowB'] == 6 and
                        counts['under'] + counts['over'] >= 1,
                        key + size + ' empty layer')
                variants[size] = {
                    'width': w, 'height': h,
                    'body': [10, 40, w - 20, h - 50],
                    'layerCounts': counts,
                    'layers': parsed,
                }
            require(title and code, key + ' header')
            require(set(variants) == {'413x168', '511x326'}, key + ' variants')
            schemas[key] = {
                'key': key,
                'title': title,
                'code': code,
                'family': key.split('-')[0],
                'modules': entry['modules'],
                'phase': entry['phase'],
                'focus': entry['focus'],
                'description_en': entry['description_en'],
                'source_authority': entry['source_authority'],
                'display_code_reference_only': entry['display_code_reference_only'],
                'source_limit': entry['source_limit'],
                'source_math_status': entry['source_math_status'],
                'native_event_mapping': entry['native_event_mapping'],
                'variants': variants,
            }
    require(len(schemas) == 80, '80 schemas expected')
    return {
        'schema': 'rgs.autoheal.ah_v2_scene_catalog.v1',
        'status': 'dynamic native scene representation derived from verified immutable v2 layers; no DSP or event authority',
        'archive_sha256': receipt['archive_sha256'],
        'manifest_sha256': receipt['manifest_sha256'],
        'diagram_ids': 80,
        'reference_variants': ['413x168', '511x326'],
        'derived_layers': 640,
        'reference_svg_untouched': True,
        'palette': {
            'cyan': '#67CFFF', 'amber': '#FFB54D', 'green': '#66E5AD',
            'red': '#FF657C', 'purple': '#B49BFA', 'grey': '#8194A8',
            'white': '#E5EDF5', 'dark': '#354653', 'panel': '#17232D',
            'backgroundTop': '#17232D', 'backgroundBottom': '#0C131B',
        },
        'glowB': [{'width': w, 'opacity': o} for w, o in GLOW],
        'staticGlow': [{'width': 9, 'opacity': 0.055},
                       {'width': 5, 'opacity': 0.13}],
        'schemas': schemas,
    }


def render_js(catalog):
    payload = json.dumps(catalog, ensure_ascii=False, separators=(',', ':'))
    return (
        '.pragma library\n'
        '// Generated by tools/qualification/generate_ah_v2_scene_catalog.py.\n'
        '// Dynamic vector scene data derived from verified v2.0 archive layers.\n'
        '// Reference SVGs remain immutable; no DSP/event authority is granted.\n'
        f'var CATALOG = {payload};\n'
        'function schema(id) { return CATALOG.schemas[id] || null; }\n'
        'function has(id) { return Object.prototype.hasOwnProperty.call(CATALOG.schemas, id); }\n'
        'function keys() { return Object.keys(CATALOG.schemas); }\n'
        'function variant(id, width, height) {\n'
        '    var item = schema(id);\n'
        '    if (!item) return null;\n'
        '    return (width >= 486 && height >= 270) ? item.variants["511x326"] : item.variants["413x168"];\n'
        '}\n'
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', nargs='?', type=Path,
                        default=ROOT / 'AutoHeal_Visual_Library_v2.0_COMPLETE_RETTIFICA_1(1).zip')
    parser.add_argument('--out', type=Path, default=DEFAULT_OUT)
    args = parser.parse_args()
    catalog = build_catalog(args.archive)
    text = render_js(catalog)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(text, encoding='utf-8')
    total_elements = sum(v['layerCounts'][name]
                         for s in catalog['schemas'].values()
                         for v in s['variants'].values()
                         for name in ('under', 'weak', 'glowB', 'over'))
    print(f'AH_V2_SCENE_CATALOG=PASS schemas=80 variants=160 layers=640 '
          f'elements={total_elements} bytes={len(text.encode("utf-8"))} out={args.out}')


if __name__ == '__main__':
    main()
