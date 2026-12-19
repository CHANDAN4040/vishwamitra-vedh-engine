#!/usr/bin/env python3
"""Compare Vedh minor-body states with frozen JPL Horizons geometric vectors."""

import argparse
import ctypes as ct
import json
import os
from pathlib import Path

import numpy as np

from check_de440_precision import (AU_KM, file_sha256, load_library, residuals,
                                   summarize, vedh_states)

FIXTURE = Path(__file__).resolve().parents[1] / 'tests' / 'minor_horizons_cases.json'


def load_elements(engine, paths):
    engine.vv_load_asteroids.argtypes = [ct.c_char_p]
    engine.vv_add_asteroids.argtypes = [ct.c_char_p]
    engine.vv_find_minor.argtypes = [ct.c_char_p, ct.POINTER(ct.c_int)]
    engine.vv_minor_info.argtypes = [ct.c_int, ct.POINTER(ct.c_double)]
    for index, path in enumerate(paths):
        loader = engine.vv_add_asteroids if index else engine.vv_load_asteroids
        if loader(os.fsencode(path.resolve())) != 0:
            raise RuntimeError(f'Could not load orbital elements from {path}')


def report_metrics(actual, expected, epochs):
    summary = residuals(actual, expected, epochs)
    position_error = np.linalg.norm(actual[:, :3] - expected[:, :3], axis=1) * AU_KM
    summary['position_vector_km'] = summarize(position_error, epochs)
    rows = [{'jd_tdb': float(jd), 'position_vector_km': float(error)}
            for jd, error in zip(epochs, position_error)]
    return {'summary': summary, 'samples': rows}


def compare_seed(engine, seed, epochs, expected, catalogue, reuse_cache):
    engine.vv_set_user_barycentric_state.argtypes = [ct.c_int] + [ct.c_double] * 7
    engine.vv_clear_user_orbit.argtypes = [ct.c_int]
    selected = epochs >= seed[0]
    epochs, expected = epochs[selected], expected[selected]
    if not len(epochs):
        raise ValueError('The comparison needs samples at or after the seed epoch')
    slot = 0
    if engine.vv_set_user_barycentric_state(slot, *seed) != 0:
        raise RuntimeError('Could not seed the minor-body integrator')
    try:
        if reuse_cache:
            actual = vedh_states(engine, epochs, 60 + slot, 'seeded orbit')
        else:
            states = []
            for jd in epochs:
                if engine.vv_set_user_barycentric_state(slot, *seed) != 0:
                    raise RuntimeError('Could not reset the minor-body integrator')
                states.append(vedh_states(engine, [jd], 60 + slot, 'seeded orbit')[0])
            actual = np.asarray(states)
    finally:
        engine.vv_clear_user_orbit(slot)
    before = report_metrics(catalogue[selected], expected, epochs)
    after = report_metrics(actual, expected, epochs)
    return {'seed_jd_tdb': seed[0], 'catalogue': before, 'barycentric_seed': after}


def compare(engine, entry, element_packs, reuse_cache, compare_seeds):
    name = entry['name']
    body = ct.c_int()
    if engine.vv_find_minor(entry['designation'].encode('ascii'), ct.byref(body)) != 0:
        raise RuntimeError(f'Loaded orbital element packs do not contain {name}')
    info = (ct.c_double * 9)()
    if engine.vv_minor_info(body.value, info) != 0:
        raise RuntimeError(f'Could not read the loaded element epoch for {name}')
    vectors = np.asarray(entry['states'])
    epochs, expected = vectors[:, 0], vectors[:, 1:]
    if reuse_cache:
        actual = vedh_states(engine, epochs, body.value, name)
    else:
        # Each dated reference starts from the same orbital elements.
        # A near encounter can amplify errors due to reusing older states.
        states = []
        for jd in epochs:
            load_elements(engine, element_packs)
            states.append(vedh_states(engine, [jd], body.value, name)[0])
        actual = np.asarray(states)
    result = report_metrics(actual, expected, epochs)
    summary = result['summary']
    print(f'{name:<8} {len(epochs):2} epochs | element JD {info[0]:.1f} | ' +
          ' | '.join(f'{metric} {value["p95"]:.6f}/{value["max"]:.6f}'
                     for metric, value in summary.items()))
    result.update(target=entry['horizons_target'], element_jd=info[0])
    if compare_seeds and 'barycentric_seed' in entry:
        seeded = compare_seed(engine, entry['barycentric_seed'], epochs, expected,
                              actual, reuse_cache)
        result['seed_comparison'] = seeded
        before = seeded['catalogue']['summary']['position_vector_km']['max']
        after = seeded['barycentric_seed']['summary']['position_vector_km']['max']
        print(f'{name:<8} maximum position difference from seed epoch: '
              f'{before:.3f} km (catalogue) / {after:.3f} km (barycentric seed)')
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('library', type=Path)
    parser.add_argument('planetary_pack', type=Path)
    parser.add_argument('element_packs', type=Path, nargs='+')
    parser.add_argument('--reuse-cache', action='store_true', help='carry the integrator state from one date to the next')
    parser.add_argument('--compare-seeds', action='store_true', help='also evaluate ICRF state initialization')
    parser.add_argument('--json', type=Path, help='save residuals and input checksums')
    args = parser.parse_args()
    fixture = json.loads(FIXTURE.read_text(encoding='utf-8'))
    engine = load_library(args.library, args.planetary_pack)
    load_elements(engine, args.element_packs)
    print('Geometric geocentric ICRF vs JPL Horizons, p95/max')
    results = {entry['name']: compare(engine, entry, args.element_packs, args.reuse_cache, args.compare_seeds)
               for entry in fixture['objects']}
    if args.json:
        inputs = [args.library, args.planetary_pack, *args.element_packs, FIXTURE]
        report = {'source': fixture['source'], 'retrieved': fixture['retrieved'],
                  'reuse_cache': args.reuse_cache,
                  'inputs': [{'file': file.name, 'sha256': file_sha256(file)} for file in inputs],
                  'objects': results}
        args.json.write_text(json.dumps(report, indent=2, allow_nan=False) + '\n',
                             encoding='utf-8')


if __name__ == '__main__':
    main()
