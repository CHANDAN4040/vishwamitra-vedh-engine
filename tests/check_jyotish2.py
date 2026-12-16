"""Check Vimshopaka bala, gochar, Tribhagi dasha, Sudarshan Chakra and
Prashna against independent restatements of their rules and a published
transit. No network or third-party modules."""
import ctypes as ct
import math
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
LAHIRI = 1
SU, MO, ME, VE, MA, JU, SA = 0, 1, 2, 3, 4, 5, 6  # enum vv_body
TRAD = [SU, MO, MA, ME, JU, VE, SA]
T = {b: i for i, b in enumerate(TRAD)}  # vv_body -> traditional index
LORD_T = [2, 5, 3, 1, 0, 3, 5, 2, 4, 6, 6, 4]  # sign lords, traditional index
EXALT_T = [0, 1, 9, 5, 3, 11, 6]
NATURAL = [[0, 1, 1, 0, 1, -1, -1], [1, 0, 0, 1, 0, 0, 0], [1, 1, 0, -1, 1, 0, 0],
           [1, -1, 0, 0, 0, 1, 0], [1, 1, 1, -1, 0, -1, 0], [-1, -1, 0, 1, 0, 0, 1],
           [-1, -1, -1, 1, 0, 1, 0]]
LORD_BODY = [MA, VE, ME, MO, SU, ME, VE, MA, JU, SA, SA, JU]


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


