"""Check the extended API against stored Swiss Ephemeris and Astronomy
Engine values (tools/generate_extras_reference.py) and a few fixed facts.
No network or third-party modules."""
import ctypes as ct
import json
import math
import sys
from pathlib import Path

D, I, P = ct.c_double, ct.c_int, ct.POINTER


class Position(ct.Structure):
    _fields_ = [('longitude', D), ('latitude', D), ('distance', D)]


def angle(a, b):
    return abs((a - b + 180) % 360 - 180)


def close(actual, expected, tolerance, what):
    assert abs(actual - expected) <= tolerance, (what, actual, expected)


def main(path):
    lib = ct.CDLL(path)
    signatures = {
        'vv_set_delta_t': [D], 'vv_set_delta_t_model': [I], 'vv_delta_t': [D, P(D)],
        'vv_julday': [I, I, I, D, I, P(D)], 'vv_revjul': [D, I, P(I), P(I), P(I), P(D)],
        'vv_houses': [D, D, D, I, I, P(D)], 'vv_gauquelin_sectors': [D, D, D, I, P(D)],
        'vv_angles': [D, D, D, I, P(D)], 'vv_get_ayanamsa': [D, I, P(D)],
        'vv_heliocentric_position': [D, I, I, P(Position)],
        'vv_orbital_elements': [D, I, P(D)], 'vv_planet_nodes_apsides': [D, I, I, I, P(D)],
        'vv_libration': [D, P(D)], 'vv_rotation_axis': [D, I, P(D)],
        'vv_jovian_moon_position': [D, I, P(D)], 'vv_galactic': [D, D, P(D)],
        'vv_constellation': [D, D, P(I)], 'vv_next_max_elongation': [I, D, D, P(D)],
        'vv_next_moon_node': [D, D, P(D), P(I)], 'vv_next_peak_magnitude': [I, D, D, P(D)],
        'vv_next_hour_angle': [I, D, D, D, D, P(D)], 'vv_sidereal_time': [D, D, I, P(D)],
        'vv_equation_of_time': [D, P(D)], 'vv_find_star': [ct.c_char_p],
        'vv_named_star_position': [D, ct.c_char_p, P(Position)],
        'vv_lagrange_point': [D, I, I, I, P(D)], 'vv_next_moon_crescent': [D, D, D, D, I, D, P(D)],
        'vv_atmosphere': [D, P(D)],
    }
    for name, args in signatures.items():
        getattr(lib, name).argtypes = args
    lib.vv_constellation_symbol.argtypes = [I]
    lib.vv_constellation_symbol.restype = ct.c_char_p
    cases = json.loads((Path(__file__).with_name('extras_cases.json')).read_text())
    counts = {}
    for case in cases:
        kind = case['kind']
        counts[kind] = counts.get(kind, 0) + 1
        if 'delta_t' in case:
            lib.vv_set_delta_t(case['delta_t'])
        if kind == 'calendar':
            year, month, day, hour = case['date']
            jd = D()
            assert lib.vv_julday(year, month, day, hour, case['calendar'], ct.byref(jd)) == 0
            close(jd.value, case['jd'], 1e-9, 'julday')
            y, m, d, h = I(), I(), I(), D()
            lib.vv_revjul(jd, case['calendar'], ct.byref(y), ct.byref(m), ct.byref(d), ct.byref(h))
            assert (y.value, m.value, d.value) == (year, month, day)
        elif kind == 'houses':
            args = (case['jd'], case['lat'], case['lon'])
            cusps, angles, sectors = (D * 12)(), (D * 8)(), (D * 36)()
            assert lib.vv_houses(*args, case['system'], 1, cusps) == 0
            assert lib.vv_angles(*args, 1, angles) == 0
            assert lib.vv_gauquelin_sectors(*args, 1, sectors) == 0
            # Horizontal cusps cross the ecliptic at shallow angles, which
            # magnifies the few arcseconds the frames differ by.
            limit = 15 if case['system'] == 17 else 9
            for a, b in zip(cusps, case['cusps']):
                assert angle(a, b) * 3600 < limit, ('cusp', case['system'], a, b)
            for i, (a, b) in enumerate(zip(angles, case['angles'])):
                # The Vertex, like the horizontal cusps, meets the ecliptic
                # at a shallow angle.
                assert angle(a, b) * 3600 < (15 if i == 3 else 9), ('angle', i, a, b)
            for a, b in zip(sectors, case['sectors']):
                assert angle(a, b) * 3600 < 9, ('sector', a, b)
        elif kind == 'ayanamsa':
            value = D()
            assert lib.vv_get_ayanamsa(case['jd'], case['mode'], ct.byref(value)) == 0
            assert angle(value.value, case['value']) * 3600 < 1, (case['mode'], value.value)
        elif kind == 'orbit':
            position = Position()
            assert lib.vv_heliocentric_position(case['jd'], case['body'], 0, ct.byref(position)) == 0
            assert angle(position.longitude, case['helio'][0]) * 3600 < 10
            elements = (D * 17)()
            assert lib.vv_orbital_elements(case['jd'], case['body'], elements) == 0
            close(elements[0], case['elements'][0], 0.003 * case['elements'][0], 'a')
            close(elements[1], case['elements'][1], 0.001, 'e')
            assert angle(elements[3], case['elements'][3]) < 0.05
            nodes = (D * 12)()
            assert lib.vv_planet_nodes_apsides(case['jd'], case['body'], 0, 1, nodes) == 0
            for i, point in enumerate(case['mean_nodes']):
                # Neptune's nearly circular orbit leaves its mean perihelion
                # loosely defined: Meeus's table and Swiss differ by ~2'.
                limit = 200 if case['body'] == 8 and i >= 2 else 6
                assert angle(nodes[3 * i], point[0]) * 3600 < limit, ('mean node', i)
        elif kind == 'delta_t_smh':
            lib.vv_set_delta_t(float('nan'))
            lib.vv_set_delta_t_model(1)
            value = D()
            lib.vv_delta_t(case['jd'], ct.byref(value))
            lib.vv_set_delta_t_model(0)
            close(value.value, case['value'], 1.0, 'delta t')
        elif kind == 'astronomy':
            jd = case['jd']
            out = (D * 6)()
            lib.vv_libration(jd, out)
            close(out[0], case['libration'][0], 0.002, 'libration latitude')
            assert angle(out[1], case['libration'][1]) < 0.003
            close(out[5], case['libration'][2], 0.0003, 'lunar diameter')
            for body, (ra, dec, spin) in case['axes'].items():
                axis = (D * 3)()
                assert lib.vv_rotation_axis(jd, int(body), axis) == 0
                assert angle(axis[0], ra) < 1e-4 and abs(axis[1] - dec) < 1e-4
                assert angle(axis[2], spin) < 1e-4
            lib.vv_set_delta_t(case['jupiter_moons_dt'])
            io = (D * 3)()
            moon_jd = case['jupiter_moons_tt'] + 2451545.0 - case['jupiter_moons_dt'] / 86400
            assert lib.vv_jovian_moon_position(moon_jd, 0, io) == 0
            assert math.dist(io, case['io_km']) < 1
            lib.vv_set_delta_t(case['delta_t'])
            galactic = (D * 2)()
            lib.vv_galactic(*case['radec'], galactic)
            assert angle(galactic[0], case['galactic'][0]) < 1e-9
            index = I()
            assert lib.vv_constellation(*case['radec'], ct.byref(index)) == 0
            assert lib.vv_constellation_symbol(index.value).decode() == case['constellation']
            found = (D * 2)()
            assert lib.vv_next_max_elongation(3, jd, jd + 600, found) == 0
            close(found[0], case['max_elongation'], 0.01, 'greatest elongation')
            event, ascending = D(), I()
            assert lib.vv_next_moon_node(jd, jd + 30, ct.byref(event), ct.byref(ascending)) == 0
            close(event.value, case['moon_node'], 0.001, 'moon node')
            assert lib.vv_next_peak_magnitude(3, jd, jd + 600, found) == 0
            close(found[0], case['peak_venus'], 0.05, 'greatest brilliancy')
            assert lib.vv_next_hour_angle(5, *case['site'], 3.0, jd, ct.byref(event)) == 0
            close(event.value, case['hour_angle'], 2 / 86400, 'hour angle')
            hours, minutes = D(), D()
            lib.vv_sidereal_time(jd, 0, 1, ct.byref(hours))
            assert abs((hours.value - case['sidereal'] + 12) % 24 - 12) * 3600 < 0.2
            lib.vv_equation_of_time(jd, ct.byref(minutes))
            close(minutes.value, case['eot'], 0.5 / 60, 'equation of time')
    assert counts.get('houses') and counts.get('astronomy') and counts.get('orbit')

    # UTC leap-second boundaries (Gregorian calendar).
    lib.vv_utc_to_jd.argtypes = [I, I, I, I, I, D, I, P(D)]
    lib.vv_jd_to_utc.argtypes = [D, I, P(I), P(I), P(I), P(I), P(I), P(D)]
    times = (D * 2)()
    assert lib.vv_utc_to_jd(1971, 12, 31, 23, 59, 60.0, 1, times) == -1
    assert lib.vv_utc_to_jd(2016, 12, 30, 23, 59, 60.0, 1, times) == -1
    for second in (60.0, 60.5, 60.9):
        assert lib.vv_utc_to_jd(2016, 12, 31, 23, 59, second, 1, times) == 0
        fields = [I() for _ in range(5)]
        sec = D()
        assert lib.vv_jd_to_utc(times[0], 1, *(ct.byref(v) for v in fields), ct.byref(sec)) == 0
        assert [v.value for v in fields] == [2016, 12, 31, 23, 59]
        assert abs(sec.value - second) < 0.0002

    # Fixed facts and edge cases.
    jd = D()
    assert lib.vv_julday(1582, 10, 10, 0, 2, ct.byref(jd)) == -1   # skipped days
    assert lib.vv_julday(1900, 2, 29, 0, 1, ct.byref(jd)) == -1    # not a Gregorian leap year
    assert lib.vv_julday(1900, 2, 29, 0, 0, ct.byref(jd)) == 0     # but a Julian one
    assert lib.vv_find_star(b'sirius') == lib.vv_find_star(b'HIP 32349') == lib.vv_find_star(b'HR 2491')
    assert lib.vv_find_star(b'no such star') == -1
    lib.vv_set_delta_t(69.0)
    star = Position()
    assert lib.vv_named_star_position(2451545.0, b'Betelgeuse', ct.byref(star)) == 0
    assert abs(star.longitude - 88.79) < 0.05
    point = (D * 6)()
    assert lib.vv_lagrange_point(2460000.5, 0, 10, 1, point) == 0   # Sun-Earth L1
    distance = math.sqrt(sum(v * v for v in point[:3]))
    earth = Position()
    lib.vv_heliocentric_position(2460000.5, 10, 1, ct.byref(earth))
    assert 0.0095 < earth.distance - distance < 0.0105              # about 1.5 million km
    crescent = (D * 2)()
    assert lib.vv_next_moon_crescent(28.6, 77.2, 2460000.5, 2460040.5, 0, -0.014, crescent) == 0
    assert crescent[1] > -0.014
    air = (D * 3)()
    assert lib.vv_atmosphere(0, air) == 0 and abs(air[0] - 101325) < 1e-6
    lib.vv_set_delta_t(float('nan'))
    # Mars's 2020 retrograde loop crossed 20 Aries three times: direct
    # (August), retrograde (October), direct again (January).
    lib.vv_next_crossing.argtypes = [I, D, I, I, D, D, P(D)]
    jd, out, signs = 2459000.5, (D * 2)(), []
    for _ in range(3):
        assert lib.vv_next_crossing(4, 20.0, 0, 0, jd, 2459400.5, out) == 0
        signs.append(out[1] > 0)
        jd = out[0] + 0.01
    assert signs == [True, False, True], signs
    assert lib.vv_next_crossing(4, 20.0, 0, 0, jd, 2459400.5, out) == -2
    assert lib.vv_next_crossing(4, 20.0, 8, 0, 2459000.5, 2459400.5, out) == -1  # equatorial
    print('Extended API cases passed:', ', '.join(f'{k} {v}' for k, v in sorted(counts.items())))


if __name__ == '__main__':
    main(sys.argv[1])
