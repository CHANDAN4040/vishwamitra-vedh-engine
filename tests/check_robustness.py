"""Regression cases from fuzzing (fuzz/README.md): each input once crashed,
hung or invoked undefined behaviour, and must now give a clean error.
Also hostile inputs every public API must survive: NaN, infinities and
extremes for every double argument of a set of entry points. No network
or third-party modules."""
import ctypes as ct
import json
import math
from pathlib import Path
import sys
import time

D, I = ct.c_double, ct.c_int
INVALID = -1


def with_checksum(line):
    total = sum(int(c) if c.isdigit() else c == '-' for c in line[:68])
    return line[:68] + str(total % 10)


def audit_boundaries(lib):
    out = (D * 36)()
    for div in (1,2,3,4,5,6,7,8,9,10,11,12,16,20,24,27,30,40,45,60,81):
        for i in range(1, 12*div + 1):
            x = i*30/div
            for angle in (math.nextafter(x, 0), x, math.nextafter(x, 361)):
                assert lib.vv_varga(D(angle), div, out) == 0
                assert (out[0]-1)*30 <= out[1] < out[0]*30
    for node in (-1, 2):
        jd = D(2451545)
        assert lib.vv_positions(jd, 1, node, out) == INVALID
        for fn in (lib.vv_chart_ex, lib.vv_kaal_sarp):
            assert fn(jd, D(25), D(86), 1, node, out) == INVALID
    for direction in (0, 1):
        for temp in (-273.1, -273.0):
            assert lib.vv_refraction(D(10), D(1010), D(temp), direction, out) == INVALID
    for fn in (lib.vv_horizontal_to_equatorial, lib.vv_equatorial_to_horizontal):
        assert fn(D(1e50), D(25), D(86), D(120), D(15), out) == INVALID
    # UT1 just before midnight at a small Julian date retains sub-microsecond precision.
    ut = 0.5 - 2e-7/86400
    dt, sec = D(), D()
    assert lib.vv_delta_t(D(ut), ct.byref(dt)) == 0
    parts = [I() for _ in range(5)]
    assert lib.vv_jd_to_utc(D(ut + dt.value/86400), 1, *map(ct.byref, parts), ct.byref(sec)) == 0
    assert [x.value for x in parts] == [-4713, 11, 25, 0, 0] and sec.value == 0


