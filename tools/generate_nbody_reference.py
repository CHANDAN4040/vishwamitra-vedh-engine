"""Write tests/nbody_cases.json from JPL Horizons, for the minor-body
integrator's non-gravitational forces and close approaches:

- 2P/Encke: Horizons' osculating elements, A1/A2/A3 and g(r) law, and
  heliocentric geometric J2000 ecliptic positions up to 2.2 years either
  side of the epoch (through the 2027 perihelion).
- 99942 Apophis: the same with its Yarkovsky A2 (1/r^2 law), positions up
  to 8 years after the 2021 epoch (before the 2029 encounter); and a
  barycentric ICRF state 10 days before the 2029 April 13 encounter with
  the encounter's time, geocentric distance and speed found from Horizons'
  own geocentric vectors at 20 s spacing.

Needs network access to ssd.jpl.nasa.gov. Usage:
    python3 tools/generate_nbody_reference.py
"""
import json
import math
import re
import urllib.parse
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
API = 'https://ssd.jpl.nasa.gov/api/horizons.api'
AU_KM = 149597870.7


def query(**params):
    params = {k: f"'{v}'" for k, v in params.items()}
    params['format'] = 'json'
    url = API + '?' + urllib.parse.urlencode(params, safe="'")
    with urllib.request.urlopen(url, timeout=180) as response:
        return json.load(response)['result']


def number(text, key):
    m = re.search(r'(?<![A-Z0-9])' + key + r'=\s*([-+.\dE]+)', text)
    return float(m.group(1))


def elements(command):
    text = query(COMMAND=command, OBJ_DATA='YES', MAKE_EPHEM='NO')
    return text, {
        'epoch': number(text, 'EPOCH'), 'e': number(text, 'EC'), 'q': number(text, 'QR'),
        'tp': number(text, 'TP'), 'node': number(text, 'OM'), 'peri': number(text, 'W'),
        'i': number(text, 'IN'),
        'nongrav': [number(text, 'A1'), number(text, 'A2'), number(text, 'A3')],
        'law': [number(text, 'ALN'), number(text, 'R0'), number(text, 'NM'),
                number(text, 'NN'), number(text, 'NK')]}


def vectors(command, center, dates, plane, span=None):
    """Geometric vectors at a list of TDB dates, or over span = (start,
    stop, step) given as Horizons strings."""
    times = ({'TLIST': ' '.join(f'{d:.9f}' for d in dates)} if span is None else
             {'START_TIME': span[0], 'STOP_TIME': span[1], 'STEP_SIZE': span[2]})
    text = query(COMMAND=command, OBJ_DATA='NO', MAKE_EPHEM='YES', EPHEM_TYPE='VECTORS',
                 CENTER=center, REF_PLANE=plane, REF_SYSTEM='ICRF', VEC_CORR='NONE',
                 VEC_TABLE='2', OUT_UNITS='AU-D', CSV_FORMAT='YES', TIME_TYPE='TDB', **times)
    rows = text[text.index('$$SOE') + 5:text.index('$$EOE')].strip().splitlines()
    out = []
    for row in rows:
        f = [x.strip() for x in row.split(',')]
        out.append([float(f[0])] + [float(x) for x in f[2:8]])
    assert span is not None or len(out) == len(dates)
    return text, out


def case(command, offsets):
    text, el = elements(command)
    dates = [el['epoch'] + d for d in offsets]
    _, states = vectors(command, '500@10', dates, 'ECLIPTIC')
    version = re.search(r'Soln\.date:\s*(\S+)', text).group(1)
    return {'command': command, 'solution_date': version, 'elements': el,
            'helio_ecliptic_j2000': [s[:4] for s in states]}


def encounter():
    # Barycentric ICRF state ten days ahead, then geocentric vectors.
    start = 2462230.5   # 2029 April 3.0 TDB
    _, [state] = vectors('99942;', '500@0', [start], 'FRAME')
    _, geo = vectors('99942;', '500@399', None, 'FRAME',
                     ('2029-04-13 17:00', '2029-04-14 02:00', '1620'))   # 20 s steps
    best = min(geo, key=lambda s: math.hypot(*s[1:4]))
    i = geo.index(best)
    # Parabola through the three samples around the minimum of distance.
    (t0, *a), (t1, *b), (t2, *c) = geo[i - 1], geo[i], geo[i + 1]
    d0, d1, d2 = (math.hypot(*p[:3]) for p in (a, b, c))
    h = t1 - t0
    shift = 0.5 * h * (d0 - d2) / (d0 - 2 * d1 + d2)
    distance = d1 - (d0 - d2) ** 2 / (8 * (d0 - 2 * d1 + d2))
    speed = math.hypot(*b[3:6]) * AU_KM / 86400
    return {'start_tdb': start, 'barycentric_icrf_state': state[1:7],
            'closest_tdb': t1 + shift, 'distance_au': distance, 'speed_km_s': speed}


def main():
    cases = {'source': 'JPL Horizons API (DE441, JPL small-body solutions)',
             'encke': case('DES=2P;CAP;NOFRAG', [-800, -400, 400, 700, 800]),
             'apophis': case('99942;', [365, 1000, 2000, 2900]),
             'apophis_encounter': encounter()}
    (ROOT / 'tests' / 'nbody_cases.json').write_text(json.dumps(cases, indent=1) + '\n')
    print(json.dumps(cases['apophis_encounter'], indent=1))


if __name__ == '__main__':
    main()
