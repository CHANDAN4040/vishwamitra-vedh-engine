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
    print('Independent native chart, KP, rise events and date range passed.')


if __name__ == '__main__':
    main(sys.argv[1])
