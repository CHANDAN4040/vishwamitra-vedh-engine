#!/usr/bin/env python3
"""Compare geometric geocentric position and velocity with the original DE440,
read at TDB (the engine takes TT and looks its coefficients up at TDB)."""

import argparse
import ctypes as ct
import hashlib
import json
import os
from functools import partial
from importlib.metadata import version
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np
from jplephem.spk import SPK

AU_KM = 149597870.7
DE440_SHA256 = 'a4ce9bf9b3282becc9f4b2ac3cebe03a2ae7599981aabd7265fd8482fff7c4b5'
FLAGS = 4096 | 16 | 32 | 2048  # ICRF | XYZ | TRUEPOS | SPEED.
D = ct.c_double
BODIES = (
    ('Sun', 10), ('Moon', 301), ('Mercury', 1), ('Venus', 2), ('Mars', 4),
    ('Jupiter', 5), ('Saturn', 6), ('Uranus', 7), ('Neptune', 8), ('Pluto', 9),
)


def file_sha256(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def load_library(library, pack):
    engine = ct.CDLL(os.fsdecode(library.resolve()))
    engine.vv_load_data.argtypes = [ct.c_char_p]
    engine.vv_set_delta_t.argtypes = [D]
    engine.vv_calc.argtypes = [D, ct.c_int, ct.c_int, ct.c_int, ct.POINTER(D)]
    if engine.vv_load_data(os.fsencode(pack.resolve())) != 0:
        raise RuntimeError(f'Engine could not load {pack}')
    # Geometric inertial vectors have no Earth rotation term. Evaluate all
    # engines at the same numeric dynamical Julian day as the SPK.
    if engine.vv_set_delta_t(0) != 0:
        raise RuntimeError('Could not align the engine evaluation time')
    return engine


def vedh_states(engine, epochs, body, _name):
    out = (D * 6)()
    states = []
    for jd in epochs:
        status = engine.vv_calc(jd, body, FLAGS, 0, out)
        if status != 0:
            raise RuntimeError(f'Vedh failed for body {body} at JD {jd}: {status}')
        states.append(out[:])
    return np.asarray(states)


def packed_states(segment, epochs):
    position, velocity = segment.compute_and_differentiate(epochs)
    return np.column_stack((position.T, velocity.T)) / AU_KM


def astronomy_comparator(epochs):
    import astronomy
    import erfa

    times = [astronomy.Time.FromTerrestrialTime(float(jd) - 2451545.0) for jd in epochs]
    # SOFA/ERFA bp06 gives ICRF to mean J2000 for column vectors. Multiplying
    # row vectors by that matrix maps Astronomy Engine's EQJ back to ICRF.
    bias, _, _ = erfa.bp06(2451545.0, 0.0)

    def components(state):
        return state.x, state.y, state.z, state.vx, state.vy, state.vz

    earth = np.asarray([components(astronomy.HelioState(astronomy.Body.Earth, t))
                        for t in times])

    def compare(body, name):
        if body == 1:
            states = np.asarray([components(astronomy.GeoMoonState(t)) for t in times])
        else:
            target = astronomy.Body[name]
            states = np.asarray([components(astronomy.HelioState(target, t))
                                 for t in times]) - earth
        return np.column_stack((states[:, :3] @ bias, states[:, 3:] @ bias))

    return compare


def swiss_comparator(epochs, empty_ephe_path):
    import swisseph3

    flags = (swisseph3.FLG_SWIEPH | swisseph3.FLG_TRUEPOS | swisseph3.FLG_J2000 |
             swisseph3.FLG_EQUATORIAL | swisseph3.FLG_XYZ | swisseph3.FLG_ICRS |
             swisseph3.FLG_SPEED)
    # Use the wheel's embedded DE441 rather than a machine's external files.
    # An optional external path could otherwise change the reference version.
    swisseph3.close()
    os.environ.pop('SE_EPHE_PATH', None)
    swisseph3.set_ephe_path(empty_ephe_path)

    def compare(body, name):
        states = []
        for jd in epochs:
            state, used = swisseph3.calc(float(jd), body, flags)
            if (used & flags) != flags:
                raise RuntimeError(f'Swiss Ephemeris changed modes for {name} at JD {jd}: {used}')
            states.append(state)
        return np.asarray(states)

    return compare


def summarize(errors, epochs):
    worst = int(np.argmax(errors))
    return dict(p95=float(np.percentile(errors, 95)), max=float(errors[worst]),
                worst_jd=float(epochs[worst]))


def residuals(actual, expected, epochs):
    if not np.isfinite(actual).all() or np.any(np.linalg.norm(actual[:, :3], axis=1) == 0):
        raise RuntimeError('Engine returned a non-finite state or a zero position')
    actual_position = actual[:, :3]
    expected_position = expected[:, :3]
    actual_range = np.linalg.norm(actual_position, axis=1)
    expected_range = np.linalg.norm(expected_position, axis=1)
    cross = np.linalg.norm(np.cross(actual_position, expected_position), axis=1)
    dot = np.einsum('ij,ij->i', actual_position, expected_position)
    angle = np.degrees(np.arctan2(cross, dot)) * 3600
    speed = np.linalg.norm(actual[:, 3:] - expected[:, 3:], axis=1) * (AU_KM * 1000 / 86400)
    return {'angle_arcsec': summarize(angle, epochs),
            'range_km': summarize(np.abs(actual_range - expected_range) * AU_KM, epochs),
            'velocity_m_s': summarize(speed, epochs)}


def tdb(epochs):
    """TT Julian days (the engine's argument, with Delta T 0) to TDB, the
    SPK's own time argument (ERFA dtdb, geocentric)."""
    import erfa
    return epochs + np.array([erfa.dtdb(jd, 0.0, 0.0, 0.0, 0.0, 0.0) for jd in epochs]) / 86400


def compare(kernel, epochs, engines):
    at = tdb(epochs)
    earth_relative = packed_states(kernel[3, 399], at)
    earth = packed_states(kernel[0, 3], at) + earth_relative
    metrics = {}
    for body, (name, target) in enumerate(BODIES):
        expected = (packed_states(kernel[3, 301], at) - earth_relative if body == 1
                    else packed_states(kernel[0, target], at) - earth)
        metrics[name] = {}
        for label, states in engines.items():
            results = residuals(states(body, name), expected, epochs)
            metrics[name][label] = results
            formatted = ' | '.join(
                f'{unit} {result["p95"]:.6f}/{result["max"]:.6f}'
                for unit, result in results.items()
            )
            print(f'{name:<8} {label:<17} {formatted}', flush=True)
    return metrics


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('kernel', type=Path)
    parser.add_argument('library', type=Path)
    parser.add_argument('pack', type=Path)
    parser.add_argument('--baseline-library', type=Path)
    parser.add_argument('--baseline-pack', type=Path,
                        help='data pack for the baseline library (default: current pack)')
    parser.add_argument('--compare-engines', action='store_true',
                        help='compare Astronomy Engine and Swiss Ephemeris on the modern sample')
    parser.add_argument('--json', type=Path, help='save per-body results, sample epochs and checksums')
    args = parser.parse_args()
    if args.baseline_pack is not None and args.baseline_library is None:
        parser.error('--baseline-pack requires --baseline-library')
    baseline_pack = args.baseline_pack or args.pack
    if (args.baseline_library is not None and args.library.samefile(args.baseline_library)
            and not args.pack.samefile(baseline_pack)):
        parser.error('use separate library files when comparing different packs')
    if file_sha256(args.kernel) != DE440_SHA256:
        parser.error('the kernel must match the bundled pack’s DE440 SHA-256')

    inputs = {'kernel_sha256': DE440_SHA256, 'library_sha256': file_sha256(args.library),
              'pack_sha256': file_sha256(args.pack)}
    libraries = {'current': load_library(args.library, args.pack)}
    if args.baseline_library is not None:
        libraries['baseline'] = load_library(args.baseline_library, baseline_pack)
        inputs['baseline_library_sha256'] = file_sha256(args.baseline_library)
        inputs['baseline_pack_sha256'] = file_sha256(baseline_pack)

    rng = np.random.default_rng(440)
    # Keep the existing samples, away from the SPK endpoints where finite
    # differences or light-time calculations may need adjoining data.
    modern = np.sort(rng.uniform(2415020.5, 2488434.5, 720))
    extended = np.sort(np.append(rng.uniform(2287550.0, 2688610.0, 360), 2451545.0))
    report = {'inputs': inputs, 'versions': {'numpy': version('numpy'),
              'jplephem': version('jplephem')}, 'samples': {}}
    if args.compare_engines:
        report['versions'].update({name: version(name)
                                   for name in ('astronomy-engine', 'pyswisseph3', 'pyerfa')})

    with SPK.open(str(args.kernel)) as kernel, TemporaryDirectory() as empty_ephe_path:
        for label, epochs in (('modern', modern), ('extended', extended)):
            active = {name: partial(vedh_states, library, epochs)
                      for name, library in libraries.items()}
            if args.compare_engines and label == 'modern':
                active['astronomy-engine'] = astronomy_comparator(epochs)
                active['swiss-ephemeris'] = swiss_comparator(epochs, empty_ephe_path)
            print(f'\n{label}: {len(epochs)} epochs per body, p95/max vs JPL DE440')
            report['samples'][label] = {'epochs_jd': epochs.tolist(),
                                        'bodies': compare(kernel, epochs, active)}

    if args.json:
        args.json.write_text(json.dumps(report, indent=2, allow_nan=False) + '\n',
                             encoding='utf-8')


if __name__ == '__main__':
    main()
