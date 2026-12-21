"""Verify natal house conversion against a published chart and engine inputs."""

import ctypes as ct
import random
import sys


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

    print('Lal Kitab: published Aquarius example, all sign pairs, 144 natal charts with both node modes')


if __name__ == '__main__':
    main(sys.argv[1])
