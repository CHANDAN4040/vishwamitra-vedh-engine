"""Check the fallback ephemeris (no data pack) against the fitted one: the
positions, and that charts, panchang and the rest still work. No network
or third-party modules."""
import ctypes as ct
import math
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER


class Position(ct.Structure):
    _fields_ = [('longitude', D), ('latitude', D), ('distance', D)]


def main(path):
    lib = ct.CDLL(path)
    lib.vv_position.argtypes = [D, I, P(Position)]
    lib.vv_panchang.argtypes = [D, I, P(D)]
    lib.vv_uncertainty.argtypes = [D, I, P(D)]
    rng = random.Random(2026)
    start, stop = 2287186.5, 2688973.5
    jds = [start + (stop - start) * (i + rng.random()) / 480 for i in range(480)]
    lib.vv_panchang_span.argtypes = [D, I, I, D * 3]
    boundary_dates = jds[::16]
    def boundaries():
        ends = []
        for jd in boundary_dates:
            for limb in (0, 1):
                span = (D * 3)()
                assert lib.vv_panchang_span(jd, limb, 1, span) == 0
                ends.append(span[2])
        return ends
    reference_ends = boundaries()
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
    def ayan(t, mode):
        angle = D()
        assert lib.vv_get_ayanamsa(D(t), mode, ct.byref(angle)) == 0
        return angle.value
    anchors = {(t, mode): ayan(t, mode) for t in jds[::24] for mode in range(48)}
    lib.vv_unload_data()
    assert lib.vv_position(jds[0], 0, ct.byref(p)) != 0      # no data, no fallback
    assert lib.vv_set_fallback(1) == 0 and lib.vv_set_fallback(2) != 0
    lib.vv_fallback_used()
    for (t, mode), expected in anchors.items():
        assert abs(math.remainder(ayan(t, mode) - expected, 360)) * 3600 < 0.01
    assert lib.vv_fallback_used() == 1
    worst = [0.0] * 10
    for jd, row in zip(jds, full):
        for b in range(10):
            assert lib.vv_position(jd, b, ct.byref(p)) == 0
            lon, lat = row[b]
            dl = (p.longitude - lon + 180) % 360 - 180
            error = 3600 * math.hypot(dl * math.cos(math.radians(lat)), p.latitude - lat)
            worst[b] = max(worst[b], error)
    for body, error in enumerate(worst):
        assert error < 1.3, (body, error)
    assert max(abs(a - b) * 86400 for a, b in zip(reference_ends, boundaries())) < 3
    # Tithis agree except very close to a boundary.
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
    assert u[0] >= 300            # the legacy conservative fallback estimate is retained
    lib.vv_set_fallback(0)
    assert lib.vv_position(jd, 0, ct.byref(p)) != 0
    print('fallback within', ', '.join(f'{w:.1f}' for w in worst), 'arcsec; tithi', agree, '/', len(jds))


if __name__ == '__main__':
    main(sys.argv[1])
