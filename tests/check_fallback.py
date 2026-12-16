"""Check the fallback ephemeris (no data pack) against the fitted one: the
positions, and that charts, panchang and the rest still work. No network
or third-party modules."""
import ctypes as ct
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
LIMIT_ARCMIN = [0.8, 8, 2, 2.5, 4, 2.5, 4, 3.5, 3, 2]   # Sun ... Pluto, 1800-2100


class Position(ct.Structure):
    _fields_ = [('longitude', D), ('latitude', D), ('distance', D)]


def main(path):
    lib = ct.CDLL(path)
    lib.vv_position.argtypes = [D, I, P(Position)]
    lib.vv_panchang.argtypes = [D, I, P(D)]
    lib.vv_uncertainty.argtypes = [D, I, P(D)]
    rng = random.Random(1800)
    jds = [2378496.5 + rng.uniform(0, 109572) for _ in range(300)]   # 1800-2100
    p = Position()
    full, tithi = [], []
    pan = (D * 12)()
    for jd in jds:
        row = []
        for b in range(10):
            assert lib.vv_position(jd, b, ct.byref(p)) == 0
            row.append((p.longitude, p.latitude))
        full.append(row)
        lib.vv_panchang(jd, 1, pan)
        tithi.append(int(pan[0]))
    lib.vv_unload_data()
    assert lib.vv_position(jds[0], 0, ct.byref(p)) != 0      # no data, no fallback
    assert lib.vv_set_fallback(1) == 0 and lib.vv_set_fallback(2) != 0
    worst = [0.0] * 10
    for jd, row in zip(jds, full):
        for b in range(10):
            assert lib.vv_position(jd, b, ct.byref(p)) == 0
            worst[b] = max(worst[b], abs((p.longitude - row[b][0] + 180) % 360 - 180) * 60)
    for b in range(10):
        assert worst[b] < LIMIT_ARCMIN[b], (b, worst[b])
    # Tithis agree except within minutes of a boundary.
    agree = 0
    for jd, t in zip(jds, tithi):
        lib.vv_panchang(jd, 1, pan)
        agree += int(pan[0]) == t
    assert agree >= 0.97 * len(jds), agree
    # Everything built on positions still runs.
    jd, lat, lon = 2451545.25, 23.183, 75.768
    for name, args, size in (
            ('vv_chart_ex', (jd, lat, lon, 1, 1), 17), ('vv_hindu_day', (jd, lat, lon, 1), 12),
            ('vv_muhurta', (jd, lat, lon), 14), ('vv_lunar_month', (jd, 1), 12),
            ('vv_shadbala', (jd, lat, lon, 1), 168), ('vv_positions', (jd, 1, 1), 36)):
        out = (D * size)()
        f = getattr(lib, name)
        f.argtypes = [D if isinstance(a, float) else I for a in args] + [P(D)]
        assert f(*args, out) == 0, name
    u = (D * 4)()
    lib.vv_uncertainty(jd, 1, u)
    assert u[0] >= 300            # the Moon is good to minutes, and says so
    lib.vv_set_fallback(0)
    assert lib.vv_position(jd, 0, ct.byref(p)) != 0
    print('fallback within', ', '.join(f'{w:.1f}' for w in worst), 'arcmin; tithi', agree, '/', len(jds))


if __name__ == '__main__':
    main(sys.argv[1])
