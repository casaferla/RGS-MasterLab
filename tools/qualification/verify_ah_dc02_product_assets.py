#!/usr/bin/env python3
"""Verify the exact two registered historical DC-02 bodies, not runtime admission."""
import argparse
from pathlib import Path
import xml.etree.ElementTree as ET
import zipfile
from import_ah_visual_v2 import verify, require

NS = "{http://www.w3.org/2000/svg}"


def tree_signature(node):
    return (node.tag, sorted(node.attrib.items()), node.text or "",
            [tree_signature(child) for child in node])


def verify_bodies(archive, directory):
    verify(archive)
    with zipfile.ZipFile(archive) as source:
        for size, w, h in (("413x168", 393, 118), ("511x326", 491, 276)):
            original = ET.fromstring(source.read(f"svg/DC-02_{size}.svg"))
            body = [child for child in original if child.get("data-body") == "true"]
            require(len(body) == 1, "unique original DC-02 body")
            actual = ET.parse(directory / f"DC-02_{size}_body.svg").getroot()
            require(actual.tag == NS + "svg" and actual.attrib == {
                "width": str(w), "height": str(h), "viewBox": f"10 40 {w} {h}"
            }, "exact native body viewport")
            require(len(actual) == 1 and tree_signature(actual[0]) == tree_signature(body[0]),
                    "unchanged approved body geometry, typography and draw order")
            require(not any(child.get("data-body") == "true" for child in actual[0]),
                    "no duplicated body")
    require({path.name for path in directory.glob("*.svg")} ==
            {"DC-02_413x168_body.svg", "DC-02_511x326_body.svg"},
            "only admitted DC-02 product bodies")
    print("AH_DC02_PRODUCT_BODY_WITNESS=2/2; fixed reference geometry; no DSP admission")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    verify_bodies(args.archive, args.directory)
