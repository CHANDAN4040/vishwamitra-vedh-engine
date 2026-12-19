"""Write tests/gaia_cases.json: apparent places (mean ecliptic and equinox of
date, as vv_star_position_epoch gives them) of stars catalogued at Gaia DR3's
epoch J2016.0, computed with SOFA (pyerfa, pinned in tools/requirements.txt):
rigorous space motion from the catalogue epoch to the date (pmsafe), then
parallax, light deflection, aberration and the bias-precession-nutation
matrix (apci13, atciq), back to GCRS axes and on to the ecliptic of date
(ecm06). The star parameters are test values shaped like Gaia's (a fast
nearby star, a distant one, a pole star), not catalogue entries. Dates are
TT; the test sets Delta T to 0.
"""
import json
import math
from pathlib import Path

import erfa

ROOT = Path(__file__).resolve().parents[1]
MAS = math.radians(1 / 3600000)
EPOCH = 2457389.0   # J2016.0
STARS = {
    'fast nearby': (269.4486143, 4.7393653, -801.551, 10362.394, 546.976, -110.47),
    'southern nearby': (217.3923487, -62.6763479, -3781.741, 769.465, 768.067, -22.40),
    'distant': (201.2982473, -11.1613194, -42.35, -30.67, 13.06, 1.0),
    'near the pole': (37.9529, 89.2641, 44.48, -11.85, 7.54, -16.42),
    'no parallax': (83.8221, -5.3911, 1.2, -0.4, 0.0, 0.0),
}


def apparent(tt, ra, dec, pm_ra, pm_dec, plx, rv):
    a, d = math.radians(ra), math.radians(dec)
    r2, d2, _, _, px2, _ = erfa.pmsafe(a, d, pm_ra * MAS / math.cos(d), pm_dec * MAS,
                                       plx / 1000, rv, EPOCH, 0.0, tt, 0.0)
    astrom, _ = erfa.apci13(tt, 0.0)
    astrom['pmt'] = 0.0   # the space motion is already applied
    ri, di = erfa.atciq(r2, d2, 0.0, 0.0, px2, 0.0, astrom)
    e = erfa.ecm06(tt, 0.0) @ (astrom['bpn'].T @ erfa.s2c(ri, di))
    return math.degrees(math.atan2(e[1], e[0])) % 360, math.degrees(math.asin(e[2]))


def main():
    cases = {'source': 'pyerfa %s (ERFA %s): pmsafe, apci13, atciq, ecm06; epoch J2016.0'
             % (erfa.__version__, erfa.version.erfa_version), 'epoch': EPOCH, 'cases': []}
    for name, star in STARS.items():
        for year in (1600, 1800, 1950, 2016, 2026, 2100, 2400, 2600):
            tt = 2451545.0 + (year - 2000) * 365.25 + 0.3
            lon, lat = apparent(tt, *star)
            cases['cases'].append({'star': name, 'tt': tt, 'catalogue': star,
                                   'longitude': lon, 'latitude': lat})
    (ROOT / 'tests' / 'gaia_cases.json').write_text(json.dumps(cases, indent=1) + '\n')


if __name__ == '__main__':
    main()
