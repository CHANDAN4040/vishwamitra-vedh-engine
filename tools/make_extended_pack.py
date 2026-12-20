#!/usr/bin/env python3
"""Build an extension data pack from JPL DE441 for dates outside the core
pack's 1550-2650, to load with vv_add_data. Never run at app startup.

    python3 tools/make_extended_pack.py de441_part-1.bsp --start-year 550 --end-year 1550 \\
        vishwamitra-vedh-de441-0550-1550.vvd
    python3 tools/make_extended_pack.py de441_part-1.bsp --kernel-part de441_part-2.bsp --all packs/

Years are astronomical (0 = 1 BCE, -999 = 1000 BCE). The pack holds the
same Moon, heliocentric and solar barycentre channels as the core pack
(not the Galilean moons or the fitted asteroids) and uses the engine's
frame: IAU 2006 precession blended into Vondrak et al. (2011) outside
1300-2700, exactly as src/stars.c and src/longterm.c do. DE441 covers
-13200 to 17191; packs of 1000 years are about 18 MB.

Requires jplephem, NumPy and pyerfa.
"""
import argparse
import hashlib
import json
import tempfile
from pathlib import Path

import erfa
import numpy as np
from jplephem.spk import SPK

import generate_ephemeris as ge
import generate_heliocentric as gh
import make_data_pack
from make_data_pack import year_jd

J2000 = 2451545.0


def _weight(t):
    a = np.abs(t)
    x = np.clip((a - 7) / 3, 0, 1)
    return x * x * (3 - 2 * x)


def engine_ecliptic_matrix(dates):
    """ICRS to the engine's mean ecliptic of date, shape (n, 3, 3)."""
    dates = np.atleast_1d(np.asarray(dates, dtype=float))
    e0 = erfa.ecm06(J2000, 0.0)
    m06 = erfa.ecm06(J2000, dates - J2000)
    t = (dates - J2000) / 36525
    w = _weight(t)
    if not np.any(w > 0):
        return m06
    l0 = erfa.ltecm(2000.0)
    relative = np.einsum('nij,kj->nik', m06, e0)                 # J2000 ecliptic -> date
    longterm = np.einsum('nij,kj->nik', erfa.ltecm(2000 + t * 100), l0)
    m = relative + w[:, None, None] * (longterm - relative)
    # Gram-Schmidt on the columns, as the engine does.
    for k in range(3):
        for j in range(k):
            d = np.einsum('ni,ni->n', m[:, :, k], m[:, :, j])
            m[:, :, k] -= d[:, None] * m[:, :, j]
        m[:, :, k] /= np.linalg.norm(m[:, :, k], axis=1)[:, None]
    return np.einsum('nij,jk->nik', m, e0)


class _Erfa:
    """erfa with ecm06 replaced by the engine's blended frame."""

    def __getattr__(self, name):
        return getattr(erfa, name)

    @staticmethod
    def ecm06(date1, date2):
        return engine_ecliptic_matrix(np.asarray(date1) + np.asarray(date2))


class _Pair:
    """A centre-target pair spread over several SPK segments (DE441 has
    two per body, split at 1969)."""

    def __init__(self, segments):
        self.segments = sorted(segments, key=lambda s: s.start_jd)

    def _dispatch(self, method, dates):
        dates = np.asarray(dates, dtype=float)
        flat = dates.ravel()
        results = None
        for seg in self.segments:
            mask = (flat >= seg.start_jd) & (flat <= seg.end_jd)
            if results is not None:
                mask &= ~done
            if not mask.any():
                continue
            value = getattr(seg, method)(flat[mask])
            if results is None:
                values = value if isinstance(value, tuple) else (value,)
                results = [np.empty((v.shape[0], flat.size)) for v in values]
                done = np.zeros(flat.size, dtype=bool)
            values = value if isinstance(value, tuple) else (value,)
            for r, v in zip(results, values):
                r[:, mask] = v
            done |= mask
        if results is None or not done.all():
            raise ValueError('date outside the kernel')
        shaped = [r.reshape(r.shape[:1] + dates.shape) for r in results]
        return tuple(shaped) if len(shaped) > 1 else shaped[0]

    def compute(self, dates):
        return self._dispatch('compute', dates)

    def compute_and_differentiate(self, dates):
        return self._dispatch('compute_and_differentiate', dates)


class Kernel:
    """One or more SPK files (a path or a list of paths) seen as one."""

    def __init__(self, paths):
        paths = [paths] if isinstance(paths, (str, Path)) else list(paths)
        self.spks = [SPK.open(str(p)) for p in paths]
        self.pairs = {}
        for spk in self.spks:
            for seg in spk.segments:
                self.pairs.setdefault((seg.center, seg.target), []).append(seg)

    def __getitem__(self, key):
        return _Pair(self.pairs[key])

    def close(self):
        for spk in self.spks:
            spk.close()


