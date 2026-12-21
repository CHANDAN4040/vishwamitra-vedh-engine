#!/usr/bin/env python3
"""Narayana dasha (vv_narayana_dasha, vv_narayana_antardasha) and Kalachakra
dasha (vv_kalachakra_dasha, vv_kalachakra_antardasha).

Worked examples from P. V. R. Narasimha Rao, "Vedic Astrology: An
Integrated Approach": Narayana dasha Example 66 and Exercise 27 (ch. 18),
Kalachakra dasha Example 95, Exercise 34 and Example 97 (ch. 24); and
Jagannatha Hora's Narayana dashas for 7 Dec 1996, 10:34 IST, Chennai, as
recorded in PyJHora's tests. All Lahiri. No network or third-party modules.
"""
import ctypes as ct
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
LAHIRI = 1


def ut(lib, y, m, d, hours, tz):
    jd = D()
    assert lib.vv_julday(y, m, d, 0.0, 1, ct.byref(jd)) == 0
    return jd.value + (hours - tz) / 24


def narayana(lib):
    lib.vv_narayana_dasha.argtypes = [D, D, D, I, D, P(D)]
    lib.vv_narayana_antardasha.argtypes = [D, D, D, I, I, P(D)]
    cases = [  # birth, site, (sign 0-11, years) for the dashas the book lists
        ((1912, 8, 8, 19 + 38 / 60, 5.5), (13.0, 77 + 35 / 60),
         [(4, 1), (9, 8), (2, 2), (7, 9), (0, 4), (5, 1), (10, 9), (3, 3), (8, 11), (1, 3),
          (6, 10), (11, 4), (4, 11), (9, 4), (2, 10), (7, 3), (0, 8), (5, 11), (10, 3), (3, 9)]),
        ((1960, 11, 25, 22 / 60, -5.0), (38 + 54 / 60, -77 - 2 / 60),
         [(10, 2), (5, 11), (0, 2), (7, 3), (2, 4), (9, 1), (4, 9), (11, 3), (6, 2), (1, 7),
          (8, 12), (3, 5), (10, 10), (5, 1), (0, 10), (7, 9), (2, 8), (9, 11), (4, 3), (11, 9)]),
        ((1996, 12, 7, 10 + 34 / 60, 5.5), (13.0878, 80.2785),
         [(3, 9), (2, 6), (1, 5), (0, 4), (11, 3), (10, 11), (9, 10), (8, 12), (7, 4), (6, 12),
          (5, 9), (4, 9), (3, 3), (2, 6), (1, 7), (0, 8), (11, 9)]),
    ]
    out = (D * 72)()
    for birth, site, expected in cases:
        jd = ut(lib, *birth)
        assert lib.vv_narayana_dasha(jd, *site, LAHIRI, 0, out) == 0
        got = [(int(out[3 * i]) - 1, round((out[3 * i + 2] - out[3 * i + 1]) / 365.25))
               for i in range(24) if out[3 * i] == out[3 * i]]
        assert got[:len(expected)] == expected, (birth, got)
        assert out[1] == jd
    # Antardashas of the 1996 chart (PVR 18.3), as PyJHora's PVR-book rules
    # give them: Karka from Tula forward, Vrishabha from Meena backward,
    # Mesha from Tula forward.
    ad = (D * 12)()
    for sign, start, step in ((4, 7, 1), (2, 12, -1), (1, 7, 1)):
        assert lib.vv_narayana_antardasha(jd, *cases[2][1], LAHIRI, sign, ad) == 0
        assert [int(x) for x in ad] == [(start - 1 + step * k) % 12 + 1 for k in range(12)]
    print('Narayana dasha: 2 book examples and Jagannatha Hora')


def kalachakra(lib):
    lib.vv_next_crossing.argtypes = [I, D, I, I, D, D, P(D)]
    lib.vv_kalachakra_dasha.argtypes = [D, I, D, P(D)]
    lib.vv_kalachakra_antardasha.argtypes = [D, I, D, I, P(D)]

    def moon_at(lon):  # a moment with the sidereal Moon at lon
        o = (D * 2)()
        assert lib.vv_next_crossing(1, lon, 256, LAHIRI, 2451545.0, 2451585.0, o) == 0
        return o[0]

    cases = [  # Moon, then (sign 0-11, years); the first is the balance at birth
        (45 + 50 / 60, [(7, 4.75), (6, 16), (5, 9), (4, 5), (3, 21), (2, 9), (1, 16), (0, 7), (8, 10)]),
        (93.0, [(11, 8.6), (7, 7), (6, 16), (5, 9), (3, 21), (4, 5), (2, 9), (1, 16), (0, 7)]),
        (305 + 50 / 60, [(2, 2), (1, 16), (0, 7), (8, 10), (9, 4), (10, 4), (11, 10), (0, 7),
                         (1, 16), (2, 9)]),
    ]
    out = (D * 90)()
    for moon, expected in cases:
        jd = moon_at(moon)
        assert lib.vv_kalachakra_dasha(jd, LAHIRI, 0, out) == 0
        got = [(int(out[0]) - 1, round((out[2] - jd) / 365.25, 2))]
        got += [(int(out[3 * i]) - 1, round((out[3 * i + 2] - out[3 * i + 1]) / 365.25, 2))
                for i in range(1, len(expected))]
        assert got == [(s, float(y)) for s, y in expected], (moon, got)
        for i in range(29):
            assert out[3 * i + 2] == out[3 * i + 4]
    # Example 97: the antardashas of the 4th dasha (Simha, 5 years), each a
    # share of 86 years.
    jd = moon_at(45 + 50 / 60)
    ad = (D * 27)()
    assert lib.vv_kalachakra_antardasha(jd, LAHIRI, 0, 3, ad) == 0
    signs = [4, 3, 2, 1, 0, 8, 9, 10, 11]
    years = [5, 21, 9, 16, 7, 10, 4, 4, 10]
    for i in range(9):
        assert int(ad[3 * i]) - 1 == signs[i]
        assert abs((ad[3 * i + 2] - ad[3 * i + 1]) / 365.25 - years[i] / 86 * 5) < 1e-9
    assert lib.vv_kalachakra_dasha(jd, LAHIRI, 0, out) == 0
    assert abs(ad[1] - out[10]) < 1e-6 and abs(ad[26] - out[11]) < 1e-6
    print('Kalachakra dasha: 3 book examples and the antardashas of Example 97')


