#!/usr/bin/env python3
"""Speed of the same work in three engines, from Python: Vishwamitra Vedh
(ctypes, plus its batch call), Swiss Ephemeris (pyswisseph3, a C
extension, embedded DE441 compressed files) and Astronomy Engine (pure
Python). Each case runs a fixed-seed set of epochs; the median of several
repeats is reported per call. Python call overhead is included for all
three, so the native engine figures (tools/benchmark_runtime.py) are
lower still.

    python tools/compare_speed.py build/libvishwamitra_vedh.so build/vishwamitra-vedh-de440.vvd \\
        --json speed.json

Requires the pinned tools/requirements-benchmark.txt.
"""
import argparse
import ctypes as ct
import json
import platform
import random
import statistics
import time

import astronomy
import swisseph3 as swe

D, I = ct.c_double, ct.c_int
BODIES = 10          # Sun, Moon, Mercury ... Pluto
DELHI = (28.6139, 77.209, 216.0)


def median_per_call(run, calls, repeats=7):
    samples = []
    for _ in range(repeats):
        start = time.perf_counter()
        run()
        samples.append((time.perf_counter() - start) / calls * 1e6)
    return statistics.median(samples)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('library')
    parser.add_argument('pack')
    parser.add_argument('--epochs', type=int, default=200)
    parser.add_argument('--json')
    args = parser.parse_args()
    rng = random.Random(18)
    epochs = [2415020.5 + rng.uniform(0, 73050) for _ in range(args.epochs)]

    lib = ct.CDLL(args.library)
    lib.vv_load_data.argtypes = [ct.c_char_p]
    assert lib.vv_load_data(args.pack.encode()) == 0
    lib.vv_calc.argtypes = [D, I, I, I, D * 6]
    lib.vv_positions.argtypes = [D, I, I, D * 36]
    lib.vv_houses.argtypes = [D, D, D, I, I, D * 12]
    lib.vv_rise_transit.argtypes = [D, D, D, I, I, D, I, ct.POINTER(D)]
    out6, out36, out12, event = (D * 6)(), (D * 36)(), (D * 12)(), D()
    swe.set_ephe_path(None)
    sw_flags = swe.FLG_SWIEPH | swe.FLG_SPEED

    a_bodies = [astronomy.Body.Sun, astronomy.Body.Moon, astronomy.Body.Mercury, astronomy.Body.Venus,
                astronomy.Body.Mars, astronomy.Body.Jupiter, astronomy.Body.Saturn,
                astronomy.Body.Uranus, astronomy.Body.Neptune, astronomy.Body.Pluto]
    a_times = [astronomy.Time(jd - 2451545.0) for jd in epochs]
    observer = astronomy.Observer(*DELHI)

    n = len(epochs)
    results = {}

    # Apparent geocentric ecliptic longitude, latitude, distance and speeds
    # of the ten bodies (Astronomy Engine: apparent ecliptic of date, no speeds).
    results['apparent_position'] = {
        'vishwamitra_vedh': median_per_call(
            lambda: [lib.vv_calc(jd, b, 2048, 0, out6) for jd in epochs for b in range(BODIES)],
            n * BODIES),
        'vishwamitra_vedh_batch': median_per_call(
            lambda: [lib.vv_positions(jd, 0, 1, out36) for jd in epochs], n * 9),
        'swiss_ephemeris': median_per_call(
            lambda: [swe.calc_ut(jd, b, sw_flags) for jd in epochs for b in range(BODIES)],
            n * BODIES),
        'astronomy_engine': median_per_call(
            lambda: [astronomy.Ecliptic(astronomy.GeoVector(b, t, True)) for t in a_times
                     for b in a_bodies], n * BODIES, repeats=3),
    }
    # Placidus cusps at Delhi.
    results['houses_placidus'] = {
        'vishwamitra_vedh': median_per_call(
            lambda: [lib.vv_houses(jd, DELHI[0], DELHI[1], 2, 0, out12) for jd in epochs], n),
        'swiss_ephemeris': median_per_call(
            lambda: [swe.houses(jd, DELHI[0], DELHI[1], b'P') for jd in epochs], n),
    }
    # Next sunrise at Delhi.
    results['sunrise'] = {
        'vishwamitra_vedh': median_per_call(
            lambda: [lib.vv_rise_transit(jd, DELHI[0], DELHI[1], 0, 0, 0.0, 0, ct.byref(event))
                     for jd in epochs[:50]], 50, repeats=5),
        'swiss_ephemeris': median_per_call(
            lambda: [swe.rise_trans(jd, swe.SUN, swe.CALC_RISE, (DELHI[1], DELHI[0], DELHI[2]))
                     for jd in epochs[:50]], 50, repeats=5),
        'astronomy_engine': median_per_call(
            lambda: [astronomy.SearchRiseSet(astronomy.Body.Sun, observer, astronomy.Direction.Rise,
                                             t, 1.5) for t in a_times[:50]], 50, repeats=3),
    }
    report = {'unit': 'microseconds per call (median of repeats), from Python',
              'epochs': n, 'machine': platform.platform(), 'python': platform.python_version(),
              'versions': {'pyswisseph3': swe.version, 'astronomy-engine': '2.1.19'},
              'cases': results}
    print(json.dumps(report, indent=2))
    if args.json:
        with open(args.json, 'w', encoding='utf-8') as stream:
            json.dump(report, stream, indent=2)


if __name__ == '__main__':
    main()