def build_pack(kernel_path, start_year, end_year, output):
    # A day's margin each side so every time zone and the light time to
    # Pluto stay inside; neighbouring packs overlap slightly.
    ge.FIRST_JD = year_jd(start_year) - 1
    ge.LAST_JD = year_jd(end_year) + 1
    ge.erfa = gh.erfa = _Erfa()
    kernel = Kernel(kernel_path)
    with tempfile.TemporaryDirectory() as tmp:
        ge.ROOT = Path(tmp)
        (ge.ROOT / 'data').mkdir()
        try:
            for channel in ge.CHANNELS:
                ge.fit(kernel, *channel)
            for name, target, interval, terms in gh.BODIES:
                for suffix, component, scale, budget in (
                        ('', 0, 1e6, 0.0001), ('_latitude', 1, 1e6, 0.0001),
                        ('_distance', 2, 1e7, 5e-7)):
                    ge.fit(kernel, 'helio_' + name + suffix, target, interval, terms, component,
                           values=lambda d, t=target, c=component: gh.heliocentric(kernel, t, d, c),
                           scale=scale, angular=component == 0, budget=budget)
            for axis, label in enumerate('xyz'):
                ge.fit(kernel, 'sun_barycentre_' + label, 10, 32, 10, axis,
                       values=lambda d, a=axis: gh.sun_offset(kernel, d, a),
                       scale=1e10, angular=False, budget=1e-9)
        finally:
            kernel.close()
        output.write_bytes(make_data_pack.build(ge.ROOT / 'data'))
    print(f'{output}: {output.stat().st_size} bytes', flush=True)


# The whole of DE441 outside the core pack's 1550-2650, in packs of at
# most a thousand years on thousand-year boundaries.
FIRST_YEAR, LAST_YEAR = -13199, 17190


def all_chunks():
    edges = [FIRST_YEAR] + list(range(-13000, 1001, 1000)) + [1550]
    chunks = list(zip(edges[:-1], edges[1:]))
    edges = [2650, 3000] + list(range(4000, 17001, 1000)) + [LAST_YEAR]
    return chunks + list(zip(edges[:-1], edges[1:]))


def pack_name(start, end):
    def year(y):
        return f'm{-y:05d}' if y < 0 else f'{y:05d}'
    return f'vishwamitra-vedh-de441-{year(start)}-{year(end)}.vvd'


def matches_manifest(target, sources, start, end):
    if not target.is_file() or not make_data_pack.manifest_path(target).is_file():
        return False
    try:
        record = json.loads(make_data_pack.manifest_path(target).read_text(encoding='utf-8'))
    except (ValueError, OSError):
        return False
    years = {'start_inclusive': start, 'end_exclusive': end}
    return (isinstance(record, dict) and record.get('manifest_version') == make_data_pack.MANIFEST_VERSION
            and record.get('sources') == sources and record.get('requested_gregorian_years') == years
            and record.get('sha256') == hashlib.sha256(target.read_bytes()).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('kernel')
    parser.add_argument('output', type=Path, help='pack file, or a directory with --all')
    parser.add_argument('--kernel-part', action='append', default=[],
                        help='additional SPK file, such as de441_part-2.bsp')
    parser.add_argument('--start-year', type=int)
    parser.add_argument('--end-year', type=int)
    parser.add_argument('--manifest', action='store_true', help='write JSON sidecars for the packs')
    parser.add_argument('--all', action='store_true',
                        help='every pack outside 1550-2650, named by span, into a directory')
    args = parser.parse_args()
    kernels = [args.kernel, *args.kernel_part]
    sources = make_data_pack.source_hashes(kernels) if args.manifest else None

    def build(start, end, target):
        build_pack(kernels, start, end, target)
        if sources is not None:
            make_data_pack.write_manifest(target, 'VVDATA01', sources, (start, end))

    if args.all:
        args.output.mkdir(parents=True, exist_ok=True)
        for start, end in all_chunks():
            target = args.output / pack_name(start, end)
            existing = (target.exists() if sources is None
                        else matches_manifest(target, sources, start, end))
            if not existing:
                build(start, end, target)
        return
    if args.start_year is None or args.end_year is None or args.end_year <= args.start_year:
        parser.error('give --start-year and a later --end-year, or --all')
    build(args.start_year, args.end_year, args.output)


if __name__ == '__main__':
    main()
