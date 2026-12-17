"""Write tests/reference_cases.json from independent engines.

Run in a separate environment with pyswisseph and astronomy-engine; the
regular build and tests never import them. Each case stores the reference
engine's Delta T so the check isolates ephemeris and geometry from the
choice of Delta T model.

    python3 -m pip install pyswisseph==2.10.3.2 astronomy-engine==2.1.19
    python3 tools/generate_reference.py

The true Lilith cases use Swiss Ephemeris's own files (DE431-based .se1),
not Moshier: Moshier's osculating apogee is itself off by up to about 3'.
Put semo_*.se1 and sepl_*.se1 (https://github.com/aloistr/swisseph, ephe/)
in a folder and set SE_EPHE_PATH to it.
"""
import json
import os
import random
from pathlib import Path

import astronomy as ae
import swisseph as swe

OUT = Path(__file__).resolve().parents[1] / 'tests' / 'reference_cases.json'
MOSEPH = swe.FLG_MOSEPH
SID = {1: swe.SIDM_LAHIRI, 2: swe.SIDM_KRISHNAMURTI, 7: swe.SIDM_YUKTESHWAR,
       9: swe.SIDM_SURYASIDDHANTA, 24: swe.SIDM_TRUE_CITRA, 26: swe.SIDM_TRUE_PUSHYA}
HOUSES = {0: b'W', 1: b'E', 2: b'P', 3: b'O', 4: b'R', 5: b'C', 6: b'S', 7: b'K',
          8: b'T', 9: b'B', 10: b'M', 11: b'X'}
AE_BODY = [ae.Body.Sun, ae.Body.Moon, ae.Body.Mercury, ae.Body.Venus, ae.Body.Mars,
           ae.Body.Jupiter, ae.Body.Saturn, ae.Body.Uranus, ae.Body.Neptune, ae.Body.Pluto]


