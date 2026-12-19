"""Check vv_calc, house positions, Gauquelin sectors, eclipse
circumstances, time and coordinate helpers, data packs and the asteroid
integrator against stored references (tools/generate_parity_reference.py).
No network or third-party modules."""
import ctypes as ct
import json
import math
import struct
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

D, I, P = ct.c_double, ct.c_int, ct.POINTER


def angle(a, b):
    return abs((a - b + 180) % 360 - 180)


def check(ok, *what):
    assert ok, what


def check_icrf(lib):
    jd, venus = 2451545.0, 3
    icrf, xyz, geometric = 4096, 16, 32
    mean, inertial, spherical = (D * 6)(), (D * 6)(), (D * 6)()
    check(lib.vv_calc(jd, venus, 4 | 8 | xyz | geometric, 0, mean) == 0)
    check(lib.vv_calc(jd, venus, icrf | xyz | geometric, 0, inertial) == 0)
    check(lib.vv_calc(jd, venus, icrf | geometric, 0, spherical) == 0)
    x, y, z = inertial[:3]
    distance = math.hypot(x, y, z)
    check(abs(distance - math.hypot(*mean[:3])) < 1e-13, 'ICRF distance')
    check(1e-8 < math.dist(mean[:3], inertial[:3]) < 1e-6, 'ICRF frame bias')
    check(angle(spherical[0], math.degrees(math.atan2(y, x))) < 1e-11, 'ICRF RA')
    check(abs(spherical[1] - math.degrees(math.atan2(z, math.hypot(x, y)))) < 1e-11,
          'ICRF declination')
    for incompatible in (128, 256):
        check(lib.vv_calc(jd, venus, icrf | incompatible, 0, inertial) == -1, 'ICRF flags')


def check_geometric_moon_distance(lib):
    # DE440 SPK at J2000: (3,301) minus (3,399), in ICRF AU.
    expected = (-0.00194928165266617, -0.00178289190979931, -0.000508713705240606)
    out = (D * 6)()
    check(lib.vv_set_delta_t(0) == 0)
    try:
        check(lib.vv_calc(2451545.0, 1, 4096 | 16 | 32, 0, out) == 0)
        error_km = abs(math.hypot(*out[:3]) - math.hypot(*expected)) * 149597870.7
        check(error_km < 0.1, 'geometric Moon distance error (km)', error_km)
    finally:
        check(lib.vv_set_delta_t(math.nan) == 0)


def check_pack_replacement(lib, pack):
    lib.vv_load_data.argtypes = [ct.c_char_p]
    lib.vv_load_data_memory.argtypes = [ct.c_void_p, ct.c_size_t]
    lib.vv_add_data_memory.argtypes = [ct.c_void_p, ct.c_size_t]
    lib.vv_position.argtypes = [D, I, P(D)]
    jd, moon = 2451545.0, 1
    expected, out = (D * 3)(), (D * 3)()
    check(lib.vv_position(jd, moon, expected) == 0)

    # A correctly identified but truncated pack must leave the core usable.
    malformed = struct.pack('<8sII', b'VVDATA01', 1, 0)
    check(lib.vv_load_data_memory(malformed, len(malformed)) == -1)
    check(lib.vv_position(jd, moon, out) == 0 and list(out) == list(expected))
    with TemporaryDirectory() as directory:
        path = Path(directory) / 'truncated.vvd'
        path.write_bytes(malformed)
        check(lib.vv_load_data(bytes(path)) == -1)
        check(lib.vv_position(jd, moon, out) == 0 and list(out) == list(expected))

    # An overlapping extension may have a different fit. Querying it first
    # must not change which coefficients are used in the overlap.
    first, last = D(), D()
    check(lib.vv_data_range(ct.byref(first), ct.byref(last)) == 0)
    offset = 16 + 3 * 64
    channels = (
        (b'moon', 110_000_000),
        (b'moon_latitude', 0),
        (b'moon_distance', 25_000_000),
    )
    entries = b''.join(struct.pack('<48sQQ', name, offset + i * 28, 28)
                       for i, (name, _) in enumerate(channels))
    coefficients = b''.join(struct.pack('<ddIIi', last.value - 5, 10, 1, 1, value)
                            for _, value in channels)
    extension = struct.pack('<8sII', b'VVDATA01', len(channels), 0) + entries + coefficients
    check(lib.vv_position(last.value - 2, moon, expected) == 0)
    check(lib.vv_add_data_memory(extension, len(extension)) == 0)
    check(lib.vv_position(last.value + 2, moon, out) == 0 and out[0] == 110)
    check(lib.vv_position(last.value - 2, moon, out) == 0 and list(out) == list(expected))

    # Successful replacement removes the old extension.
    core = Path(pack).read_bytes()
    check(lib.vv_load_data_memory(core, len(core)) == 0)
    check(lib.vv_position(last.value + 2, moon, out) == -1)
    check(lib.vv_position(last.value - 2, moon, out) == 0 and list(out) == list(expected))
    lib.vv_unload_data()


