"""Check rendered charts against the public engine JSON and house conventions."""

import json
from xml.etree import ElementTree as ET

import pytest
import vishwamitra_vedh as vv
from vishwamitra_vedh.chart_render import render_png, render_svg

SVG = {"s": "http://www.w3.org/2000/svg"}


@pytest.fixture
def chart():
    jd = vv.julday(2000, 1, 1, 12.0, vv.GREGORIAN_CALENDAR)
    result = json.loads(vv.chart_json(jd, 28.61, 77.21, vv.LAHIRI))
    assert len(result["grahas"]) == 9
    return result


@pytest.mark.parametrize("layout", ["north", "south", "east"])
def test_svg_chart_placement(chart, layout):
    root = ET.fromstring(render_svg(chart, layout))
    cells = root.findall("s:g", SVG)
    assert sorted(int(c.get("data-sign")) for c in cells) == list(range(1, 13))
    assert sorted(int(c.get("data-house")) for c in cells) == list(range(1, 13))
    asc = chart["lagna"]["sign"]
    asc_cell = next(c for c in cells if c.get("data-house") == "1")
    assert int(asc_cell.get("data-sign")) == asc
    assert "As" in "|".join(node.text for node in asc_cell.findall("s:text", SVG))
    assert int(cells[0].get("data-sign")) == (asc if layout == "north" else 1)
    assert len(root.findall("s:g/s:polygon", SVG)) == 12
    moon = next(p for p in chart["grahas"] if p["name"] == "Moon")
    cell = next(c for c in cells if int(c.get("data-sign")) == moon["sign"])
    assert any("Mo" in t.text.split() for t in cell.findall("s:text", SVG))


@pytest.mark.parametrize("layout", ["north", "south", "east"])
def test_dense_chart_and_png(chart, layout, tmp_path):
    pillow = pytest.importorskip("PIL.Image")
    for graha in chart["grahas"]:
        graha["sign"] = chart["lagna"]["sign"]
    root = ET.fromstring(render_svg(chart, layout))
    asc = next(c for c in root.findall("s:g", SVG) if c.get("data-house") == "1")
    entries = [name for label in asc.findall("s:text", SVG)[1:] for name in label.text.split()]
    assert len(entries) == len(set(entries)) == 10
    assert all(float(label.get("font-size")) > 0 for label in asc.findall("s:text", SVG))
    outfile = tmp_path / f"{layout}.png"
    render_png(chart, layout, size=484).save(outfile)
    with pillow.open(outfile) as image:
        assert image.size == (484, 484)
        assert image.getpixel((0, 0)) != image.getpixel((2, 2))


def test_invalid_chart(chart):
    chart["lagna"]["sign"] = 13
    with pytest.raises(ValueError):
        render_svg(chart)
