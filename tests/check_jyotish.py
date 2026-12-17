"""Check Kaal Sarp, Sade Sati, Ashtottari and Chara dasha, arudha padas,
rashi drishti, Varshaphala and yuddha bala against published dates and
against independent restatements of their rules. No network or
third-party modules."""
import ctypes as ct
import math
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
LAHIRI, RAHU, KETU = 1, 101, 102
SU, MO, ME, VE, MA, JU, SA = 0, 1, 2, 3, 4, 5, 6  # enum vv_body
TRAD = [SU, MO, MA, ME, JU, VE, SA]
LORD = [MA, VE, ME, MO, SU, ME, VE, MA, JU, SA, SA, JU]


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


def sade_sati(lib):
    # Saturn's sidereal (Lahiri) ingresses as published: Makara 2020-01-24,
    # Kumbha 2022-04-29, back to Makara 2022-07-12, Kumbha 2023-01-17,
    # Meena 2025-03-29, Mesha 2027-06-03, back to Meena 2027-10-20, Mesha
    # 2028-02-23. For a Kumbha Moon that is the whole Sade Sati.
    out = call(lib, 'vv_sade_sati', 300, [I, I, D, D], 11, LAHIRI,
               jd_of(2019, 1, 1), jd_of(2029, 1, 1))
    want = [(1, (2020, 1, 24), (2022, 4, 29)), (2, (2022, 4, 29), (2022, 7, 12)),
            (1, (2022, 7, 12), (2023, 1, 17)), (2, (2023, 1, 17), (2025, 3, 29)),
            (3, (2025, 3, 29), (2027, 6, 3)), (3, (2027, 10, 20), (2028, 2, 23))]
    for i, (kind, a, b) in enumerate(want):
        assert out[3 * i] == kind, (i, out[3 * i])
        for value, day in ((out[3 * i + 1], a), (out[3 * i + 2], b)):
            ist = value + 5.5 / 24
            assert jd_of(*day) <= ist < jd_of(*day) + 1, (i, day, value)
    assert math.isnan(out[3 * len(want)])
    # Every period's kind matches Saturn's sign from the Moon at its middle.
    rng = random.Random(3)
    for _ in range(4):
        moon = rng.randint(1, 12)
        start = jd_of(1950, 1, 1) + rng.uniform(0, 20000)
        out = call(lib, 'vv_sade_sati', 300, [I, I, D, D], moon, LAHIRI, start, start + 40 * 365.25)
        last = start
        for i in range(100):
            if math.isnan(out[3 * i]):
                break
            kind, a, b = int(out[3 * i]), out[3 * i + 1], out[3 * i + 2]
            assert a >= last - 1e-6 and b > a
            last = b
            pos = call(lib, 'vv_positions', 36, [D, I, I], (a + b) / 2, LAHIRI, 0)
            house = (int(pos[3 * SA] // 30) - (moon - 1)) % 12 + 1
            assert {12: 1, 1: 2, 2: 3, 4: 4, 8: 8}[house] == kind


def kaal_sarp(lib):
    rng = random.Random(11)
    seen = [0, 0]
    for _ in range(400):
        jd = jd_of(1900, 1, 1) + rng.uniform(0, 73000)
        lat, lon = rng.uniform(-50, 50), rng.uniform(-180, 180)
        k = call(lib, 'vv_kaal_sarp', 5, [D, D, D, I, I], jd, lat, lon, LAHIRI, 0)
        pos = call(lib, 'vv_positions', 36, [D, I, I], jd, LAHIRI, 0)
        rahu = pos[30] % 360
        d = [(pos[3 * b] - rahu) % 360 for b in TRAD]
        full = all(x < 180 for x in d) or all(x >= 180 for x in d)
        assert k[0] == full
        rs = int(rahu // 30)
        s = [(int(pos[3 * b] % 360 // 30) - rs) % 12 for b in TRAD]
        by_sign = all(x <= 6 for x in s) or all(x == 0 or x >= 6 for x in s)
        assert k[1] == (by_sign and not full)
        if full:
            assert k[2] == (1 if all(x < 180 for x in d) else 2)
        chart = call(lib, 'vv_chart_ex', 17, [D, D, D, I, I], jd, lat, lon, LAHIRI, 0)
        house = (rs - int(chart[0] % 360 // 30)) % 12 + 1
        assert k[4] == house and k[3] == (house if k[0] or k[1] else 0)
        seen[int(k[0])] += 1
    assert seen[1] > 5, seen  # Kaal Sarp does occur in a random sample


def ashtottari(lib):
    # Groups from Ardra: Sun 4, Moon 3, Mars 4, Mercury 3, Saturn 4 (with
    # Abhijit), Jupiter 3, Rahu 4, Venus 3 nakshatras; 108 years in all.
    lords = [SU, MO, MA, ME, SA, JU, RAHU, VE]
    years = [6, 15, 8, 17, 10, 19, 12, 21]
    span = 360 / 27
    starts, at = [], 5 * span
    for n in (4, 3, 4, 3, 3, 3, 4, 3):  # Abhijit lies inside Saturn's three
        starts.append((at % 360, n * span))
        at += n * span
    rng = random.Random(5)
    for _ in range(200):
        birth = jd_of(1900, 1, 1) + rng.uniform(0, 70000)
        pan = (D * 12)()
        lib.vv_panchang.argtypes = [D, I, P(D)]
        lib.vv_panchang(birth, LAHIRI, pan)
        moon = pan[10] % 360
        g = next(i for i, (a, w) in enumerate(starts) if (moon - a) % 360 < w)
        balance = (1 - (moon - starts[g][0]) % 360 / starts[g][1]) * years[g] * 365.25
        chain = call(lib, 'vv_dasha', 15, [D, I, I, D, D], birth, 2, LAHIRI, 0.0, birth)
        assert chain[0] == lords[g] and abs(chain[2] - birth - balance) < 1e-6
        # The first antardasha is the mahadasha lord's own, of years^2/108.
        md = chain[2] - chain[1]
        first = call(lib, 'vv_dasha', 15, [D, I, I, D, D], birth, 2, LAHIRI, 0.0, chain[1] + 1e-6)
        assert first[3] == lords[g]
        assert abs((first[5] - first[4]) - md * years[g] / 108) < 1e-6
        listing = call(lib, 'vv_dasha_list', 27, [D, I, I, D, D, I], birth, 2, LAHIRI, 0.0,
                       birth, 1)
        assert abs(listing[23] - listing[1] - 108 * 365.25) < 1e-6 and math.isnan(listing[24])


def rashi_drishti(lib):
    for s in range(1, 13):
        got = sorted(int(x) for x in call(lib, 'vv_rashi_drishti', 3, [I], s))
        k = (s - 1) % 3
        want = []
        for t in range(1, 13):
            if t == s:
                continue
            adjacent = (t - s) % 12 in (1, 11)
            kt = (t - 1) % 3
            if (k == 0 and kt == 1 and not adjacent) or (k == 1 and kt == 0 and not adjacent) \
                    or (k == 2 and kt == 2):
                want.append(t)
        assert got == want, (s, got)
    # Mesha aspects Simha, Vrishchika, Kumbha; Vrishabha aspects Karka,
    # Tula, Makara; Mithuna aspects Kanya, Dhanu, Meena.
    assert sorted(call(lib, 'vv_rashi_drishti', 3, [I], 1)) == [5, 8, 11]
    assert sorted(call(lib, 'vv_rashi_drishti', 3, [I], 2)) == [4, 7, 10]
    assert sorted(call(lib, 'vv_rashi_drishti', 3, [I], 3)) == [6, 9, 12]


def jaimini_chart(lib, jd, lat, lon):
    c = call(lib, 'vv_chart_ex', 17, [D, D, D, I, I], jd, lat, lon, LAHIRI, 0)
    place = {}
    for i, body in enumerate([SU, MO, ME, VE, MA, JU, SA, RAHU]):
        place[body] = c[1 + 2 * i] % 360
    place[KETU] = (place[RAHU] + 180) % 360
    return int(c[0] % 360 // 30), place


def stronger(place, s):
    sign = {b: int(v // 30) for b, v in place.items()}
    a, b = (MA, KETU) if s == 7 else (SA, RAHU)
    if (sign[a] == s) != (sign[b] == s):
        return b if sign[a] == s else a
    company = {x: sum(1 for y in sign if y != x and sign[y] == sign[x]) for x in (a, b)}
    if company[a] != company[b]:
        return a if company[a] > company[b] else b
    exalt = {MA: 9, KETU: 7, SA: 6, RAHU: 1}
    ea, eb = sign[a] == exalt[a], sign[b] == exalt[b]
    if ea != eb:
        return a if ea else b
    return a if place[a] % 30 >= place[b] % 30 else b


def lord(place, s):
    return stronger(place, s) if s in (7, 10) else LORD[s]


def arudha_and_chara(lib):
    rng = random.Random(17)
    for _ in range(150):
        jd = jd_of(1900, 1, 1) + rng.uniform(0, 73000)
        lat, lon = rng.uniform(-50, 50), rng.uniform(-180, 180)
        lagna, place = jaimini_chart(lib, jd, lat, lon)
        sign = {b: int(v // 30) for b, v in place.items()}
        ar = call(lib, 'vv_arudha', 12, [D, D, D, I], jd, lat, lon, LAHIRI)
        for h in range(12):
            s = (lagna + h) % 12
            ls = sign[lord(place, s)]
            pada = (2 * ls - s) % 12
            if pada in (s, (s + 6) % 12):
                pada = (pada + 9) % 12
            assert ar[h] == pada + 1, (h, ar[h], pada + 1)
        cd = call(lib, 'vv_chara_dasha', 72, [D, D, D, I, D], jd, lat, lon, LAHIRI, 0.0)
        savya = lambda x: x <= 2 or 6 <= x <= 8
        forward = savya((lagna + 8) % 12)
        exalt = {SU: 0, MO: 1, MA: 9, ME: 5, JU: 3, VE: 11, SA: 6, RAHU: 1, KETU: 7}
        debil = {k: (v + 6) % 12 for k, v in exalt.items()}
        t = jd
        for cycle in range(2):
            for k in range(12):
                s = (lagna + k) % 12 if forward else (lagna - k) % 12
                lb = lord(place, s)
                n = ((sign[lb] - s) if savya(s) else (s - sign[lb])) % 12 or 12
                n += 1 if sign[lb] == exalt[lb] else -1 if sign[lb] == debil[lb] else 0
                n = min(12, max(1, n))
                y = n if cycle == 0 else 12 - n
                row = cd[3 * (12 * cycle + k):3 * (12 * cycle + k) + 3]
                if y == 0:
                    assert math.isnan(row[0])
                    continue
                assert row[0] == s + 1 and abs(row[1] - t) < 1e-6
                t += y * 365.25
                assert abs(row[2] - t) < 1e-6


def varshphal(lib):
    tri = [(SU, JU), (VE, MO), (SA, ME), (VE, MA), (JU, SU), (MO, VE), (ME, SA), (MA, VE),
           (SA, SA), (MA, MA), (JU, JU), (MO, MO)]
    orb = [15, 12, 8, 7, 9, 7, 9]
    rng = random.Random(23)
    for _ in range(60):
        birth = jd_of(1940, 1, 1) + rng.uniform(0, 25000)
        lat, lon = rng.uniform(-50, 50), rng.uniform(-180, 180)
        age = rng.randint(0, 70)
        v = call(lib, 'vv_varshphal', 61, [D, D, D, D, D, I, I], birth, lat, lon, lat, lon,
                 LAHIRI, age)
        sun0 = call(lib, 'vv_positions', 36, [D, I, I], birth, LAHIRI, 0)[0]
        sun1 = call(lib, 'vv_positions', 36, [D, I, I], v[0], LAHIRI, 0)[0]
        assert abs((sun1 - sun0 + 180) % 360 - 180) < 1e-7
        assert abs(v[0] - birth - age * 365.2564) < 1.5
        natal = call(lib, 'vv_chart_ex', 17, [D, D, D, I, I], birth, lat, lon, LAHIRI, 0)
        ret = call(lib, 'vv_chart_ex', 17, [D, D, D, I, I], v[0], lat, lon, LAHIRI, 0)
        lagna, nl = int(ret[0] % 360 // 30), int(natal[0] % 360 // 30)
        muntha = (nl + age) % 12
        assert v[2] == muntha + 1 and v[3] == (muntha - lagna) % 12 + 1
        assert v[4] == LORD[muntha] and v[5] == LORD[nl] and v[6] == LORD[lagna]
        day = v[9]
        assert v[7] == tri[lagna][0 if day else 1]
        assert v[8] == (LORD[int(ret[1] % 360 // 30)] if day else LORD[int(ret[3] % 360 // 30)])
        slot = [0, 1, 4, 2, 5, 3, 6]
        L = [ret[1 + 2 * slot[p]] % 360 for p in range(7)]
        S = [abs(ret[2 + 2 * slot[p]]) for p in range(7)]
        houses = [(int(x // 30) - lagna) % 12 + 1 for x in L]
        assert v[10] == all(h % 3 for h in houses) and v[11] == all(h % 3 == 0 for h in houses)
        for a in range(7):
            for b in range(7):
                if a == b:
                    continue
                h = (int(L[b] // 30) - int(L[a] // 30)) % 12 + 1
                code = 0
                if h not in (2, 6, 8, 12):
                    f, s = (a, b) if S[a] >= S[b] else (b, a)
                    df, ds, o = L[f] % 30, L[s] % 30, (orb[a] + orb[b]) / 2
                    code = 1 if df < ds and ds - df <= o else 2 if df >= ds and df - ds <= o else 0
                assert v[12 + 7 * a + b] == code, (a, b)


def yuddha(lib):
    # Venus and Jupiter met within half a degree on 2023-03-02 (UT).
    lat, lon = 28.61, 77.21
    for jd in (jd_of(2023, 3, 1, 12), jd_of(2023, 3, 2, 12)):
        sb = call(lib, 'vv_shadbala', 168, [D, D, D, I], jd, lat, lon, LAHIRI)
        pos = call(lib, 'vv_positions', 36, [D, I, I], jd, LAHIRI, 0)
        ve, ju = TRAD.index(VE), TRAD.index(JU)
        if abs((pos[3 * VE] - pos[3 * JU] + 180) % 360 - 180) < 1:
            base = [sb[24 * p + 5] + sb[24 * p + 6] + sb[24 * p + 16] - sb[24 * p + 15]
                    for p in range(7)]
            diff = abs(base[ve] - base[ju]) / abs(16.6 - 190.4)  # over the disc diameters
            winner = ve if pos[3 * VE + 1] >= pos[3 * JU + 1] else ju
            loser = ju if winner == ve else ve
            assert abs(sb[24 * winner + 15] - diff) < 1e-9 and abs(sb[24 * loser + 15] + diff) < 1e-9
            for p in range(7):
                assert abs(sb[24 * p + 20] - (sb[24 * p + 5] + sb[24 * p + 6] + sb[24 * p + 16] +
                                              sb[24 * p + 17] + sb[24 * p + 18] + sb[24 * p + 19])) < 1e-9
            break
    else:
        raise AssertionError('no Venus-Jupiter war found')
    # No war, no yuddha bala.
    rng = random.Random(29)
    for _ in range(100):
        jd = jd_of(1950, 1, 1) + rng.uniform(0, 30000)
        pos = call(lib, 'vv_positions', 36, [D, I, I], jd, LAHIRI, 0)
        sb = call(lib, 'vv_shadbala', 168, [D, D, D, I], jd, 20.0, 78.0, LAHIRI)
        for p, body in enumerate(TRAD):
            close = any(abs((pos[3 * body] - pos[3 * o] + 180) % 360 - 180) < 1
                        for o in (MA, ME, JU, VE, SA) if o != body)
            if body in (MA, ME, JU, VE, SA) and not close:
                assert sb[24 * p + 15] == 0
            if body in (SU, MO):
                assert sb[24 * p + 15] == 0


def manglik(lib):
    rng = random.Random(31)
    for _ in range(200):
        jd = jd_of(1900, 1, 1) + rng.uniform(0, 73000)
        lat, lon = rng.uniform(-50, 50), rng.uniform(-180, 180)
        c = call(lib, 'vv_chart_ex', 17, [D, D, D, I, I], jd, lat, lon, LAHIRI, 0)
        m = call(lib, 'vv_manglik', 10, [D, D, D, I], jd, lat, lon, LAHIRI)
        mars = int(c[9] % 360 // 30)
        for i, ref in enumerate((c[0], c[3], c[7])):  # lagna, Moon, Venus
            house = (mars - int(ref % 360 // 30)) % 12 + 1
            assert m[i] == house
            assert m[3 + i] == (house in (1, 2, 4, 7, 8, 12))
            assert m[6 + i] == (house in (1, 4, 7, 8, 12))
        assert m[9] == (mars in (0, 7, 9))


def main(path):
    lib = ct.CDLL(path)
    sade_sati(lib)
    kaal_sarp(lib)
    ashtottari(lib)
    rashi_drishti(lib)
    arudha_and_chara(lib)
    varshphal(lib)
    yuddha(lib)
    manglik(lib)
    print('jyotish: ok')


if __name__ == '__main__':
    main(sys.argv[1])
