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
    lib.vv_uncertainty.argtypes = [D, I, D * 4]
    lib.vv_set_delta_t.argtypes = [D]
    lib.vv_load_eop_memory.argtypes = [ct.c_char_p, ct.c_size_t]
    out, flags = (D * 6)(), I()

    def budget(year, body=1):
        assert lib.vv_uncertainty_ex(jd_of(year), body, out, ct.byref(flags)) == 0, year
        return list(out), flags.value

    lib.vv_delta_t.argtypes = [D, ct.POINTER(D)]

    def dt(mjd):
        seconds = D()
        assert lib.vv_delta_t(2400000.5 + mjd, ct.byref(seconds)) == 0
        return seconds.value

    # USNO finals2000A.daily, UT1-UTC and published errors at the I/P boundary.
    for mjd, value, sigma, flag in [
            (61406, 69.3097311, 0.0000111, OBSERVED),
            (61406.5, 69.31037845, 0.00004365, PREDICTED),
            (61407, 69.3110258, 0.0000762, PREDICTED),
            (61588, 69.26, 0.408, PREDICTED)]:
        assert abs(dt(mjd) - value) < 1e-8
        assert lib.vv_uncertainty_ex(2400000.5 + mjd, 1, out, ct.byref(flags)) == 0
        assert flags.value == flag and abs(out[2] - sigma) < 1e-8
    for edge in (50814, 51179, 61317, 61406, 61497, 63871, 69807):
        assert abs(dt(edge - 0.00001) - dt(edge + 0.00001)) < 0.001
    try:
        assert lib.vv_set_delta_t_model(0) == 0 and 75.69 < dt(61407) < 75.70
        assert lib.vv_set_thread_delta_t_model(2) == 0
        assert abs(dt(61407) - 69.3110258) < 1e-8
        assert lib.vv_set_delta_t(60) == 0 and dt(61407) == 60
    finally:
        lib.vv_set_delta_t(math.nan)
        lib.vv_set_thread_delta_t_model(-1)
        lib.vv_set_delta_t_model(2)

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
        assert 0 < got[0] < 0.1 and 0 < got[1] < 0.1 and f == OBSERVED, (body, got)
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
    # The UT1 status column and formal UT1 error must both survive loading.
    line = ' ' * 7 + '57419.00 I -0.003225 0.000031  0.299494 0.000025  I 0.0262864 0.0000042  1.3154'
    predicted = line[:7] + '57420.00' + line[15:57] + 'P' + line[58:68] + ' 0.0127659' + line[78:]
    no_error = line[:7] + '57421.00' + line[15:68] + ' ' * 10 + line[78:]
    text = '\n'.join((line, predicted, no_error)).encode()
    assert lib.vv_load_eop_memory(text, len(text)) == 0
    try:
        legacy = (D * 4)()
        for jd, source, error in (
                (2457419.5, OBSERVED, 0.0000042),
                (2457420.0, PREDICTED, (0.0000042 + 0.0127659) / 2),
                (2457420.5, PREDICTED, 0.0127659),
                (2457421.0, PREDICTED, math.nan),
                (2457421.5, OBSERVED, math.nan)):
            assert lib.vv_uncertainty_ex(jd, 1, out, ct.byref(flags)) == 0
            assert flags.value == source
            assert lib.vv_uncertainty(jd, 1, legacy) == 0
            if math.isnan(error):
                assert math.isnan(out[2]) and math.isnan(legacy[1])
            else:
                assert out[2] == legacy[1] == error and out[3] > 0
    finally:
        lib.vv_unload_eop()
    assert lib.vv_uncertainty_ex(math.nan, 1, out, None) == -1
    print('uncertainty: Delta T sigma as published (1600-1950, 2500); flags; derived terms')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
