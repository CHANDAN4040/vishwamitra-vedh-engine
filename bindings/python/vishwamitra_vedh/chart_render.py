"""Render Vishwamitra Vedh's chart JSON without recomputing the horoscope."""

import argparse
import json
from pathlib import Path
from xml.etree import ElementTree as ET

GRAHAS = dict(zip(
    ("Sun", "Moon", "Mars", "Mercury", "Jupiter", "Venus", "Saturn", "Rahu", "Ketu"),
    ("Su", "Mo", "Ma", "Me", "Ju", "Ve", "Sa", "Ra", "Ke"),
))
SVG = "http://www.w3.org/2000/svg"
FOREGROUND, ACCENT, PAPER = "#263448", "#9b341f", "#fffcf5"


def _rect(x, y, width, height):
    return ((x, y), (x + width, y), (x + width, y + height), (x, y + height))


# North: first house at top, progressing counterclockwise.
_NORTH = (
    ((240, 0), (360, 120), (240, 240), (120, 120)),
    ((0, 0), (240, 0), (120, 120)),
    ((0, 0), (120, 120), (0, 240)),
    ((0, 240), (120, 120), (240, 240), (120, 360)),
    ((0, 240), (120, 360), (0, 480)),
    ((0, 480), (120, 360), (240, 480)),
    ((240, 240), (360, 360), (240, 480), (120, 360)),
    ((240, 480), (360, 360), (480, 480)),
    ((360, 360), (480, 240), (480, 480)),
    ((240, 240), (360, 120), (480, 240), (360, 360)),
    ((480, 0), (480, 240), (360, 120)),
    ((240, 0), (480, 0), (360, 120)),
)
# South: Aries in the second cell of the top row, progressing clockwise.
_SOUTH = tuple(_rect(120 * x, 120 * y, 120, 120) for x, y in
               ((1, 0), (2, 0), (3, 0), (3, 1), (3, 2), (3, 3),
                (2, 3), (1, 3), (0, 3), (0, 2), (0, 1), (0, 0)))
# East: Aries at top centre, progressing counterclockwise through corner triangles.
_EAST = (
    _rect(160, 0, 160, 160),
    ((0, 0), (160, 0), (160, 160)),
    ((0, 0), (160, 160), (0, 160)),
    _rect(0, 160, 160, 160),
    ((0, 320), (160, 320), (0, 480)),
    ((160, 320), (160, 480), (0, 480)),
    _rect(160, 320, 160, 160),
    ((320, 320), (480, 480), (320, 480)),
    ((320, 320), (480, 320), (480, 480)),
    _rect(320, 160, 160, 160),
    ((320, 160), (480, 0), (480, 160)),
    ((320, 0), (480, 0), (320, 160)),
)
_LAYOUTS = {"north": _NORTH, "south": _SOUTH, "east": _EAST}


def _sign(record):
    sign = record["sign"]
    if type(sign) is not int or not 1 <= sign <= 12:
        raise ValueError("sign must be an integer from 1 to 12")
    return sign


def _cells(chart, layout):
    if layout not in _LAYOUTS:
        raise ValueError("layout must be north, south or east")
    try:
        asc = _sign(chart["lagna"])
        positions = [[] for _ in range(12)]
        positions[asc - 1].append("As")
        seen = set()
        for planet in chart["grahas"]:
            name = planet["name"]
            if name in seen:
                raise ValueError(f"duplicate graha {name}")
            seen.add(name)
            positions[_sign(planet) - 1].append(GRAHAS[name])
    except (KeyError, TypeError) as exc:
        raise ValueError("expected chart JSON with lagna and named grahas") from exc
    for index, polygon in enumerate(_LAYOUTS[layout]):
        sign = (asc + index - 1) % 12 + 1 if layout == "north" else index + 1
        house = (sign - asc) % 12 + 1
        yield sign, house, polygon, positions[sign - 1]


