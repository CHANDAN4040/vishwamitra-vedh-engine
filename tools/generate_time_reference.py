"""Write tests/time_cases.json: reference values for vv_time_convert and
vv_tdb_minus_tt_at from ERFA (pyerfa, pinned in tools/requirements.txt),
which follows the IAU SOFA algorithms. No IERS table is involved, so UT1
cases are left to tests/check_time.py, which builds its own.

Cases: UTC to TAI and TT across 1960-2026 (the drift years, every leap
second boundary and the inserted seconds themselves), TT to TDB over
1550-2650, and observer-dependent TDB - TT at three sites.
"""
import json
from pathlib import Path

import erfa
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
SITES = [('New Delhi', 28.6139, 77.2090, 216.0), ('Quito', -0.1807, -78.4678, 2850.0),
         ('Tromso', 69.6492, 18.9553, 10.0)]


def two_part(jd1, jd2):
    return [float(jd1), float(jd2)]


def main():
    cases = {'source': 'pyerfa %s (ERFA %s)' % (erfa.__version__, erfa.version.erfa_version),
             'utc': [], 'tdb': [], 'topocentric': []}
    # UTC: drift era, the first instants of each leap-second offset, the
    # inserted second, and ordinary instants.
    stamps = [(1960, 1, 1, 0, 0, 0.0), (1960, 6, 15, 12, 30, 1.5), (1961, 1, 1, 0, 0, 0.0),
              (1961, 7, 31, 23, 59, 59.9), (1965, 3, 1, 6, 0, 0.0), (1968, 2, 1, 0, 0, 0.0),
              (1971, 12, 31, 23, 59, 59.0), (1972, 1, 1, 0, 0, 0.0), (1990, 5, 17, 18, 0, 0.0),
              (2026, 12, 19, 16, 3, 0.25)]
    for year, month in [(1972, 7), (1973, 1), (1979, 1), (1983, 7), (1999, 1), (2006, 1),
                        (2012, 7), (2015, 7), (2017, 1)]:
        prev_y, prev_m = (year, month - 1) if month > 1 else (year - 1, 12)
        last = 30 if prev_m in (4, 6, 9, 11) else 31
        stamps += [(prev_y, prev_m, last, 23, 59, 59.5), (prev_y, prev_m, last, 23, 59, 60.0),
                   (prev_y, prev_m, last, 23, 59, 60.75), (year, month, 1, 0, 0, 0.0)]
    for stamp in stamps:
        u1, u2 = erfa.dtf2d('UTC', *stamp)
        a1, a2 = erfa.utctai(u1, u2)
        t1, t2 = erfa.taitt(a1, a2)
        cases['utc'].append({'utc': list(stamp), 'jd': two_part(u1, u2),
                             'tai': two_part(a1, a2), 'tt': two_part(t1, t2)})
    for year in np.linspace(1550, 2650, 23):
        tt = 2451545.0 + (year - 2000) * 365.25
        t1, t2 = np.floor(tt), tt - np.floor(tt)
        dtr = erfa.dtdb(t1, t2, 0, 0, 0, 0)
        b1, b2 = erfa.tttdb(t1, t2, dtr)
        cases['tdb'].append({'tt': two_part(t1, t2), 'tdb': two_part(b1, b2),
                             'tdb_minus_tt': float(dtr)})
    for name, lat, lon, height in SITES:
        x, y, z = erfa.gd2gc(1, np.radians(lon), np.radians(lat), height)
        u, v = np.hypot(x, y) / 1000, z / 1000
        for jd in (2451545.0, 2460665.25, 2469807.75):
            # UT1 fraction of the day: TT less a fixed 69 s; the observer
            # terms change by under 0.1 ns per minute of UT error.
            ut = (jd - 0.5 - 69.0 / 86400) % 1
            cases['topocentric'].append({
                'site': name, 'lat': lat, 'lon': lon, 'height': height,
                'tt': [jd, 0.0], 'ut1_fraction': ut,
                'tdb_minus_tt': float(erfa.dtdb(jd, 0, ut, np.radians(lon), u, v))})
    (ROOT / 'tests' / 'time_cases.json').write_text(json.dumps(cases, indent=1) + '\n')


if __name__ == '__main__':
    main()
