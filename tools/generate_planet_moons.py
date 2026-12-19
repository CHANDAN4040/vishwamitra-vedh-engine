#!/usr/bin/env python3
"""Build the optional planetary-moons data pack (load with vv_add_data):
geometric planet-centred J2000/ICRF positions of the moons of Mars,
Saturn, Uranus and Neptune, fitted with Chebyshev series to JPL satellite
ephemerides. Never run at app startup.

    python3 tools/generate_planet_moons.py --mars mar097.bsp --saturn sat441l.bsp \\
        --uranus ura111.bsp --neptune Triton.nep097.30kyr.bsp --neptune nep101.bsp --start-year 1975 --end-year 2075 \\
        vishwamitra-vedh-moons.vvd

Kernels: https://ssd.jpl.nasa.gov/ftp/eph/satellites/bsp/. Each moon's
segment length and number of terms are chosen for the fewest bytes with a
fit error under 5 km; coefficients are stored in units of 0.1 km.
Requires jplephem and NumPy.
"""
import argparse
import gzip
import tempfile
from pathlib import Path

import numpy as np
from jplephem.spk import SPK

import make_data_pack
from make_data_pack import year_jd
from make_extended_pack import Kernel

# name, kernel option, planet centre (system barycentre), moon, planet body
MOONS = [
    ('phobos', 'mars', 4, 401, 499), ('deimos', 'mars', 4, 402, 499),
    ('mimas', 'saturn', 6, 601, 699), ('enceladus', 'saturn', 6, 602, 699),
    ('tethys', 'saturn', 6, 603, 699), ('dione', 'saturn', 6, 604, 699),
    ('rhea', 'saturn', 6, 605, 699), ('titan', 'saturn', 6, 606, 699),
    ('hyperion', 'saturn', 6, 607, 699), ('iapetus', 'saturn', 6, 608, 699),
    ('phoebe', 'saturn', 6, 609, 699),
    ('miranda', 'uranus', 7, 705, 799), ('ariel', 'uranus', 7, 701, 799),
    ('umbriel', 'uranus', 7, 702, 799), ('titania', 'uranus', 7, 703, 799),
    ('oberon', 'uranus', 7, 704, 799),
    ('triton', 'neptune', 8, 801, 899), ('nereid', 'neptune', 8, 802, 899),
]
SCALE = 10          # 0.1 km
TOLERANCE = 5.0     # km (0.01″ seen from Earth for Mars, less beyond)


def offsets(kernel, centre, moon, planet):
    def position(dates):
        return (kernel[centre, moon].compute(dates)[:3] - kernel[centre, planet].compute(dates)[:3])
    return position


def fit(position, first, last, interval, terms, check_only=None):
    count = int(np.ceil((last - first) / interval))
    interval = (last - first) / count
    nodes = np.cos((np.arange(terms) + 0.5) * np.pi / terms)
    checks = np.linspace(-1, 1, 9)
    indices = range(count) if check_only is None else check_only
    blocks, worst = [], 0.0
    idx = np.array(list(indices))
    for start in range(0, len(idx), 2048):
        chunk = idx[start:start + 2048]
        centres = first + (chunk + 0.5) * interval
        samples = position((centres[:, None] + nodes * interval / 2).ravel())
        coeff = []
        for axis in range(3):
            values = samples[axis].reshape(-1, terms)
            c = np.polynomial.chebyshev.chebfit(nodes, values.T, terms - 1).T
            q = np.rint(c * SCALE)
            if np.abs(q).max() >= 2 ** 31:
                raise OverflowError
            expected = position((centres[:, None] + checks * interval / 2).ravel())[axis]
            got = np.polynomial.chebyshev.chebval(checks, (q / SCALE).T).ravel()
            worst = max(worst, float(np.abs(got - expected).max()))
            coeff.append(q.astype('<i4'))
        blocks.append(coeff)
    return count, worst, blocks


def choose(position, first, last, period, tolerance=TOLERANCE):
    """Segment length and terms with the fewest bytes per day under the
    tolerance, tried on a sample of segments; the tolerance doubles for a
    moon whose source data are rougher than that (Phoebe)."""
    best = None
    for fraction in (0.125, 0.25, 0.5, 1, 2, 4, 8, 16):
        interval = period * fraction
        if interval > (last - first) / 2:
            break
        count = int(np.ceil((last - first) / interval))
        sample = sorted(set(np.linspace(0, count - 1, min(count, 60)).astype(int)))
        for terms in range(6, 19):
            try:
                _, worst, _ = fit(position, first, last, interval, terms, sample)
            except OverflowError:
                break
            if worst < tolerance * 0.7:
                cost = terms / interval
                if best is None or cost < best[0]:
                    best = (cost, interval, terms)
                break
    if best is None:
        return choose(position, first, last, period, tolerance * 2)
    return best[1], best[2]


def period_of(position, first):
    """Orbital period from the mean motion over a few hundred days."""
    t = first + np.linspace(0, 400, 40001)
    p = position(t)
    angle = np.unwrap(np.arctan2(p[1], p[0]))
    rate = abs(angle[-1] - angle[0]) / 400
    return 2 * np.pi / rate


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('output', type=Path)
    for planet in ('mars', 'saturn', 'uranus', 'neptune'):
        parser.add_argument('--' + planet, action='append',
                            help='kernel file (repeat to combine several)')
    parser.add_argument('--start-year', type=int, default=1975)
    parser.add_argument('--end-year', type=int, default=2075)
    parser.add_argument('--only', action='append', help='fit only these moons')
    parser.add_argument('--manifest', action='store_true', help='write a JSON sidecar')
    args = parser.parse_args()
    first, last = year_jd(args.start_year) - 1, year_jd(args.end_year) + 1
    kernels = {}
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        for name, option, centre, moon, planet in MOONS:
            path = getattr(args, option)
            if not path or (args.only and name not in args.only):
                continue
            if option not in kernels:
                kernels[option] = Kernel(path)
            kernel = kernels[option]
            if (centre, moon) not in kernel.pairs or (centre, planet) not in kernel.pairs:
                print(f'{name}: not in {path}, skipped')
                continue
            position = offsets(kernel, centre, moon, planet)
            period = period_of(position, first)
            interval, terms = choose(position, first, last, period)
            count, worst, blocks = fit(position, first, last, interval, terms)
            interval = (last - first) / count
            for axis in range(3):
                data = np.concatenate([b[axis] for b in blocks]).tobytes()
                header = np.array([first, interval], '<f8').tobytes() + \
                    np.array([count, terms], '<u4').tobytes()
                (folder / f'{name}_{axis}.gz').write_bytes(gzip.compress(header + data, 9, mtime=0))
            print(f'{name}: period {period:.3f} d, {count} segments of {interval:.3f} d x '
                  f'{terms} terms, {3 * count * terms * 4 / 1e6:.1f} MB, max error {worst:.3f} km',
                  flush=True)
        args.output.write_bytes(make_data_pack.build(folder))
    for kernel in kernels.values():
        kernel.close()
    if args.manifest:
        sources = make_data_pack.source_hashes(path for option in kernels for path in getattr(args, option))
        make_data_pack.write_manifest(args.output, 'VVDATA01', sources, (args.start_year, args.end_year))
    print(f'{args.output}: {args.output.stat().st_size} bytes')


if __name__ == '__main__':
    main()
