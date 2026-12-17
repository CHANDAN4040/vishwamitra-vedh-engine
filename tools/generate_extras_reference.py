"""Generate tests/extras_cases.json: reference values for the extended API
from pyswisseph 2.10 (Moshier) and Astronomy Engine. Delta T is stored with
each case so that the native check fixes it to the reference value.
Requires pyswisseph and astronomy-engine. Never run at app startup.
"""
import json
import random
from pathlib import Path

import astronomy as ae
import swisseph as swe

ROOT = Path(__file__).resolve().parents[1]
MOSEPH = swe.FLG_MOSEPH | swe.FLG_NONUT
NEW_HOUSES = {12: b'V', 13: b'D', 14: b'N', 15: b'F', 16: b'U', 17: b'H', 18: b'Y',
              19: b'L', 20: b'Q', 21: b'I'}
NEW_AYANAMSAS = {28: 'BABYL_KUGLER1', 29: 'BABYL_KUGLER2', 30: 'BABYL_KUGLER3',
                 31: 'BABYL_HUBER', 32: 'BABYL_ETPSC', 33: 'BABYL_BRITTON',
                 34: 'ALDEBARAN_15TAU', 35: 'GALALIGN_MARDYKS', 36: 'GALEQU_FIORENZA',
                 37: 'VALENS_MOON', 38: 'J2000', 39: 'J1900', 40: 'B1950',
                 44: 'GALEQU_IAU1958', 45: 'GALEQU_TRUE', 46: 'GALEQU_MULA',
                 47: 'TRUE_SHEORAN'}
PLANETS = {2: swe.MERCURY, 3: swe.VENUS, 4: swe.MARS, 5: swe.JUPITER, 6: swe.SATURN,
           7: swe.URANUS, 8: swe.NEPTUNE}
AE_BODY = {0: ae.Body.Sun, 1: ae.Body.Moon, 2: ae.Body.Mercury, 3: ae.Body.Venus,
           4: ae.Body.Mars, 5: ae.Body.Jupiter, 6: ae.Body.Saturn, 7: ae.Body.Uranus,
           8: ae.Body.Neptune, 9: ae.Body.Pluto, 10: ae.Body.Earth}



def venus_peak(near):
    """Greatest brilliancy of Venus with Mallama and Hilton (2018), the
    magnitudes Swiss Ephemeris gives, found within 20 days of Astronomy
    Engine's peak (which uses the older Hilton 2005 curve). Set SE_EPHE_PATH
    to a folder with the Swiss .se1 files."""
    def mag(t):
        return swe.pheno_ut(t, swe.VENUS, swe.FLG_SWIEPH)[4]
    best = min((near - 20 + i * 0.25 for i in range(161)), key=mag)
    a, b, g = best - 0.5, best + 0.5, (5 ** 0.5 - 1) / 2
    for _ in range(80):
        c, e = b - g * (b - a), a + g * (b - a)
        if mag(c) < mag(e):
            b = e
        else:
            a = c
    return (a + b) / 2