def _label_rows(polygon, sign, labels):
    cy = sum(y for _, y in polygon) / len(polygon)
    rows = [str(sign)] + ["  ".join(labels[i:i + 3]) for i in range(0, len(labels), 3)]
    edges = tuple(zip(polygon, polygon[1:] + polygon[:1]))
    for i, row in enumerate(rows):
        y = cy + (i - (len(rows) - 1) / 2) * 12
        # Use the common horizontal span at both edges of the text row.
        spans = [
            sorted(x1 + (x2 - x1) * (sample - y1) / (y2 - y1)
                   for (x1, y1), (x2, y2) in edges if min(y1, y2) <= sample < max(y1, y2))
            for sample in (y - 5, y + 5)
        ]
        left, right = max(span[0] for span in spans), min(span[-1] for span in spans)
        size = min(13, (right - left - 8) / (len(row) * .80))
        yield (left + right) / 2, y, row, size, ACCENT if i == 0 else FOREGROUND


def render_svg(chart, layout="north"):
    """Return a self-contained SVG string for the selected house layout."""
    root = ET.Element("svg", xmlns=SVG, viewBox="-2 -2 484 484", role="img", attrib={"aria-label": "Kundli"})
    ET.SubElement(root, "title").text = f"{layout.title()} Indian kundli"
    ET.SubElement(root, "rect", x="-2", y="-2", width="484", height="484", fill=PAPER)
    for sign, house, polygon, labels in _cells(chart, layout):
        cell = ET.SubElement(root, "g", {"data-sign": str(sign), "data-house": str(house)})
        ET.SubElement(cell, "polygon", points=" ".join(f"{x},{y}" for x, y in polygon),
                      fill="none", stroke=FOREGROUND, attrib={"stroke-width": "1.2"})
        for x, y, line, size, color in _label_rows(polygon, sign, labels):
            ET.SubElement(cell, "text", x=f"{x:.2f}", y=f"{y:.2f}", fill=color,
                          attrib={"text-anchor": "middle", "dominant-baseline": "central",
                                  "font-family": "sans-serif", "font-size": f"{size:.2f}"}).text = line
    return ET.tostring(root, encoding="unicode")


def render_png(chart, layout="north", size=968):
    """Return a Pillow image at the requested square size."""
    from PIL import Image, ImageDraw, ImageFont

    if type(size) is not int or not 256 <= size <= 4096:
        raise ValueError("PNG size must be an integer from 256 to 4096")
    image = Image.new("RGB", (size, size), PAPER)
    draw = ImageDraw.Draw(image)
    scale = size / 484
    for sign, house, polygon, labels in _cells(chart, layout):
        points = [((x + 2) * scale, (y + 2) * scale) for x, y in polygon]
        draw.line(points + points[:1], fill=FOREGROUND, width=max(1, round(1.2 * scale)))
        for x, y, line, font_size, color in _label_rows(polygon, sign, labels):
            font = ImageFont.load_default(size=max(1, round(font_size * scale)))
            draw.text(((x + 2) * scale, (y + 2) * scale), line, anchor="mm", fill=color, font=font)
    return image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("chart", type=Path, help="JSON from vv_chart_json")
    parser.add_argument("output", type=Path, help="output .svg or .png")
    parser.add_argument("--layout", choices=tuple(_LAYOUTS), default="north")
    parser.add_argument("--size", type=int, default=968, help="PNG width and height in pixels")
    args = parser.parse_args()
    try:
        doc = json.loads(args.chart.read_text(encoding="utf-8"))
        suffix = args.output.suffix.lower()
        if suffix == ".svg":
            args.output.write_text(render_svg(doc, args.layout), encoding="utf-8")
        elif suffix == ".png":
            render_png(doc, args.layout, args.size).save(args.output, format="PNG")
        else:
            parser.error("output must end in .svg or .png")
    except ImportError:
        parser.error("PNG export requires Pillow 10.1 or newer")
    except (OSError, ValueError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
