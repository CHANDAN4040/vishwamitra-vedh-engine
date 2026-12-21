#!/usr/bin/env python3
"""Generate C coefficient tables from the published VSOP87E files.

Use the Bretagnon and Francou VSOP87 Version E barycentric X/Y/Z tables.
Retain terms whose maximum weighted amplitude over 1550–2650 is at
least 1e-8 AU. See THIRD-PARTY.md for the source.
"""

import argparse
from pathlib import Path
import re

BODIES = ("sun", "mer", "ven", "ear", "mar", "jup", "sat", "ura", "nep")
ROOT = Path(__file__).resolve().parents[1]


def compile_body(source):
    terms = []
    groups = []
    for line in source.read_text().splitlines():
        if line.startswith(" VSOP"):
            match = re.search(r"VERSION E.*VARIABLE\s+([1-3]).*\*\*([0-5])", line)
            if not match:
                raise ValueError(f"unexpected table header: {line}")
            axis, power = map(int, match.groups())
            groups.append((axis - 1, power, []))
        elif line.strip():
            a, b, c = line.split()[-3:]
            if abs(float(a)) * .651 ** groups[-1][1] >= 1e-8:
                groups[-1][2].append((a, b, c))
    blocks = []
    for axis, power, values in groups:
        if not values:
            continue
        start = len(terms)
        terms.extend(values)
        blocks.append((axis, power, start, len(terms)))
    if not terms:
        raise ValueError(f"empty table: {source}")
    return terms, blocks


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="folder with VSOP87E files")
    args = parser.parse_args()
    output = ROOT / "src" / "vsop87"
    output.mkdir(exist_ok=True)
    for body in BODIES:
        terms, blocks = compile_body(args.source / f"VSOP87E.{body}")
        rows = ["/* Generated from published VSOP87E coefficients. See THIRD-PARTY.md. */",
                f"static const vsop_term vsop_{body}_terms[] = {{"]
        rows.extend("    {" + ", ".join(term) + "}," for term in terms)
        rows.extend(("};", f"static const vsop_block vsop_{body}_blocks[] = {{"))
        rows.extend("    {" + ", ".join(map(str, block)) + "}," for block in blocks)
        rows.extend(("};", ""))
        (output / f"{body}.inc").write_text("\n".join(rows))
        print(f"{body}: {len(terms)} terms")


if __name__ == "__main__":
    main()
