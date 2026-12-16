"""Store reference values for tests/check_parity.py: Swiss Ephemeris 2.10
(pyswisseph, Moshier mode) for vv_calc, house positions, Gauquelin
sectors, eclipse circumstances and the time and coordinate helpers, and
JPL Horizons astrometric positions of Ceres for the asteroid integrator.
Run once in a data preparation environment; the test needs no network.

    python3 tools/generate_parity_reference.py
"""
import json
import random
import urllib.parse
import urllib.request
from pathlib import Path

import swisseph as swe

ROOT = Path(__file__).resolve().parents[1]
FLAGS = {  # name: (vv_calc flags, Swiss flags); 128 = VV_FLG_NUTATION
    'apparent': (0, swe.FLG_NONUT),
    'nutation': (128, 0),
    'j2000': (4, swe.FLG_J2000 | swe.FLG_NONUT),
    'equatorial': (8 | 128, swe.FLG_EQUATORIAL),
    'truepos': (32, swe.FLG_TRUEPOS | swe.FLG_NONUT),
    'heliocentric': (1, swe.FLG_HELCTR | swe.FLG_NONUT),
    'sidereal': (256, swe.FLG_SIDEREAL | swe.FLG_NONUT),
    'speed': (2048, swe.FLG_SPEED | swe.FLG_NONUT),
}
BODIES = [(0, swe.SUN), (1, swe.MOON), (2, swe.MERCURY), (5, swe.JUPITER), (9, swe.PLUTO),
          (11, swe.MEAN_NODE), (40, 40), (47, 47), (54, 54)]
HOUSES = {b'P': 2, b'O': 3, b'R': 4, b'C': 5, b'K': 7, b'B': 9, b'M': 10, b'X': 11,
          b'F': 15, b'U': 16, b'Y': 18}
CERES = {'epoch': 61200 + 2400000.5, 'a': 2.7655526, 'e': 0.07969230, 'i': 10.58803,
         'w': 73.29421, 'node': 80.24863, 'M': 274.4193464, 'H': 3.34, 'G': 0.12}


def horizons(number, times):
    q = {'format': 'json', 'COMMAND': f"'{number};'", 'EPHEM_TYPE': 'OBSERVER',
         'CENTER': "'500@399'", 'TLIST': ' '.join(f"'{t}'" for t in times), 'TIME_TYPE': 'TT',
         'QUANTITIES': "'1'", 'ANG_FORMAT': 'DEG', 'EXTRA_PREC': 'YES', 'CSV_FORMAT': 'YES'}
    url = 'https://ssd.jpl.nasa.gov/api/horizons.api?' + urllib.parse.urlencode(q)
    result = json.load(urllib.request.urlopen(url, timeout=120))['result']
    body = result[result.index('$$SOE') + 5:result.index('$$EOE')]
    return [[float(f.strip()) for f in line.split(',')[3:5]] for line in body.strip().splitlines()]


