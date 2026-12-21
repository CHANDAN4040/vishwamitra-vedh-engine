"""Check natal houses, the Varshphal table, and the 35-year graha cycle."""

import ctypes as ct
import random
import sys
import zlib


def check_cycle(lib):
    d, i, p = ct.c_double, ct.c_int, ct.POINTER
    lib.vv_lal_kitab_cycle.argtypes = [i, i, p(d)]

    # Rupchand Joshi, Lal Kitab (1952), printed pages 38–40.
    jupiter, sun, moon, venus, mars, mercury, saturn, rahu, ketu = (5, 0, 1, 3, 4, 2, 6, 101, 102)
    expected_order = (jupiter, sun, moon, venus, mars, mercury, saturn, rahu, ketu)
    expected_lengths = (72, 24, 12, 36, 72, 24, 72, 72, 36)
    expected_intermediaries = (
        (ketu, jupiter, sun), (sun, moon, mars), (jupiter, sun, moon),
        (mars, venus, mercury), (mars, saturn, venus), (moon, mars, jupiter),
        (rahu, mercury, saturn), (mars, ketu, rahu), (saturn, rahu, ketu),
    )
    timeline = []
    starts = []
    for graha, months, intermediaries in zip(expected_order, expected_lengths, expected_intermediaries):
        starts.append(len(timeline))
        third = months // 3
        for offset, intermediary in enumerate(intermediaries):
            timeline.extend(
                (graha, intermediary, offset * third + month, months, month, third)
                for month in range(third)
            )
    assert len(timeline) == 420

    out = (d * 6)()
    for first, start in zip(expected_order, starts):
        for elapsed in (*range(841), 2**31 - 1):
            assert lib.vv_lal_kitab_cycle(first, elapsed, out) == 0
            assert tuple(out) == timeline[(start + elapsed) % 420]

    out = (d * 6)(*([42] * 6))
    for graha, elapsed in ((-1, 0), (7, 0), (sun, -1)):
        assert lib.vv_lal_kitab_cycle(graha, elapsed, out) == -1
        assert tuple(out) == (42,) * 6
    assert lib.vv_lal_kitab_cycle(sun, 0, None) == -1


def check_varshphal(lib):
    d, i, p = ct.c_double, ct.c_int, ct.POINTER
    lib.vv_lal_kitab_varshphal_house.argtypes = [i, i, p(i)]
    lib.vv_lal_kitab_varshphal.argtypes = [d, d, d, i, i, i, p(d)]
    lib.vv_lal_kitab_varshphal_month.argtypes = [i, i, i, p(i)]
    lib.vv_lal_kitab_rotate_house.argtypes = [i, i, i, p(i)]

    def scalar(function, *args):
        result = i()
        assert function(*args, ct.byref(result)) == 0
        return result.value

    year_house = lib.vv_lal_kitab_varshphal_house
    table = [
        [scalar(year_house, year, house) for house in range(1, 13)]
        for year in range(1, 121)
    ]
    # Read from the printed table, pp. 222–225 of the Pancholi transcription,
    # with the eleven cells that break its structure corrected.
    assert table[0] == [1, 9, 10, 3, 5, 2, 11, 7, 6, 12, 4, 8]
    # Years 81–84 as in independent copies of the table (e.g. R. N.
    # Bhandari's Varshphal chart and the Astrostudents chart).
    assert table[80] == [12, 1, 7, 5, 11, 10, 9, 4, 8, 3, 2, 6]
    assert table[81] == [10, 12, 2, 7, 5, 3, 4, 9, 6, 8, 11, 1]
    assert table[82] == [8, 6, 12, 10, 3, 5, 11, 1, 9, 2, 4, 7]
    assert table[83][:9] == [6, 7, 8, 12, 10, 9, 3, 5, 4]
    assert table[50][4:6] == [8, 3] and table[51][4:6] == [11, 7]
    assert table[116][4] == 6 and table[119][0] == 6
    houses = set(range(1, 13))
    for year, row in enumerate(table):
        assert set(row) == houses, year + 1
        assert row[0] == table[year % 12][0], year + 1
    for start in range(0, 120, 12):
        for column in range(12):
            assert {table[start + k][column] for k in range(12)} == houses
    assert zlib.crc32(bytes(house for row in table for house in row)) == 0xF557EABE

    for node in (0, 1):
        birth = (2451545, 28.6, 77.2, 1, node)
        natal, annual = (d * 9)(), (d * 9)()
        assert lib.vv_lal_kitab_chart(*birth, natal) == 0
        for year, row in enumerate(table, 1):
            assert lib.vv_lal_kitab_varshphal(*birth, year, annual) == 0
            assert list(annual) == [row[int(house) - 1] for house in natal]

    # Printed pp. 218–221: Mars in an empty natal fourth house follows
    # the annual Sun's eighth month. The worked monthly chart sends the
    # annual Sun at house 12 to house 5 and Ketu at house 1 to house 6.
    month = lib.vv_lal_kitab_varshphal_month
    assert scalar(month, 4, 0, 8) == 8
    assert scalar(month, 2, 1, 8) == 2
    rotate = lib.vv_lal_kitab_rotate_house
    assert scalar(rotate, 12, 12, 5) == 5
    assert scalar(rotate, 1, 12, 5) == 6
    for anchor in range(1, 13):
        for target in range(1, 13):
            result = [scalar(rotate, h, anchor, target) for h in range(1, 13)]
            assert set(result) == set(range(1, 13))
            assert result[anchor - 1] == target

    sentinel = i(42)
    for function, args in (
        (year_house, (0, 1)), (year_house, (121, 1)), (year_house, (1, 13)),
        (month, (1, 2, 3)), (month, (1, 1, 13)), (rotate, (1, 0, 1)),
    ):
        assert function(*args, ct.byref(sentinel)) == -1
        assert sentinel.value == 42
    annual = (d * 9)(*([42] * 9))
    assert lib.vv_lal_kitab_varshphal(*birth, 121, annual) == -1
    assert lib.vv_lal_kitab_varshphal(1e6, *birth[1:], 1, annual) == -1
    assert list(annual) == [42] * 9


