#!/usr/bin/env python3
"""Sthira and Shoola dashas, argala, Ishta-Kashta phala, Sarvatobhadra,
Kalanala and Shoola chakras, Shayanadi avasthas.

Sthira and Shoola dashas for 7 Dec 1996, 10:34 IST, Chennai, Lahiri, are
checked against PyJHora (which matches Jagannatha Hora on its seeds); the
Shoola seed agreed on 150 random charts as well. Sarvatobhadra vedha is
checked against the classical pairs facing each other across the grid.
The rest is recomputed here from vv_chart_ex, vv_shadbala and
vv_hindu_day over random charts. No network or third-party modules.
"""
import ctypes as ct
import math
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
LAHIRI = 1
SLOT = [0, 1, 4, 2, 5, 3, 6]          # traditional order -> vv_chart_ex slot
SPAN = 360 / 27


def ut(lib, y, m, d, hours, tz):
    jd = D()
    assert lib.vv_julday(y, m, d, 0.0, 1, ct.byref(jd)) == 0
    return jd.value + (hours - tz) / 24


def grahas(lib, jd, lat=0.0, lon=0.0):
    c = (D * 17)()
    assert lib.vv_chart_ex(jd, lat, lon, LAHIRI, 0, c) == 0
    L = [c[1 + 2 * s] % 360 for s in SLOT] + [c[15] % 360, (c[15] + 180) % 360]
    return c[0] % 360, L


