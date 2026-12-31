"""Check the IAU 2006/2000A Earth orientation functions against ERFA
reference values (tests/earth_cases.json, tools/generate_earth_reference.py),
the IERS table interpolation (four-point Lagrange, dX/dY columns, leap
second, ends and gaps), the UTC convenience matrix and invalid input.
No network or third-party modules."""
import ctypes as ct
import json
import math
import sys
from pathlib import Path

D, I = ct.c_double, ct.c_int
UAS = 1e-6 / 3600   # one microarcsecond in degrees
POLE_MODEL = 8


def angle(a, b):
    return (a - b + 180) % 360 - 180


def setup(path):
    lib = ct.CDLL(path)
    lib.vv_nutation_iau2006a.argtypes = [D, D, ct.POINTER(D), ct.POINTER(D)]
    lib.vv_cip.argtypes = [D, D, D * 3]
    lib.vv_earth_rotation_angle.argtypes = [D, D, ct.POINTER(D)]
    lib.vv_gast_iau2006a.argtypes = [D, D, D, D, ct.POINTER(D)]
    lib.vv_celestial_to_terrestrial.argtypes = [D] * 8 + [D * 9]
    lib.vv_celestial_to_terrestrial_utc.argtypes = [D, D, D * 9, ct.POINTER(I)]
    lib.vv_eop.argtypes = [D, D * 4]
    lib.vv_eop_full.argtypes = [D, D * 6]
    lib.vv_load_eop_memory.argtypes = [ct.c_char_p, ct.c_size_t]
    return lib


def check_reference(lib, cases):
    worst = {}

    def note(key, value, limit):
        worst[key] = max(worst.get(key, 0.0), abs(value))
        assert abs(value) <= limit, (key, value)

    for case in cases['cases']:
        tt, ut1 = case['tt'], case['ut1']
        dpsi, deps = D(), D()
        assert lib.vv_nutation_iau2006a(*tt, ct.byref(dpsi), ct.byref(deps)) == 0
        note('nutation (uas)', (dpsi.value - case['nutation_deg'][0]) / UAS, 1e-3)
        note('nutation (uas)', (deps.value - case['nutation_deg'][1]) / UAS, 1e-3)
        cip = (D * 3)()
        assert lib.vv_cip(*tt, cip) == 0
        for got, want in zip(cip, case['cip_arcsec']):
            note('X, Y, s (uas)', (got - want) * 1e6, 1e-3)
        value = D()
        assert lib.vv_earth_rotation_angle(*ut1, ct.byref(value)) == 0
        # ERA and GAST are angles near 2 pi: one rounding of a double there is
        # about 0.2 uas, and libm differs between platforms by that much.
        note('ERA (uas)', angle(value.value, case['era_deg']) / UAS, 1.0)
        assert lib.vv_gast_iau2006a(*ut1, *tt, ct.byref(value)) == 0
        note('GAST (uas)', angle(value.value, case['gast_deg']) / UAS, 1.0)
        matrix = (D * 9)()
        assert lib.vv_celestial_to_terrestrial(*tt, *ut1, *case['pole'], matrix) == 0
        # 5e-12 is 1 uas, the same rounding limit through the rotation angle.
        note('GCRS to ITRS', max(abs(a - b) for a, b in zip(matrix, case['c2t'])), 5e-12)
        # The matrix is a rotation.
        m = [matrix[3 * i:3 * i + 3] for i in range(3)]
        for i in range(3):
            for j in range(3):
                dot = sum(m[i][k] * m[j][k] for k in range(3))
                assert abs(dot - (i == j)) < 1e-14
    return worst


def finals_line(mjd, x, y, dut1, lod=None, dx=None, dy=None):
    """A finals2000A row: MJD 8-15, x 19-27, y 38-46, UT1-UTC 59-68, LOD
    80-86, dX 98-106 and dY 117-125 (mas), 1-based columns."""
    line = [' '] * 185
    fields = [(7, '%8.2f' % mjd), (18, '%9.6f' % x), (37, '%9.6f' % y), (58, '%10.7f' % dut1)]
    if lod is not None:
        fields.append((79, '%7.4f' % lod))
    if dx is not None:
        fields += [(97, '%9.3f' % dx), (116, '%9.3f' % dy)]
    for start, text in fields:
        line[start:start + len(text)] = text
    return ''.join(line).rstrip()


def cubic(t, a):
    return a[0] + a[1] * t + a[2] * t * t + a[3] * t ** 3


