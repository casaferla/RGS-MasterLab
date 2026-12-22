#!/usr/bin/env python3
"""Verify/stage exact AutoHeal Visual Library v2.0 Rettifica 1, reference only."""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import shutil
import tempfile
import xml.etree.ElementTree as ET
import zipfile

ARCHIVE_SHA = "5c447a8f1cef23e3e22804cf263aa17d037aea85627990c5cc1667a41a41e4a6"
MANIFEST_SHA = "2f924f701cbac815bc04066495cfda8ce2fe62e619f691a314ef946b43f3e157"
VARIANTS = {"413x168", "511x326"}
GLOW = [("26","0.035"),("20","0.065"),("15","0.115"),("10","0.2"),("6","0.34"),("3.5","0.48")]

def require(ok, reason):
    if not ok:
        raise ValueError(reason)

def digest(data):
    return hashlib.sha256(data).hexdigest()

def verify(archive):
    require(digest(archive.read_bytes()) == ARCHIVE_SHA, "archive SHA-256")
    with zipfile.ZipFile(archive) as z:
        names = z.namelist()
        require(len(names) == len(set(names)) == 412 and z.testzip() is None, "ZIP integrity")
        for name in names:
            p = PurePosixPath(name)
            require(not p.is_absolute() and ".." not in p.parts and "\\" not in name and ":" not in name, "unsafe path")
        require(digest(z.read("manifest.json")) == MANIFEST_SHA, "manifest SHA-256")
        m = json.loads(z.read("manifest.json"))
        catalog = json.loads(z.read("originals/catalog.json"))
        old = {e["key"]: e for e in catalog["entries"]}
        ids = {e["key"] for e in m["entries"]}
        require(ids == set(old) and len(ids) == len(old) == len(m["entries"]) == len(catalog["entries"]) == 80, "ID coverage")
        checked = set()
        for e in m["entries"]:
            key = e["key"]
            o = old[key]
            original = "originals/" + o["asset"]
            require(digest(z.read(original)) == o["sha256"] == e["source_sha256"], key+" original hash")
            checked.add(original)
            require(set(e["assets"]) == VARIANTS, key+" variants")
            require(e["native_event_mapping"] == "unverified; no authority implied", key+" authority")
            for size, a in e["assets"].items():
                require(a["static"] == f"svg/{key}_{size}.svg", key+" static path")
                require(a["focus_overlay"] == f"focus_layers/{key}_{size}_glowB.svg", key+" focus path")
                for layer in ("static", "focus_overlay"):
                    name = a[layer]
                    require(digest(z.read(name)) == a[layer+"_sha256"], name+" hash")
                    root = ET.fromstring(z.read(name))
                    w, h = size.split("x")
                    require(root.get("viewBox") == f"0 0 {w} {h}", name+" viewport")
                    groups = [g for g in root.iter() if g.get("data-focus") == "true"]
                    require(len(groups) == 1, name+" focus count")
                    if layer == "focus_overlay":
                        require([(el.get("stroke-width"), el.get("opacity")) for el in groups[0]] == GLOW, name+" Glow B")
                    checked.add(name)
        require(checked == {n for n in names if n.endswith(".svg")} and len(checked) == 400, "SVG coverage")
        for name in checked:
            ET.fromstring(z.read(name))
        static_names = {PurePosixPath(n).name for n in names if n.startswith("svg/") and n.endswith(".svg")}
        require(set(m["output_hashes"]) == set(m["files"]) == static_names and len(static_names) == 160, "summary coverage")
        require(m["output_hashes"] == m["files"], "summary mismatch")
        for name, sha in m["files"].items():
            require(digest(z.read("svg/"+name)) == sha, name+" summary hash")
    return {"archive_sha256": ARCHIVE_SHA, "manifest_sha256": MANIFEST_SHA,
            "archive_entries": 412, "diagram_ids": 80, "verified_svg": 400,
            "verified_v2_layers": 320, "verified_originals": 80, "glow_b_overlays": 160,
            "summary_mismatches": 0, "production_mapping": "none",
            "status": "reference only; native qualification pending"}

def stage(archive, dest, receipt):
    require(not dest.exists(), "destination exists; no overwrite")
    dest.parent.mkdir(parents=True, exist_ok=True)
    temp = Path(tempfile.mkdtemp(prefix=".ah-v2-", dir=dest.parent))
    try:
        with zipfile.ZipFile(archive) as z:
            for name in z.namelist():
                target = temp / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(z.read(name))
        (temp/"ACQUISITION_RECEIPT.json").write_text(json.dumps(receipt, indent=2)+"\n", encoding="utf-8")
        temp.rename(dest)
    finally:
        if temp.exists():
            shutil.rmtree(temp)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--dest", type=Path, help="new reference-only directory; not Qt registration")
    args = parser.parse_args()
    receipt = verify(args.archive)
    if args.dest:
        stage(args.archive, args.dest, receipt)
    print(json.dumps(receipt, indent=2))

if __name__ == "__main__":
    main()
