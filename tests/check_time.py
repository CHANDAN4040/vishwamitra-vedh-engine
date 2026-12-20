"""Check vv_time_convert and vv_tdb_minus_tt_at against ERFA reference
values (tests/time_cases.json, tools/generate_time_reference.py), round
trips between every pair of scales, the flags, UT1 from an IERS table,
and invalid input. No network or third-party modules."""
import ctypes as ct
import json
import math
import sys
from pathlib import Path

D, I = ct.c_double, ct.c_int
UTC, TAI, TT, TDB, UT1 = range(5)
UT1_MODEL, UTC_AS_UT1, LEAP_UNKNOWN = 1, 2, 4
NS = 1e-9 / 86400   # one nanosecond in days


def seconds(a, b):
    """Difference of two two-part days in seconds."""
    return ((a[0] - b[0]) + (a[1] - b[1])) * 86400


class Lib:
    def __init__(self, path):
        self.lib = ct.CDLL(path)
        self.lib.vv_time_convert.argtypes = [D, D, I, I, D * 2, ct.POINTER(I)]
        self.lib.vv_tdb_minus_tt_at.argtypes = [D, D, D, D, D, ct.POINTER(D)]
        self.lib.vv_load_eop_memory.argtypes = [ct.c_char_p, ct.c_size_t]

    def convert(self, jd, src, dst):
        out, flags = (D * 2)(), I(-1)
        status = self.lib.vv_time_convert(jd[0], jd[1], src, dst, out, ct.byref(flags))
        assert status == 0, (jd, src, dst, status)
        return [out[0], out[1]], flags.value

    def tdb_minus_tt(self, jd, lat=math.nan, lon=0.0, height=0.0):
        s = D()
        assert self.lib.vv_tdb_minus_tt_at(jd[0], jd[1], lat, lon, height, ct.byref(s)) == 0
        return s.value


def check_reference(lib, cases):
    worst = {}

    def note(key, value, limit):
        worst[key] = max(worst.get(key, 0.0), abs(value))
        assert abs(value) <= limit, (key, value)

    for case in cases['utc']:
        tai, flags = lib.convert(case['jd'], UTC, TAI)
        note('UTC to TAI', seconds(tai, case['tai']), 1e-9)
        assert flags == 0, case
        tt, _ = lib.convert(case['jd'], UTC, TT)
        note('UTC to TT', seconds(tt, case['tt']), 1e-9)
        back, _ = lib.convert(case['tai'], TAI, UTC)
        note('TAI to UTC', seconds(back, case['jd']), 1e-8)
    for case in cases['tdb']:
        tdb, _ = lib.convert(case['tt'], TT, TDB)
        note('TT to TDB', seconds(tdb, case['tdb']), 1e-12)
        back, _ = lib.convert(case['tdb'], TDB, TT)
        note('TDB to TT', seconds(back, case['tt']), 1e-12)
        note('TDB - TT', lib.tdb_minus_tt(case['tt']) - case['tdb_minus_tt'], 1e-15)
    for case in cases['topocentric']:
        value = lib.tdb_minus_tt(case['tt'], case['lat'], case['lon'], case['height'])
        note('TDB - TT at a site', value - case['tdb_minus_tt'], 5e-9)
    return worst


def check_round_trips(lib):
    worst = 0.0
    for jd in ([2440000.5, 0.3], [2451545.0, 0.0], [2457754.5, -0.25], [2460663.5, 0.6],
               [2268923.5, 0.1], [2688976.5, 0.9]):
        for src in range(5):
            for dst in range(5):
                there, flags = lib.convert(jd, src, dst)
                reversed_parts, reversed_flags = lib.convert(jd[::-1], src, dst)
                assert reversed_parts[::-1] == there, (jd, src, dst, there, reversed_parts)
                assert reversed_flags == flags
                back, _ = lib.convert(there, dst, src)
                worst = max(worst, abs(seconds(back, jd)))
    # UTC before 1960 goes through UT1's Delta T model, which is iterated.
    assert worst < 1e-6, worst
    return worst


