#!/usr/bin/env python3
"""Build a Vishwamitra Vedh minor-body element pack (.vva) from JPL's
element files (https://ssd.jpl.nasa.gov/dat/): ELEMENTS.NUMBR (numbered
asteroids), ELEMENTS.UNNUM (unnumbered asteroids) and ELEMENTS.COMET
(comets), in any combination; the file type is read from its header.

    python3 tools/make_asteroid_pack.py asteroids.vva ELEMENTS.NUMBR
    python3 tools/make_asteroid_pack.py main.vva ELEMENTS.NUMBR --max-number 10000
    python3 tools/make_asteroid_pack.py comets.vva ELEMENTS.COMET
    python3 tools/make_asteroid_pack.py all.vva ELEMENTS.NUMBR ELEMENTS.UNNUM ELEMENTS.COMET

Format "VVAST002": u32 count, u32 record size 96, u32 numbered count, u32
reserved; numbered records sorted by number, then the rest in file order.
Record: u32 number (0 if none), u32 flags (1 comet), f32 H, f32 G, char
name[24], f64 epoch (JD TT), q (AU), e, i, argument of perihelion, node
(degrees, J2000 ecliptic), time of perihelion (JD TT).
"""
import argparse
import math
import struct
import sys
from pathlib import Path

import make_data_pack

RECORD = struct.Struct("<IIff24s7d")
GAUSS = 0.01720209895


def columns(f):
    header = f.readline()
    rule = f.readline()
    spans, start = [], None
    for i, ch in enumerate(rule.rstrip("\n") + " "):
        if ch == "-" and start is None:
            start = i
        elif ch != "-" and start is not None:
            spans.append((start, i))
            start = None
    names = [header[a:b].strip() for a, b in spans]
    return spans, names


def calendar_jd(text):
    """YYYYMMDD.ddddd (Gregorian) to a Julian day."""
    value = float(text)
    day_part = value % 100
    year, month = int(value // 10000), int(value // 100) % 100
    day = int(day_part)
    a = (14 - month) // 12
    y, m = year + 4800 - a, month + 12 * a - 3
    jdn = day + (153 * m + 2) // 5 + 365 * y + y // 4 - y // 100 + y // 400 - 32045
    return jdn - 0.5 + (day_part - day)


def parse(path, max_number, numbers):
    with open(path, encoding="latin-1") as f:
        spans, names = columns(f)
        idx = {n: k for k, n in enumerate(names)}
        comet = "Tp" in idx
        numbered = "Num" in idx and not comet
        key = "Num  Name" if "Num  Name" in idx else ("Name" if numbered else "Designation")
        for line in f:
            if not line.strip():
                continue
            cols = [line[a:b] for a, b in spans]

            def num(name, default=float("nan")):
                text = cols[idx[name]].strip()
                return float(text) if text else default

            number = int(cols[idx["Num"]]) if numbered else 0
            if numbered and ((max_number and number > max_number) or (numbers and number not in numbers)):
                continue
            if not numbered and (max_number or numbers):
                continue
            name = cols[idx[key]].strip()
            epoch = num("Epoch") + 2400000.5
            e = num("e")
            if comet:
                q, tp, h, g, flags = num("q"), calendar_jd(cols[idx["Tp"]]), math.nan, math.nan, 1
            else:
                a = num("a")
                q = a * (1 - e)
                n = math.degrees(GAUSS / abs(a) ** 1.5)
                tp = epoch - num("M") / n
                h, g, flags = num("H"), num("G", 0.15), 0
            yield number, (flags, h, g, name, epoch, q, e, num("i"), num("w"), num("Node"), tp)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("output", type=Path)
    ap.add_argument("elements", nargs="+")
    ap.add_argument("--max-number", type=int, default=0,
                    help="keep numbered asteroids up to this (and nothing unnumbered)")
    ap.add_argument("--numbers", default="", help="comma-separated numbers to keep")
    ap.add_argument("--manifest", action="store_true", help="write a JSON sidecar")
    args = ap.parse_args()
    keep = {int(x) for x in args.numbers.split(",") if x.strip()}
    rows = [r for path in args.elements for r in parse(path, args.max_number, keep)]
    if not rows:
        ap.error("no orbital element records match the selection")
    numbered = sorted(r for r in rows if r[0])
    others = [r for r in rows if not r[0]]
    with open(args.output, "wb") as out:
        out.write(b"VVAST002" + struct.pack("<IIII", len(rows), RECORD.size, len(numbered), 0))
        for number, (flags, h, g, name, *orbit) in numbered + others:
            out.write(RECORD.pack(number, flags, h, g, name.encode("latin-1")[:24], *orbit))
    if args.manifest:
        epochs = [elements[4] for _, elements in rows if math.isfinite(elements[4])]
        statistics = {
            'numbered_records': len(numbered), 'other_records': len(others),
            'epoch_jd_tt': {'earliest': min(epochs), 'latest': max(epochs)} if epochs else None,
            'propagation_coverage': 'Depends on the loaded planetary ephemeris and orbit quality.',
        }
        make_data_pack.write_manifest(args.output, 'VVAST002',
                                      make_data_pack.source_hashes(args.elements), coverage=statistics)
    print(f"{len(numbered)} numbered and {len(others)} other bodies -> {args.output}", file=sys.stderr)


if __name__ == "__main__":
    main()
