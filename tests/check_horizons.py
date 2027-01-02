"""Check geocentric positions against JPL Horizons (tests/horizons_cases.json,
tools/generate_horizons_reference.py), an independent end-to-end reference:
astrometric ICRF places (light time only) and apparent places of date built
the SOFA way from them (deflection, aberration, IAU 2006/2000A). Ten bodies,
42 TT dates 1600-2600. No network or third-party modules.

Limits, in milliarcseconds, are about 1.3 times the measured worst case and
record what each part of the engine contributes:
- planets: the data pack's integer coefficients (1e-6 degree, 1e-7 AU) and,
  for apparent places, IAU 2000B nutation (up to about 25 mas at 1600/2600);
- the Moon: Horizons' DE441 Moon differs from DE440 along track by about
  10 m a century from now, growing quadratically (about 0.5 km at 1600), so
  outside 1850-2150 the limit is wide.
"""
import ctypes as ct
import json
import math
import os
import sys
from pathlib import Path

D, I = ct.c_double, ct.c_int
EQUATORIAL, NOABERR, NUTATION, ICRF, IAU2000A = 8, 64, 128, 4096, 8192
NAMES = 'Sun Moon Mercury Venus Mars Jupiter Saturn Uranus Neptune Pluto'.split()
# Body: (astrometric, apparent) limits in mas; the Moon's apply 1850-2150.
LIMITS = {0: (12, 28), 1: (12, 12), 2: (30, 34), 3: (58, 60), 4: (31, 38), 5: (11, 26),
          6: (7, 28), 7: (7, 27), 8: (7, 23), 9: (5, 23)}
MOON_OUTSIDE = 320


def separation(a, b):
    """Angle between two (RA, Dec) directions in degrees, in mas."""
    ra1, de1, ra2, de2 = (math.radians(x) for x in (a[0], a[1], b[0], b[1]))
    u = (math.cos(de1) * math.cos(ra1), math.cos(de1) * math.sin(ra1), math.sin(de1))
    v = (math.cos(de2) * math.cos(ra2), math.cos(de2) * math.sin(ra2), math.sin(de2))
    cross = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    dot = sum(x * y for x, y in zip(u, v))
    return math.degrees(math.atan2(math.sqrt(sum(c * c for c in cross)), dot)) * 3.6e6


def main(path):
    lib = ct.CDLL(path)
    lib.vv_load_data.argtypes = [ct.c_char_p]
    pack = os.environ.get('VISHWAMITRA_VEDH_DATA')
    if pack:
        assert lib.vv_load_data(pack.encode()) == 0
    lib.vv_set_delta_t.argtypes = [D]
    lib.vv_calc.argtypes = [D, I, I, I, D * 6]
    assert lib.vv_set_delta_t(0.0) == 0   # dates are TT
    cases = json.loads(Path(__file__).with_name('horizons_cases.json').read_text())
    out = (D * 6)()
    print('geocentric places against %s (mas):' % cases['source'])
    try:
        for key, rows in sorted(cases['bodies'].items(), key=lambda kv: int(kv[0])):
            body = int(key)
            worst = [0.0, 0.0, 0.0]
            for row in rows:
                year = 2000 + (row['jd_tt'] - 2451545.0) / 365.25
                limit = LIMITS[body]
                if body == 1 and not 1850 <= year <= 2150:
                    limit = (MOON_OUTSIDE, MOON_OUTSIDE)
                assert lib.vv_calc(row['jd_tt'], body, ICRF | EQUATORIAL | NOABERR, 0, out) == 0
                astrometric = separation(out[:2], row['icrf'])
                assert lib.vv_calc(row['jd_tt'], body, EQUATORIAL | NUTATION, 0, out) == 0
                apparent = separation(out[:2], row['sofa_apparent'])
                # The same with the full nutation series (VV_FLG_IAU2000A):
                # no worse than the astrometric place plus 2 mas.
                assert lib.vv_calc(row['jd_tt'], body, EQUATORIAL | NUTATION | IAU2000A, 0, out) == 0
                full = separation(out[:2], row['sofa_apparent'])
                assert astrometric <= limit[0] and apparent <= limit[1], (
                    NAMES[body], round(year), astrometric, apparent)
                assert full <= max(limit[0], astrometric + 2), (NAMES[body], round(year), full)
                if body != 1 or 1850 <= year <= 2150:
                    worst = [max(worst[0], astrometric), max(worst[1], apparent), max(worst[2], full)]
            print('  %-8s astrometric %6.1f   apparent %6.1f   apparent 2000A %6.1f' % (NAMES[body], *worst))
        # New monthly samples use TT, independent of the selected Delta T.
        monthly = json.loads(Path(__file__).with_name('sky_2027.json').read_text())['positions']
        assert len(monthly) == len(NAMES)
        for body, name in enumerate(NAMES):
            rows = monthly[str(body)]
            assert len(rows) == 12
            for epoch, ra, dec, distance in rows:
                assert lib.vv_calc(epoch, body, ICRF | EQUATORIAL | NOABERR, 0, out) == 0
                error = separation(out[:2], (ra, dec))
                assert error <= LIMITS[body][0], (name, epoch, error)
                # Include the compact pack's coarser distance coefficients.
                km = abs(out[2] - distance) * 149597870.7
                assert km < (0.1 if body == 1 else 35), (name, epoch, km)
    finally:
        lib.vv_set_delta_t(math.nan)


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
