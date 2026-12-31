"""Build read-only angular coefficients from JPL DE440. Never run at app startup.

Requires jplephem, NumPy and pyerfa in a separate data preparation environment.
"""
import argparse
import gzip
import hashlib
import struct
from pathlib import Path

import erfa
import numpy as np
from jplephem.spk import SPK

ROOT = Path(__file__).resolve().parents[1]
# The full DE440 span (JD 2287184.5 to 2688976.5). The lower edge leaves room
# for the light time to Pluto; together the two edges cover civil dates
# 1550-01-01 to 2649-12-31 (proleptic Gregorian) in every time zone.
FIRST_JD = 2287184.8
LAST_JD = 2688975.5
AU_KM = 149597870.7
C_KM_DAY = 299792.458 * 86400
# name, DE440 body, nominal days per segment, Chebyshev terms, component.
# Each channel stretches its segment slightly so that whole segments fill
# exactly FIRST_JD to LAST_JD.
# Only the Moon is fitted geocentrically. The Sun and planets are derived in
# the engine from the heliocentric and barycentric channels
# (tools/generate_heliocentric.py), with light time and aberration.
CHANNELS = (
    ('moon', 301, 8, 11, 0),
    ('moon_latitude', 301, 8, 11, 1),
    ('moon_distance', 301, 8, 10, 2),
)
# The true node is computed in the engine from the Moon's channels.
EXTENDED_CHANNELS = ()


def true_node(kernel, dates):
    position, velocity = kernel[3, 301].compute_and_differentiate(dates)
    angular_momentum = np.cross(position.T, velocity.T)
    normal_of_date = np.einsum(
        'nij,nj->ni', erfa.ecm06(2451545.0, dates - 2451545.0), angular_momentum,
    )
    return np.degrees(np.arctan2(normal_of_date[:, 0], -normal_of_date[:, 1]))


def apparent_position(kernel, target, dates):
    earth_mb, earth_mb_v = kernel[0, 3].compute_and_differentiate(dates)
    earth_rel, earth_rel_v = kernel[3, 399].compute_and_differentiate(dates)
    earth = earth_mb + earth_rel
    velocity = earth_mb_v + earth_rel_v

    def barycentric(at):
        if target == 301:
            return kernel[0, 3].compute(at) + kernel[3, 301].compute(at)
        return kernel[0, target].compute(at)

    ray = barycentric(dates) - earth
    for _ in range(3):
        ray = barycentric(dates - np.linalg.norm(ray, axis=0) / C_KM_DAY) - earth
    distance = np.linalg.norm(ray, axis=0)
    # First-order stellar aberration; deflection is omitted. The dates are the
    # kernel's own argument, TDB: the engine reads these coefficients at TDB.
    direction = ray / distance
    beta = velocity / C_KM_DAY
    direction += beta - direction * np.sum(direction * beta, axis=0)
    ecliptic = np.einsum('nij,jn->in', erfa.ecm06(2451545.0, dates - 2451545.0), direction)
    return (
        np.degrees(np.arctan2(ecliptic[1], ecliptic[0])),
        np.degrees(np.arctan2(ecliptic[2], np.hypot(ecliptic[0], ecliptic[1]))),
        distance / AU_KM,
    )


def segments(nominal):
    count = int(round((LAST_JD - FIRST_JD) / nominal))
    return count, (LAST_JD - FIRST_JD) / count


def fit(kernel, name, target, interval, terms, component, values=None, scale=None,
        angular=None, budget=None, output_dir=None, fine_scale=None):
    count, interval = segments(interval)
    if scale is None:
        scale = 1e10 if name == 'moon_distance' else 1e7 if component == 2 else 1e6
    if angular is None:
        angular = component in (0, 3)

    if values is None:
        def values(dates):
            if component == 3:
                return true_node(kernel, dates)
            return apparent_position(kernel, target, dates)[component]
    nodes = np.cos((np.arange(terms) + 0.5) * np.pi / terms)
    centers = FIRST_JD + (np.arange(count) + 0.5) * interval
    coeffs = []
    corrections = []
    largest_error = 0.0
    checks = np.array([-1.0, -0.79, -0.31, 0.04, 0.43, 0.88, 1.0])
    for start in range(0, count, 1024):
        batch = centers[start:start + 1024]
        samples = values((batch[:, None] + nodes * interval / 2).ravel()).reshape(-1, terms)
        if angular:
            samples = np.degrees(np.unwrap(np.radians(samples), axis=1))
        coeff = np.polynomial.chebyshev.chebfit(nodes, samples.T, terms - 1).T
        quantized = np.rint(coeff * scale).astype('<i4')
        coeffs.append(quantized)
        fitted = quantized / scale
        if fine_scale is not None:
            correction = np.rint((coeff - fitted) * fine_scale)
            if not np.all(np.abs(correction) <= 2147483647):
                raise ValueError(f'{name} correction overflow')
            corrections.append(correction.astype('<i4'))
            fitted += correction / fine_scale
        expected = values((batch[:, None] + checks * interval / 2).ravel())
        residual = (np.polynomial.chebyshev.chebval(checks, fitted.T).ravel() - expected)
        if angular:
            residual = (residual + 180) % 360 - 180
        largest_error = max(largest_error, float(np.max(np.abs(residual))))
    if budget is None:
        budget = 5e-9 if name == 'moon_distance' else 3e-6 if component == 2 else 0.0005
    if largest_error > budget:
        raise RuntimeError(f'{name} interpolation error exceeded budget: {largest_error}')
    header = struct.pack('<ddII', FIRST_JD, interval, count, terms)
    if corrections:
        fine = (output_dir or ROOT / 'data') / (name + '_fine.gz')
        fine.write_bytes(gzip.compress(header + np.concatenate(corrections).tobytes(), mtime=0))
    data = header + np.concatenate(coeffs).tobytes()
    dest = (output_dir or ROOT / 'data') / (name + '.gz')
    dest.write_bytes(gzip.compress(data, compresslevel=9, mtime=0))
    print(f'{name}: {dest.stat().st_size} bytes; maximum sampled fit error {largest_error:.8g}', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('kernel', type=Path)
    parser.add_argument('--extended-only', action='store_true')
    parser.add_argument('--channel', action='append', help='Generate only the selected channels')
    args = parser.parse_args()
    with args.kernel.open('rb') as stream:
        print('DE440 SHA-256:', hashlib.file_digest(stream, 'sha256').hexdigest(), flush=True)
    (ROOT / 'data').mkdir(exist_ok=True)
    kernel = SPK.open(args.kernel)
    try:
        selected = EXTENDED_CHANNELS if args.extended_only else CHANNELS + EXTENDED_CHANNELS
        for channel in selected:
            if not args.channel or channel[0] in args.channel:
                fit(kernel, *channel)
    finally:
        kernel.close()


if __name__ == '__main__':
    main()
