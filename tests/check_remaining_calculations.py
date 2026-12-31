#!/usr/bin/env python3
"""Worked examples and boundary checks for four final engine calculations."""
import ctypes as ct
import math
import os
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
LAHIRI = 1
TRADITIONAL_SLOTS = (0, 1, 4, 2, 5, 3, 6, 10, 11)


def test_sphutas(lib):
    lib.vv_sphutas.argtypes = [D, D, D, I, I, I, P(D)]
    lib.vv_chart_ex.argtypes = [D, D, D, I, I, P(D)]
    lib.vv_upagrahas.argtypes = [D, D, D, I, P(D)]
    jd = 2451545.123
    chart, upagrahas, point = (D * 17)(), (D * 13)(), (D * 6)()
    for i in range(100):
        site = (jd + 120.72 * i, (i * 31) % 105 - 52, (i * 79) % 359 - 179, LAHIRI)
        assert lib.vv_upagrahas(*site, upagrahas) == 0
        for node in (0, 1):
            assert lib.vv_chart_ex(*site, node, chart) == 0
            rising, sun, moon, rahu = chart[0], chart[1], chart[3], chart[15]
            for convention, slot in enumerate((3, 0, 1, 2)):
                gulika = upagrahas[slot]
                expected = (rising + moon + gulika, rising + moon + gulika + sun,
                            rising + moon + gulika + sun + rahu, rising * 5 + gulika,
                            moon * 8 + gulika, gulika * 7 + sun)
                assert lib.vv_sphutas(*site, convention, node, point) == 0
                assert all(abs(actual - answer % 360) < 1e-9 for actual, answer in zip(point, expected))
    previous = point[:]
    assert lib.vv_sphutas(*site, 4, 0, point) == -1
    assert lib.vv_sphutas(*site, 0, -1, point) == -1
    assert list(point) == previous


def test_graha_arudhas(lib):
    lib.vv_graha_arudhas.argtypes = [D, I, I, I, I, P(D)]
    lib.vv_positions.argtypes = [D, I, I, P(D)]
    lib.vv_varga_ex.argtypes = [D, I, I, P(D)]
    lib.vv_julday.argtypes = [I, I, I, D, I, P(D)]
    rows, pos, varga, jd = (D * 9)(), (D * 36)(), (D * 2)(), D()
    assert lib.vv_julday(2000, 4, 9, 16.0, 1, ct.byref(jd)) == 0
    # P. V. R. Narasimha Rao, Vedic Astrology: An Integrated Approach, ex. 30.
    assert lib.vv_graha_arudhas(jd.value, LAHIRI, 0, 1, 0, rows) == 0
    assert list(rows) == [10, 5, 10, 3, 11, 2, 4, 6, 6]

    def project(start, owner):
        sign = (2 * owner - start) % 12
        return (sign + 9) % 12 if (sign - start) % 6 == 0 else sign

    ownership = ((4,), (3,), (0, 7), (2, 5), (8, 11), (1, 6), (9, 10), (10,), (7,))
    for i in range(120):
        time = 2440588.13 + i * 113.9
        node = i % 2
        assert lib.vv_positions(time, LAHIRI, node, pos) == 0
        for division, scheme in ((1, 0), (9, 0), (27, 1)):
            assert lib.vv_graha_arudhas(time, LAHIRI, node, division, scheme, rows) == 0
            signs = []
            for slot in TRADITIONAL_SLOTS:
                assert lib.vv_varga_ex(pos[3 * slot], division, scheme, varga) == 0
                signs.append(int(varga[0]) - 1)
            for got, start, owned in zip(rows, signs, ownership):
                occupancy = max(signs.count(s) for s in owned)
                valid = {project(start, s) + 1 for s in owned if signs.count(s) == occupancy}
                assert got in valid, (time, division, got, valid)
    sentinel = rows[:]
    assert lib.vv_graha_arudhas(jd.value, LAHIRI, 0, 0, 0, rows) == -1
    assert lib.vv_graha_arudhas(jd.value, LAHIRI, 0, 9, 99, rows) == -1
    assert rows[:] == sentinel


