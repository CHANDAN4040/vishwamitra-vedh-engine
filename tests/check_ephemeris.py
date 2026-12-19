"""Exercise the native library without Flutter or FastAPI."""
import ctypes
import math
import random
import sys
from datetime import datetime, timezone

J2000 = datetime(2000, 1, 1, 12, tzinfo=timezone.utc)


def julian(value):
    return 2451545 + (value - J2000).total_seconds() / 86400


def close_angle(actual, expected, degrees):
    assert abs((actual - expected + 180) % 360 - 180) < degrees, (actual, expected)


def check_inertial_rates(library):
    double = ctypes.c_double
    integer = ctypes.c_int
    library.vv_set_delta_t.argtypes = [double]
    library.vv_calc.argtypes = [double, integer, integer, integer, ctypes.POINTER(double)]
    icrf, xyz, truepos, speed = 4096, 16, 32, 2048
    au_day_to_m_s = 149597870700 / 86400
    # JPL DE440 analytic velocities in ICRF, in m/s. The first two
    # epochs place the old central difference across a record boundary.
    cases = (
        (9, 2424016.3089173203, 0, (-19649.793804939, -24949.638656412, -9421.291582794)),
        (8, 2633295.7072740383, 0, (-16623.254537136, -15735.488424635, -6977.081399587)),
        (2, 2471739.2278027725, 0, (-69894.438633120, 14904.166257192, 11412.616650754)),
        (9, 2449391.7074104818, 0, (24652.329300556, 17760.516442526, 6650.872378112)),
        (5, 2451545.0, 2, (-7900.525116641, 10171.796309238, 4552.467787263)),
        (10, 2451545.0, 1, (-29794.260070422, -5018.052308786, -2175.393802827)),
        (0, 2451545.0, 1, (0.0, 0.0, 0.0)),
        (0, 2451545.0, 2, (9.312571927, -11.701506128, -5.251266205)),
    )
    assert library.vv_set_delta_t(0) == 0
    try:
        for body, jd, centre, expected in cases:
            flags = icrf | xyz | truepos | centre
            state, position = (double * 6)(), (double * 6)()
            assert library.vv_calc(jd, body, flags | speed, 0, state) == 0
            assert library.vv_calc(jd, body, flags, 0, position) == 0
            assert state[:3] == position[:3]
            velocity = [value * au_day_to_m_s for value in state[3:]]
            error = math.dist(velocity, expected)
            assert error < 2, (body, jd, centre, error)
    finally:
        assert library.vv_set_delta_t(math.nan) == 0


def main(path):
    library = ctypes.CDLL(path)

    def read(name, size, jd, lat=28.61, lon=77.21, code=0):
        fn = getattr(library, name)
        fn.argtypes = [ctypes.c_double] * 3 + [ctypes.POINTER(ctypes.c_double)]
        fn.restype = ctypes.c_int
        result = (ctypes.c_double * size)()
        actual = fn(jd, lat, lon, result)
        assert actual == code, (name, jd, actual, code)
        return tuple(result)

    # Reference chart from the previous release, compared with a degree
    # tolerance rather than bit-for-bit agreement between physical models.
    birth = julian(datetime(2000, 1, 1, 6, 30, tzinfo=timezone.utc))
    chart = read('vv_chart', 17, birth)
    close_angle(chart[0], 343.1901941332, .004)
    close_angle(chart[3], 196.7116876905, .004)
    assert chart[4] > 10 and chart[16] < 0

    midnight = julian(datetime(2026, 12, 12, 18, 30, tzinfo=timezone.utc))
    rise, sunset, sun, moon = read('vv_day', 4, midnight)
    assert int((moon - sun) % 360 // 12) + 1 == 4
    assert midnight < rise < sunset < midnight + 1
    event, = read('vv_moonrise', 1, midnight)
    assert midnight < event < midnight + 1
    read('vv_day', 4, midnight, 78.2, 15.6, -2)
    read('vv_kp', 20, birth, 78.2, 15.6, -3)
    read('vv_chart', 17, birth, 91, 0, -1)
    read('vv_chart', 17, 0, code=-1)

    # Range, angular differences and parallel-safe read-only evaluation.
    rng = random.Random(27128)
    for year in (1550, 1650, 1800, 2000, 2199, 2400, 2649):
        day = julian(datetime(year, 1, 1, tzinfo=timezone.utc))
        for _ in range(30):
            jd = day + rng.uniform(0, 360)
            lat = rng.uniform(-65, 65)
            lon = rng.uniform(-180, 180)
            kp = read('vv_kp', 20, jd, lat, lon)
            assert all(math.isfinite(v) and 0 <= v < 360 for v in kp)
            chart = read('vv_chart', 17, jd, lat, lon)
            assert all(math.isfinite(v) for v in chart)
            assert all((kp[(i + 1) % 12] - kp[i]) % 360 < 180 for i in range(12))
            for i in range(6):
                close_angle(kp[i + 6], kp[i] + 180, 1e-10)
    check_inertial_rates(library)
    print('Native chart, KP, rise events, date range and inertial velocities passed.')


if __name__ == '__main__':
    main(sys.argv[1])
