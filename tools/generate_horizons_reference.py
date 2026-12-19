"""Write tests/horizons_cases.json: geocentric astrometric (ICRF) and
apparent (true equator and equinox of date) right ascension, declination
and distance of the Sun, Moon and planets from JPL Horizons, an
independent end-to-end reference (light time, aberration, deflection,
frame bias, precession and nutation as Horizons applies them).

Horizons uses DE441 (planets within a metre of DE440; the Moon differs
along track by about 10 m a century from now, growing quadratically) and
IAU 1976/1980 precession and nutation, whose apparent places drift from
IAU 2006/2000A by up to 2" at 1600 and 2600. So each case also carries an
apparent place built the SOFA way from Horizons' astrometric direction:
the Sun's light deflection (ERFA ld, with the body and Earth positions of
DE440), aberration (ERFA ab, Earth's DE440 velocity) and the IAU
2006/2000A bias-precession-nutation matrix (ERFA pnm06a). Dates are TT,
so no Delta T is involved. Needs network access to ssd.jpl.nasa.gov and
the DE440 file; the regular tests read only the saved file.

    python3 tools/generate_horizons_reference.py /path/to/de440.bsp
"""
import argparse
import math
import json
import urllib.parse
import urllib.request
from pathlib import Path

import erfa
import numpy as np
from jplephem.spk import SPK

ROOT = Path(__file__).resolve().parents[1]
API = 'https://ssd.jpl.nasa.gov/api/horizons.api'
# Engine body number, Horizons target. Mars to Pluto are their system
# barycentres, as in the engine (DE440 targets 4-9) and Swiss Ephemeris.
BODIES = ((0, '10'), (1, '301'), (2, '199'), (3, '299'), (4, '4'), (5, '5'),
          (6, '6'), (7, '7'), (8, '8'), (9, '9'))


def epochs():
    # 41 TT dates from 1600 February to 2599 December, at irregular hours,
    # and J2000.
    days = [2305500.5 + i * 9129 + (i * 0.137) % 1 for i in range(41)]
    return sorted(set(days + [2451545.0]))


def query(target, dates):
    params = {
        'format': 'json', 'COMMAND': f"'{target}'", 'OBJ_DATA': "'NO'",
        'MAKE_EPHEM': "'YES'", 'EPHEM_TYPE': "'OBSERVER'", 'CENTER': "'500@399'",
        'TLIST': ' '.join(f"'{d:.6f}'" for d in dates), 'TLIST_TYPE': "'JD'",
        'TIME_TYPE': "'TT'", 'QUANTITIES': "'1,2,20'", 'ANG_FORMAT': "'DEG'",
        'EXTRA_PREC': "'YES'", 'CSV_FORMAT': "'YES'", 'APPARENT': "'AIRLESS'",
    }
    url = API + '?' + urllib.parse.urlencode(params, safe="'")
    with urllib.request.urlopen(url, timeout=120) as response:
        data = json.load(response)
    text = data['result']
    version = data['signature']['version']
    rows = text[text.index('$$SOE') + 5:text.index('$$EOE')].strip().splitlines()
    out = []
    for date, row in zip(dates, rows):
        fields = [f.strip() for f in row.split(',')]
        values = [float(f) for f in fields[3:9]]
        out.append({'jd_tt': date, 'icrf': values[0:2], 'apparent': values[2:4],
                    'distance_au': values[4]})
    assert len(out) == len(dates), (target, len(out))
    return version, out


KM_AU = 149597870.7
C_AU_DAY = 299792.458 * 86400 / KM_AU
DE440 = {0: 10, 2: 1, 3: 2, 4: 4, 5: 5, 6: 6, 7: 7, 8: 8, 9: 9}


def sofa_apparent(kernel, body, row):
    """Apparent RA and Dec (true equator and equinox of date, degrees)."""
    tt = row['jd_tt']
    tdb = tt + erfa.dtdb(tt, 0, 0, 0, 0, 0) / 86400
    ra, dec = (math.radians(a) for a in row['icrf'])
    p = np.array([math.cos(dec) * math.cos(ra), math.cos(dec) * math.sin(ra), math.sin(dec)])
    earth, earth_v = kernel[0, 3].compute_and_differentiate(tdb)
    rel, rel_v = kernel[3, 399].compute_and_differentiate(tdb)
    earth, earth_v = (earth + rel) / KM_AU, (earth_v + rel_v) / KM_AU
    sun = kernel[0, 10].compute(tdb) / KM_AU
    e = earth - sun
    em = np.linalg.norm(e)
    if body in DE440 and body != 0:
        emitted = tdb - row['distance_au'] / C_AU_DAY
        q = (kernel[0, DE440[body]].compute(emitted) - kernel[0, 10].compute(emitted)) / KM_AU
        p = erfa.ld(1.0, p, q / np.linalg.norm(q), e / em, em, 1e-9)
    # The Moon's deflection by the Sun is far below a milliarcsecond.
    v = earth_v / C_AU_DAY
    p = erfa.ab(p, v, em, math.sqrt(1 - v @ v))
    p = erfa.pnm06a(tt, 0) @ p
    return [math.degrees(math.atan2(p[1], p[0])) % 360,
            math.degrees(math.atan2(p[2], math.hypot(p[0], p[1])))]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('kernel', help='JPL DE440 SPK file')
    parser.add_argument('--offline', action='store_true',
                        help='recompute the SOFA places from the saved Horizons values')
    args = parser.parse_args()
    kernel = SPK.open(args.kernel)
    path = ROOT / 'tests' / 'horizons_cases.json'
    dates = epochs()
    cases = json.loads(path.read_text()) if args.offline else {'source': None, 'bodies': {}}
    for body, target in BODIES:
        if not args.offline:
            version, rows = query(target, dates)
            cases['source'] = (f'JPL Horizons API {version} (DE441), geocentric, TT dates; '
                               f'sofa_apparent from pyerfa {erfa.__version__} and DE440')
            cases['bodies'][str(body)] = rows
        for row in cases['bodies'][str(body)]:
            row['sofa_apparent'] = sofa_apparent(kernel, body, row)
        print(target, len(cases['bodies'][str(body)]), flush=True)
    path.write_text(json.dumps(cases, indent=1) + '\n')


if __name__ == '__main__':
    main()
