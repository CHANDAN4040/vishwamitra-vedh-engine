"""Generate optional astronomical-object tables from local JPL kernels."""
import argparse
import gzip
import hashlib
import struct
from pathlib import Path

import numpy as np
from jplephem.spk import SPK

from generate_ephemeris import ROOT, apparent_position

START = 2458849.5  # 2020-01-01 TDB
STOP = 2466154.5  # 2040-01-01 TDB
MOONS = (('io', 501, 1.0), ('europa', 502, 2.0),
         ('ganymede', 503, 4.0), ('callisto', 504, 4.0))
ASTEROIDS = {'ceres': 20000001, 'pallas': 20000002, 'juno': 20000003,
             'vesta': 20000004, 'chiron': 20002060,
             'astraea': 20000005, 'iris': 20000007, 'flora': 20000008, 'hygiea': 20000010,
             'psyche': 20000016, 'eros': 20000433, 'haumea': 20136108, 'eris': 20136199}


def write_tables(name, values, first, end, interval, terms, scales, budgets, wrap=False):
    count = int(np.floor((end - first) / interval))
    centers = first + (np.arange(count) + 0.5) * interval
    nodes = np.cos((np.arange(terms) + 0.5) * np.pi / terms)
    checks = np.linspace(-1, 1, 23)
    dates = (centers[:, None] + nodes * interval / 2).ravel()
    validation_dates = (centers[:, None] + checks * interval / 2).ravel()
    if count <= 0:
        raise ValueError('Coefficient range contains no full interval')
    for i, (samples, reference) in enumerate(zip(values(dates), values(validation_dates), strict=True)):
        samples = samples.reshape(count, terms)
        if wrap and i == 0:
            samples = np.degrees(np.unwrap(np.radians(samples), axis=1))
        coefficients = np.polynomial.chebyshev.chebfit(nodes, samples.T, terms - 1).T
        rounded = np.rint(coefficients * scales[i])
        if np.max(np.abs(rounded)) >= 2**31:
            raise ValueError(f'{name} coefficient overflow')
        encoded = rounded.astype('<i4')
        residual = np.polynomial.chebyshev.chebval(checks, encoded.T / scales[i]).ravel() - reference
        if wrap and i == 0:
            residual = (residual + 180) % 360 - 180
        error = float(np.max(np.abs(residual)))
        if error > budgets[i]:
            raise ValueError(f'{name} component {i} exceeds budget: {error}')
        payload = struct.pack('<ddII', first, interval, count, terms) + encoded.tobytes()
        destination = ROOT / 'data' / f'{name}_{i}.gz'
        destination.write_bytes(gzip.compress(payload, compresslevel=9, mtime=0))
        print(f'{name} component {i}: error {error:.7g}, {destination.stat().st_size} bytes', flush=True)


def generate_moons(path):
    with path.open('rb') as stream:
        print('JUP365 SHA-256:', hashlib.file_digest(stream, 'sha256').hexdigest(), flush=True)
    kernel = SPK.open(path)
    try:
        for name, target, interval in MOONS:
            def position(dates):
                return kernel[5, target].compute(dates) - kernel[5, 599].compute(dates)
            write_tables(name, position, START, STOP, interval, 11, (100,)*3, (10,)*3)
    finally:
        kernel.close()


def generate_asteroid(de_path, name, path):
    import spiceypy as spice  # Only the offline SPK Type 21 data preparation step.

    with path.open("rb") as stream:
        print(f"{name} SHA-256:", hashlib.file_digest(stream, "sha256").hexdigest(), flush=True)
    de = SPK.open(de_path)
    spice.furnsh(str(path))
    try:
        target = ASTEROIDS[name]
        # Horizons Type 21 small-body kernels in this workflow are Sun-centred.
        def heliocentric(dates):
            times = (dates - 2451545) * 86400
            vectors, _ = spice.spkpos(str(target), times, 'J2000', 'NONE', 'SUN')
            return np.asarray(vectors).T

        class Kernel:
            def __getitem__(self, key):
                if key == (0, target):
                    class Segment:
                        @staticmethod
                        def compute(dates):
                            return heliocentric(dates) + de[0, 10].compute(dates)
                    return Segment()
                return de[key]

        coverage = spice.spkcov(str(path), target)
        if spice.wncard(coverage) != 1:
            raise ValueError(f'{name} requires one contiguous coverage window')
        start, stop = spice.wnfetd(coverage, 0)
        first = 2451545 + start / 86400 + 1  # Reserve light-time padding.
        end = 2451545 + stop / 86400 - 0.1
        write_tables(name, lambda dates: apparent_position(Kernel(), target, dates),
                     first, end, 8.0, 10, (1e6, 1e6, 1e7), (0.0005, 0.0005, 3e-6), wrap=True)
    finally:
        spice.unload(str(path))
        de.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--jup365', type=Path)
    parser.add_argument('--de440', type=Path)
    parser.add_argument('--asteroid', nargs=2, action='append', metavar=('NAME', 'SPK'))
    args = parser.parse_args()
    if args.jup365:
        generate_moons(args.jup365)
    if args.asteroid and not args.de440:
        parser.error('--asteroid requires --de440')
    for name, path in args.asteroid or []:
        generate_asteroid(args.de440, name, Path(path))


if __name__ == '__main__':
    main()
