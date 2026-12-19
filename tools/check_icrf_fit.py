#!/usr/bin/env python3
"""Estimate error and size for a Cartesian ICRF fit without changing data packs."""

import argparse
import gzip
import json
from pathlib import Path

import numpy as np
from jplephem.spk import SPK

from check_de440_precision import (AU_KM, BODIES, DE440_SHA256, file_sha256,
                                   packed_states, residuals)
from generate_ephemeris import FIRST_JD, LAST_JD

# DE440 target, nominal segment days, integer coefficient scale. Store each
# axis's constant term as a double so it does not consume the integer range.
FITS = (
    (399, 16, 1e10), (301, 8, 5e11), (1, 16, 1e9), (2, 32, 1e9),
    (4, 32, 1e9), (5, 64, 1e9), (6, 64, 1e9), (7, 128, 1e9),
    (8, 128, 1e9), (9, 128, 1e9),
)
TERMS = 14


def positions(kernel, target, dates):
    if target == 301:
        moon = kernel[3, 301].compute(dates)
        earth = kernel[3, 399].compute(dates)
        return (moon - earth).T / AU_KM
    if target == 399:
        planet = kernel[0, 3].compute(dates) + kernel[3, 399].compute(dates)
    else:
        planet = kernel[0, target].compute(dates)
    return (planet - kernel[0, 10].compute(dates)).T / AU_KM


def fit_states(kernel, target, nominal, scale, epochs):
    count = round((LAST_JD - FIRST_JD) / nominal)
    stride = (LAST_JD - FIRST_JD) / count
    nodes = np.cos((np.arange(TERMS) + 0.5) * np.pi / TERMS)
    interpolate = np.linalg.inv(np.polynomial.chebyshev.chebvander(nodes, TERMS - 1))
    record = (epochs - FIRST_JD) / stride
    index = record.astype(int)
    x = 2 * (record - index) - 1
    states = np.empty((len(epochs), 6))
    raw_size = compressed_size = 0

    for first in range(0, count, 2048):
        centers = FIRST_JD + (np.arange(first, min(count, first + 2048)) + 0.5) * stride
        dates = centers[:, None] + nodes[None, :] * (stride / 2)
        sampled = positions(kernel, target, dates.ravel()).reshape(len(centers), TERMS, 3)
        coefficients = np.einsum('ij,njk->nik', interpolate, sampled)
        integers = np.rint(coefficients[:, 1:] * scale)
        limits = np.iinfo(np.int32)
        if np.any((integers < limits.min) | (integers > limits.max)):
            raise ValueError(f'Coefficient overflow for DE440 target {target}')
        encoded = integers.astype('<i4')
        chunk = coefficients[:, 0].astype('<f8').tobytes() + encoded.tobytes()
        raw_size += len(chunk)
        compressed_size += len(gzip.compress(chunk, compresslevel=6, mtime=0))

        mask = (index >= first) & (index < first + len(centers))
        if mask.any():
            coefficients[:, 1:] = encoded / scale
            c = coefficients[index[mask] - first].transpose(1, 0, 2)
            sample_x = x[mask, None]
            states[mask, :3] = np.polynomial.chebyshev.chebval(sample_x, c, tensor=False)
            rate = np.polynomial.chebyshev.chebder(c, scl=2 / stride, axis=0)
            states[mask, 3:] = np.polynomial.chebyshev.chebval(sample_x, rate, tensor=False)
    return states, raw_size, compressed_size


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('kernel', type=Path)
    parser.add_argument('benchmark_json', type=Path, help='report from check_de440_precision.py')
    args = parser.parse_args()
    if file_sha256(args.kernel) != DE440_SHA256:
        parser.error('the kernel must be the original DE440 SPK')
    report = json.loads(args.benchmark_json.read_text(encoding='utf-8'))
    epochs = np.sort(np.concatenate([sample['epochs_jd'] for sample in report['samples'].values()]))
    if (not len(epochs) or not np.isfinite(epochs).all() or
            epochs[0] < FIRST_JD or epochs[-1] >= LAST_JD):
        parser.error('benchmark epochs must be finite and inside the bundled DE440 range')

    with SPK.open(str(args.kernel)) as kernel:
        fits = {target: fit_states(kernel, target, days, scale, epochs)
                for target, days, scale in FITS}
        earth = fits[399][0]
        earth_from_jpl = packed_states(kernel[3, 399], epochs)
        earth_barycentric = packed_states(kernel[0, 3], epochs) + earth_from_jpl
        print(f'{len(epochs)} epochs per body, p95/max vs JPL DE440')
        for name, target in BODIES:
            if target == 301:
                expected = packed_states(kernel[3, 301], epochs) - earth_from_jpl
                actual = fits[target][0]
            else:
                expected = packed_states(kernel[0, target], epochs) - earth_barycentric
                actual = -earth if target == 10 else fits[target][0] - earth
            result = residuals(actual, expected, epochs)
            metrics = ' | '.join(f'{unit} {value["p95"]:.7f}/{value["max"]:.7f}'
                                 for unit, value in result.items())
            print(f'{name:<8} {metrics}')
        print('Estimated coefficient bytes (raw / gzip in chunks):',
              sum(fit[1] for fit in fits.values()), '/', sum(fit[2] for fit in fits.values()))


if __name__ == '__main__':
    main()
