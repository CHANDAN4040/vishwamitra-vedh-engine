"""Check shadbala components against their definitions and fixed rules.
The two worked examples printed in B. V. Raman's "Graha and Bhava Balas"
and V. P. Jain's book are checked component by component at the end.
No network or third-party modules."""
import ctypes as ct
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
SU, MO, MA, ME, JU, VE, SA = range(7)
NAISARGIKA = [60, 60 * 6 / 7, 60 * 2 / 7, 60 * 3 / 7, 60 * 4 / 7, 60 * 5 / 7, 60 / 7]
REQUIRED = [6.5, 6, 5, 7, 6.5, 5.5, 5]
EXALTATION = [10, 33, 298, 165, 95, 357, 200]


def reduce180(a):
    a %= 360
    return 360 - a if a > 180 else a


def main(path):
    lib = ct.CDLL(path)
    lib.vv_shadbala.argtypes = [D, D, D, I, P(D)]
    lib.vv_chart_ex.argtypes = [D, D, D, I, I, P(D)]
    out, chart = (D * 168)(), (D * 17)()
    rng = random.Random(27)
    slot = [0, 1, 4, 2, 5, 3, 6]  # traditional order -> vv_chart order
    for _ in range(150):
        jd = 2415020.5 + rng.uniform(0, 73000)
        lat, lon, mode = rng.uniform(-55, 55), rng.uniform(-180, 180), rng.choice([1, 2])
        assert lib.vv_shadbala(jd, lat, lon, mode, out) == 0
        assert lib.vv_chart_ex(jd, lat, lon, mode, 0, chart) == 0
        rows = [out[24 * p:24 * p + 24] for p in range(7)]
        for p, r in enumerate(rows):
            lon_p = chart[1 + 2 * slot[p]]
            assert abs(r[0] - reduce180(lon_p - EXALTATION[p] - 180) / 3) < 1e-9
            assert 7 * 1.875 <= r[1] <= 45 + 6 * 30 and r[2] in (0, 15, 30) and r[3] in (15, 30, 60)
            assert r[4] in (0, 15) and abs(r[5] - sum(r[0:5])) < 1e-9
            assert 0 <= r[6] <= 60 and 0 <= r[7] <= 60
            assert abs(r[16] - sum(r[7:16])) < 1e-9  # yuddha (r[15]): check_jyotish.py
            assert abs(r[18] - NAISARGIKA[p]) < 1e-9
            assert abs(r[20] - (r[5] + r[6] + r[16] + r[17] + r[18] + r[19])) < 1e-9
            assert abs(r[21] - r[20] / 60) < 1e-12 and r[22] == REQUIRED[p]
            assert 0 <= r[14] <= (120 if p == SU else 60) and 0 <= r[17] <= 60
        # Day and night strength are complementary; Mercury always 60.
        assert abs(rows[SU][7] + rows[MO][7] - 60) < 1e-9 and rows[ME][7] == 60
        assert rows[SU][7] == rows[JU][7] == rows[VE][7]
        assert rows[MO][7] == rows[MA][7] == rows[SA][7]
        # Paksha: benefics and malefics complementary; the Moon doubled;
        # Mercury takes the side of the planets in its sign.
        assert abs(rows[JU][8] + rows[SU][8] - 60) < 1e-9
        assert rows[JU][8] == rows[VE][8] and rows[SU][8] == rows[MA][8]
        assert rows[ME][8] in (rows[JU][8], rows[SU][8])
        assert 0 <= rows[MO][8] <= 120
        # One lord each for the year, month, day and hora; tribhaga goes to
        # Jupiter and one other planet.
        for k, value in ((10, 15), (11, 30), (12, 45), (13, 60)):
            assert sorted(r[k] for r in rows) == [0] * 6 + [value], k
        assert rows[JU][9] == 60 and sum(r[9] for r in rows) == 120
        # Chesta: none for the Sun and Moon (their doubled ayana and paksha
        # balas stand for it, as in Raman).
        assert rows[SU][17] == 0 and rows[MO][17] == 0
        # Kendradi by sign from the lagna.
        for p, r in enumerate(rows):
            house = (int(chart[1 + 2 * slot[p]] // 30) - int(chart[0] // 30)) % 12
            assert r[3] == (60, 30, 15)[house % 3]
        # Ayana: Mercury is never below the middle value.
        assert rows[ME][14] >= 30 - 1e-9
    # Polar day: no sunset, no shadbala.
    assert lib.vv_shadbala(2461212.5, 80, 0, 1, out) == -2
    print('150 charts: shadbala components follow their rules')
    books(lib)
    ayurdaya(lib)


def ayurdaya(lib):
    lib.vv_ayurdaya.argtypes = [D, D, D, I, P(D)]
    lib.vv_maitri.argtypes = [D, I, P(D)]
    out, chart, bala, maitri = (D * 29)(), (D * 17)(), (D * 168)(), (D * 147)()
    slot = [1, 3, 9, 5, 11, 7, 13]
    lords = [MA, VE, ME, MO, SU, ME, VE, MA, JU, SA, SA, JU]
    pinda = [19, 25, 15, 12, 15, 21, 20]
    nisarga = [20, 1, 2, 9, 18, 20, 50]
    orbs = [0, 12, 17, 14, 11, 0, 0]
    rng = random.Random(43)
    mask_seen, reductions_seen = set(), set()
    for _ in range(150):
        jd = rng.uniform(2415020.5, 2488020.5)
        lat, lon = rng.uniform(-55, 55), rng.uniform(-179, 179)
        mode = rng.choice([0, 1, 2, 3])
        assert lib.vv_ayurdaya(jd, lat, lon, mode, out) == 0
        assert lib.vv_chart_ex(jd, lat, lon, mode, 0, chart) == 0
        assert lib.vv_shadbala(jd, lat, lon, mode, bala) == 0
        assert lib.vv_maitri(jd, mode, maitri) == 0
        degrees = [chart[s] for s in slot]
        signs = [int(x / 30) for x in degrees]
        powers = list(bala[20::24])
        asc = int(chart[0] / 30)
        lord = lords[asc]
        occupied = {signs[p] for p in (SU, MA, SA)}
        benefics = {JU, VE}
        if signs[ME] not in occupied:
            benefics.add(ME)
        if (degrees[MO] - degrees[SU]) % 360 < 180:
            benefics.add(MO)
        aspected = {(signs[p] + 6) % 12 for p in benefics}
        aspected.update((signs[JU] + offset) % 12 for offset in (4, 8))
        rows = [[], [], []]
        for p, x in enumerate(degrees):
            sign, within = divmod(x, 30)
            sign = int(sign)
            navamsas = x / (10 / 3)
            d3 = (sign + 4 * int(within / 10)) % 12
            d9 = int(navamsas) % 12
            year_factor = 1
            if lords[sign] == p or int(EXALTATION[p] / 30) == sign:
                year_factor = 3
            elif p in (lords[d3], lords[d9]) or d9 == sign:
                year_factor = 2
            elong = reduce180(x - degrees[SU])
            retrograde = chart[slot[p] + 1] < 0
            orb = 12 if retrograde and p == ME else orbs[p]
            loss = (0.5 if elong < orb else 1 / 3
                    if not retrograde and maitri[7 * p + lords[sign]] < 0 else 0)
            if loss:
                reductions_seen.add(loss)
            behind = (asc - sign) % 12
            peers = [q for q in range(7) if signs[q] == sign]
            whole_sign_loss = 0
            if 1 <= behind <= 6 and p == max(peers, key=powers.__getitem__):
                beneficiary = p in benefics or p == MO
                whole_sign_loss = (0.5 if beneficiary else 1) / behind
                reductions_seen.add('visible')
            rising_loss = chart[0] / 360 if asc in occupied else 0
            if asc in aspected:
                rising_loss /= 2
            if rising_loss:
                reductions_seen.add('rising')
            remaining = (1 - whole_sign_loss) * (1 - rising_loss) * (1 - loss)
            arc = 360 - reduce180(x - EXALTATION[p])
            rows[0].append(pinda[p] * arc * remaining / 360)
            rows[1].append(nisarga[p] * arc * remaining / 360)
            rows[2].append((navamsas % 12) * year_factor * remaining)
        d9_lord = lords[int(chart[0] / (10 / 3)) % 12]
        lagna = ((chart[0] % 30) / (10 / 3)
                 if powers[d9_lord] > powers[lord] else chart[0] / 30)
        rows[0].append(lagna)
        rows[1].append(lagna)
        rows[2].append(chart[0] / (10 / 3) % 12)
        totals = list(map(sum, rows))
        candidates = [powers[SU], powers[MO], powers[lord] if signs[lord] in aspected else -float('inf')]
        selected = [i for i, score in enumerate(candidates) if abs(score - max(candidates)) <= 1e-9]
        mask = sum(2 ** i for i in selected)
        mask_seen.add(mask)
        expected = sum(rows, []) + totals + [sum(totals[i] for i in selected) / len(selected), mask]
        assert max(abs(a - b) for a, b in zip(out, expected)) < 1e-9, (jd, lat, lon, out[:], expected)
    assert {1, 2, 4}.issubset(mask_seen)
    assert reductions_seen == {0.5, 1 / 3, 'visible', 'rising'}
    assert lib.vv_ayurdaya(2461212.5, 80, 0, 1, out) == -2
    assert lib.vv_ayurdaya(2451545, 0, 0, -2, out) != 0
    assert lib.vv_ayurdaya(2451545, 0, 0, 1, None) != 0
    print('150 charts: all three Ayurdaya methods, Haranas and selection')


# Worked examples, Sun Moon Mars Mercury Jupiter Venus Saturn, in virupas.
# Raman: 16 Oct 1918, 14:22:16 IST, 13 N 77 35 E, Raman ayanamsa.
# Jain: 13 Sep 1981, 01:30 IST, 28 39 N 77 13 E, Lahiri.
# Values that differ for known reasons are left out and listed in BOOK_NOTES.
BOOKS = [
    ((1918, 10, 16, 14 + 22 / 60 + 16 / 3600), 13.0, 77 + 35 / 60, 3, {
        1: [90, 48.75, 90, 135, 71.25, 116.25, 97.5],          # saptavargaja
        2: [30, 15, 15, 30, 15, 30, 15], 3: [60, 30, 30, 60, 15, 15, 30],
        4: [15, 0, 0, 0, 0, 15, 0],
        5: [198, 126.5, 172.06, 279.5, 157.58, 178.2, 177.3],  # sthana
        8: [16.54, 86.92, 16.54, 16.54, 43.46, 43.46, 16.54],  # paksha
        9: [0, 0, 0, 0, 60, 0, 60], 10: [0, 0, 0, 0, 0, 0, 15], 11: [0, 0, 0, 30, 0, 0, 0],
        12: [0, 0, 0, 45, 0, 0, 0], 13: [0, 60, 0, 0, 0, 0, 0],
        14: [38.12, 43.44, 1.84, 41.25, 59.4, 23.75, 13.75],   # ayana
        17: [0, 0, 22.23, 2.30, 35.26, 5.95, 21.14],           # chesta
        19: [15.86, -21.73, 0.95, 15.64, -16.04, 18.47, 7.21],  # drik
    }),
    ((1981, 9, 13, 1.5), 28 + 39 / 60, 77 + 13 / 60, 1 | 0x10000, {  # moolatrikona by sign
        1: [127.5, 30, 135, 120, 58.13, 150, 82.5],
        2: [15, 0, 15, 0, 0, 15, 0],
        6: [6.59, 12.22, 20.99, 31.97, 31.99, 53.29, 26.67],   # dig
        7: [6.1, 53.9, 53.9, 60, 6.1, 6.1, 53.9],
        8: [5.62, 108.76, 5.62, 54.38, 54.38, 54.38, 5.62],
        9: [0, 0, 0, 0, 60, 60, 0], 10: [0, 0, 15, 0, 0, 0, 0], 11: [0, 0, 30, 0, 0, 0, 0],
        12: [0, 0, 0, 0, 0, 0, 45],
        14: [70.08, 43.19, 53.56, 37.10, 22.94, 15.41, 35.04],
        17: [0, 0, 20.93, 28.76, 8.43, 28.18, 5.05],
        19: [11.24, -0.32, -5.10, 4.29, 4.32, -2.86, 5.82],
        20: [331.67, 346.35, 396.98, 539.57, 376.23, 455.45, 391.98],  # totals
    }),
]
BOOK_NOTES = '''Left out: Raman's Mars dig bala (printed 64.30, above the 60 maximum:
the 193 degree arc was not reduced to 167; 55.4 here),
and Raman's illustrative yuddha bala (Mercury and Jupiter are 97 degrees
apart). Jain counts moolatrikona by the whole sign, so his example is run
with VV_MOOLATRIKONA_BY_SIGN.'''


def books(lib):
    lib.vv_julday.argtypes = [I, I, I, D, I, P(D)]
    out, jd = (D * 168)(), D()
    for (y, m, d, h), lat, lon, mode, expected in BOOKS:
        assert lib.vv_julday(y, m, d, 0.0, 1, ct.byref(jd)) == 0
        assert lib.vv_shadbala(jd.value + (h - 5.5) / 24, lat, lon, mode, out) == 0
        for k, values in expected.items():
            for p, want in enumerate(values):
                if want is None:
                    continue
                got = out[24 * p + k]
                assert abs(got - want) <= 1.0, (y, k, p, got, want)
    print('2 worked examples (Raman, Jain): components within 1 virupa')
    bhava_book(lib)


# V. P. Jain's bhava bala of the same chart: bhavadhipati + dig + drishti
# (he adds no occupation or rising-sign terms; those are separate here).
# Run with VV_MOOLATRIKONA_BY_SIGN, as Jain counts it. Left out: bhava 9
# (printed total 390.63, 30 below the sum of its own lord's shadbala, dig
# and drishti; unexplained).
JAIN_BHAVA = {1: (60, 18.56, 618.13), 2: (40, 8.41, 394.76), 3: (None, None, 354.61),
              4: (30, None, 575.50), 5: (20, None, 464.20), 6: (50, None, 454.07),
              7: (30, 68.73, 474.96), 8: (20, 73.67, 485.65), 10: (0, None, 450.12),
              11: (50, None, 535.35), 12: (40, 95.35, 590.80)}


def bhava_book(lib):
    lib.vv_bhava_bala.argtypes = [D, D, D, I, P(D)]
    jd, out = D(), (D * 72)()
    assert lib.vv_julday(1981, 9, 13, 0.0, 1, ct.byref(jd)) == 0
    assert lib.vv_bhava_bala(jd.value - 4 / 24, 28 + 39 / 60, 77 + 13 / 60, 1 | 0x10000, out) == 0
    for house, (dig, drishti, total) in JAIN_BHAVA.items():
        r = out[6 * (house - 1):6 * house]
        assert dig is None or r[1] == dig, (house, r[1])
        if drishti is not None:
            assert abs(r[2] - drishti) <= 0.1, (house, r[2])
        assert abs(r[0] + r[1] + r[2] - total) <= 1.0, (house, r[0] + r[1] + r[2])
    print("Jain's bhava bala: 11 bhavas within 1 virupa")
    # The option changes only moolatrikona: BPHS's degrees give the Sun and
    # Mercury (outside their ranges) 15 less saptavargaja here.
    plain, by_sign = (D * 168)(), (D * 168)()
    assert lib.vv_shadbala(jd.value - 4 / 24, 28.65, 77.2, 1, plain) == 0
    assert lib.vv_shadbala(jd.value - 4 / 24, 28.65, 77.2, 1 | 0x10000, by_sign) == 0
    assert [round(by_sign[24 * p + 1] - plain[24 * p + 1], 9) for p in range(7)] == \
        [15, 0, 0, 15, 0, 0, 0]


if __name__ == '__main__':
    main(sys.argv[1])
