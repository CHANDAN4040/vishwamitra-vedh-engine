"""Precision modes: VV_FLG_IAU2000A against ERFA's IAU 2006/2000A nutation,
VV_FLG_STRICT against the fallback theories, and the model bits that
vv_calc_ex reports (Delta T source, nutation model, fallback, long-term
precession). Reference values from pyerfa 2.0.1.5 erfa.nut06a; no
third-party modules at test time."""
import ctypes as ct
import math
import os
import sys

D, I = ct.c_double, ct.c_int
ECL_NUT, IAU2000A, STRICT, ICRF, XYZ, TRUEPOS = 128, 8192, 16384, 4096, 16, 32
J2000 = 4
DELTA_T, DELTA_T_SET, NUT_2000B, FALLBACK, LONG_TERM = 1, 2, 4, 8, 16
OK, INVALID = 0, -1
# TT Julian day: IAU 2006/2000A nutation in longitude (degrees), erfa.nut06a.
NUT06A = {2305447.5: 0.004195102039953687, 2451545.0: -0.0038700007985607615,
          2460545.25: -0.0004306581997780934, 2670000.5: -0.0042339447233337435}


def main(path):
    lib = ct.CDLL(path)
    lib.vv_load_data.argtypes = [ct.c_char_p]
    lib.vv_calc.argtypes = [D, I, I, I, D * 6]
    lib.vv_calc_ex.argtypes = [D, I, I, I, D * 6, ct.POINTER(I)]
    lib.vv_set_delta_t.argtypes = [D]
    lib.vv_load_eop_memory.argtypes = [ct.c_char_p, ct.c_size_t]
    pack = os.environ['VISHWAMITRA_VEDH_DATA'].encode()
    assert lib.vv_load_data(pack) == OK
    out, other, models = (D * 6)(), (D * 6)(), I()

    def ex(jd, body, flags):
        status = lib.vv_calc_ex(jd, body, flags, 0, out, ct.byref(models))
        return status, models.value

    # Full nutation: true minus mean longitude is exactly the nutation in
    # longitude (a rotation about the ecliptic pole of date).
    assert lib.vv_set_delta_t(0.0) == OK
    try:
        worst = 0
        for jd, dpsi in NUT06A.items():
            for body in (0, 1, 5):
                assert lib.vv_calc(jd, body, 0, 0, other) == OK
                assert ex(jd, body, ECL_NUT | IAU2000A) == (OK, DELTA_T_SET)
                worst = max(worst, abs(math.remainder(out[0] - other[0] - dpsi, 360)))
                # 2000B: flagged, and within 0.03" of the full series.
                assert ex(jd, body, ECL_NUT) == (OK, DELTA_T_SET | NUT_2000B)
                assert abs(math.remainder(out[0] - other[0] - dpsi, 360)) < 0.03 / 3600
                # IAU2000A alone changes nothing (no nutation asked for).
                assert ex(jd, body, IAU2000A) == (OK, DELTA_T_SET)
                assert list(out) == list(other)
                # A fixed J2000 frame never applies nutation of date.
                assert lib.vv_calc(jd, body, J2000, 0, other) == OK
                assert ex(jd, body, J2000 | ECL_NUT) == (OK, DELTA_T_SET)
                assert list(out) == list(other)
        assert worst < 1e-12, worst
    finally:
        lib.vv_set_delta_t(math.nan)

    # Delta T source: the model, then an IERS table for the date.
    jd = 2457419.75
    assert ex(jd, 4, 0) == (OK, DELTA_T)
    line = ' ' * 7 + '57419.00 I -0.003225 0.000031  0.299494 0.000025  I 0.0262864 0.0000042  1.3154'
    text = (line + '\n' + line.replace('57419.00', '57420.00') + '\n').encode()
    assert lib.vv_load_eop_memory(text, len(text)) == OK
    try:
        assert ex(jd, 4, 0) == (OK, 0)
        assert ex(jd + 10, 4, 0) == (OK, DELTA_T)
    finally:
        lib.vv_unload_eop()

    # No silent fallback: without data the call fails unless the fallback is
    # switched on, and then each result says so; STRICT refuses it per call.
    lib.vv_unload_data()
    lib.vv_position.argtypes = [D, I, D * 3]
    try:
        assert lib.vv_set_fallback(0) == OK
        assert ex(2451545.0, 1, 0)[0] == INVALID
        assert lib.vv_set_fallback(1) == OK
        lib.vv_fallback_used()
        # vv_calc serves the Moon (and its nodes) from the fallback; the
        # planets need the pack and fail.
        assert ex(2451545.0, 1, 0) == (OK, DELTA_T | FALLBACK)
        assert ex(2451545.0, 4, 0)[0] == INVALID
        assert ex(2451545.0, 1, STRICT)[0] == INVALID
        assert ex(2451545.0, 1, 0) == (OK, DELTA_T | FALLBACK)    # STRICT was per call
        status, bits = ex(2451545.0 - 1000 * 365.25, 1, 0)       # year 1000
        assert status == OK and bits == DELTA_T | FALLBACK | LONG_TERM, bits
        # Other APIs: the thread's record of fallback use, cleared on reading.
        assert lib.vv_fallback_used() == 1 and lib.vv_fallback_used() == 0
        assert lib.vv_position(2451545.0, 4, (D * 3)()) == OK
        assert lib.vv_fallback_used() == 1 and lib.vv_fallback_used() == 0
    finally:
        lib.vv_set_fallback(0)
        assert lib.vv_load_data(pack) == OK
    assert ex(2451545.0, 1, STRICT) == (OK, DELTA_T)
    assert lib.vv_fallback_used() == 0
    assert lib.vv_calc_ex(2451545.0, 4, 0, 0, out, None) == OK
    print(f'precision modes: IAU 2006/2000A nutation within {worst * 3.6e9:.1e} uas of ERFA')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
