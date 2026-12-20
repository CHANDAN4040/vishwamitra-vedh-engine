#!/usr/bin/env python3
"""Build an optional geometric Earth state pack from a JPL SPK kernel."""

import argparse
import gzip
import math
import tempfile
from pathlib import Path

import numpy as np
from jplephem.spk import SPK

import make_data_pack

AU_KM = 149597870.7
STRIDE = 4
TERMS = 14


def earth_state(kernel, dates, offsets, with_rate=False):
    """Heliocentric Earth centre in ICRF, in AU and AU per TDB day."""
    paths = ((0, 3, 1), (3, 399, 1), (0, 10, -1))
    if with_rate:
        pos, vel = 0, 0
        for center, target, sign in paths:
            p, v = kernel[center, target].compute_and_differentiate(dates, offsets)
            pos = pos + sign * p
            vel = vel + sign * v
        return pos / AU_KM, vel / AU_KM
    return sum(sign * kernel[center, target].compute(dates, offsets)
               for center, target, sign in paths) / AU_KM


def fit(kernel, start, count):
    # Chebyshev nodes and projection matrix for each four-day record.
    angles = np.pi * (np.arange(TERMS) + .5) / TERMS
    transform = np.cos(angles[:, None] * np.arange(TERMS)) * (2 / TERMS)
    transform[:, 0] *= .5
    centers = start + (np.arange(count) + .5) * STRIDE
    offsets = np.cos(angles) * STRIDE / 2
    samples = earth_state(kernel, np.repeat(centers, TERMS), np.tile(offsets, count))
    coefficients = samples.reshape(3, count, TERMS) @ transform

    # Preserve the sub-metre position and rate in the existing int32 format.
    coarse = np.rint(coefficients * 1e9)
    residual = np.rint((coefficients - coarse / 1e9) * 1e16)
    limit = np.iinfo(np.int32)
    if not all(np.all((a >= limit.min) & (a <= limit.max)) for a in (coarse, residual)):
        raise ValueError("Earth coefficients exceed the pack's int32 range")
    restored = coarse / 1e9 + residual / 1e16

    # Verify at independent offsets, including both edges of the record.
    nodes = np.array([-1, -.83, -.57, -.21, 0, .19, .52, .81, 1])
    pos, vel = earth_state(kernel, np.repeat(centers, len(nodes)),
                           np.tile(nodes * STRIDE / 2, count), with_rate=True)
    model = np.polynomial.chebyshev.chebval(nodes, restored.transpose(2, 0, 1))
    derivative = np.polynomial.chebyshev.chebder(restored, axis=2) * (2 / STRIDE)
    model_rate = np.polynomial.chebyshev.chebval(nodes, derivative.transpose(2, 0, 1))
    delta = (model.reshape(3, -1) - pos) * AU_KM
    delta_rate = (model_rate.reshape(3, -1) - vel) * AU_KM / 86400
    max_km = np.max(np.linalg.norm(delta, axis=0))
    max_km_s = np.max(np.linalg.norm(delta_rate, axis=0))
    if max_km > .0001 or max_km_s > 1e-6:
        raise ValueError(f"Earth fit failed: {max_km:g} km, {max_km_s:g} km/s")
    return coarse.astype('<i4'), residual.astype('<i4'), max_km, max_km_s


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("kernel", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--start-year", type=int, required=True)
    parser.add_argument("--end-year", type=int, required=True)
    args = parser.parse_args()
    if args.start_year >= args.end_year:
        parser.error("--end-year must be after --start-year")
    start = make_data_pack.year_jd(args.start_year)
    end = make_data_pack.year_jd(args.end_year)
    count = math.ceil((end - start) / STRIDE)
    with SPK.open(str(args.kernel)) as kernel:
        for pair in ((0, 3), (3, 399), (0, 10)):
            segment = kernel[pair]
            if start < segment.start_jd or start + count * STRIDE > segment.end_jd:
                parser.error(f"the kernel's {pair} segment does not cover the requested years")
        coarse, residual, error, rate_error = fit(kernel, start, count)
    with tempfile.TemporaryDirectory() as tmp:
        temporary = Path(tmp)
        header = make_data_pack.HEADER.pack(start, STRIDE, count, TERMS)
        for label, coefficients in (("coarse", coarse), ("residual", residual)):
            for axis, values in zip("xyz", coefficients):
                (temporary / f"neo_earth_{axis}_{label}.gz").write_bytes(
                    gzip.compress(header + values.tobytes(), mtime=0))
        args.output.write_bytes(make_data_pack.build(temporary))
    make_data_pack.write_manifest(
        args.output, "VVDATA01", make_data_pack.source_hashes([args.kernel]),
        [args.start_year, args.end_year], coverage={
            "earth_heliocentric_icrf_tdb_jd": [start, start + count * STRIDE],
            "verified_position_error_km": float(error),
            "verified_velocity_error_km_per_s": float(rate_error),
        })
    print(f"{args.output}: {error * 1000:.4g} m and {rate_error * 1000:.4g} m/s "
          "maximum sampled fit errors")


if __name__ == "__main__":
    main()