def check_eop(lib):
    # Missing rows around 2017-01-01. UT1-TAI drifts by -1 ms/day.
    # DUT1 must jump at midnight even when that row is missing.
    text = '\n'.join([finals_line(57752, 0.01, 0.30, -0.407),
                      finals_line(57756, 0.01, 0.30, 0.589)]).encode()
    assert lib.vv_load_eop_memory(text, len(text)) == 0
    try:
        gap = (D * 6)()
        for day, expected in [(57753.5, -0.4085), (57754, 0.591), (57755.5, 0.5895)]:
            assert lib.vv_eop_full(2400000.5 + day, gap) == 0
            assert abs(gap[2] - expected) < 1e-10, (day, gap[2], expected)
    finally:
        lib.vv_unload_eop()

    # Ten consecutive days whose columns follow cubics, which four-point
    # Lagrange interpolation reproduces exactly; then a gap and two rows.
    coeffs = {'x': (0.1, 0.002, -3e-4, 1e-5), 'y': (0.3, -0.001, 2e-4, -2e-6),
              'dut1': (-0.2, -0.0012, 1e-5, 3e-7), 'lod': (1.2, 0.01, -2e-3, 1e-4),
              'dx': (0.25, 0.01, -1e-3, 2e-5), 'dy': (-0.1, 0.02, 3e-4, -1e-5)}
    lines = []
    for day in range(10):
        v = {k: cubic(day, a) for k, a in coeffs.items()}
        lines.append(finals_line(60000 + day, v['x'], v['y'], v['dut1'], v['lod'],
                                 v['dx'], v['dy']))
    lines += [finals_line(60100, 0.2, 0.3, -0.1), finals_line(60101, 0.21, 0.31, -0.11)]
    text = '\n'.join(lines).encode()
    assert lib.vv_load_eop_memory(text, len(text)) == 0
    try:
        out = (D * 6)()
        for day in (1.25, 4.5, 7.9):
            assert lib.vv_eop_full(2400000.5 + 60000 + day, out) == 0
            want = [cubic(day, coeffs[k]) for k in ('x', 'y', 'dut1', 'lod')]
            want += [cubic(day, coeffs[k]) / 1000 for k in ('dx', 'dy')]
            # The table holds 6-7 decimals; the interpolation itself is exact.
            for got, w in zip(out, want):
                assert abs(got - w) < 2e-6, (day, list(out), want)
        # vv_eop gives the first four of the same values.
        four = (D * 4)()
        assert lib.vv_eop(2400000.5 + 60004.5, four) == 0
        lib.vv_eop_full(2400000.5 + 60004.5, out)
        assert list(four) == list(out)[:4]
        # Ends and gaps fall back to linear; rows without dX/dY give NaN.
        assert lib.vv_eop_full(2400000.5 + 60100.5, out) == 0
        assert abs(out[0] - 0.205) < 1e-12 and math.isnan(out[4]) and math.isnan(out[5])
        assert lib.vv_eop_full(2400000.5 + 60050.0, out) == 0   # inside the gap: linear
        assert lib.vv_eop_full(2400000.5 + 60200.0, out) == -2
        # The UTC matrix uses the table's pole where it has one.
        matrix, ref, flags = (D * 9)(), (D * 9)(), I(-1)
        utc = 2400000.5 + 60004
        assert lib.vv_celestial_to_terrestrial_utc(utc, 0.5, matrix, ct.byref(flags)) == 0
        assert not flags.value & POLE_MODEL, flags.value
        flags.value = -1
        assert lib.vv_celestial_to_terrestrial_utc(2400000.5 + 60100, 0.5, matrix,
                                                   ct.byref(flags)) == 0
        assert flags.value & POLE_MODEL
    finally:
        lib.vv_unload_eop()
    flags = I(-1)
    assert lib.vv_celestial_to_terrestrial_utc(2460000.5, 0.25, matrix, ct.byref(flags)) == 0
    assert flags.value & POLE_MODEL and flags.value & 1   # pole and UT1 from models


def check_tides(lib):
    lib.vv_eop_tidal_correction.argtypes = [D] * 4 + [D * 4]
    correction, later, before = (D * 4)(), (D * 4)(), (D * 4)()
    # IERS subdaily ocean and libration series, combined at these split JDs.
    for jd, expected in (
            (2451545.0, (6.84036791543e-5, 1.76900280521e-5, -1.62768421e-5, -0.24057134677)),
            (2460131.5, (-0.0001814639396168, 0.000623173111613, -4.7722714973e-5, 0.392669613))):
        assert lib.vv_eop_tidal_correction(jd, .1, jd, .0992, correction) == 0
        assert all(abs(a - b) < 1e-8 for a, b in zip(correction, expected))
        dt = 1e-4
        assert lib.vv_eop_tidal_correction(jd, .1 + dt, jd, .0992 + dt, later) == 0
        assert lib.vv_eop_tidal_correction(jd, .1 - dt, jd, .0992 - dt, before) == 0
        # LOD is minus the time derivative of UT1 with units converted to ms.
        assert abs(correction[3] + 1000 * (later[2] - before[2]) / (2 * dt)) < 1e-6
    rows = '\n'.join(finals_line(mjd, .2, .3, -.1, .4, .1, .2) for mjd in (60000, 60001)).encode()
    assert lib.vv_load_eop_memory(rows, len(rows)) == 0
    raw, corrected, reset = (D * 6)(), (D * 6)(), (D * 6)()
    try:
        assert lib.vv_eop_full(2460000.75, raw) == 0
        assert lib.vv_set_eop_tides(1) == 0
        assert lib.vv_eop_full(2460000.75, corrected) == 0
        assert all(raw[i] != corrected[i] for i in range(4))
        assert raw[4:] == corrected[4:]
        assert lib.vv_set_eop_tides(0) == 0
        assert lib.vv_eop_full(2460000.75, reset) == 0 and list(raw) == list(reset)
    finally:
        lib.vv_set_eop_tides(0)
        lib.vv_unload_eop()


def check_invalid(lib):
    value, matrix = D(), (D * 9)()
    assert lib.vv_nutation_iau2006a(math.nan, 0, ct.byref(value), ct.byref(value)) == -1
    assert lib.vv_earth_rotation_angle(2451545.0, math.inf, ct.byref(value)) == -1
    assert lib.vv_celestial_to_terrestrial(2451545.0, 0, 2451545.0, 0, math.nan, 0, 0, 0,
                                           matrix) == -1


def main(path):
    lib = setup(path)
    cases = json.loads(Path(__file__).with_name('earth_cases.json').read_text())
    worst = check_reference(lib, cases)
    check_eop(lib)
    check_tides(lib)
    check_invalid(lib)
    print('Earth orientation against %s:' % cases['source'])
    for key, value in worst.items():
        print('  %-16s %.2e' % (key, value))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
