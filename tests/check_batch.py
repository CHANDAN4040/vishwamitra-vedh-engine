"""Check the batch calls against the single calls they gather, and the
uncertainty estimate's behaviour. No network or third-party modules."""
import ctypes as ct
import math
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER


class Position(ct.Structure):
    _fields_ = [('longitude', D), ('latitude', D), ('distance', D)]


def near(a, b, tol):
    return abs((a - b + 180) % 360 - 180) < tol


def main(path):
    lib = ct.CDLL(path)
    lib.vv_positions.argtypes = [D, I, I, P(D)]
    lib.vv_longitude_series.argtypes = [I, I, D, D, I, P(D)]
    lib.vv_hindu_days.argtypes = [D, D, D, I, I, P(D)]
    lib.vv_hindu_day.argtypes = [D, D, D, I, P(D)]
    lib.vv_uncertainty.argtypes = [D, I, P(D)]
    lib.vv_position.argtypes = [D, I, P(Position)]
    lib.vv_get_ayanamsa.argtypes = [D, I, P(D)]
    lib.vv_lunar_nodes.argtypes = [D, P(D), P(D)]
    lib.vv_chart_ex.argtypes = [D, D, D, I, I, P(D)]
    lib.vv_load_eop_memory.argtypes = [ct.c_char_p, ct.c_size_t]
    rng = random.Random(36)
    out, p, ayan = (D * 36)(), Position(), D()
    for _ in range(100):
        jd, mode, true_node = 2415020.5 + rng.uniform(0, 73000), rng.choice([0, 1, 2]), rng.randint(0, 1)
        assert lib.vv_positions(jd, mode, true_node, out) == 0
        lib.vv_get_ayanamsa(jd, mode, ct.byref(ayan))
        for b in range(10):
            lib.vv_position(jd, b, ct.byref(p))
            assert near(out[3 * b], p.longitude - ayan.value, 1e-9) and abs(out[3 * b + 1] - p.latitude) < 1e-12
        mean, true = D(), D()
        lib.vv_lunar_nodes(jd, ct.byref(mean), ct.byref(true))
        node = (true if true_node else mean).value - ayan.value
        assert near(out[30], node, 1e-9) and near(out[33], node + 180, 1e-9)
        # Daily motions agree with the chart's speeds (Sun to Saturn).
        chart = (D * 17)()
        lib.vv_chart_ex(jd, 28.6, 77.2, mode, true_node, chart)
        for b, slot in ((0, 0), (1, 1), (2, 2), (3, 3), (4, 4), (5, 5), (6, 6)):
            assert abs(out[3 * b + 2] - chart[2 + 2 * slot]) < 1e-5, (b, out[3 * b + 2], chart[2 + 2 * slot])
    # The Moon's motion: 11.8-15.4 degrees a day; Rahu backwards.
    assert 11.5 < out[5] < 15.5 and out[32] < 0.1
    series = (D * 400)()
    assert lib.vv_longitude_series(1, 1, 2461000.5, 0.25, 400, series) == 0
    for i in range(0, 400, 37):
        lib.vv_position(2461000.5 + 0.25 * i, 1, ct.byref(p))
        lib.vv_get_ayanamsa(2461000.5 + 0.25 * i, 1, ct.byref(ayan))
        assert near(series[i], p.longitude - ayan.value, 1e-12)
    assert lib.vv_longitude_series(1, 1, 2461000.5, 1, 401, series) != 0
    # Mean Rahu and Ketu series use the same longitude as the single-node call.
    for body, shift in ((101, 0), (102, 180)):
        assert lib.vv_longitude_series(body, 1, 2461000.5, -0.25, 4, series) == 0
        for i in range(4):
            jd = 2461000.5 - .25 * i
            assert lib.vv_lunar_nodes(jd, ct.byref(mean), ct.byref(true)) == 0
            assert lib.vv_get_ayanamsa(jd, 1, ct.byref(ayan)) == 0
            assert near(series[i], mean.value + shift - ayan.value, 1e-12)

    days, day = (D * 372)(), (D * 12)()
    assert lib.vv_hindu_days(2461375.5, 28.61, 77.21, 1, 31, days) == 0
    t = 2461375.5
    for i in range(31):
        lib.vv_hindu_day(t, 28.61, 77.21, 1, day)
        assert [round(x, 9) for x in days[12 * i:12 * i + 12]] == [round(x, 9) for x in day]
        if i:
            # each sunrise is the last day's next (rise searches agree to ~0.1 s)
            assert abs(days[12 * i] - days[12 * i - 10]) < 1e-6
        t = day[2] + 1e-4
    # Uncertainty: grows away from the present; tiny with an IERS table.
    u = (D * 4)()
    sigma = {}
    for year in (1600, 1900, 2026, 2100, 2400):
        jd = 2451545 + (year - 2000) * 365.25
        assert lib.vv_uncertainty(jd, 1, u) == 0
        assert abs(u[3] - math.hypot(u[0], u[2])) < 1e-12
        sigma[year] = u[1]
    assert sigma[1900] < sigma[1600] and sigma[2026] < sigma[2100] < sigma[2400]
    # Huber's prediction error from 2005 (Espenak and Meeus): 47.9 s by 2100.
    assert abs(sigma[2100] - 47.91) < 0.01, sigma[2100]
    line = ' ' * 7 + '57419.00 I -0.003225 0.000031  0.299494 0.000025  I 0.0262864 0.0000042  1.3154'
    line2 = line.replace('57419.00', '57420.00')
    text = (line + '\n' + line2 + '\n').encode()
    assert lib.vv_load_eop_memory(text, len(text)) == 0
    lib.vv_uncertainty(2457419.75, 1, u)
    assert u[1] < 0.001 and u[2] < 0.001
    print('batch calls equal single calls; uncertainty grows away from the present')


if __name__ == '__main__':
    main(sys.argv[1])
