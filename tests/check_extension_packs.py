"""Check that generated DE441 packs join the bundled DE440 coverage."""
import ctypes as ct
import math
import os
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER


def main(library, core, *extensions):
    lib = ct.CDLL(library)
    lib.vv_load_data.argtypes = [ct.c_char_p]
    lib.vv_add_data.argtypes = [ct.c_char_p]
    lib.vv_julday.argtypes = [I, I, I, D, I, P(D)]
    lib.vv_data_range.argtypes = [P(D), P(D)]
    lib.vv_position.argtypes = [D, I, P(D)]

    assert lib.vv_load_data(os.fsencode(core)) == 0, core
    for pack in extensions:
        assert lib.vv_add_data(os.fsencode(pack)) == 0, pack

    first, last = D(), D()
    assert lib.vv_data_range(ct.byref(first), ct.byref(last)) == 0
    years = (-13199, 17189) if len(extensions) > 2 else (1549, 2650)
    for year, month, day in ((years[0], 7, 1), (1549, 12, 31), (1550, 1, 2),
                             (2649, 12, 30), (2650, 1, 2), (years[1], 7, 1)):
        jd = D()
        assert lib.vv_julday(year, month, day, 12, 1, ct.byref(jd)) == 0
        assert first.value < jd.value < last.value, (year, first.value, last.value)
        for body in range(10):
            position = (D * 3)()
            assert lib.vv_position(jd, body, position) == 0, (year, month, day, body)
            assert all(map(math.isfinite, position)) and position[2] > 0, (year, body)
    print(f'DE440 and {len(extensions)} DE441 packs loaded, with contiguous Moon coverage.')


if __name__ == '__main__':
    main(*sys.argv[1:])
