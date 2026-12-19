#!/usr/bin/env python3
"""Measure native data loading, Linux process RSS and batch calculation time."""

import argparse
import ctypes as ct
import json
import math
import os
from pathlib import Path
import platform
import statistics
import time

D = ct.c_double
I = ct.c_int
P = ct.POINTER(D)
J2000 = 2451545.0
LAHIRI = 1
MOON = 1


def rss_bytes():
    path = Path('/proc/self/statm')
    if path.is_file():
        pages = int(path.read_text(encoding='ascii').split()[1])
        return pages * os.sysconf('SC_PAGE_SIZE')
    return None


def checked(status):
    if status:
        raise RuntimeError(f'Engine returned status {status}')


def timing(samples, calls=1):
    ms = sorted(elapsed * 1000 / calls for elapsed in samples)
    return {'median_ms': statistics.median(ms), 'p95_ms': ms[math.ceil(len(ms) * .95) - 1]}


def measure(run, calls, repeats):
    checked(run())  # Warm code and file-backed data before the steady-state samples.
    samples = []
    for _ in range(repeats):
        start = time.perf_counter()
        for _ in range(calls):
            checked(run())
        samples.append(time.perf_counter() - start)
    return timing(samples, calls)


def benchmark(library, pack, repeats):
    engine = ct.CDLL(os.fsdecode(library.resolve()))
    engine.vv_version.restype = ct.c_char_p
    engine.vv_load_data.argtypes = [ct.c_char_p]
    engine.vv_unload_data.restype = None
    engine.vv_positions.argtypes = [D, I, I, P]
    engine.vv_longitude_series.argtypes = [I, I, D, D, I, P]
    engine.vv_hindu_days.argtypes = [D, D, D, I, I, P]
    data_path = os.fsencode(pack.resolve())
    rss = {'before_load': rss_bytes()}
    loads = []
    for _ in range(repeats):
        engine.vv_unload_data()
        start = time.perf_counter()
        checked(engine.vv_load_data(data_path))
        loads.append(time.perf_counter() - start)
    rss['after_load'] = rss_bytes()
    positions, series, days = (D * 36)(), (D * 400)(), (D * 372)()
    workloads = {
        'positions_12': (lambda: engine.vv_positions(J2000, LAHIRI, 1, positions), 300),
        'longitude_series_400': (lambda: engine.vv_longitude_series(MOON, LAHIRI, J2000, .25,
                                                                    400, series), 20),
        'hindu_days_31': (lambda: engine.vv_hindu_days(J2000, 28.6139, 77.209, LAHIRI,
                                                       31, days), 3),
    }
    batches = {name: measure(run, calls, repeats) for name, (run, calls) in workloads.items()}
    rss['after_batch_work'] = rss_bytes()
    engine.vv_unload_data()
    rss['after_unload'] = rss_bytes()
    return {'engine_version': engine.vv_version().decode('ascii'),
            'platform': f'{platform.system()} {platform.machine()}',
            'pack': pack.name, 'pack_bytes': pack.stat().st_size, 'repeats': repeats,
            'first_load_ms': loads[0] * 1000, 'file_load': timing(loads),
            'rss_bytes': rss, 'batches': batches}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('library', type=Path)
    parser.add_argument('pack', type=Path)
    parser.add_argument('--repeats', type=int, default=9)
    args = parser.parse_args()
    if args.repeats < 2:
        parser.error('--repeats must be at least 2')
    print(json.dumps(benchmark(args.library, args.pack, args.repeats), indent=2))


if __name__ == '__main__':
    main()
