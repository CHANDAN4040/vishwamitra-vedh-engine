"""Generate tests/star_cases.json: geocentric astrometric ICRS directions of
nearby high-proper-motion stars with their parallax and radial velocity, as
SOFA computes them (pyerfa, pinned in tools/requirements.txt): rigorous space
motion from J2000 with the Doppler and light-time terms (pmsafe), then the
annual parallax from the Earth's barycentric position (DE440, pmpx). Dates
are TT; the test sets Delta T to 0. Usage:
generate_star_reference.py /path/to/de440.bsp
"""
import sys
import json
import math
from pathlib import Path

import erfa
from jplephem.spk import SPK

KERNEL = None

ROOT = Path(__file__).resolve().parents[1]
MAS = math.radians(1 / 3600000)
# ICRS J2000 RA, Dec (deg), pm RA*cos(Dec), pm Dec (mas/yr), parallax (mas),
# radial velocity (km/s): Hipparcos/SIMBAD.
STARS = {
    'Proxima Centauri': (217.42894222, -62.67949007, -3775.75, 765.54, 768.13, -21.70),
    "Barnard's Star": (269.45207511, 4.69339088, -798.58, 10328.12, 548.31, -110.51),
    'Sirius': (101.28715533, -16.71611586, -546.01, -1223.07, 379.21, -5.50),
    '61 Cygni A': (316.72474825, 38.74941781, 4164.21, 3249.99, 286.15, -65.97),
}


def direction(tt, ra, dec, pm_ra, pm_dec, plx, rv):
    a, d = math.radians(ra), math.radians(dec)
    r2, d2, _, _, px2, _ = erfa.pmsafe(a, d, pm_ra * MAS / math.cos(d), pm_dec * MAS,
                                       plx / 1000, rv, 2451545.0, 0.0, tt, 0.0)
    tdb = tt + erfa.dtdb(tt, 0.0, 0.0, 0.0, 0.0, 0.0) / 86400
    pb = (KERNEL[0, 3].compute(tdb) + KERNEL[3, 399].compute(tdb)) / 149597870.7
    p = erfa.pmpx(r2, d2, 0.0, 0.0, px2, 0.0, 0.0, pb)
    ra2, dec2 = erfa.c2s(p)
    return math.degrees(ra2) % 360, math.degrees(dec2)


def main():
    global KERNEL
    KERNEL = SPK.open(sys.argv[1])
    cases = []
    for name, star in STARS.items():
        for year in (1600, 1800, 1900, 2000, 2026, 2100, 2300, 2600):
            for month in (1, 4, 7, 10):
                jd = erfa.cal2jd(year, month, 1)[0] + erfa.cal2jd(year, month, 1)[1]
                ra, dec = direction(jd, *star)
                cases.append({'star': name, 'jd': jd, 'catalogue': star, 'ra': ra, 'dec': dec})
    path = ROOT / 'tests' / 'star_cases.json'
    path.write_text(json.dumps(cases, indent=0) + '\n')
    print(len(cases), 'cases ->', path)


if __name__ == '__main__':
    main()
