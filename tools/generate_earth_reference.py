"""Write tests/earth_cases.json: reference values for the IAU 2006/2000A
Earth orientation functions (vv_nutation_iau2006a, vv_cip,
vv_earth_rotation_angle, vv_gast_iau2006a, vv_celestial_to_terrestrial)
from ERFA (pyerfa, pinned in tools/requirements.txt), over 1550-2650.
"""
import json
import math
from pathlib import Path

import erfa
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
AS = math.radians(1 / 3600)


def main():
    cases = {'source': 'pyerfa %s (ERFA %s)' % (erfa.__version__, erfa.version.erfa_version),
             'cases': []}
    for i, year in enumerate(np.linspace(1550, 2650, 45)):
        tt = 2451545.0 + (year - 2000) * 365.25 + 0.137 * i
        j1 = float(np.floor(tt))
        j2 = float(tt - j1)
        u2 = j2 - 0.0008   # UT1 about 69 s behind TT; any value serves
        xp, yp = 0.05 + 0.01 * (i % 7), 0.30 - 0.02 * (i % 5)
        dx, dy = 0.0002 * ((i % 3) - 1), -0.0001 * ((i % 4) - 1.5)
        dpsi, deps = erfa.nut06a(j1, j2)
        x, y, s = erfa.xys06a(j1, j2)
        rc2i = erfa.c2ixys(x + dx * AS, y + dy * AS, s)
        rpom = erfa.pom00(xp * AS, yp * AS, erfa.sp00(j1, j2))
        matrix = erfa.c2tcio(rc2i, erfa.era00(j1, u2), rpom)
        cases['cases'].append({
            'tt': [j1, j2], 'ut1': [j1, u2], 'pole': [xp, yp, dx, dy],
            'nutation_deg': [math.degrees(dpsi), math.degrees(deps)],
            'cip_arcsec': [x / AS, y / AS, s / AS],
            'era_deg': math.degrees(erfa.era00(j1, u2)),
            'gast_deg': math.degrees(erfa.gst06a(j1, u2, j1, j2)),
            'c2t': [float(v) for v in matrix.ravel()]})
    (ROOT / 'tests' / 'earth_cases.json').write_text(json.dumps(cases, indent=1) + '\n')


if __name__ == '__main__':
    main()