def main():
    rng = random.Random(20261215)
    cases = []

    def moment(low=1900, high=2100):
        jd = swe.julday(rng.randint(low, high), 1, 1, 0) + rng.uniform(0, 365)
        return jd, swe.deltat(jd) * 86400

    for _ in range(40):
        year, month, day = rng.randint(-1000, 3000), rng.randint(1, 12), rng.randint(1, 28)
        hour, calendar = rng.uniform(0, 24), rng.randint(0, 1)
        cases.append({'kind': 'calendar', 'date': [year, month, day, hour], 'calendar': calendar,
                      'jd': swe.julday(year, month, day, hour, calendar)})

    swe.set_sid_mode(swe.SIDM_LAHIRI)
    for _ in range(40):
        jd, dt = moment()
        lat, lon = rng.uniform(-60, 60), rng.uniform(-180, 180)
        system = rng.choice(sorted(NEW_HOUSES))
        flags = swe.FLG_MOSEPH | swe.FLG_SIDEREAL
        cusps, ascmc = swe.houses_ex(jd, lat, lon, NEW_HOUSES[system], flags)
        sectors = swe.houses_ex(jd, lat, lon, b'G', flags)[0]
        cases.append({'kind': 'houses', 'jd': jd, 'delta_t': dt, 'lat': lat, 'lon': lon,
                      'system': system, 'cusps': list(cusps[:12]), 'angles': list(ascmc[:8]),
                      'sectors': list(sectors)})

    for mode, name in NEW_AYANAMSAS.items():
        jd, dt = moment(1550, 2649)
        swe.set_sid_mode(getattr(swe, 'SIDM_' + name))
        cases.append({'kind': 'ayanamsa', 'jd': jd, 'delta_t': dt, 'mode': mode,
                      'value': swe.get_ayanamsa_ex_ut(jd, swe.FLG_NONUT)[1]})

    for _ in range(20):
        jd, dt = moment()
        body = rng.choice(sorted(PLANETS))
        planet = PLANETS[body]
        cases.append({
            'kind': 'orbit', 'jd': jd, 'delta_t': dt, 'body': body,
            'helio': swe.calc_ut(jd, planet, MOSEPH | swe.FLG_HELCTR)[0][:3],
            'elements': list(swe.get_orbital_elements(jd + dt / 86400, planet,
                                                      swe.FLG_MOSEPH)[:6]),
            'mean_nodes': [list(p[:3]) for p in swe.nod_aps_ut(
                jd, planet, swe.NODBIT_MEAN, MOSEPH | swe.FLG_HELCTR)]})

    # Swiss Ephemeris 2.10 uses the same spline family (its 2016 release);
    # compare only where both are fitted to observations.
    for _ in range(20):
        jd = rng.uniform(swe.julday(1700, 1, 1, 0), swe.julday(2019, 1, 1, 0))
        cases.append({'kind': 'delta_t_smh', 'jd': jd, 'value': swe.deltat(jd) * 86400})

    for _ in range(15):
        jd, dt = moment()
        time = ae.Time(jd - 2451545.0)
        dt = (time.tt - time.ut) * 86400
        lib = ae.Libration(time)
        axes = {b: [ae.RotationAxis(AE_BODY[b], time).ra * 15,
                    ae.RotationAxis(AE_BODY[b], time).dec,
                    ae.RotationAxis(AE_BODY[b], time).spin] for b in range(10)}
        moons = ae.JupiterMoons(ae.Time(rng.uniform(-150, -30) * 365.25))
        ra, dec = rng.uniform(0, 360), rng.uniform(-89, 89)
        gal = ae.SphereFromVector(ae.RotateVector(
            ae.Rotation_EQJ_GAL(), ae.VectorFromSphere(ae.Spherical(dec, ra, 1), time)))
        site = ae.Observer(rng.uniform(-55, 55), rng.uniform(-180, 180), 0)
        cases.append({
            'kind': 'astronomy', 'jd': jd, 'delta_t': dt,
            'libration': [lib.elat, lib.elon, lib.diam_deg],
            'axes': {str(k): v for k, v in axes.items()},
            'jupiter_moons_tt': moons.io.t.tt, 'jupiter_moons_dt': (moons.io.t.tt - moons.io.t.ut) * 86400,
            'io_km': [moons.io.x * 149597870.7, moons.io.y * 149597870.7, moons.io.z * 149597870.7],
            'radec': [ra, dec], 'galactic': [gal.lon, gal.lat],
            'constellation': ae.Constellation(ra / 15, dec).symbol,
            'max_elongation': ae.SearchMaxElongation(ae.Body.Venus, time).time.ut + 2451545.0,
            'moon_node': ae.SearchMoonNode(time).time.ut + 2451545.0,
            'peak_venus': venus_peak(ae.SearchPeakMagnitude(ae.Body.Venus, time).time.ut + 2451545.0),
            'site': [site.latitude, site.longitude],
            'hour_angle': ae.SearchHourAngle(ae.Body.Jupiter, site, 3.0, time).time.ut + 2451545.0,
            'sidereal': swe.sidtime(jd), 'eot': swe.time_equ(jd) * 1440})

    out = ROOT / 'tests' / 'extras_cases.json'
    out.write_text(json.dumps(cases, indent=1) + '\n')
    print(len(cases), 'cases')


if __name__ == '__main__':
    main()