def vimshopaka(lib, rng):
    schemes = [([1, 2, 3, 9, 12, 30], [6, 2, 4, 5, 2, 1]),
               ([1, 2, 3, 7, 9, 12, 30], [5, 2, 3, 2.5, 4.5, 2, 1]),
               ([1, 2, 3, 7, 9, 10, 12, 16, 30, 60], [3] + [1.5] * 8 + [5]),
               ([1, 2, 3, 4, 7, 9, 10, 12, 16, 20, 24, 27, 30, 40, 45, 60],
                [3.5, 1, 1, .5, .5, 3, .5, .5, 2, .5, .5, .5, 1, .5, .5, 4])]
    assert all(abs(sum(w) - 20) < 1e-12 for _, w in schemes)
    for _ in range(80):
        jd = jd_of(1900, 1, 1) + rng.uniform(0, 73000)
        pos = call(lib, 'vv_positions', 36, [D, I, I], jd, LAHIRI, 0)
        L = [pos[3 * b] % 360 for b in TRAD]
        rasi = [int(x // 30) for x in L]
        got = call(lib, 'vv_vimshopaka', 42, [D, I], jd, LAHIRI)
        for p in range(7):
            def pts(s):
                lord = LORD_T[s]
                if lord == p or EXALT_T[p] == s:
                    return 20
                h = (rasi[lord] - rasi[p]) % 12 + 1
                c = NATURAL[p][lord] + (1 if h in (2, 3, 4, 10, 11, 12) else -1)
                return {2: 18, 1: 15, 0: 10, -1: 7, -2: 5}[c]
            signs = {}
            for d in {d for ds, _ in schemes for d in ds}:
                signs[d] = int(call(lib, 'vv_varga', 2, [D, I], L[p], d)[0]) - 1
            for k, (ds, ws) in enumerate(schemes):
                want = sum(w * pts(signs[d]) / 20 for d, w in zip(ds, ws))
                assert abs(got[6 * p + k] - want) < 1e-9, (p, k)
                assert 0 < got[6 * p + k] <= 20
            good = sum(LORD_T[signs[d]] == p or EXALT_T[p] == signs[d] for d in schemes[2][0])
            assert got[6 * p + 4] == good and got[6 * p + 5] == (good if good >= 2 else 0)


def gochar(lib, rng):
    # Saturn entered sidereal Meena on 2025-03-29 near 21:45 IST.
    birth, lat, lon = jd_of(2000, 1, 1, 12), 28.61, 77.21
    out = call(lib, 'vv_gochar', 400, [D, D, D, I, I, D, D], birth, lat, lon, LAHIRI, SA,
                jd_of(2025, 3, 1), jd_of(2025, 5, 1))
    rows = [out[8 * i:8 * i + 8] for i in range(50) if not math.isnan(out[8 * i])]
    meena = [r for r in rows if r[1] == 12]
    assert meena and abs(meena[0][0] + 5.5 / 24 - jd_of(2025, 3, 29, 21.75)) < 10 / 1440
    av = call(lib, 'vv_ashtakavarga', 96, [D, D, D, I], birth, lat, lon, LAHIRI)
    natal = call(lib, 'vv_chart_ex', 17, [D, D, D, I, I], birth, lat, lon, LAHIRI, 0)
    for body in (MO, SU, MA, JU, 101):
        start = jd_of(2026, 1, 1) + rng.uniform(0, 300)
        span = 6 if body == MO else 400 if body in (JU, 101) else 200
        out = call(lib, 'vv_gochar', 400, [D, D, D, I, I, D, D], birth, lat, lon, LAHIRI, body,
                   start, start + span)
        rows = [out[8 * i:8 * i + 8] for i in range(50) if not math.isnan(out[8 * i])]
        assert rows[0][0] == start and len(rows) > 1, body
        slot = 10 if body == 101 else body
        for i, r in enumerate(rows):
            t = r[0] + (2 / 86400 if i else 0)
            x = call(lib, 'vv_positions', 36, [D, I, I], t, LAHIRI, 0)[3 * slot] % 360
            sign, nak = int(x // 30), int(x // (40 / 3))
            assert r[1] == sign + 1 and r[2] == nak + 1, (body, i)
            assert r[3] == (sign - int(natal[0] % 360 // 30)) % 12 + 1
            assert r[4] == (sign - int(natal[3] % 360 // 30)) % 12 + 1
            assert r[6] == av[84 + sign]
            assert (r[5] == av[12 * body + sign]) if body < 7 else math.isnan(r[5])
            if i:
                before = call(lib, 'vv_positions', 36, [D, I, I], r[0] - 2 / 86400, LAHIRI,
                              0)[3 * slot] % 360
                assert (int(before // 30), int(before // (40 / 3))) != (sign, nak)


def tribhagi_and_sudarshan(lib, rng):
    for _ in range(100):
        birth = jd_of(1920, 1, 1) + rng.uniform(0, 30000)
        v = call(lib, 'vv_dasha', 15, [D, I, I, D, D], birth, 0, LAHIRI, 0.0, birth)
        t = call(lib, 'vv_dasha', 15, [D, I, I, D, D], birth, 3, LAHIRI, 0.0, birth)
        assert t[0] == v[0]
        assert abs((t[2] - birth) * 3 - (v[2] - birth)) < 1e-6
        assert abs((t[2] - t[1]) * 3 - (v[2] - v[1])) < 1e-6
        listing = call(lib, 'vv_dasha_list', 27, [D, I, I, D, D, I], birth, 3, LAHIRI, 0.0,
                       birth, 1)
        assert abs(listing[26] - listing[1] - 40 * 365.25) < 1e-6
        lat, lon = rng.uniform(-50, 50), rng.uniform(-180, 180)
        jd = birth + rng.uniform(0, 30000)
        c = call(lib, 'vv_chart_ex', 17, [D, D, D, I, I], birth, lat, lon, LAHIRI, 0)
        s = call(lib, 'vv_sudarshan', 6, [D, D, D, I, D], birth, lat, lon, LAHIRI, jd)
        years = (jd - birth) / 365.2422
        y, m = int(years), int((years - int(years)) * 12)
        for i, x in enumerate((c[0], c[3], c[1])):
            a = (int(x % 360 // 30) + y) % 12
            assert s[i] == a + 1 and s[3 + i] == (a + m) % 12 + 1


def prashna(lib, rng):
    orb = [15, 12, 8, 7, 9, 7, 9]
    for _ in range(200):
        jd = jd_of(1950, 1, 1) + rng.uniform(0, 30000)
        lat, lon = rng.uniform(-50, 50), rng.uniform(-180, 180)
        house = rng.randint(1, 12)
        q = call(lib, 'vv_prashna', 8, [D, D, D, I, I], jd, lat, lon, LAHIRI, house)
        c = call(lib, 'vv_chart_ex', 17, [D, D, D, I, I], jd, lat, lon, LAHIRI, 0)
        slot = [0, 1, 4, 2, 5, 3, 6]
        L = [c[1 + 2 * slot[p]] % 360 for p in range(7)]
        S = [abs(c[2 + 2 * slot[p]]) for p in range(7)]
        lag = int(c[0] % 360 // 30)
        karya = (lag + house - 1) % 12

        def rel(a, b):
            if a == b:
                return 3
            h = (int(L[b] // 30) - int(L[a] // 30)) % 12 + 1
            if h in (2, 6, 8, 12):
                return 0
            f, s = (a, b) if S[a] >= S[b] else (b, a)
            df, ds, o = L[f] % 30, L[s] % 30, (orb[a] + orb[b]) / 2
            return 1 if df < ds and ds - df <= o else 2 if df >= ds and df - ds <= o else 0
        a, b = T[LORD_BODY[lag]], T[LORD_BODY[karya]]
        assert q[:4] == [lag + 1, LORD_BODY[lag], karya + 1, LORD_BODY[karya]]
        assert q[4] == rel(a, b) and q[5] == rel(1, b) and q[6] == rel(1, a)
        assert q[7] == (int(L[a] // 30) - lag) % 12 + 1


def main(path):
    lib = ct.CDLL(path)
    rng = random.Random(77)
    vimshopaka(lib, rng)
    gochar(lib, rng)
    tribhagi_and_sudarshan(lib, rng)
    prashna(lib, rng)
    print('jyotish2: ok')


if __name__ == '__main__':
    main(sys.argv[1])