def main():
    r = random.Random(11)
    swe.set_sid_mode(swe.SIDM_LAHIRI)
    cases = []
    for _ in range(6):
        jd = r.uniform(2415020, 2488070)
        dt = swe.deltat(jd) * 86400
        for name, (ours, theirs) in FLAGS.items():
            for body, sbody in BODIES:
                if name == 'heliocentric' and body in (1, 11):
                    continue
                s = swe.calc_ut(jd, sbody, swe.FLG_MOSEPH | theirs)[0]
                cases.append({'kind': 'calc', 'jd': jd, 'delta_t': dt, 'body': body,
                              'flags': ours, 'mode': 1 if name == 'sidereal' else 0,
                              'name': name, 'expected': list(s[:4])})
    for _ in range(12):
        jd = r.uniform(2415020, 2488070)
        lat, lon = r.uniform(-55, 55), r.uniform(-180, 180)
        nut = swe.calc_ut(jd, swe.ECL_NUT)[0]
        armc = swe.houses_ex(jd, lat, lon, b'P')[1][2]
        lam, bet = r.uniform(0, 360), r.uniform(-6, 6)
        dt = swe.deltat(jd) * 86400
        for code, system in HOUSES.items():
            cases.append({'kind': 'house_position', 'jd': jd, 'delta_t': dt, 'lat': lat,
                          'lon': lon, 'system': system, 'ecl': [lam - nut[2], bet],
                          'expected': swe.house_pos(armc, lat, nut[0], (lam, bet), code)})
        cases.append({'kind': 'gauquelin', 'jd': jd, 'delta_t': dt, 'lat': lat, 'lon': lon,
                      'ecl': [lam - nut[2], bet],
                      'expected': swe.house_pos(armc, lat, nut[0], (lam, bet), b'G')})
    added = 0
    while added < 16:
        jd, lat, lon = r.uniform(2440000, 2470000), r.uniform(-55, 55), r.uniform(-180, 180)
        body, method = r.choice([0, 1, 2, 4, 5]), r.choice([2, 3, 4, 5])
        try:
            sector = swe.gauquelin_sector(jd, body, method, (lon, lat, 0), 1013.25, 10, swe.FLG_MOSEPH)
        except swe.Error:
            continue
        cases.append({'kind': 'gauquelin_rise', 'jd': jd, 'delta_t': swe.deltat(jd) * 86400,
                      'lat': lat, 'lon': lon, 'body': body, 'method': method, 'expected': sector})
        added += 1
    t = swe.julday(1950, 1, 1)
    for _ in range(8):
        jd = swe.lun_eclipse_when(t)[1][0]
        t = jd + 20
        how = swe.lun_eclipse_how(jd, (0, 0, 0))[1]
        cases.append({'kind': 'lunar_eclipse', 'jd': jd, 'delta_t': swe.deltat(jd) * 86400,
                      'expected': [how[0], how[1]]})
    t = swe.julday(1990, 1, 1)
    for _ in range(6):
        g = swe.sol_eclipse_when_loc(t, (77.2, 28.6, 0))
        jd = g[1][0]
        t = jd + 20
        cases.append({'kind': 'solar_eclipse', 'jd': jd, 'delta_t': swe.deltat(jd) * 86400,
                      'lat': 28.6, 'lon': 77.2, 'expected': list(g[2][:3])})
    known_saros = [  # (type, jd UT, series, member) from NASA's eclipse catalogues
        (0, swe.julday(2024, 4, 8, 18.3), 139, 30), (0, swe.julday(2017, 8, 21, 18.4), 145, 22),
        (0, swe.julday(2010, 1, 15, 7.1), 141, 23), (1, swe.julday(2018, 7, 27, 20.4), 129, 38),
        (1, swe.julday(2000, 1, 21, 4.7), 124, 48)]
    for kind, jd, series, member in known_saros:
        cases.append({'kind': 'saros', 'type': kind, 'jd': jd, 'expected': series,
                      'member': member})
    for args in [(2016, 12, 31, 23, 59, 60.5), (2024, 3, 15, 6, 30, 12.25),
                 (1985, 6, 30, 23, 59, 59.9), (1999, 1, 1, 0, 0, 0.0)]:
        cases.append({'kind': 'utc', 'args': list(args), 'expected': swe.utc_to_jd(*args, 1)[0]})
    for _ in range(10):
        jd, lon = r.uniform(2420000, 2480000), r.uniform(-180, 180)
        cases.append({'kind': 'lmt', 'jd': jd, 'lon': lon, 'delta_t': swe.deltat(jd) * 86400,
                      'expected': swe.lmt_to_lat(jd, lon)})
    for alt in (0.0, 0.5, 5.0, 20.0, 60.0):
        cases.append({'kind': 'refraction', 'altitude': alt,
                      'expected': swe.refrac(alt, 1013.25, 15, swe.TRUE_TO_APP)})
    for _ in range(10):
        jd, lat, lon = r.uniform(2440000, 2470000), r.uniform(-80, 80), r.uniform(-180, 180)
        az, alt = r.uniform(0, 360), r.uniform(-30, 89)
        cases.append({'kind': 'azalt_rev', 'jd': jd, 'lat': lat, 'lon': lon, 'az': az,
                      'alt': alt, 'delta_t': swe.deltat(jd) * 86400,
                      'expected': list(swe.azalt_rev(jd, swe.HOR2EQU, (lon, lat, 0),
                                                     (az - 180) % 360, alt))})
    names = {2: 'mercury', 3: 'venus', 4: 'mars', 5: 'jupiter', 6: 'saturn'}
    added = 0
    while added < 12:
        lat, lon = r.uniform(-35, 50), r.uniform(-120, 120)
        body, setting = r.choice(list(names)), r.choice([0, 1])
        try:
            jd = swe.heliacal_ut(r.uniform(2455000, 2462000), (lon, lat, 0), (1013.25, 15, 40, 0),
                                 (36, 1, 0, 0, 0, 0), names[body],
                                 swe.HELIACAL_SETTING if setting else swe.HELIACAL_RISING,
                                 swe.FLG_MOSEPH)[0]
        except swe.Error:
            continue
        cases.append({'kind': 'heliacal', 'body': body, 'lat': lat, 'lon': lon,
                      'setting': setting, 'delta_t': swe.deltat(jd) * 86400, 'expected': jd})
        added += 1
    added = 0
    while added < 12:
        lat, lon = r.uniform(-50, 50), r.uniform(-180, 180)
        try:
            sunrise = swe.rise_trans(r.uniform(2459000, 2462000), 0, swe.CALC_RISE, (lon, lat, 0),
                                     0, 0, swe.FLG_MOSEPH)[1][0]
        except swe.Error:
            continue
        jd = sunrise - r.uniform(0.01, 0.06)
        status, d = swe.vis_limit_mag(jd, (lon, lat, 0), (1013.25, 15, 40, 0), (36, 1, 0, 0, 0, 0),
                                      'venus', swe.FLG_MOSEPH)
        if status < 0 or d[1] < 3 or not -12 < d[3] < 0:
            continue
        cases.append({'kind': 'limiting_magnitude', 'jd': jd, 'lat': lat, 'lon': lon, 'az': d[2],
                      'alt': d[1], 'delta_t': swe.deltat(jd) * 86400, 'expected': d[0]})
        added += 1
    times = [2433282.5, 2451545.0, 2461000.5, 2488069.5]
    cases.append({'kind': 'ceres', 'elements': CERES, 'times': times,
                  'expected': horizons(1, times)})
    path = ROOT / 'tests' / 'parity_cases.json'
    path.write_text(json.dumps(cases, indent=0) + '\n')
    print(len(cases), 'cases ->', path)


if __name__ == '__main__':
    main()