def main(path):
    audit_boundaries(ct.CDLL(path))
    lib = ct.CDLL(path)
    out = (D * 64)()

    # 1. A user ayanamsa anchored at an absurd epoch: no angle, so charts
    # built on it fail instead of converting NaN to a nakshatra number.
    lib.vv_set_user_ayanamsa.argtypes = [D, D]
    lib.vv_get_ayanamsa.argtypes = [D, I, ct.POINTER(D)]
    lib.vv_sarvatobhadra.argtypes = [D, I, D * 64]
    user = 48
    value = D()
    try:
        assert lib.vv_set_user_ayanamsa(1e300, 0.0) == 0
        assert lib.vv_get_ayanamsa(2451545.0, user, ct.byref(value)) == INVALID
        assert lib.vv_sarvatobhadra(2451545.0, user, out) == INVALID
    finally:
        lib.vv_set_user_ayanamsa(2451545.0, 0.0)
    assert lib.vv_get_ayanamsa(2451545.0, user, ct.byref(value)) == 0 and abs(value.value) < 1e-6

    # 2. Two-line elements whose fields atof reads as huge or NaN, and a
    # deep-space orbit propagated absurdly far: refused, and quickly (the
    # 12-hour resonance integrator once looped for minutes).
    lib.vv_satellite.argtypes = [ct.c_char_p, ct.c_char_p, D, D * 64]
    lib.vv_satellite_since_epoch.argtypes = [ct.c_char_p, ct.c_char_p, D, D * 64]
    cases = json.loads(Path(__file__).with_name('satellite_cases.json').read_text())
    deep = next(c for c in cases if float(c['line2'][52:63]) < 2.5)     # resonant, deep space
    l1, l2 = deep['line1'], deep['line2']
    assert lib.vv_satellite_since_epoch(l1.encode(), l2.encode(), 1440.0, out) == 0
    started = time.perf_counter()
    for minutes in (1e9, -1e9, 1e300, math.inf, math.nan):
        assert lib.vv_satellite_since_epoch(l1.encode(), l2.encode(), minutes, out) == INVALID
    assert lib.vv_satellite(l1.encode(), l2.encode(), 2451545.0 + 1e6, out) == INVALID
    assert time.perf_counter() - started < 1
    for start, end, text in ((20, 32, ' 1e300      '), (20, 32, ' nan        '),
                             (20, 32, '-5.00000000 '), (8, 16, '     nan'), (52, 63, '        inf')):
        line = l1 if start == 20 else l2
        bad = with_checksum(line[:start] + text + line[end:])
        pair = (bad, l2) if line is l1 else (l1, bad)
        assert lib.vv_satellite_since_epoch(pair[0].encode(), pair[1].encode(), 0.0, out) == INVALID, text

    # OMM epochs with an endless day-of-year field or negative hours.
    lib.vv_sat_elements.argtypes = [ct.c_char_p, D * 64]
    good = ('{"EPOCH":"2008-264T12:25:40.104192","MEAN_MOTION":15.72125391,"ECCENTRICITY":0.0006703,'
            '"INCLINATION":51.6416,"RA_OF_ASC_NODE":247.4627,"ARG_OF_PERICENTER":130.536,'
            '"MEAN_ANOMALY":325.0288,"BSTAR":-1.1606e-05}')
    assert lib.vv_sat_elements(good.encode(), out) == 0
    for epoch in ('2008-9120527771T00:00:00', '2008-264T-1:25:40', '2008-264T12:-5:40', '+208-264T12:25:40',
                  '2008-264T12:25:nan'):
        assert lib.vv_sat_elements(good.replace('2008-264T12:25:40.104192', epoch).encode(), out) == INVALID

    # A weekday for a day number too large to have a units digit.
    lib.vv_day_of_week.argtypes = [D, ct.POINTER(I)]
    weekday = I()
    assert lib.vv_day_of_week(2451545.0, ct.byref(weekday)) == 0 and weekday.value == 5
    for jd in (6.1236e200, -1.17e214, 1e9):
        assert lib.vv_day_of_week(jd, ct.byref(weekday)) == INVALID

    # An asteroid pack record with a number near 2^31 (found by fuzzing:
    # the body id overflowed); the record stays findable by name.
    import struct
    record = struct.pack('<IIff24s7d', 2147481601, 0, 3.3, 0.12, b'Ceres', 2460600.5, 2.55, 0.0789,
                         10.59, 73.3, 80.25, 2461000.5)
    pack = ct.create_string_buffer(b'VVAST002' + struct.pack('<IIII', 1, 96, 1, 0) + record, 120)
    lib.vv_load_asteroids_memory.argtypes = [ct.c_void_p, ct.c_size_t]
    lib.vv_find_minor.argtypes = [ct.c_char_p, ct.POINTER(I)]
    body = I()
    assert lib.vv_load_asteroids_memory(pack, 120) == 0
    try:
        assert lib.vv_find_minor(b'Ceres', ct.byref(body)) == 0 and body.value == 100000000
        # Numbered IDs cannot enter the packed-record namespace or overflow.
        lib.vv_asteroid_name.argtypes = [I, ct.POINTER(ct.c_char_p)]
        lib.vv_asteroid_info.argtypes = [I, D * 9]
        name = ct.c_char_p(b'unchanged')
        info = (D * 9)(*range(9))
        for number in (99990000, 2147483519, 2147483647, 0, -1):
            assert lib.vv_asteroid_name(number, ct.byref(name)) == INVALID
            assert lib.vv_asteroid_info(number, info) == INVALID
            assert name.value == b'unchanged' and list(info) == list(range(9))
    finally:
        lib.vv_unload_asteroids()

    # Valid numbered record with a missing destination.
    struct.pack_into('<I', pack, 24, 1)
    assert lib.vv_load_asteroids_memory(pack, 120) == 0
    try:
        lib.vv_asteroid_info.argtypes = [I, ct.POINTER(D)]
        assert lib.vv_asteroid_info(1, (D * 9)()) == 0
        assert lib.vv_asteroid_info(1, None) == INVALID
    finally:
        lib.vv_unload_asteroids()

    # 3. Mudda dasha with a NaN or absurd annual chart moment.
    lib.vv_mudda_dasha.argtypes = [D, D, I, D, D * 64]
    assert lib.vv_mudda_dasha(2451545.0, 2451545.0 + 365.25 * 30, 1, 0, out) == 0
    for annual in (math.nan, math.inf, 1e308, 2451545.0 + 1e7):
        assert lib.vv_mudda_dasha(2451545.0, annual, 1, 0, out) == INVALID, annual

    # Dasha year lengths far from a year: the period arithmetic once looped
    # forever (vv_dasha with 1e308 days); now refused everywhere.
    lib.vv_dasha.argtypes = [D, I, I, D, D, D * 64]
    lib.vv_chara_dasha.argtypes = [D, D, D, I, D, D * 64]
    lib.vv_kalachakra_dasha.argtypes = [D, I, D, D * 64]
    birth = 2425120.0
    assert lib.vv_dasha(birth, 0, 1, 360, 2457713.0, out) == 0
    started = time.perf_counter()
    for days in (1e308, 1e-300, 5.0, math.nan, -365.25, 1000.0):
        assert lib.vv_dasha(birth, 0, 1, days, 2457713.0, out) == INVALID, days
        assert lib.vv_chara_dasha(birth, 28.6, 77.2, 1, days, out) == INVALID, days
        assert lib.vv_kalachakra_dasha(birth, 1, days, out) == INVALID, days
        assert lib.vv_mudda_dasha(birth, birth + 365.25 * 30, 1, days, out) == INVALID, days
    assert lib.vv_dasha(birth, 0, 1, 0, 1e300, out) == INVALID
    lib.vv_sudarshan.argtypes = [D, D, D, I, D, D * 64]
    assert lib.vv_sudarshan(birth, 28.6, 77.2, 1, birth + 365.25 * 40, out) == 0
    for jd in (3.39e87, math.inf, math.nan, birth - 1):
        assert lib.vv_sudarshan(birth, 28.6, 77.2, 1, jd, out) == INVALID, jd
    assert time.perf_counter() - started < 2

    # Orbit covariance for a perturbed orbit at a date far outside the loaded
    # planets: refused at once (it once integrated for minutes first).
    lib.vv_set_user_comet.argtypes = [I, D, D, D, D, D, D, D, I]
    lib.vv_set_orbit_covariance.argtypes = [I, I, I, D]
    lib.vv_orbit_covariance_at.argtypes = [I, D, D * 64]
    lib.vv_calc.argtypes = [D, I, I, I, D * 64]
    assert lib.vv_set_user_comet(3, 2460000.5, 0.9, 0.3, 12.0, 80.0, 40.0, 2459950.5, 1) == 0
    try:
        assert lib.vv_set_orbit_covariance(63, 2, 2, 0.01) == 0
        assert lib.vv_orbit_covariance_at(63, 2460100.5, out) == 0
        started = time.perf_counter()
        for tt in (180.0, 2287000.0, 3e6):
            assert lib.vv_orbit_covariance_at(63, tt, out) == INVALID, tt
            assert lib.vv_calc(tt, 63, 0, 0, out) == INVALID, tt          # the orbit itself
        assert time.perf_counter() - started < 0.05    # was 0.5 s each natively, ~60 s fuzzed
    finally:
        lib.vv_clear_orbit_covariance(63)
        lib.vv_clear_user_orbit(3)

    # Varga divisions that do not exist, including absurd ones (an int
    # overflow before the division was checked).
    lib.vv_varga.argtypes = [D, I, D * 64]
    assert lib.vv_varga(100.0, 9, out) == 0
    for division in (-1936946160, 0, 301, 2**31 - 1):
        assert lib.vv_varga(100.0, division, out) == INVALID, division

    # 4. Hostile doubles through a spread of entry points: every result is
    # a clean status (no crash, no hang), and VV_OK only with finite output.
    lib.vv_calc.argtypes = [D, I, I, I, D * 64]
    lib.vv_chart_ex.argtypes = [D, D, D, I, I, D * 64]
    lib.vv_panchang.argtypes = [D, I, D * 64]
    hostile = (math.nan, math.inf, -math.inf, 1e308, -1e308, 5e-324, -0.0, 1e17, -1e17)
    started = time.perf_counter()
    for x in hostile:
        checks = (
            (lib.vv_calc(x, 4, 2048, 0, out), 6),
            (lib.vv_chart_ex(x, 28.6, 77.2, 1, 1, out), 17),
            (lib.vv_chart_ex(2451545.0, x, 77.2, 1, 1, out), 17),
            (lib.vv_chart_ex(2451545.0, 28.6, x, 1, 1, out), 17),
            (lib.vv_panchang(x, 1, out), 12),
        )
        for status, size in checks:
            assert status in (0, -1, -2), (x, status)
            if status == 0:
                assert all(math.isfinite(v) for v in out[:size]), x
    assert time.perf_counter() - started < 5
    print('robustness: fuzz regressions and hostile inputs give clean errors')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