def check_flags(lib):
    _, flags = lib.convert([2415020.5, 0.0], UTC, TT)       # 1900
    assert flags == UTC_AS_UT1 | UT1_MODEL, flags
    _, flags = lib.convert([2462503.5, 0.0], UTC, TAI)      # 2030
    assert flags == LEAP_UNKNOWN, flags
    _, flags = lib.convert([2460663.5, 0.0], UTC, TAI)      # 2024
    assert flags == 0, flags
    _, flags = lib.convert([2460663.5, 0.0], TT, UT1)
    assert flags == UT1_MODEL, flags
    # The first instant of UTC and the last of 1959.
    tai, flags = lib.convert([2436934.5, 0.0], UTC, TAI)
    assert abs(seconds(tai, [2436934.5, 0.0]) - 0.943482) < 1e-9 and flags == 0
    _, flags = lib.convert([2436934.5, -1e-6], UTC, TAI)
    assert flags & UTC_AS_UT1, flags
    # Same scale: the input split is kept and no flag is set.
    same, flags = lib.convert([2451545.0, 0.123], UT1, UT1)
    assert same == [2451545.0, 0.123] and flags == 0
    out = (D * 2)()
    for args in ((math.nan, 0, UTC, TT), (2451545.0, math.inf, UTC, TT),
                 (2451545.0, 0, -1, TT), (2451545.0, 0, UTC, 5)):
        assert lib.lib.vv_time_convert(*args, out, None) == -1, args
    raw = ct.CDLL(lib.lib._name).vv_time_convert
    raw.argtypes = [D, D, I, I, ct.c_void_p, ct.c_void_p]
    assert raw(2451545.0, 0, UTC, TT, None, None) == -1
    s = D()
    assert lib.lib.vv_tdb_minus_tt_at(2451545.0, 0, 91.0, 0, 0, ct.byref(s)) == -1
    assert lib.lib.vv_tdb_minus_tt_at(2451545.0, 0, 0, 181.0, 0, ct.byref(s)) == -1


def finals_line(mjd, x, y, dut1):
    line = [' '] * 90
    for start, text in ((7, '%8.2f' % mjd), (18, '%9.6f' % x), (37, '%9.6f' % y),
                        (58, '%10.7f' % dut1)):
        line[start:start + len(text)] = text
    return ''.join(line).rstrip()


def check_ut1_from_table(lib):
    # UT1 - UTC around the leap second at the end of 2016 (-0.41 to +0.59 s).
    text = '\n'.join([finals_line(57752, 0.01, 0.30, -0.4070000),
                      finals_line(57753, 0.01, 0.30, -0.4080000),
                      finals_line(57754, 0.01, 0.30, 0.5910000),
                      finals_line(57755, 0.01, 0.30, 0.5900000)]).encode()
    assert lib.lib.vv_load_eop_memory(text, len(text)) == 0
    try:
        # 2016-12-30 12h UTC: UT1 = UTC - 0.4075 s; TT = UTC + 68.184 s.
        # (Not the 31st: that day has 86401 s, so its fraction 0.5 is
        # 12:00:00.5 in SOFA's convention.)
        utc = [2457752.5, 0.5]
        ut1, flags = lib.convert(utc, UTC, UT1)
        assert flags == 0 and abs(seconds(ut1, utc) + 0.4075) < 1e-6, (ut1, flags)
        tt, _ = lib.convert(ut1, UT1, TT)
        assert abs(seconds(tt, utc) - 68.184) < 1e-6
        # 2017-01-01 6h UTC: UT1 - UTC = 0.59075 s, TAI - UTC = 37 s.
        utc = [2457754.5, 0.25]
        tt, _ = lib.convert(utc, UTC, TT)
        ut1, flags = lib.convert(tt, TT, UT1)
        assert flags == 0 and abs(seconds(ut1, utc) - 0.59075) < 1e-6, seconds(ut1, utc)
        back, flags = lib.convert(ut1, UT1, UTC)
        assert flags == 0 and abs(seconds(back, utc)) < 1e-6
        # Outside the table: the model again, and flagged.
        _, flags = lib.convert([2458000.5, 0.0], TT, UT1)
        assert flags == UT1_MODEL
    finally:
        lib.lib.vv_unload_eop()


def main(path):
    lib = Lib(path)
    cases = json.loads(Path(__file__).with_name('time_cases.json').read_text())
    worst = check_reference(lib, cases)
    trip = check_round_trips(lib)
    check_flags(lib)
    check_ut1_from_table(lib)
    print('time scales against %s:' % cases['source'])
    for key, value in worst.items():
        print('  %-20s %.2e s' % (key, value))
    print('  round trips          %.2e s' % trip)


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
