"""Check the KP functions: sub-lord boundaries and the 249 horary numbers
against published KP tables, and the chart, significators, ruling planets
and horary cusps against their definitions. No network or third-party
modules."""
import ctypes as ct
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
KP = 2  # VV_KRISHNAMURTI
SU, MO, ME, VE, MA, JU, SA = 0, 1, 2, 3, 4, 5, 6
RAHU, KETU = 101, 102
ORDER = [KETU, VE, SU, MO, MA, RAHU, JU, SA, ME]
YEARS = [7, 20, 6, 10, 7, 18, 16, 19, 17]
SIGN_LORD = [MA, VE, ME, MO, SU, ME, VE, MA, JU, SA, SA, JU]
BIT = {SU: 0, MO: 1, MA: 2, ME: 3, JU: 4, VE: 5, SA: 6, RAHU: 7, KETU: 8}


def jd_of(y, m, d, hours=0.0):
    a = (14 - m) // 12
    yy, mm = y + 4800 - a, m + 12 * a - 3
    return d + (153 * mm + 2) // 5 + 365 * yy + yy // 4 - yy // 100 + yy // 400 - 32045.5 + hours / 24


def call(lib, name, size, types, *args):
    f = getattr(lib, name)
    f.argtypes = types + [P(D)]
    out = (D * size)()
    status = f(*args, out)
    assert status == 0, (name, status)
    return list(out)


def dms(d, m=0, s=0):
    return d + m / 60 + s / 3600


def lords(lon):
    lon %= 360
    nak = int(lon // (40 / 3))
    k = nak % 9
    within = lon - nak * 40 / 3
    for i in range(9):
        length = 40 / 3 * YEARS[(k + i) % 9] / 120
        if within < length or i == 8:
            sub = (k + i) % 9
            break
        within -= length
    s = 0
    for j in range(9):
        l2 = length * YEARS[(sub + j) % 9] / 120
        if within < s + l2 or j == 8:
            ss = (sub + j) % 9
            break
        s += l2
    return [SIGN_LORD[int(lon // 30)], ORDER[k], ORDER[sub], ORDER[ss]]


def main(path):
    lib = ct.CDLL(path)
    # Ashwini's subs (published tables): Ketu 0, Venus 0 46'40", Sun 3 00',
    # Moon 3 40', Mars 4 46'40", Rahu 5 33'20", Jupiter 7 33'20", Saturn
    # 9 20', Mercury 11 26'40"; Bharani's Mars sub from 17 20'.
    for start, sub in ((0, KETU), (dms(0, 46, 40), VE), (3, SU), (dms(3, 40), MO),
                       (dms(4, 46, 40), MA), (dms(5, 33, 20), RAHU), (dms(7, 33, 20), JU),
                       (dms(9, 20), SA), (dms(11, 26, 40), ME), (dms(17, 20), MA)):
        assert call(lib, 'vv_kp_lords', 4, [D], start + 1e-7)[2] == sub, start
        if start:
            assert call(lib, 'vv_kp_lords', 4, [D], start - 1e-7)[2] != sub, start
    rng = random.Random(4)
    for _ in range(5000):
        lon = rng.uniform(0, 360)
        assert call(lib, 'vv_kp_lords', 4, [D], lon) == lords(lon), lon
    # Horary numbers: published starts where a sub crosses a sign.
    start = lambda n: call(lib, 'vv_kp_horary_start', 1, [I], n)[0]
    for n, (sign, d, m, s) in {1: (0, 0, 0, 0), 2: (0, 0, 46, 40), 22: (0, 29, 13, 20),
                               23: (1, 0, 0, 0), 62: (2, 29, 26, 40), 63: (3, 0, 0, 0),
                               105: (4, 29, 13, 20), 106: (5, 0, 0, 0),
                               145: (6, 29, 26, 40), 146: (7, 0, 0, 0),
                               188: (8, 29, 13, 20), 189: (9, 0, 0, 0),
                               228: (10, 29, 26, 40), 229: (11, 0, 0, 0),
                               249: (11, 27, 53, 20)}.items():
        assert abs(start(n) - (30 * sign + dms(d, m, s))) < 1e-9, n
    starts = [start(n) for n in range(1, 250)]
    assert all(b > a for a, b in zip(starts, starts[1:]))
    for bad in (0, 250):
        assert lib.vv_kp_horary_start(bad, (D * 1)()) != 0
    # Charts.
    for _ in range(60):
        jd = jd_of(1950, 1, 1) + rng.uniform(0, 30000)
        lat, lon = rng.uniform(-55, 55), rng.uniform(-180, 180)
        chart = call(lib, 'vv_kp_chart', 105, [D, D, D, I], jd, lat, lon, KP)
        cusps = call(lib, 'vv_houses', 12, [D, D, D, I, I], jd, lat, lon, 2, KP)  # Placidus
        pos = call(lib, 'vv_positions', 36, [D, I, I], jd, KP, 1)
        for h in range(12):
            assert abs(chart[5 * h] - cusps[h]) < 1e-9
            assert chart[5 * h + 1:5 * h + 5] == lords(cusps[h])
        bodies = [SU, MO, MA, ME, JU, VE, SA]
        lon9 = [pos[3 * b] % 360 for b in bodies] + [pos[30] % 360, pos[33] % 360]
        for p in range(9):
            row = chart[60 + 5 * p:65 + 5 * p]
            assert abs((row[0] - lon9[p] + 180) % 360 - 180) < 1e-9
            assert row[1:] == lords(lon9[p])
        # Significators restated.
        idx = [SU, MO, MA, ME, JU, VE, SA, RAHU, KETU]

        def house_of(x):
            for h in range(12):
                if (x - cusps[h]) % 360 < (cusps[(h + 1) % 12] - cusps[h]) % 360:
                    return h + 1
            return 12
        houses = [house_of(x) for x in lon9]
        stars = [lords(x)[1] for x in lon9]
        sig = call(lib, 'vv_kp_significators', 48, [D, D, D, I], jd, lat, lon, KP)
        for h in range(1, 13):
            occ = {idx[p] for p in range(9) if houses[p] == h}
            owner = SIGN_LORD[int(cusps[h - 1] // 30)]
            mask = lambda s: sum(1 << BIT[x] for x in s)
            want = [mask({idx[p] for p in range(9) if stars[p] in occ}), mask(occ),
                    mask({idx[p] for p in range(9) if stars[p] == owner}), mask({owner})]
            assert sig[4 * (h - 1):4 * h] == want, h
        # Ruling planets.
        rp = call(lib, 'vv_kp_ruling_planets', 7, [D, D, D, I], jd, lat, lon, KP)
        day = call(lib, 'vv_hindu_day', 12, [D, D, D, I], jd, lat, lon, KP)
        c = call(lib, 'vv_chart_ex', 17, [D, D, D, I, I], jd, lat, lon, KP, 1)
        vara = [SU, MO, MA, ME, JU, VE, SA][int(day[3]) - 1]
        assert rp == [vara] + lords(c[3])[:3] + lords(c[0])[:3]
        # Horary: the number's degree rises.
        n = rng.randint(1, 249)
        hor = call(lib, 'vv_kp_horary', 13, [I, D, D, D, I], n, jd, lat, lon, KP)
        assert hor[0] == start(n) and hor[1] == start(n)
        assert all(abs((hor[1 + h] - hor[1 + (h + 6) % 12] - 180 + 180) % 360 - 180) < 1e-6
                   for h in range(6))
    print('kp: ok')


if __name__ == '__main__':
    main(sys.argv[1])
