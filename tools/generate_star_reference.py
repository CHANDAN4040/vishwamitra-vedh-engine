"""Generate tests/star_cases.json: geocentric astrometric ICRS directions of
nearby high-proper-motion stars with their parallax and radial velocity,
computed independently with straight-line space motion and the Earth taken
as the negative of the Moshier geocentric Sun (pyswisseph), which leaves the
barycentric offset of the Sun (under 10 mas at Proxima). Requires pyswisseph.
"""
import json
import math
from pathlib import Path

import swisseph as swe

ROOT = Path(__file__).resolve().parents[1]
AU = 149597870.7
MAS = math.radians(1 / 3600000)
# ICRS J2000 RA, Dec (deg), pm RA*cos(Dec), pm Dec (mas/yr), parallax (mas),
# radial velocity (km/s): Hipparcos/SIMBAD.
STARS = {
    'Proxima Centauri': (217.42894222, -62.67949007, -3775.75, 765.54, 768.13, -21.70),
    "Barnard's Star": (269.45207511, 4.69339088, -798.58, 10328.12, 548.31, -110.51),
    'Sirius': (101.28715533, -16.71611586, -546.01, -1223.07, 379.21, -5.50),
    '61 Cygni A': (316.72474825, 38.74941781, 4164.21, 3249.99, 286.15, -65.97),
}


def direction(jd_ut, ra, dec, pm_ra, pm_dec, plx, rv):
    tt = jd_ut + swe.deltat(jd_ut)
    days = tt - 2451545.0
    a, d = math.radians(ra), math.radians(dec)
    dist = 1 / (plx * MAS)
    u = (math.cos(d) * math.cos(a), math.cos(d) * math.sin(a), math.sin(d))
    e = (-math.sin(a), math.cos(a), 0.0)
    n = (-math.sin(d) * math.cos(a), -math.sin(d) * math.sin(a), math.cos(d))
    vte, vtn = pm_ra * MAS * dist / 365.25, pm_dec * MAS * dist / 365.25
    vr = rv * 86400 / AU
    r = [dist * u[i] + (vte * e[i] + vtn * n[i] + vr * u[i]) * days for i in range(3)]
    flags = (swe.FLG_MOSEPH | swe.FLG_J2000 | swe.FLG_EQUATORIAL | swe.FLG_XYZ | swe.FLG_TRUEPOS |
             swe.FLG_NONUT | swe.FLG_ICRS)
    sun = swe.calc(tt, swe.SUN, flags)[0][:3]
    g = [r[i] + sun[i] for i in range(3)]
    norm = math.sqrt(sum(x * x for x in g))
    return math.degrees(math.atan2(g[1], g[0])) % 360, math.degrees(math.asin(g[2] / norm))


def main():
    cases = []
    for name, star in STARS.items():
        for year in (1600, 1800, 1900, 2000, 2026, 2100, 2300, 2600):
            for month in (1, 4, 7, 10):
                jd = swe.julday(year, month, 1, 0)
                ra, dec = direction(jd, *star)
                cases.append({'star': name, 'jd': jd, 'catalogue': star, 'ra': ra, 'dec': dec})
    path = ROOT / 'tests' / 'star_cases.json'
    path.write_text(json.dumps(cases, indent=0) + '\n')
    print(len(cases), 'cases ->', path)


if __name__ == '__main__':
    main()