def main():
    if not os.environ.get('SE_EPHE_PATH'):
        raise SystemExit('Set SE_EPHE_PATH to a folder with the Swiss .se1 files (see above).')
    swe.set_ephe_path(os.environ['SE_EPHE_PATH'])
    rng = random.Random(20261214)
    cases = []

    def moment(low=1800, high=2199):
        jd = swe.julday(rng.randint(low, high), 1, 1, 0) + rng.uniform(0, 365)
        return jd, swe.deltat(jd) * 86400

    for _ in range(60):
        jd, dt = moment()
        lat, lon = rng.uniform(-60, 60), rng.uniform(-180, 180)
        mode = rng.choice(sorted(SID))
        swe.set_sid_mode(SID[mode])
        flags = MOSEPH | swe.FLG_SIDEREAL
        bodies = [swe.calc_ut(jd, b, flags)[0][0] for b in range(7)]
        bodies.append(swe.calc_ut(jd, swe.MEAN_NODE, flags)[0][0])
        asc = swe.houses_ex(jd, lat, lon, b'W', flags)[1][0]
        system = rng.choice(sorted(HOUSES))
        cusps = list(swe.houses_ex(jd, lat, lon, HOUSES[system], flags)[0][:12])
        cases.append({'kind': 'chart', 'jd': jd, 'delta_t': dt, 'lat': lat, 'lon': lon,
                      'mode': mode, 'ascendant': asc, 'bodies': bodies,
                      'system': system, 'cusps': cusps,
                      'ayanamsa': swe.get_ayanamsa_ex_ut(jd, swe.FLG_NONUT)[1]})
    for _ in range(40):
        jd, dt = moment(1900, 2100)
        lat, lon = rng.uniform(-55, 55), rng.uniform(-180, 180)
        body = rng.choice([0, 1, 2, 3, 4, 5, 6])
        rise = swe.rise_trans(jd, body, swe.CALC_RISE | swe.BIT_DISC_CENTER | swe.BIT_NO_REFRACTION,
                              (lon, lat, 0), 0, 0, MOSEPH)
        transit = swe.rise_trans(jd, body, swe.CALC_MTRANSIT, (lon, lat, 0), 0, 0, MOSEPH)
        dawn = swe.rise_trans(jd, 0, swe.CALC_RISE | swe.BIT_NAUTIC_TWILIGHT, (lon, lat, 0), 0, 0, MOSEPH)
        if rise[0] or transit[0] or dawn[0]:
            continue
        cases.append({'kind': 'sky', 'jd': jd, 'delta_t': dt, 'lat': lat, 'lon': lon,
                      'body': body, 'rise': rise[1][0], 'transit': transit[1][0],
                      'nautical_dawn': dawn[1][0]})
    for _ in range(30):
        jd, dt = moment(1900, 2100)
        body = rng.randint(1, 9)
        t = ae.Time(jd - 2451545)
        light = ae.Illumination(AE_BODY[body], t)
        # Planets: Mallama and Hilton (2018) as Swiss Ephemeris gives it;
        # the Moon and Pluto: Astronomy Engine.
        mag = (swe.pheno_ut(jd, [0, 1, swe.MERCURY, swe.VENUS, swe.MARS, swe.JUPITER, swe.SATURN,
                                 swe.URANUS, swe.NEPTUNE][body], swe.FLG_SWIEPH)[4]
               if 2 <= body <= 8 else light.mag)
        cases.append({'kind': 'phenomena', 'jd': jd, 'delta_t': dt, 'body': body,
                      'magnitude': mag, 'elongation': ae.AngleFromSun(AE_BODY[body], t),
                      'lilith': swe.calc_ut(jd, swe.MEAN_APOG, MOSEPH | swe.FLG_NONUT)[0][0]})
    for body, name in [(3, 'Venus'), (4, 'Mars'), (6, 'Saturn')]:
        start = swe.julday(2024, 1, 1, 0)
        for _ in range(2):
            peak = swe.lun_occult_when_glob(start, body, MOSEPH, 0)[1][0]
            cases.append({'kind': 'occultation', 'jd': start, 'delta_t': swe.deltat(peak) * 86400,
                          'body': body, 'peak': peak})
            start = peak + 1
    for lat, lon in [(28.6, 77.2), (22.6, 88.4)]:
        for body, name in [(3, 'Venus'), (4, 'Mars'), (5, 'Jupiter'), (6, 'Saturn')]:
            sw = swe.heliacal_ut(swe.julday(2010, 1, 1, 0), (lon, lat, 0), (1013.25, 15, 40, 0),
                                 (25, 1, 0, 0, 0, 0), name, swe.HELIACAL_RISING, MOSEPH)[0]
            cases.append({'kind': 'heliacal', 'jd': sw - 60, 'delta_t': swe.deltat(sw) * 86400,
                          'body': body, 'lat': lat, 'lon': lon, 'rising': sw})
    for _ in range(20):
        jd, dt = moment(1950, 2050)
        cases.append({'kind': 'true_lilith', 'jd': jd, 'delta_t': dt,
                      'longitude': swe.calc_ut(jd, swe.OSCU_APOG, swe.FLG_SWIEPH | swe.FLG_NONUT)[0][0]})
    # Heliacal rising and setting at 52 and 60 degrees north, where light
    # summer nights interrupt visibility. Swiss Ephemeris skips a cycle when
    # the first sighting after the conjunction comes months later (Mars
    # from JD 2455756.78, Saturn from JD 2461186.45 at 60 N); the engine
    # reports that first sighting, so those cases are left out.
    hel = random.Random(20261217)
    names = {3: 'Venus', 4: 'Mars', 5: 'Jupiter', 6: 'Saturn'}
    for body in (3, 4, 5, 6):
        for lat in (52.0, 60.0):
            for setting in (0, 1):
                for _ in range(2):
                    start, lon = hel.uniform(2451545, 2469000), hel.uniform(-10, 40)
                    kind = swe.HELIACAL_SETTING if setting else swe.HELIACAL_RISING
                    event = swe.heliacal_ut(start, (lon, lat, 0), (1013.25, 15, 40, 0),
                                            (36, 1, 0, 0, 0, 0), names[body], kind,
                                            swe.FLG_SWIEPH | swe.HELFLAG_HIGH_PRECISION)[0]
                    if any(abs(start - skip) < 0.5 for skip in (2455756.78, 2461186.45)):
                        continue
                    cases.append({'kind': 'heliacal_high', 'body': body, 'lat': lat, 'lon': lon,
                                  'jd': start, 'setting': setting, 'event': event,
                                  'delta_t': swe.deltat(start) * 86400})
    # Longitude crossings (vv_next_crossing): Sun and Moon, tropical and
    # Lahiri, and heliocentric Mars and Jupiter, mean equinox of date.
    swe.set_sid_mode(swe.SIDM_LAHIRI)
    flags = swe.FLG_SWIEPH | swe.FLG_NONUT
    cross = random.Random(20261218)
    for _ in range(12):
        jd, lon = cross.uniform(2378496, 2524593), cross.uniform(0, 360)
        dt = swe.deltat(jd) * 86400
        for body, sid, event in (
                (0, 0, swe.solcross_ut(lon, jd, flags)),
                (0, 1, swe.solcross_ut(lon, jd, flags | swe.FLG_SIDEREAL)),
                (1, 0, swe.mooncross_ut(lon, jd, flags)),
                (1, 1, swe.mooncross_ut(lon, jd, flags | swe.FLG_SIDEREAL))):
            cases.append({'kind': 'crossing', 'jd': jd, 'delta_t': dt, 'body': body,
                          'longitude': lon, 'flags': 256 if sid else 0, 'mode': sid,
                          'event': event})
        for body, pid in ((4, swe.MARS), (5, swe.JUPITER)):
            event = swe.helio_cross_ut(pid, lon, jd, flags, 0)
            event = event[1] if isinstance(event, tuple) else event
            cases.append({'kind': 'crossing', 'jd': jd, 'delta_t': dt, 'body': body,
                          'longitude': lon, 'flags': 1, 'mode': 0, 'event': event})
    OUT.write_text(json.dumps({'source': 'pyswisseph (Moshier; true Lilith from the Swiss .se1 files) and Astronomy Engine',
                               'cases': cases}, indent=1) + '\n')
    print(f'{len(cases)} cases written to {OUT}')


if __name__ == '__main__':
    main()
