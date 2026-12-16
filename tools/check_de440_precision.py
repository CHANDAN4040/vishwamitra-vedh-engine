#!/usr/bin/env python3
"""Measure geometric ICRF positions against the bundled pack's source SPK.

Install tools/requirements.txt, then pass the original JPL de440.bsp,
the engine shared library and the packed DE440 coefficients. An optional
baseline library uses the same coefficient pack and the same epochs.
"""
import argparse
import ctypes as ct
import hashlib
import os
from pathlib import Path

import numpy as np
from jplephem.spk import SPK

AU_KM = 149597870.7
DE440_SHA256 = 'a4ce9bf9b3282becc9f4b2ac3cebe03a2ae7599981aabd7265fd8482fff7c4b5'
FLAGS = 4096 | 16 | 32  # VV_FLG_ICRF | VV_FLG_XYZ | VV_FLG_TRUEPOS.
D = ct.c_double
BODIES = (
    ('Sun', 10), ('Moon', 301), ('Mercury', 1), ('Venus', 2), ('Mars', 4),
    ('Jupiter', 5), ('Saturn', 6), ('Uranus', 7), ('Neptune', 8), ('Pluto', 9),
)


def load_library(library, pack):
    engine = ct.CDLL(os.fsdecode(library.resolve()))
    engine.vv_load_data.argtypes = [ct.c_char_p]
    engine.vv_set_delta_t.argtypes = [D]
    engine.vv_calc.argtypes = [D, ct.c_int, ct.c_int, ct.c_int, ct.POINTER(D)]
    if engine.vv_load_data(os.fsencode(pack.resolve())) != 0:
        raise RuntimeError(f'Engine could not load {pack}')
    # These geometric vectors have no Earth rotation term. Zero ΔT lets
    # vv_calc evaluate the exact numeric SPK epochs without a TT/TDB offset.
    if engine.vv_set_delta_t(0) != 0:
        raise RuntimeError('Could not align the engine evaluation time')
    return engine


def positions(engine, body, epochs):
    out = (D * 6)()
    values = []
    for jd in epochs:
        status = engine.vv_calc(jd, body, FLAGS, 0, out)
        if status != 0:
            raise RuntimeError(f'Position failed for body {body} at JD {jd}: {status}')
        values.append(out[:3])
    return np.asarray(values) * AU_KM


def compare(kernel, engine, baseline):
    rng = np.random.default_rng(440)
    # Cover the modern era and the wider bundled interval, away from the
    # SPK endpoints where some operations require adjoining samples.
    epochs = np.sort(np.concatenate([rng.uniform(2415020.5, 2488434.5, 720),
                                     rng.uniform(2287550.0, 2688610.0, 360), [2451545.0]]))
    earth_relative = kernel[3, 399].compute(epochs)
    earth = kernel[0, 3].compute(epochs) + earth_relative
    metrics = {}
    for body, (name, target) in enumerate(BODIES):
        expected = ((kernel[3, 301].compute(epochs) - earth_relative) if body == 1
                    else (kernel[0, target].compute(epochs) - earth)).T
        if body == 1:
            vector = expected[np.searchsorted(epochs, 2451545.0)] / AU_KM
            print('DE440 Moon at J2000 (ICRF AU):', *(f'{value:.15g}' for value in vector))
        variants = [('current', engine)]
        if baseline is not None:
            variants.insert(0, ('baseline', baseline))
        for label, library in variants:
            actual = positions(library, body, epochs)
            cross = np.linalg.norm(np.cross(actual, expected), axis=1)
            dot = np.einsum('ij,ij->i', actual, expected)
            angle = np.degrees(np.arctan2(cross, dot)) * 3600
            range_error = np.abs(np.linalg.norm(expected, axis=1) - np.linalg.norm(actual, axis=1))
            summary = (np.percentile(angle, 95), np.max(angle),
                       np.percentile(range_error, 95), np.max(range_error))
            metrics[name, label] = summary
            print(f'{name:<8} {label:<8} angular p95 {summary[0]:.6f}" max {summary[1]:.6f}" | '
                  f'range p95 {summary[2]:.5f} km max {summary[3]:.5f} km', flush=True)
    print(f'{len(epochs)} epochs per body compared with the original JPL DE440 kernel.')
    return metrics


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('kernel', type=Path)
    parser.add_argument('library', type=Path)
    parser.add_argument('pack', type=Path)
    parser.add_argument('--baseline-library', type=Path)
    args = parser.parse_args()
    with args.kernel.open('rb') as stream:
        if hashlib.file_digest(stream, 'sha256').hexdigest() != DE440_SHA256:
            parser.error('the kernel must match the bundled pack’s DE440 SHA-256')
    engine = load_library(args.library, args.pack)
    baseline = load_library(args.baseline_library, args.pack) if args.baseline_library else None
    kernel = SPK.open(str(args.kernel))
    try:
        compare(kernel, engine, baseline)
    finally:
        kernel.close()


if __name__ == '__main__':
    main()
