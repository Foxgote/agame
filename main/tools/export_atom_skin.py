"""Bake PB2's first player skin from the local XFL library, with Flash registration points."""
from collections import defaultdict
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
LIBRARY = ROOT / "pb2 decompiled/xfl/pb2_re34/LIBRARY"
PARTS = [2627, 2343, 2025, 1013, 1400, 1736, 1948, 1561]
TARGET = ROOT / "main/project/assets/pb2/atom_skin.png"
GUNS = [2672, 3391, 3512, 727, 720, 3388, 3370, 787, 758]


def paint(style):
    ink = style.find(".//{*}SolidColor")
    if ink is None:
        ink = style.find(".//{*}GradientEntry")
    return ink.get("color", "#000000"), ink.get("alpha", "1")


def edges(data):
    tokens = iter(re.findall(r"[!|\[]|#[\dA-Fa-f]+\.[\dA-Fa-f]+|-?\d+(?:\.\d+)?", data))
    def number():
        token = next(tokens)
        if token.startswith("#"):
            integer, fraction = token[1:].split(".")
            value = int(integer, 16)
            if value >= 0x800000:
                value -= 0x1000000
            return (value + int(fraction, 16) / 16**len(fraction)) / 20
        return float(token) / 20
    def point():
        return number(), number()
    for command in tokens:
        if command == "!":
            start = point()
        else:
            control = point() if command == "[" else None
            end = point()
            yield start, control, end
            start = end


def path_data(segments, close):
    paths = []
    remaining = segments.copy()
    while remaining:
        start, control, end = remaining.pop(0)
        paths.append("M%g %g" % start)
        while True:
            paths.append(("Q%g %g " % control if control else "L") + "%g %g" % end)
            index = next((i for i, seg in enumerate(remaining) if seg[0] == end), None)
            if index is None or end == start:
                break
            _, control, end = remaining.pop(index)
        if close:
            paths.append("Z")
    return " ".join(paths)


def shape(output, node):
    fills, strokes = defaultdict(list), defaultdict(list)
    for edge in node.findall("./{*}edges/{*}Edge"):
        lines = list(edges(edge.get("edges", "")))
        fills[edge.get("fillStyle1")].extend(lines)
        fills[edge.get("fillStyle0")].extend((b, c, a) for a, c, b in reversed(lines))
        strokes[edge.get("strokeStyle")].extend(lines)
    for style in node.findall("./{*}fills/{*}FillStyle"):
        color, alpha = paint(style)
        ET.SubElement(output, "path", d=path_data(fills[style.get("index")], True),
                      fill=color, opacity=alpha)
    for style in node.findall("./{*}strokes/{*}StrokeStyle"):
        stroke = style.find("{*}SolidStroke")
        color, alpha = paint(stroke)
        ET.SubElement(output, "path", d=path_data(strokes[style.get("index")], False),
                      fill="none", stroke=color, opacity=alpha,
                      **{"stroke-width": stroke.get("weight", "1"), "stroke-linejoin": "round",
                         "stroke-linecap": "round"})


def symbol(output, number):
    root = ET.parse(LIBRARY / f"Symbol {number}.xml").getroot()
    layers = root.findall("./{*}timeline/{*}DOMTimeline/{*}layers/{*}DOMLayer")
    for layer in reversed(layers):
        for node in layer.findall("./{*}frames/{*}DOMFrame[@index='0']/{*}elements/*"):
            if node.get("name") in {"psi", "bloddy", "ray", "riflestatus"}:
                continue
            if number in (2670, 3511) and layer.get("name") == "Layer 1":
                # Animated laser sight, drawn separately from the physical gun.
                continue
            group = ET.SubElement(output, "g")
            matrix = node.find("./{*}matrix/{*}Matrix")
            if matrix is not None:
                values = [matrix.get(k, "1" if k in ("a", "d") else "0") for k in ("a", "b", "c", "d", "tx", "ty")]
                group.set("transform", "matrix(" + " ".join(values) + ")")
            if node.tag.endswith("DOMShape"):
                shape(group, node)
            elif node.tag.endswith("DOMSymbolInstance"):
                symbol(group, int(node.get("libraryItemName").split()[1]))
            else:
                raise ValueError(node.tag)


def bake(parts, target, width=96):
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        cells = []
        for index, part in enumerate(parts):
            svg = ET.Element("svg", xmlns="http://www.w3.org/2000/svg", width=str(width*3), height="288", viewBox=f"0 0 {width} 96")
            symbol(ET.SubElement(svg, "g", transform="translate(48 48)"), part)
            path = Path(tmp) / f"{index}.svg"
            ET.ElementTree(svg).write(path)
            cells.append(str(path))
        subprocess.run(["magick", "-background", "none", *cells, "+append", f"PNG32:{target}"], check=True)


if __name__ == "__main__":
    bake(PARTS, TARGET)
    bake(GUNS, TARGET.with_name("guns.png"), 144)