def additional_sign_dashas(lib):
    """BPHS 46.174–184: seeds, grouped sign orders and major-period arithmetic."""
    lib.vv_rashi_dasha.argtypes = [D, D, D, I, I, D, P(D)]
    lib.vv_chara_dasha.argtypes = [D, D, D, I, D, P(D)]
    lib.vv_chara_karakas.argtypes = [D, I, I, P(D)]
    lib.vv_chart_ex.argtypes = [D, D, D, I, I, P(D)]
    lib.vv_positions.argtypes = [D, I, I, P(D)]
    chara, periods, chart, karakas, positions = (D * 72)(), (D * 36)(), (D * 17)(), (D * 10)(), (D * 36)()
    directions = [set() for _ in range(5)]
    for i in range(120):
        jd = 2415021.0 + 419.31 * i
        lat, lon = (i * 23) % 119 - 59, (i * 41) % 359 - 179
        site = (jd, lat, lon, LAHIRI)
        assert lib.vv_chart_ex(*site, 0, chart) == 0
        assert lib.vv_chara_dasha(*site, 360, chara) == 0
        assert lib.vv_chara_karakas(jd, LAHIRI, 7, karakas) == 0
        assert lib.vv_positions(jd, LAHIRI, 0, positions) == 0
        asc = int(chart[0] % 360 // 30)
        ak = int(positions[3 * int(karakas[0])] % 360 // 30)
        chara_years = {int(s) - 1: round((end - start) / 360)
                       for s, start, end in zip(chara[:36:3], chara[1:36:3], chara[2:36:3])}
        for system in range(5):
            year = 365.25 if i % 2 else 360
            assert lib.vv_rashi_dasha(*site, system, 0 if i % 2 else year, periods) == 0
            order = [int(s) - 1 for s in periods[::3]]
            assert sorted(order) == list(range(12))
            assert periods[1] == jd and periods[4::3] == periods[2:-1:3]
            fixed = {s: 7 + (s % 3) for s in range(12)}
            for s, start, end in zip(order, periods[1::3], periods[2::3]):
                length = {0: (chara_years[s] + fixed[s]) / 2, 3: fixed[s]}.get(system, chara_years[s])
                assert abs((end - start) / year - length) < 1e-10

            if system == 0:
                seed = order[0]
                assert seed in (asc, (asc + 6) % 12)
            elif system in (1, 3):
                seed = asc_or_seventh
            elif system == 2:
                seed = ak
            else:
                seed = order[0]
                assert seed in (asc, (asc + 4) % 12, (asc + 8) % 12)

            if system == 0:
                asc_or_seventh = seed
            step = 1 if seed % 2 == 0 else -1
            directions[system].add(step)
            zodiac = [(seed + step * k) % 12 for k in range(12)]
            if system in (0, 4):
                assert order == zodiac
            elif system == 3:
                assert order == zodiac[::3] + zodiac[1::3] + zodiac[2::3]
                assert (periods[-1] - jd) / year == 96
            else:
                for group in range(3):
                    assert set(order[4 * group:4 * group + 4]) == set(zodiac[group::3])

    assert all(d == {-1, 1} for d in directions)
    untouched = (D * 36)(*([123] * 36))
    for birth, mode, system, year in ((jd, LAHIRI, -1, 0), (jd, LAHIRI, 5, 0),
                                      (jd, -1, 0, 0), (float('nan'), LAHIRI, 0, 0),
                                      (jd, LAHIRI, 3, 299)):
        assert lib.vv_rashi_dasha(birth, lat, lon, mode, system, year, untouched) == -1
        assert list(untouched) == [123] * 36
    assert lib.vv_rashi_dasha(jd, lat, lon, LAHIRI, 2, 360, None) == -1
    print('BPHS sign dashas: five systems across 120 charts and both signs of direction')


def main(path):
    lib = ct.CDLL(path)
    lib.vv_julday.argtypes = [I, I, I, D, I, P(D)]
    narayana(lib)
    kalachakra(lib)
    additional_sign_dashas(lib)


if __name__ == '__main__':
    main(sys.argv[1])
