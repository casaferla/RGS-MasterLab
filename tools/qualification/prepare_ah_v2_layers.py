#!/usr/bin/env python3
"""Derive fixed-reference body layers; not a responsive renderer or authority."""
import argparse
import copy
import hashlib
import json
from pathlib import Path
import xml.etree.ElementTree as ET
import zipfile
from import_ah_visual_v2 import verify, require

NS = 'http://www.w3.org/2000/svg'
ET.register_namespace('', NS)

def layers(plate, overlay, size):
    p = ET.fromstring(plate)
    o = ET.fromstring(overlay)
    bodies = [g for g in p if g.get('data-body') == 'true']
    require(len(bodies) == 1, 'body count')
    body = bodies[0]
    children = list(body)
    indices = [i for i,g in enumerate(children) if g.get('data-focus') == 'true']
    require(len(indices) == 1, 'direct focus count')
    i = indices[0]
    focus = [g for g in o if g.get('data-focus') == 'true']
    require(len(focus) == 1 and focus[0].get('transform') == children[i].get('transform'), 'focus transform')
    require('url(' not in ET.tostring(body, encoding='unicode'), 'body needs definitions')
    w,h = map(int,size.split('x'))
    def make(nodes):
        root = ET.Element('{'+NS+'}svg', {'width':str(w-20),'height':str(h-50),'viewBox':f'10 40 {w-20} {h-50}'})
        group = ET.SubElement(root,body.tag,body.attrib)
        group.extend(copy.deepcopy(nodes))
        return ET.tostring(root, encoding='utf-8')
    return {'under':make(children[:i]), 'weak':make([children[i]]), 'glowB':make(focus), 'over':make(children[i+1:])}

def main():
    a=argparse.ArgumentParser(description=__doc__)
    a.add_argument('archive',type=Path)
    a.add_argument('dest',type=Path)
    args=a.parse_args()
    receipt=verify(args.archive)
    with zipfile.ZipFile(args.archive) as z:
        m=json.loads(z.read('manifest.json'))
        outputs={}
        require(not args.dest.exists(),'destination exists')
        for e in m['entries']:
            for size,v in e['assets'].items():
                for name,data in layers(z.read(v['static']),z.read(v['focus_overlay']),size).items():
                    outputs[f'{e["key"]}_{size}_{name}.svg']=data
        require(len(outputs)==640,'layer coverage')
    args.dest.mkdir(parents=True)
    hashes={}
    for name,data in sorted(outputs.items()):
        ET.fromstring(data)
        (args.dest/name).write_bytes(data)
        hashes[name]=hashlib.sha256(data).hexdigest()
    (args.dest/'layers_manifest.json').write_text(json.dumps({'source':receipt,'qualification':'reference sizes only; no native mapping or visual admission','files':hashes},indent=2)+'\n',encoding='utf-8')
    print(f'{len(outputs)} derived body layers verified')

if __name__=='__main__':
    main()
