"""Check vv_uncertainty_ex: the Delta T standard errors against the
published tables (Morrison and Stephenson 2004 as tabulated by Espenak and
Meeus, and Huber's prediction error, whose own table gives 612 s for 2500),
the measured terms, the flags and invalid input. No network or third-party
modules."""
import ctypes as ct
import math
import os
import sys

D, I = ct.c_double, ct.c_int
OBSERVED, FIXED, PREDICTED, NO_DATA, NOT_CHARACTERISED = 1, 2, 4, 8, 16


def jd_of(year):
    return 2451545.0 + (year - 2000) * 365.25


def main(path):
    lib = ct.CDLL(path)
    lib.vv_load_data.argtypes = [ct.c_char_p]
    pack = os.environ.get('VISHWAMITRA_VEDH_DATA')
    if pack:
        assert lib.vv_load_data(pack.encode()) == 0
    lib.vv_uncertainty_ex.argtypes = [D, I, D * 6, ct.POINTER(I)]
    lib.vv_set_delta_t.argtypes = [D]
    lib.vv_load_eop_memory.argtypes = [ct.c_char_p, ct.c_size_t]
    out, flags = (D * 6)(), I()

    def budget(year, body=1):
        assert lib.vv_uncertainty_ex(jd_of(year), body, out, ct.byref(flags)) == 0, year
        return list(out), flags.value

    # Published standard errors of Delta T (seconds).
    for year, sigma in ((1600, 20), (1700, 5), (1750, 2), (1800, 1), (1900, 0.1),
                        (1950, 0.1), (2500, 612)):
        got, f = budget(year)
        assert abs(got[2] - sigma) < 0.5 if year == 2500 else abs(got[2] - sigma) < 1e-9, (
            year, got[2])
        assert bool(f & PREDICTED) == (year >= 2005), (year, f)
    # The derived terms: the body's motion and Earth's rotation over sigma.
    got, _ = budget(1700)
    assert abs(got[4] - 5 * 15.041067) < 1e-9
    assert 2 < got[3] < 3.5              # the Moon moves about 0.55" a second
    assert abs(got[5] - (max(got[0], got[1]) + got[3])) < 1e-12
    sun, _ = budget(1700, 0)
    assert sun[3] < got[3] / 10          # the Sun moves 13 times slower
    # Measured terms are small and finite for the Sun to Pluto.
    for body in range(10):
        got, f = budget(2000, body)
        assert 0 < got[0] < 0.1 and 0 < got[1] < 0.1 and f == 0, (body, got)
    # Bodies without a measured limit: NaN and flagged.
    got, f = budget(2000, 10)
    assert f & NOT_CHARACTERISED and math.isnan(got[0]) and math.isnan(got[5])
    # Delta T fixed by the caller: its error is unknown.
    lib.vv_set_delta_t(69.0)
    try:
        got, f = budget(1800)
        assert f & FIXED and math.isnan(got[2]) and math.isnan(got[5])
    finally:
        lib.vv_set_delta_t(math.nan)
    # An IERS table for the date: Delta T observed.
    line = ' ' * 7 + '57419.00 I -0.003225 0.000031  0.299494 0.000025  I 0.0262864 0.0000042  1.3154'
    text = (line + '\n' + line.replace('57419.00', '57420.00') + '\n').encode()
    assert lib.vv_load_eop_memory(text, len(text)) == 0
    try:
        assert lib.vv_uncertainty_ex(2457419.75, 1, out, ct.byref(flags)) == 0
        assert flags.value & OBSERVED and out[2] == 0 and out[3] == 0
    finally:
        lib.vv_unload_eop()
    assert lib.vv_uncertainty_ex(math.nan, 1, out, None) == -1
    print('uncertainty: Delta T sigma as published (1600-1950, 2500); flags; derived terms')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