def main(library):
    lib = ct.CDLL(library)
    d, i, p = ct.c_double, ct.c_int, ct.POINTER
    lib.vv_lal_kitab_house.argtypes = [i, i, p(i)]
    args = [d, d, d, i, i, p(d)]
    lib.vv_lal_kitab_chart.argtypes = args
    lib.vv_chart_ex.argtypes = args

    def house(lagna, sign):
        out = i()
        assert lib.vv_lal_kitab_house(lagna, sign, ct.byref(out)) == 0
        return out.value

    # Vashisth and Goswami, Lal Kitab, Volume 1, Example C-II (Aquarius
    # rising). The example gives each graha’s numbered house; these are
    # the corresponding signs under the printed Aquarius mapping.
    # https://www.everand.com/book/616801664/Lal-Kitab
    signs = [6, 12, 5, 7, 5, 7, 1, 11, 5]
    assert [house(11, sign) for sign in signs] == [8, 2, 7, 9, 7, 9, 3, 1, 7]

    all_signs = list(range(1, 13))
    for lagna in all_signs:
        ordered = all_signs[lagna - 1:] + all_signs[:lagna - 1]
        assert [house(lagna, sign) for sign in ordered] == all_signs

    out = i(42)
    for lagna, sign in ((0, 1), (13, 1), (1, 0), (1, 13)):
        assert lib.vv_lal_kitab_house(lagna, sign, ct.byref(out)) == -1
        assert out.value == 42
    assert lib.vv_lal_kitab_house(1, 1, None) == -1

    rng = random.Random(5941)
    mode_choices = (1, 2, 3)  # Lahiri, Krishnamurti, Raman
    seen_lagnas = set()
    for n in range(144):
        jd = rng.uniform(2300000, 2650000)
        lat = rng.uniform(-80, 80)
        lon = rng.uniform(-180, 180)
        mode = mode_choices[n % len(mode_choices)]
        for node in (0, 1):
            raw, houses = (d * 17)(), (d * 9)()
            assert lib.vv_chart_ex(jd, lat, lon, mode, node, raw) == 0
            assert lib.vv_lal_kitab_chart(jd, lat, lon, mode, node, houses) == 0
            lagna = int(raw[0] // 30)
            seen_lagnas.add(lagna)
            ordered = all_signs[lagna:] + all_signs[:lagna]
            longitude = list(raw[1::2]) + [(raw[15] + 180) % 360]
            expected = [1 + ordered.index(1 + int(angle // 30)) for angle in longitude]
            assert list(houses) == expected
    assert len(seen_lagnas) == 12

    sentinel = (d * 9)(*([42] * 9))
    for inputs in (
        (float('nan'), 28.6, 77.2, 1, 0),
        (2451545, 91, 77.2, 1, 0),
        (2451545, 28.6, 181, 1, 0),
        (2451545, 28.6, 77.2, -1, 0),
        (2451545, 28.6, 77.2, 1, 2),
        (1000000, 28.6, 77.2, 1, 0),
    ):
        assert lib.vv_lal_kitab_chart(*inputs, sentinel) == -1
        assert list(sentinel) == [42] * 9
    assert lib.vv_lal_kitab_chart(2451545, 28.6, 77.2, 1, 0, None) == -1

    check_cycle(lib)
    check_varshphal(lib)

    print('Lal Kitab: published Aquarius example, all sign pairs, 144 natal charts with both node modes')


if __name__ == '__main__':
    main(sys.argv[1])