# Largest differences allowed from Swiss Ephemeris (Moshier), in arcseconds
# or the stated unit; the engine itself follows DE440.
CALC_TOLERANCE = {0: 5, 1: 6, 2: 5, 5: 5, 9: 5, 11: 5, 40: 3, 47: 3, 54: 3}


def main(path, pack):
    lib = ct.CDLL(path)
    for name, args in {
            'vv_set_delta_t': [D], 'vv_calc': [D, I, I, I, P(D)],
            'vv_house_position': [D, D, D, I, D, D, P(D)],
            'vv_gauquelin_sector': [D, D, D, D, D, P(D)],
            'vv_gauquelin_sector_rise': [D, D, D, I, I, P(D)],
            'vv_heliacal_event': [I, D, D, D, D, D, D, D, I, P(D)],
            'vv_limiting_magnitude': [D, D, D, D, D, D, D, D, P(D)],
            'vv_eclipse_attributes': [I, D, D, D, P(D)],
            'vv_utc_to_jd': [I, I, I, I, I, D, I, P(D)],
            'vv_jd_to_utc': [D, I, P(I), P(I), P(I), P(I), P(I), P(D)],
            'vv_lmt_to_lat': [D, D, P(D)], 'vv_lat_to_lmt': [D, D, P(D)],
            'vv_refraction': [D, D, D, I, P(D)],
            'vv_horizontal_to_equatorial': [D, D, D, D, D, P(D)],
            'vv_equatorial_to_horizontal': [D, D, D, D, D, P(D)],
            'vv_cotrans': [D, D, D, P(D)], 'vv_add_data': [ct.c_char_p],
            'vv_data_range': [P(D), P(D)], 'vv_load_asteroids_memory': [ct.c_void_p, ct.c_size_t],
            'vv_asteroid_name': [I, P(ct.c_char_p)], 'vv_find_asteroid': [ct.c_char_p, P(I)],
            'vv_set_user_orbit': [I, D, D, D, D, D, D, D, I],
            'vv_set_user_comet': [I, D, D, D, D, D, D, D, I], 'vv_find_minor': [ct.c_char_p, P(I)], 'vv_get_ayanamsa': [D, I, P(D)]}.items():
        getattr(lib, name).argtypes = args
    cases = json.loads(Path(__file__).with_name('parity_cases.json').read_text())
    counts = {}
    out = (D * 8)()
    for case in cases:
        kind = case['kind']
        counts[kind] = counts.get(kind, 0) + 1
        lib.vv_set_delta_t(case.get('delta_t', math.nan))
        if kind == 'calc':
            check(lib.vv_calc(case['jd'], case['body'], case['flags'], case['mode'], out) == 0, case)
            e = case['expected']
            if case['name'] == 'speed':
                check(abs(out[3] - e[3]) * 3600 < 2, case, out[3])
            else:
                limit = CALC_TOLERANCE[case['body']]
                if case['body'] == 9 and case['name'] == 'heliocentric':
                    limit = 5
                check(angle(out[0], e[0]) * 3600 < limit and abs(out[1] - e[1]) * 3600 < limit,
                      case, out[0], out[1])
        elif kind == 'house_position':
            check(lib.vv_house_position(case['jd'], case['lat'], case['lon'], case['system'],
                                        *case['ecl'], out) == 0, case)
            check(abs((out[0] - case['expected'] + 6) % 12 - 6) < 2e-4, case, out[0])
        elif kind == 'gauquelin':
            check(lib.vv_gauquelin_sector(case['jd'], case['lat'], case['lon'], *case['ecl'],
                                          out) == 0, case)
            check(abs((out[0] - case['expected'] + 18) % 36 - 18) < 2e-4, case, out[0])
        elif kind == 'gauquelin_rise':
            check(lib.vv_gauquelin_sector_rise(case['jd'], case['lat'], case['lon'], case['body'],
                                               case['method'], out) == 0, case)
            check(abs((out[0] - case['expected'] + 18) % 36 - 18) < 0.005, case, out[0])
        elif kind == 'heliacal':
            e = case['expected']
            check(lib.vv_heliacal_event(case['body'], case['lat'], case['lon'], 0, 15, 40, e - 30,
                                        e + 40, case['setting'], out) == 0, case)
            check(abs(out[0] - e) < 3.5, case, out[0] - e)
        elif kind == 'limiting_magnitude':
            check(lib.vv_limiting_magnitude(case['jd'], case['lat'], case['lon'], 0, 15, 40,
                                            case['az'], case['alt'], out) == 0, case)
            check(abs(out[0] - case['expected']) < 0.5, case, out[0])
        elif kind == 'lunar_eclipse':
            check(lib.vv_eclipse_attributes(1, case['jd'], math.nan, math.nan, out) == 0, case)
            check(abs(out[0] - case['expected'][0]) < 0.003 and
                  abs(out[1] - case['expected'][1]) < 0.003, case, out[0], out[1])
        elif kind == 'solar_eclipse':
            check(lib.vv_eclipse_attributes(0, case['jd'], case['lat'], case['lon'], out) == 0)
            e = case['expected']
            check(abs(out[0] - e[0]) < 0.002 and abs(out[1] - e[1]) < 0.002 and
                  abs(out[2] - e[2]) < 0.002, case, out[0], out[1], out[2])
        elif kind == 'saros':
            check(lib.vv_eclipse_attributes(case['type'], case['jd'], 28.6, 77.2, out) == 0)
            check(out[5] == case['expected'] and out[6] == case['member'], case, out[5], out[6])
        elif kind == 'utc':
            check(lib.vv_utc_to_jd(*case['args'], 1, out) == 0, case)
            check(abs(out[0] - case['expected']) * 86400 < 1e-4, case, out[0])
            parts = [I(), I(), I(), I(), I(), D()]
            check(lib.vv_jd_to_utc(out[0], 1, *[ct.byref(x) for x in parts]) == 0)
            got = [x.value for x in parts]
            check(got[:5] == case['args'][:5] and abs(got[5] - case['args'][5]) < 1e-4, case, got)
        elif kind == 'lmt':
            check(lib.vv_lmt_to_lat(case['jd'], case['lon'], out) == 0)
            check(abs(out[0] - case['expected']) * 86400 < 1, case, out[0])
            back = D()
            lib.vv_lat_to_lmt(out[0], case['lon'], ct.byref(back))
            check(abs(back.value - case['jd']) * 86400 < 0.01, case)
        elif kind == 'refraction':
            check(lib.vv_refraction(case['altitude'], 1013.25, 15, 0, out) == 0)
            check(abs(out[0] - case['expected']) < 0.0015, case, out[0])
            back = D()
            lib.vv_refraction(out[0], 1013.25, 15, 1, ct.byref(back))
            check(abs(back.value - case['altitude']) < 0.0015, case, back.value)
        elif kind == 'azalt_rev':
            check(lib.vv_horizontal_to_equatorial(case['jd'], case['lat'], case['lon'],
                                                  case['az'], case['alt'], out) == 0)
            e = case['expected']
            check(angle(out[0], e[0]) * 3600 * math.cos(math.radians(e[1])) < 0.05 and
                  abs(out[1] - e[1]) * 3600 < 0.05, case, out[0], out[1])
            ra, dec = out[0], out[1]
            lib.vv_equatorial_to_horizontal(case['jd'], case['lat'], case['lon'], ra, dec, out)
            check(abs(out[1] - case['alt']) < 1e-9, case)
        elif kind == 'ceres':
            el = case['elements']
            q = el['a'] * (1 - el['e'])
            tp = el['epoch'] - el['M'] / math.degrees(0.01720209895 / el['a'] ** 1.5)
            blob = (b'VVAST002' + struct.pack('<IIII', 1, 96, 1, 0) +
                    struct.pack('<IIff24s7d', 1, 0, el['H'], el['G'], b'Ceres', el['epoch'], q,
                                el['e'], el['i'], el['w'], el['node'], tp))
            buffer = ct.create_string_buffer(blob, len(blob))
            check(lib.vv_load_asteroids_memory(buffer, len(blob)) == 0)
            name, number = ct.c_char_p(), I()
            check(lib.vv_asteroid_name(1, ct.byref(name)) == 0 and name.value == b'Ceres')
            check(lib.vv_find_asteroid(b'ceres', ct.byref(number)) == 0 and number.value == 1)
            lib.vv_set_delta_t(0)
            for jd, (ra, dec) in zip(case['times'], case['expected']):
                check(lib.vv_calc(jd, 10001, 4 | 8 | 64, 0, out) == 0, jd)
                miss = math.hypot(angle(out[0], ra) * math.cos(math.radians(dec)), out[1] - dec)
                check(miss * 3600 < 3, 'ceres', jd, miss * 3600)
            # The same elements as an unperturbed user orbit drift by
            # arcminutes over decades but match at the epoch.
            check(lib.vv_set_user_orbit(0, el['epoch'], el['a'], el['e'], el['i'], el['w'],
                                        el['node'], el['M'], 0) == 0)
            a = (D * 6)()
            lib.vv_calc(el['epoch'], 60, 1 | 32, 0, a)
            lib.vv_calc(el['epoch'], 10001, 1 | 32, 0, out)
            check(angle(a[0], out[0]) * 3600 < 0.5, 'user orbit', a[0], out[0])
            # A parabola and a hyperbola: perihelion on the x axis at tp, and
            # the parabolic speed sqrt(2 GM / r) there.
            for e in (1.0, 1.5):
                check(lib.vv_set_user_comet(1, 2451545.0, 1.0, e, 0, 0, 0, 2451545.0, 0) == 0)
                lib.vv_calc(2451545.0, 61, 1 | 32 | 16 | 4, 0, a)
                check(abs(a[0] - 1) < 1e-12 and abs(a[1]) < 1e-12, 'conic', e, list(a))
            check(lib.vv_set_user_comet(1, 2451545.0, 1.0, 1.0, 0, 0, 0, 2451545.0, 0) == 0)
            lib.vv_calc(2451545.0, 61, 1 | 32 | 16 | 4 | 2048, 0, a)
            check(abs(math.hypot(a[3], a[4]) - math.sqrt(2) * 0.01720209895) < 1e-7, 'speed', list(a))
            # A short-perihelion conic requires the orbital velocity itself.
            # A central difference of 0.05 day smears the rapidly turning vector.
            perihelion = 0.02
            check(lib.vv_set_user_comet(1, 2451545.0, perihelion, 1.0, 0, 0, 0, 2451545.0, 0) == 0)
            check(lib.vv_calc(2451545.0, 61, 1 | 32 | 16 | 4 | 2048, 0, a) == 0)
            expected_speed = math.sqrt(2 / perihelion) * 0.01720209895
            check(abs(a[0] - perihelion) < 1e-12 and abs(a[4] - expected_speed) < 1e-10,
                  'short-perihelion inertial velocity', list(a))
            seed = (-0.933419056584825, -0.347820993544053, -0.152720131556783,
                    0.008588248529142, -0.013056996001953, -0.004623337190233)
            epoch, seed_slot = 2462238.5, 2
            lib.vv_set_user_barycentric_state.argtypes = [I] + [D] * 7
            lib.vv_clear_user_orbit.argtypes = [I]
            flags = 4096 | 32 | 16 | 2 | 2048
            check(lib.vv_set_user_barycentric_state(seed_slot, epoch, *seed) == 0)
            check(lib.vv_set_user_barycentric_state(seed_slot, epoch, *seed[:5], math.nan) == -1)
            check(lib.vv_calc(epoch, 60 + seed_slot, flags, 0, a) == 0)
            check(math.dist(a, seed) < 1e-13, 'ICRF seed identity', list(a), seed)
            check(lib.vv_calc(epoch + 1, 60 + seed_slot, flags, 0, a) == 0)
            check(math.dist(a[:3], seed[:3]) > 0.01, 'ICRF seed propagation', list(a))
            check(lib.vv_clear_user_orbit(seed_slot) == 0)
            check(lib.vv_calc(epoch, 60 + seed_slot, flags, 0, a) == -1)
            number = I()
            check(lib.vv_find_minor(b'ceres', ct.byref(number)) == 0 and number.value == 10001)
    lib.vv_set_delta_t(math.nan)
    # cotrans round trip and a known obliquity rotation.
    lib.vv_cotrans(100, 5, -23.44, out)
    ra, dec = out[0], out[1]
    lib.vv_cotrans(ra, dec, 23.44, out)
    check(angle(out[0], 100) < 1e-9 and abs(out[1] - 5) < 1e-9, 'cotrans')
    # A second copy of the pack loads alongside; the range is unchanged.
    first, last = D(), D()
    check(lib.vv_data_range(ct.byref(first), ct.byref(last)) == 0)
    check(lib.vv_add_data(pack.encode()) == 0, 'add_data')
    f2, l2 = D(), D()
    lib.vv_data_range(ct.byref(f2), ct.byref(l2))
    check(f2.value == first.value and l2.value == last.value, 'range')
    # Espenak-Meeus Delta T before 500 CE (their -500..500 and -20 + 32u^2
    # branches) at 0 CE and 3000 BCE.
    lib.vv_delta_t.argtypes = [D, P(D)]
    for jd, expected in ((1721057.5, 10583.6), (625307.5, -20 + 32 * ((-3000.0 + 0.0 - 1820) / 100) ** 2)):
        v = D()
        lib.vv_delta_t(jd, ct.byref(v))
        check(abs(v.value - expected) < 40, 'delta t', jd, v.value)
    # Long-term precession: the ayanamsa keeps changing smoothly at 3000 BCE.
    values = []
    for jd in (625000.5, 625365.75, 625731.0):
        v = D()
        check(lib.vv_get_ayanamsa(jd, 1, ct.byref(v)) == 0)
        values.append(v.value)
    rate = (values[2] - values[0]) / 2 * 3600
    check(40 < rate < 55 and abs(values[1] - (values[0] + values[2]) / 2) * 3600 < 0.01,
          'precession', values)
    check_icrf(lib)
    check_geometric_moon_distance(lib)
    check_pack_replacement(lib, pack)
    print('parity checks passed:', counts)


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