def nak28(x):
    if x < 20 * SPAN + 10:
        return int(x // SPAN) + 1
    if x < 21 * SPAN + SPAN / 15:
        return 22
    return int(x // SPAN) + 2


def dashas(lib):
    jd = ut(lib, 1996, 12, 7, 10 + 34 / 60, 5.5)
    site = (13.0878, 80.2785)
    o = (D * 37)()
    assert lib.vv_sthira_dasha(jd, *site, LAHIRI, 0.0, o) == 0
    assert [int(o[1 + 3 * k]) for k in range(12)] == [9, 10, 11, 12, 1, 2, 3, 4, 5, 6, 7, 8]
    for k in range(12):
        years = (o[3 + 3 * k] - o[2 + 3 * k]) / 365.25
        assert abs(years - (7 + (int(o[1 + 3 * k]) - 1) % 3)) < 1e-9
    assert o[2] == jd and abs(o[36] - jd - 96 * 365.25) < 1e-6
    s = (D * 36)()
    assert lib.vv_shoola_dasha(jd, *site, LAHIRI, 0.0, s) == 0
    assert [int(s[3 * k]) for k in range(12)] == [4, 5, 6, 7, 8, 9, 10, 11, 12, 1, 2, 3]
    a = (D * 12)()
    assert lib.vv_shoola_antardasha(jd, *site, LAHIRI, 4, a) == 0
    assert [int(x) for x in a] == [4, 5, 6, 7, 8, 9, 10, 11, 12, 1, 2, 3]
    print('sthira and shoola: Chennai chart as PyJHora')


def sarvatobhadra(lib):
    names = ('Ash Bha Kri Roh Mri Ard Pun Pus Asl Mag PPh UPh Has Chi Swa Vis Anu Jye Mul '
             'PSh USh Abh Shr Dha Sat PBh UBh Rev').split()
    front = dict(Kri='Shr', Roh='Abh', Mri='USh', Ard='PSh', Pun='Mul', Pus='Jye', Asl='Anu',
                 Bha='Mag', Ash='PPh', Rev='UPh', UBh='Has', PBh='Chi', Sat='Swa', Dha='Vis')
    front.update({v: k for k, v in list(front.items())})
    random.seed(11)
    out = (D * 49)()
    seen = set()
    for _ in range(300):
        jd = 2415020 + random.random() * 73000
        assert lib.vv_sarvatobhadra(jd, LAHIRI, out) == 0
        _, L = grahas(lib, jd)
        for g in range(9):
            n = int(out[40 + g])
            assert n == nak28(L[g])
            bit = 1 << g
            mine = names[n - 1]
            assert int(out[n - 1]) & bit
            assert int(out[names.index(front[mine])]) & bit, (mine, front[mine])
            hit = [k for k in range(28) if int(out[k]) & bit]
            # Own star, the one facing and at most two at the diagonals' ends.
            assert 2 <= len(hit) <= 4
            seen.add(n)
    assert len(seen) == 28
    print('sarvatobhadra: front vedha pairs over 300 charts')


def recomputed(lib):
    random.seed(5)
    arg, ik, sb, sh = (D * 180)(), (D * 14)(), (D * 168)(), (D * 18)()
    kal, shc, day = (D * 5)(), (D * 10)(), (D * 12)()
    dhruva = [5, 2, 2, 3, 5, 3, 3, 4, 4]
    for _ in range(120):
        jd = 2415020 + random.random() * 73000
        lat, lon = random.uniform(-55, 60), random.uniform(-180, 180)
        asc, L = grahas(lib, jd, lat, lon)
        signs = [int(x // 30) for x in L]
        # Argala
        assert lib.vv_argala(jd, lat, lon, LAHIRI, arg) == 0
        for s in range(12):
            for k, (h, b) in enumerate([(2, 12), (4, 10), (11, 3), (5, 9), (3, 0)]):
                cause = sum(1 << p for p in range(9) if (signs[p] - s) % 12 + 1 == h and
                            (k < 4 or p in (0, 2, 6, 7, 8)))
                block = sum(1 << p for p in range(9) if b and (signs[p] - s) % 12 + 1 == b)
                row = arg[15 * s + 3 * k:15 * s + 3 * k + 3]
                assert row[0] == cause and row[1] == block
                assert row[2] == (bin(cause).count('1') > bin(block).count('1'))
        # Ishta-Kashta
        assert lib.vv_ishta_kashta(jd, lat, lon, LAHIRI, ik) == 0
        assert lib.vv_shadbala(jd, lat, lon, LAHIRI, sb) == 0
        for p in range(7):
            u = sb[24 * p]
            c = sb[24 * p + 17] if p > 1 else sb[24 * p + (14 if p == 0 else 8)] / 2
            c = min(max(c, 0), 60)
            assert abs(ik[2 * p] - math.sqrt(u * c)) < 1e-9
            assert abs(ik[2 * p + 1] - math.sqrt((60 - u) * (60 - c))) < 1e-9
        # Shayanadi
        name = random.randrange(0, 40)
        assert lib.vv_shayanadi(jd, lat, lon, LAHIRI, name, sh) == 0
        assert lib.vv_hindu_day(jd, lat, lon, LAHIRI, day) == 0
        janma = int(L[1] // SPAN) + 1
        ghati = int(math.floor((jd - day[0]) * 60)) + 1
        for g in range(9):
            a = ((int(L[g] // SPAN) + 1) * (g + 1) * (int((L[g] % 30) // (30 / 9)) + 1) +
                 janma + ghati + int(asc // 30) + 1) % 12 or 12
            sub = ((a * a + name) % 12 + dhruva[g]) % 3 or 3
            assert sh[2 * g] == a and sh[2 * g + 1] == sub
        # Kalanala and Shoola chakras, from a birth some years before.
        birth = jd - random.random() * 20000
        _, B = grahas(lib, birth)
        assert lib.vv_kalanala(jd, birth, LAHIRI, kal) == 0
        pos = (nak28(B[1]) - nak28(L[0])) % 28 + 1
        assert kal[0] == nak28(L[0]) and kal[1] == nak28(B[1]) and kal[2] == pos
        want = 1 if pos in (1, 2, 28) else 3 if pos in (9, 21) else 4 if 11 <= pos <= 19 else 2
        assert kal[3] == want and kal[4] == (pos in (1, 9, 15, 21))
        assert lib.vv_shoola_chakra(jd, birth, LAHIRI, shc) == 0
        mask = 0
        for g in range(9):
            pg = (nak28(L[g]) - nak28(B[1])) % 28 + 1
            assert shc[g] == pg
            mask |= (pg in (1, 9, 15, 21)) << g
        assert shc[9] == mask
    print('argala, ishta-kashta, shayanadi, kalanala, shoola: rules over 120 charts')


def main(path):
    lib = ct.CDLL(path)
    lib.vv_julday.argtypes = [I, I, I, D, I, P(D)]
    lib.vv_chart_ex.argtypes = [D, D, D, I, I, P(D)]
    for name in ('vv_argala', 'vv_ishta_kashta', 'vv_shadbala', 'vv_hindu_day'):
        getattr(lib, name).argtypes = [D, D, D, I, P(D)]
    lib.vv_sthira_dasha.argtypes = [D, D, D, I, D, P(D)]
    lib.vv_shoola_dasha.argtypes = [D, D, D, I, D, P(D)]
    lib.vv_shoola_antardasha.argtypes = [D, D, D, I, I, P(D)]
    lib.vv_sarvatobhadra.argtypes = [D, I, P(D)]
    lib.vv_kalanala.argtypes = [D, D, I, P(D)]
    lib.vv_shoola_chakra.argtypes = [D, D, I, P(D)]
    lib.vv_shayanadi.argtypes = [D, D, D, I, I, P(D)]
    dashas(lib)
    sarvatobhadra(lib)
    recomputed(lib)


if __name__ == '__main__':
    main(sys.argv[1])
