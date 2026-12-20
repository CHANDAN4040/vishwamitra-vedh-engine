"""Build a portable optional Gaia DR3 catalogue from an archive TAP CSV."""
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path
import struct

FIELDS = ("ra", "dec", "pmra", "pmdec", "parallax", "radial_velocity", "phot_g_mean_mag")


def number(value):
    if value is None or value.strip().lower() in ("", "null", "nan"):
        return math.nan
    result = float(value)
    if not math.isfinite(result):
        raise ValueError("invalid infinite astrometric value")
    return result


def build(source, output):
    rows = {}
    with source.open(encoding="utf-8-sig", newline="") as stream:
        reader = csv.DictReader(stream)
        if not reader.fieldnames or not {"source_id", *FIELDS} <= set(reader.fieldnames):
            raise ValueError("CSV must contain the source ID and all seven documented columns")
        for row in reader:
            source_id = int(row["source_id"])
            values = tuple(number(row[key]) for key in FIELDS)
            if not 0 < source_id < 2**63 or source_id in rows:
                raise ValueError("invalid or duplicate Gaia source ID")
            if not (0 <= values[0] < 360 and -90 <= values[1] <= 90):
                raise ValueError(f"invalid ICRS coordinates for Gaia source {source_id}")
            rows[source_id] = values
    if not 0 < len(rows) <= 16777216:
        raise ValueError("use a nonempty archive subset of at most 16777216 rows")
    with output.open("wb") as stream:
        stream.write(struct.pack("<8sQ", b"VVGAIA01", len(rows)))
        for source_id in sorted(rows):
            stream.write(struct.pack("<Q7d", source_id, *rows[source_id]))
    digest = hashlib.sha256()
    with output.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    manifest = {"format": "VVGAIA01", "catalogue": "Gaia DR3", "epoch": "J2016.0",
                "rows": len(rows), "sha256": digest.hexdigest(),
                "credit": "ESA/Gaia/DPAC",
                "citation": "https://gea.esac.esa.int/archive/documentation/GDR3/Miscellaneous/sec_credit_and_citation_instructions/"}
    output.with_suffix(output.suffix + ".json").write_text(json.dumps(manifest, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path)
    parser.add_argument("pack", type=Path)
    args = parser.parse_args()
    build(args.csv, args.pack)


if __name__ == "__main__":
    main()
