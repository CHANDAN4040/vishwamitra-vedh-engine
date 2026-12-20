"""Write tests/neo_cases.json from JPL's small-body APIs, for the MOID and
close-approach uncertainty functions (phase 10):

- moid: osculating heliocentric J2000 ecliptic elements of NEAs and comets
  from the Small-Body Database (sbdb.api) with JPL's Earth and Jupiter
  MOIDs for the same orbit solution.
- approaches: for close approaches to the Earth from the Close Approach
  Data API (cad.api), the orbit solution's elements, non-gravitational
  parameters and the covariance at its covariance epoch (sbdb.api cov=mat),
  9x9 in the engine's order (e, q, tp, node, peri, i, A1, A2, A3; zero rows
  for parameters the solution does not estimate), with CAD's time, nominal, least and
  greatest (3-sigma) distance, relative speed and 3-sigma time.

Needs network access to ssd-api.jpl.nasa.gov. Usage:
    python3 tools/generate_neo_reference.py
"""
import json
import time
import urllib.parse
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SBDB = 'https://ssd-api.jpl.nasa.gov/sbdb.api'
CAD = 'https://ssd-api.jpl.nasa.gov/cad.api'
MOID_BODIES = ['433', '1036', '1620', '3200', '3552', '4179', '25143', '65803', '99942',
               '101955', '162173', '137108', '153814', '35396', '292220', '2024 YR4',
               '2P', '1P', '55P', '109P']
# (designation, approach date window) with CAD sigmas spanning a few
# seconds to minutes.
APPROACHES = [('99942', '2029-04-01', '2029-04-30'), ('153814', '2028-06-01', '2028-07-31'),
              ('137108', '2027-08-01', '2027-08-31'), ('35396', '2028-10-01', '2028-11-15'),
              ('292220', '2029-01-15', '2029-02-15'), ('2021 TG4', '2034-04-20', '2034-05-20'),
              ('2024 QP2', '2028-10-01', '2028-10-31')]
KEYS = ['e', 'q', 'tp', 'om', 'w', 'i']


def get(url, **params):
    full = url + '?' + urllib.parse.urlencode(params)
    for attempt in range(3):
        try:
            with urllib.request.urlopen(full, timeout=120) as response:
                return json.load(response)
        except OSError:
            time.sleep(5 * (attempt + 1))
    raise RuntimeError(full)


def elements(orbit, source):
    by_name = {e['name']: float(e['value']) for e in source}
    return {'e': by_name['e'], 'q': by_name['q'], 'tp': by_name['tp'], 'node': by_name['om'],
            'peri': by_name['w'], 'i': by_name['i']}


def nongrav(orbit):
    pars = {p['name']: float(p['value']) for p in orbit.get('model_pars', [])}
    law = [pars.get('ALN', 0.1112620426), pars.get('R0', 2.808), pars.get('NM', 2.15),
           pars.get('NN', 5.093), pars.get('NK', 4.6142)]
    return [pars.get('A1', 0.0), pars.get('A2', 0.0), pars.get('A3', 0.0)], law


def main():
    moids = []
    for des in MOID_BODIES:
        d = get(SBDB, sstr=des, **{'full-prec': '1'})
        o = d['orbit']
        el = elements(o, o['elements'])
        el['epoch'] = float(o['epoch'])
        moids.append({'des': des, 'name': d['object']['fullname'], 'orbit_id': o['orbit_id'],
                      'elements': el, 'moid_earth': float(o['moid']),
                      'moid_jupiter': float(o['moid_jup']) if o.get('moid_jup') else None})
    approaches = []
    for des, start, stop in APPROACHES:
        d = get(SBDB, sstr=des, cov='mat', **{'full-prec': '1'})
        o = d['orbit']
        cov = o['covariance']
        labels = cov['labels']
        index = [labels.index(k) if k in labels else None
                 for k in ('e', 'q', 'tp', 'node', 'peri', 'i', 'A1', 'A2', 'A3')]
        matrix = [[0.0 if r is None or c is None else float(cov['data'][r][c]) for c in index]
                  for r in index]
        el = elements(o, cov['elements'])
        el['epoch'] = float(cov['epoch'])
        a, law = nongrav(o)
        c = get(CAD, des=des, **{'date-min': start, 'date-max': stop, 'dist-max': '0.2'})
        assert c['count'] == '1' or c['count'] == 1, (des, c)
        row = dict(zip(c['fields'], c['data'][0]))
        assert row['orbit_id'] == o['orbit_id'], (des, row['orbit_id'], o['orbit_id'])
        approaches.append({'des': des, 'orbit_id': o['orbit_id'], 'elements': el,
                           'nongrav': a, 'law': law, 'covariance': matrix,
                           'jd': float(row['jd']), 'dist': float(row['dist']),
                           'dist_min': float(row['dist_min']),
                           'dist_max': float(row['dist_max']), 'v_rel': float(row['v_rel']),
                           't_sigma_f': row['t_sigma_f']})
    out = {'source': 'JPL SBDB API (sbdb.api) and Close Approach Data API (cad.api)',
           'retrieved': time.strftime('%Y-%m-%d'), 'moid': moids, 'approaches': approaches}
    path = ROOT / 'tests' / 'neo_cases.json'
    path.write_text(json.dumps(out, indent=1) + '\n')
    print(path, len(moids), len(approaches))


if __name__ == '__main__':
    main()