def test_kota(lib):
    lib.vv_kota_chakra.argtypes = [D, D, I, P(D)]
    lib.vv_next_crossing.argtypes = [I, D, I, I, D, D, P(D)]
    out, natal, transit = (D * 49)(), (D * 36)(), (D * 36)()
    lords = (4, 3, 2, 1, 0, 2, 3, 4, 5, 6, 6, 5)
    # Four ring memberships counted from the birth star, innermost first.
    rings = ({4, 11, 18, 25}, {3, 5, 10, 12, 17, 19, 24, 26},
             {2, 6, 9, 13, 16, 20, 23, 27}, {1, 7, 8, 14, 15, 21, 22, 28})
    inward = {1, 2, 3, 4, 8, 9, 10, 11, 15, 16, 17, 18, 22, 23, 24, 25}

    def nakshatra(lon):
        standard = int(lon / (40 / 3)) + 1
        if 276 + 40 / 60 <= lon < 280 + 53 / 60 + 20 / 3600:
            return 22
        return standard + (lon >= 280 + 53 / 60 + 20 / 3600)

    visited = set()
    for i in range(150):
        birth, moment = 2451545 + 1.092 * i, 2452545 + 18.27 * i
        assert lib.vv_positions(birth, LAHIRI, 0, natal) == 0
        assert lib.vv_positions(moment, LAHIRI, 0, transit) == 0
        assert lib.vv_kota_chakra(moment, birth, LAHIRI, out) == 0
        moon = natal[3]
        birth_star = nakshatra(moon)
        visited.add(birth_star)
        assert out[0] == birth_star
        assert out[1] == (0 if birth_star == 22 else int(moon * 108 / 360) % 4 + 1)
        assert out[2] == lords[int(moon // 30)]
        assert out[3] in (0, 1, 2, 3, 4, 5, 6, 101)
        for planet, slot in enumerate(TRADITIONAL_SLOTS):
            star = nakshatra(transit[3 * slot])
            offset = (star - birth_star) % 28 + 1
            retro = slot >= 10 or transit[3 * slot + 2] < 0
            expected_ring = next(r + 1 for r, positions in enumerate(rings) if offset in positions)
            path = 1 if (offset in inward) != retro else -1
            assert out[4 + 5 * planet:9 + 5 * planet] == [star, offset, expected_ring, path, retro]
    assert visited == set(range(1, 29))

    # Specific Pada lords and the separate Abhijit rule.
    event = (D * 2)()
    for longitude, star, pada, lord in ((2, 1, 1, 3), (41, 4, 1, 0), (62, 5, 3, 4),
                                         (198, 15, 4, 5), (278, 22, 0, 3)):
        assert lib.vv_next_crossing(1, longitude, 256, LAHIRI, 2451545, 2451585, event) == 0
        assert lib.vv_kota_chakra(event[0], event[0], LAHIRI, out) == 0
        assert [out[0], out[1], out[3]] == [star, pada, lord]
        assert out[9:13] == [star, 1, 4, 1]
    assert lib.vv_kota_chakra(moment, float('nan'), LAHIRI, out) == -1


def test_interpolated_apsides(lib):
    class Position(ct.Structure):
        _fields_ = (('longitude', D), ('latitude', D), ('distance', D))

    lib.vv_interpolated_lunar_apsis.argtypes = [D, I, P(D)]
    lib.vv_next_lunar_apsis.argtypes = [I, D, D, P(D), P(D)]
    lib.vv_position.argtypes = [D, I, P(Position)]
    out, event, distance, moon = (D * 3)(), D(), D(), Position()
    # SciPy PchipInterpolator applied to sampled DE440 lunar distance extrema.
    table = ((0, 2415100.0, 351.8565277037484, 4.94773188191754, 0.002390406502140331),
             (0, 2452875.168, 217.7611411535241, 1.39368170795159, 0.002464341597902055),
             (1, 2415100.0, 159.94107500287572, -4.98736747784788, 0.00271681814286253),
             (1, 2452875.168, 52.27962954719984, -0.18711521635485, 0.0027011371085230522))
    # Same SciPy PCHIP reference procedure with the split-coordinate pack.
    if os.environ.get('VV_EXPECT_PRECISE') == '1':
        table = ((0, 2415100.0, 351.85643428957303, 4.947731875502011, 0.00239040642272008),
                 (0, 2452875.168, 217.76088578309086, 1.3937035903999069, 0.0024643415851611536),
                 (1, 2415100.0, 159.94136518221887, -4.987369843249125, 0.0027168182349088235),
                 (1, 2452875.168, 52.27967232323119, -0.1871112687038516, 0.002701137151377159))
    for apogee, jd, lon, lat, au in table:
        assert lib.vv_interpolated_lunar_apsis(jd, apogee, out) == 0
        assert abs((out[0] - lon + 180) % 360 - 180) < 2e-6
        assert abs(out[1] - lat) < 2e-6
        assert abs(out[2] - au) < 1e-10
    for apogee in (0, 1):
        for i in range(30):
            jd = 2451545.0 + 279.73 * i
            assert lib.vv_next_lunar_apsis(apogee, jd, jd + 35, ct.byref(event), ct.byref(distance)) == 0
            assert lib.vv_position(event.value, 1, ct.byref(moon)) == 0
            assert lib.vv_interpolated_lunar_apsis(event.value, apogee, out) == 0
            assert abs((out[0] - moon.longitude + 180) % 360 - 180) < 3e-6
            assert abs(out[1] - moon.latitude) < 3e-6
            assert abs(out[2] - distance.value) < 1e-10
    lib.vv_data_range.argtypes = [P(D), P(D)]
    lo, hi = D(), D()
    assert lib.vv_data_range(ct.byref(lo), ct.byref(hi)) == 0
    for apogee in (0, 1):
        for jd in (lo.value + 60, hi.value - 60):
            assert lib.vv_interpolated_lunar_apsis(jd, apogee, out) == 0
        for jd in (lo.value + 3, hi.value - 3):
            assert lib.vv_interpolated_lunar_apsis(jd, apogee, out) == -2
    assert lib.vv_interpolated_lunar_apsis(2451545.0, 2, out) == -1
    assert lib.vv_interpolated_lunar_apsis(math.nan, 1, out) == -1


if __name__ == '__main__':
    engine = ct.CDLL(sys.argv[1])
    test_sphutas(engine)
    test_graha_arudhas(engine)
    test_kota(engine)
    test_interpolated_apsides(engine)
    print('Sphutas, graha arudhas, Kota Chakra and interpolated lunar apsides passed')
