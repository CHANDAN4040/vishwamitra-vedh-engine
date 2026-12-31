"""Check vargas against the rules of Brihat Parashara Hora Shastra written
out independently (sign by sign, as the text states them), the further
divisions 5, 6, 8 and 11 against P. V. R. Narasimha Rao's wording (Vedic
Astrology: An Integrated Approach, 6.2.5-6.2.11), the parivritti schemes
of vv_varga_ex against their definition, and the upagrahas against their
definitions. No network or third-party modules."""
import ctypes as ct
import math
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
AR, TA, GE, CN, LE, VI, LI, SC, SG, CP, AQ, PI = range(12)
MOVABLE, FIXED, DUAL = (AR, CN, LI, CP), (TA, LE, SC, AQ), (GE, VI, SG, PI)


def first_sign(n, s):
    """Sign of the first part of sign s in varga n, as BPHS words it."""
    odd = s % 2 == 0
    if n == 3:
        return s
    if n == 7:
        return s if odd else (s + 6) % 12
    if n == 9:  # movable from itself, fixed from the 9th, dual from the 5th
        return s if s in MOVABLE else (s + 8) % 12 if s in FIXED else (s + 4) % 12
    if n == 10:
        return s if odd else (s + 8) % 12
    if n in (12, 60):
        return s
    if n in (16, 45):
        return AR if s in MOVABLE else LE if s in FIXED else SG
    if n == 20:
        return AR if s in MOVABLE else SG if s in FIXED else LE
    if n == 24:
        return LE if odd else CN
    if n == 27:  # fire from Aries, earth from Cancer, air from Libra, water from Capricorn
        return [AR, CN, LI, CP][s % 4]
    if n == 40:
        return AR if odd else LI
    if n == 6:  # "starting from Ar or Li, based on whether the rasi is odd or even"
        return AR if odd else LI
    if n == 8:  # "starting from Ar, Sg or Le" for movable, fixed, dual
        return AR if s in MOVABLE else SG if s in FIXED else LE
    if n == 11:  # count Ar to the rasi, then as many back from Ar
        return (AR - s) % 12
    raise ValueError(n)


def expected(n, lon):
    s, deg = int(lon // 30), lon % 30
    odd = s % 2 == 0
    if n == 1:
        return s, deg / 30
    if n == 2:
        first_half = deg < 15
        sign = (LE if first_half else CN) if odd else (CN if first_half else LE)
        return sign, (deg % 15) / 15
    if n == 30:
        table = ([(5, AR), (10, AQ), (18, SG), (25, GE), (30, LI)] if odd else
                 [(5, TA), (12, VI), (20, PI), (25, CP), (30, SC)])
        low = 0
        for high, sign in table:
            if deg < high:
                return sign, (deg - low) / (high - low)
            low = high
    if n == 81:  # the navamsha of the navamsha
        s9, f9 = expected(9, lon)
        return expected(9, 30 * s9 + 30 * f9)
    if n == 5:  # "Ar, Aq, Sg, Ge and Li" in odd rasis, "Ta, Vi, Pi, Cp and Sc" in even
        part, frac = divmod(deg / 6, 1)
        return ([AR, AQ, SG, GE, LI] if odd else [TA, VI, PI, CP, SC])[int(part)], frac
    if n == 4:  # kendras: 1st, 4th, 7th, 10th
        part = int(deg // 7.5)
        return (s + 3 * part) % 12, (deg % 7.5) / 7.5
    part, frac = divmod(deg * n / 30, 1)
    step = 4 if n == 3 else 1  # drekkana: 1st, 5th, 9th
    return (first_sign(n, s) + step * int(part)) % 12, frac


def main(path):
    lib = ct.CDLL(path)
    lib.vv_varga.argtypes = [D, I, P(D)]
    lib.vv_varga_chart.argtypes = [D, D, D, I, I, I, P(D)]
    lib.vv_upagrahas.argtypes = [D, D, D, I, P(D)]
    lib.vv_chart_ex.argtypes = [D, D, D, I, I, P(D)]
    lib.vv_hindu_day.argtypes = [D, D, D, I, P(D)]
    lib.vv_muhurta.argtypes = [D, D, D, P(D)]
    lib.vv_julday.argtypes = [I, I, I, D, I, P(D)]
    lib.vv_ashtakavarga.argtypes = [D, D, D, I, P(D)]
    rng = random.Random(15122026)
    out = (D * 2)()
    for angle in (-1e-14, -1e-15, -1e-300):
        assert lib.vv_varga(angle, 9, out) == 0
        assert out[0] == 12 and 330 <= out[1] < 360, out[:]
        flags = (D * 6)()
        assert lib.vv_navamsa_flags(D(angle), 0, D(0), flags) == 0
        assert flags[:2] == [12, 12]
    divisions = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 16, 20, 24, 27, 30, 40, 45, 60, 81]
    lons = [rng.uniform(0, 360) for _ in range(5000)]
    # Part edges, where rounding matters most.
    lons += [30 * s + 30 * k / n + e for s in range(12) for n in (9, 60)
             for k in range(n) for e in (1e-9, 0.5 * 30 / n)]
    for n in divisions:
        for lon in lons:
            assert lib.vv_varga(lon, n, out) == 0
            sign, frac = expected(n, lon)
            assert int(out[0]) == sign + 1, (n, lon, out[0], sign + 1)
            want = 30 * sign + 30 * frac
            assert abs((out[1] - want + 180) % 360 - 180) < 1e-6, (n, lon, out[1], want)
    for bad in (0, 13, 108, -9):
        assert lib.vv_varga(10, bad, out) != 0
    # Worked examples: Taurus 0° is Capricorn navamsha, Gemini 0° Libra,
    # Aries 29°59' is the 60th shashtyamsha, counted from Aries: Pisces.
    # Taurus 15° is the 2nd drekkana, Virgo; Sagittarius 5° is Saturn's
    # trimshamsha (Aquarius), 10° Jupiter's (Sagittarius).
    for lon, n, sign in ((30, 9, CP), (60, 9, LI), (29.99, 60, PI), (45, 3, VI), (245, 30, AQ), (250, 30, SG)):
        assert lib.vv_varga(lon, n, out) == 0 and int(out[0]) == sign + 1, (lon, n, out[0])

    jd = D()
    lib.vv_julday(2026, 1, 14, 6.5, 1, ct.byref(jd))
    delhi = (28.6139, 77.209)
    chart, vchart = (D * 17)(), (D * 20)()
    assert lib.vv_chart_ex(jd.value, *delhi, 1, 1, chart) == 0
    assert lib.vv_varga_chart(jd.value, *delhi, 1, 1, 9, vchart) == 0
    points = [chart[0]] + [chart[1 + 2 * i] for i in range(8)] + [(chart[15] + 180) % 360]
    for i, lon in enumerate(points):
        lib.vv_varga(lon, 9, out)
        assert vchart[2 * i] == out[0] and abs(vchart[2 * i + 1] - out[1]) < 1e-9
    assert lib.vv_varga_chart(jd.value, *delhi, 1, 1, 13, vchart) != 0

    # Parivritti schemes: part p of sign s in sign (n s + p) mod 12, and
    # for the even-reversed scheme the parts of even signs taken backwards.
    # BPHS's own D9, D27 and D81 are parivritti.
    lib.vv_varga_ex.argtypes = [D, I, I, P(D)]
    lib.vv_varga_chart_ex.argtypes = [D, D, D, I, I, I, I, P(D)]
    ex = (D * 2)()
    for angle in range(30, 60, 5):
        assert lib.vv_varga_ex(angle, 6, 2, ex) == 0
        assert ex[0] == 12 - (angle - 30) // 5
        assert 30 * (ex[0] - 1) <= ex[1] < 30 * ex[0], ex[:]
    # Day/night Hora, first and second halves from Aries to Pisces.
    halves = [(8,10), (2,12), (6,1), (4,7), (5,3), (3,4),
              (7,5), (1,6), (12,2), (10,8), (11,9), (9,11)]
    for sign, pair in enumerate(halves):
        for degree in (0, 7.5, 14.9999, 15, 24, 29.9999):
            assert lib.vv_varga_ex(sign*30 + degree, 2, 7, ex) == 0
            target = pair[int(degree >= 15)]
            assert ex[0] == target and abs(ex[1] - (30*(target-1) + 2*(degree%15))) < 1e-9
    for angle, target in ((354,11), (174,4), (224,1)):
        assert lib.vv_varga_ex(angle, 2, 7, ex) == 0 and ex[0] == target
    assert lib.vv_varga_ex(10, 9, 7, ex) == -1
    reverse_stars = {4,5,6,10,11,12,16,17,18,22,23,24}
    partners = [8,7,6,4,5,3,2,1,12,11,10,9]
    for pada in range(108):
        angle = (pada + 0.5) * 360 / 108
        target = partners[pada % 12] if pada // 4 + 1 in reverse_stars else pada % 12 + 1
        assert lib.vv_varga_ex(angle, 9, 8, ex) == 0
        assert ex[0] == target and abs(ex[1] - (30*target - 15)) < 1e-9
    for scheme, starts in [(9,[10,12,2,4,6,8]), (10,[6,8,10,12,2,4])]:
        for sign in range(12):
            for part in range(10):
                want_sign = (sign+part)%12+1 if sign%2 == 0 else (starts[sign//2]-part-1)%12+1
                for degrees in (0, 1.5):
                    assert lib.vv_varga_ex(30*sign+3*part+degrees, 10, scheme, ex) == 0
                    assert ex[:] == [want_sign, (want_sign-1)*30+degrees*10]
    for scheme, invalid in [(8,10),(9,9),(10,9),(11,10)]:
        assert lib.vv_varga_ex(0, invalid, scheme, ex) == -1
    for n in (2, 3, 9, 27, 81, 108, 144, 150, 300):
        for lon in lons[:2000]:
            s, deg = int(lon // 30), lon % 30
            part, frac = divmod(deg * n / 30, 1)
            part = int(part)
            assert lib.vv_varga_ex(lon, n, 1, ex) == 0
            assert int(ex[0]) == (n * s + part) % 12 + 1, (n, lon)
            assert abs(ex[1] - 30 * ((n * s + part) % 12) - 30 * frac) < 1e-6
            if s % 2:
                part, frac = n - 1 - part, 1 - frac
            assert lib.vv_varga_ex(lon, n, 2, ex) == 0
            assert int(ex[0]) == (n * s + part) % 12 + 1, (n, lon)
            if n in (9, 27, 81):
                lib.vv_varga(lon, n, out)
                lib.vv_varga_ex(lon, n, 1, ex)
                assert list(out) == list(ex), (n, lon)
    for lon in lons[:500]:
        lib.vv_varga(lon, 11, out)
        lib.vv_varga_ex(lon, 11, 0, ex)
        assert list(out) == list(ex)
    # Somanatha: odd signs on from Aries, even signs back from Pisces, the
    # k-th pair of signs taking parts n k ... (written out as two running
    # counters, as the scheme is described).
    for n in (2, 3, 4, 9, 108):
        up, down, table = 0, 11, {}
        for pair in range(6):
            table[2 * pair] = [(up + p) % 12 for p in range(n)]
            table[2 * pair + 1] = [(down - p) % 12 for p in range(n)]
            up, down = (up + n) % 12, (down - n) % 12
        for lon in lons[:1500]:
            s_, deg = int(lon // 30), lon % 30
            assert lib.vv_varga_ex(lon, n, 3, ex) == 0
            assert int(ex[0]) == table[s_][int(deg * n / 30)] + 1, (n, lon)
    # Jagannatha drekkana: Ar (Ar Le Sg), Ta (Cp Ta Vi), Ge (Li Aq Ge),
    # Cn (Cn Sc Pi), repeating by element.
    jag = [(AR, LE, SG), (CP, TA, VI), (LI, AQ, GE), (CN, SC, PI)]
    # Kashinatha hora: the lord's two signs, odd signs first-second.
    kash = {AR: (SC, AR), TA: (LI, TA), GE: (VI, GE), CN: (CN, CN), LE: (LE, LE), VI: (VI, GE),
            LI: (LI, TA), SC: (SC, AR), SG: (PI, SG), CP: (AQ, CP), AQ: (AQ, CP), PI: (PI, SG)}
    # Nadi navamsha: fire from Ar, air from Li forward; earth from Cp,
    # water from Cn backward.
    nadi = {0: (AR, 1), 1: (CP, -1), 2: (LI, 1), 3: (CN, -1)}
    for lon in lons[:3000]:
        s_, deg = int(lon // 30), lon % 30
        assert lib.vv_varga_ex(lon, 3, 4, ex) == 0
        assert int(ex[0]) == jag[s_ % 4][int(deg // 10)] + 1, lon
        assert lib.vv_varga_ex(lon, 2, 5, ex) == 0
        first, second = kash[s_]
        if s_ % 2:
            first, second = second, first
        assert int(ex[0]) == (first if deg < 15 else second) + 1, lon
        assert lib.vv_varga_ex(lon, 9, 6, ex) == 0
        seed, step = nadi[s_ % 4]
        assert int(ex[0]) == (seed + step * int(deg * 9 / 30)) % 12 + 1, lon
    for bad in ((10, 0, 1), (10, 301, 1), (10, 9, 7), (10, 108, 0), (math.nan, 9, 1),
                (10, 9, 4), (10, 3, 5), (10, 3, 6)):
        assert lib.vv_varga_ex(*bad, ex) != 0, bad
    assert lib.vv_varga_chart_ex(jd.value, *delhi, 1, 1, 150, 1, vchart) == 0
    for i, lon in enumerate(points):
        lib.vv_varga_ex(lon, 150, 1, ex)
        assert vchart[2 * i] == ex[0] and abs(vchart[2 * i + 1] - ex[1]) < 1e-9

    # Upagrahas: Wednesday 14 January 2026 at 10:00 IST, New Delhi (day).
    up, day, mu = (D * 13)(), (D * 12)(), (D * 14)()
    moment = jd.value - 6.5 / 24 + 4.5 / 24
    assert lib.vv_upagrahas(moment, *delhi, 1, up) == 0
    assert lib.vv_hindu_day(moment, *delhi, 1, day) == 0
    assert lib.vv_muhurta(moment, *delhi, mu) == 0
    assert lib.vv_chart_ex(mu[4], *delhi, 1, 0, chart) == 0
    assert abs(up[0] - chart[0]) < 3e-6  # Gulika rises as Gulika kaal begins
    assert lib.vv_chart_ex(day[0] + (day[1] - day[0]) * 14 / 30, *delhi, 1, 0, chart) == 0
    assert abs(up[3] - chart[0]) < 3e-6  # Kerala Mandi: 14 ghatikas on Budhavara
    assert lib.vv_chart_ex(moment, *delhi, 1, 0, chart) == 0
    sun = chart[1]

    def near(a, b):
        # Sunrise and sunset searches started from different moments agree
        # to about 0.1 ms, which moves the ascendant by under 0.01".
        return abs((a - b + 180) % 360 - 180) < 3e-6

    assert near(up[4], sun + 133 + 1 / 3) and near(up[4] + up[5], 0)
    assert near(up[6], up[5] + 180) and near(up[6] + up[7], 0)
    assert near(up[8], sun - 30)  # Upaketu is 30° behind the Sun
    # Kala rises at the start of the Sun's part; on Budhavara the day's
    # parts run Mercury, Jupiter, Venus, Saturn, Sun, Moon, Mars.
    part = (day[1] - day[0]) / 8
    for k, index in ((9, 4), (10, 6), (11, 0), (12, 1)):
        assert lib.vv_chart_ex(day[0] + index * part, *delhi, 1, 0, chart) == 0
        assert near(up[k], chart[0]), k
    # At night the parts run from the fifth lord: on Budhavara night the
    # Sun, Moon, Mars, Mercury, Jupiter, Venus, Saturn, so Saturn's is 7th.
    assert lib.vv_upagrahas(day[1] + 0.01, *delhi, 1, up) == 0
    night_part = (day[2] - day[1]) / 8
    assert lib.vv_chart_ex(day[1] + 6 * night_part, *delhi, 1, 0, chart) == 0
    assert near(up[0], chart[0]), (up[0], chart[0], day[0], day[1], day[2])
    check_ashtakavarga(lib, rng)
    print(f'{len(divisions)} vargas over {len(lons)} longitudes; upagrahas; ashtakavarga')


# BPHS benefic places, written as the text lists them: for each planet's
# ashtakavarga, the houses from Sun, Moon, Mars, Mercury, Jupiter, Venus,
# Saturn and the Lagna.
BAV = {
    'Sun': [[1, 2, 4, 7, 8, 9, 10, 11], [3, 6, 10, 11], [1, 2, 4, 7, 8, 9, 10, 11],
            [3, 5, 6, 9, 10, 11, 12], [5, 6, 9, 11], [6, 7, 12], [1, 2, 4, 7, 8, 9, 10, 11],
            [3, 4, 6, 10, 11, 12]],
    'Moon': [[3, 6, 7, 8, 10, 11], [1, 3, 6, 7, 10, 11], [2, 3, 5, 6, 9, 10, 11],
             [1, 3, 4, 5, 7, 8, 10, 11], [1, 4, 7, 8, 10, 11, 12], [3, 4, 5, 7, 9, 10, 11],
             [3, 5, 6, 11], [3, 6, 10, 11]],
    'Mars': [[3, 5, 6, 10, 11], [3, 6, 11], [1, 2, 4, 7, 8, 10, 11], [3, 5, 6, 11],
             [6, 10, 11, 12], [6, 8, 11, 12], [1, 4, 7, 8, 9, 10, 11], [1, 3, 6, 10, 11]],
    'Mercury': [[5, 6, 9, 11, 12], [2, 4, 6, 8, 10, 11], [1, 2, 4, 7, 8, 9, 10, 11],
                [1, 3, 5, 6, 9, 10, 11, 12], [6, 8, 11, 12], [1, 2, 3, 4, 5, 8, 9, 11],
                [1, 2, 4, 7, 8, 9, 10, 11], [1, 2, 4, 6, 8, 10, 11]],
    'Jupiter': [[1, 2, 3, 4, 7, 8, 9, 10, 11], [2, 5, 7, 9, 11], [1, 2, 4, 7, 8, 10, 11],
                [1, 2, 4, 5, 6, 9, 10, 11], [1, 2, 3, 4, 7, 8, 10, 11], [2, 5, 6, 9, 10, 11],
                [3, 5, 6, 12], [1, 2, 4, 5, 6, 7, 9, 10, 11]],
    'Venus': [[8, 11, 12], [1, 2, 3, 4, 5, 8, 9, 11, 12], [3, 5, 6, 9, 11, 12],
              [3, 5, 6, 9, 11], [5, 8, 9, 10, 11], [1, 2, 3, 4, 5, 8, 9, 10, 11],
              [3, 4, 5, 8, 9, 10, 11], [1, 2, 3, 4, 5, 8, 9, 11]],
    'Saturn': [[1, 2, 4, 7, 8, 10, 11], [3, 6, 11], [3, 5, 6, 10, 11, 12],
               [6, 8, 9, 10, 11, 12], [5, 6, 11, 12], [6, 11, 12], [3, 5, 6, 11],
               [1, 3, 4, 6, 10, 11]],
}
TOTALS = {'Sun': 48, 'Moon': 49, 'Mars': 39, 'Mercury': 54, 'Jupiter': 56, 'Venus': 52,
          'Saturn': 39}


def check_ashtakavarga(lib, rng):
    chart, out = (D * 17)(), (D * 96)()
    # enum vv_body order of the output rows; chart order of vv_chart_ex.
    rows = ['Sun', 'Moon', 'Mercury', 'Venus', 'Mars', 'Jupiter', 'Saturn']
    contributors = ['Sun', 'Moon', 'Mars', 'Mercury', 'Jupiter', 'Venus', 'Saturn', 'Lagna']
    for name, houses in BAV.items():
        assert sum(map(len, houses)) == TOTALS[name], name
    for _ in range(200):
        jd = 2415020.5 + rng.uniform(0, 73000)
        lat, lon, mode = rng.uniform(-60, 60), rng.uniform(-180, 180), rng.choice([1, 2, 3])
        assert lib.vv_chart_ex(jd, lat, lon, mode, 0, chart) == 0
        place = dict(zip(rows, (int(chart[1 + 2 * i] // 30) for i in range(7))))
        place['Lagna'] = int(chart[0] // 30)
        assert lib.vv_ashtakavarga(jd, lat, lon, mode, out) == 0
        sav = [0] * 12
        for r, name in enumerate(rows):
            bav = [0] * 12
            for who, houses in zip(contributors, BAV[name]):
                for h in houses:
                    bav[(place[who] + h - 1) % 12] += 1
            assert [int(x) for x in out[12 * r:12 * r + 12]] == bav, (name, bav)
            assert sum(bav) == TOTALS[name]
            sav = [a + b for a, b in zip(sav, bav)]
        assert [int(x) for x in out[84:96]] == sav and sum(sav) == 337


def check_new_rules(lib):
    lib.vv_navamsa_flags.argtypes = [D, I, D, P(D)]
    flags = (D * 6)()
    for sign in range(12):
        for part in range(1, 10):
            lon = 30 * sign + (part - .5) * 30 / 9
            assert lib.vv_navamsa_flags(lon, 0, 0, flags) == 0
            nav, _ = expected(9, lon)
            assert flags[:4] == [sign + 1, nav + 1, sign == nav,
                                  part in ((7, 9), (3, 5), (6, 8), (1, 3))[sign % 4]]
    assert lib.vv_navamsa_flags(44, 0, 0, flags) == 0 and flags[:] == [2, 2, 1, 1, 14, 1]
    assert lib.vv_navamsa_flags(84, 1, 0, flags) == 0 and flags[4:] == [24, 1]
    assert lib.vv_navamsa_flags(84, 0, 0, flags) == 0 and flags[4:] == [18, 0]

    lib.vv_gandanta.argtypes = [D, I, D, P(D)]
    lib.vv_next_panchang.argtypes = [I, I, I, D, D, P(D)]
    event, knot = (D * 2)(), (D * 5)()
    for star, junction in ((1, 0), (10, 120), (19, 240)):
        assert lib.vv_next_panchang(1, star, 1, 2451545, 2451580, event) == 0
        for minutes in (-49, -47, 47, 49):
            assert lib.vv_gandanta(event[0] + minutes / 1440, 1, 0, knot) == 0
            assert knot[0] == (star if minutes > 0 else (star - 2) % 27 + 1)
            assert knot[1:4] == [1, abs(minutes) < 48, junction]
            assert abs(knot[4] - event[0]) < 1e-6
        assert lib.vv_gandanta(event[0] + .2, 1, .1, knot) == 0 and knot[2] == 0
        assert lib.vv_gandanta(event[0] + .01, 1, 1, knot) == 0 and knot[2] == 1

    lib.vv_chart_ex.argtypes = [D, D, D, I, I, P(D)]
    lib.vv_ashtakavarga.argtypes = [D, D, D, I, P(D)]
    lib.vv_shodhya_pinda.argtypes = [D, D, D, I, I, P(D)]
    chart, bav, result = (D * 17)(), (D * 96)(), (D * 27)()
    for jd in range(2451545, 2451573):
        assert lib.vv_ashtakavarga(jd, 28.61, 77.21, 1, bav) == 0
        assert lib.vv_chart_ex(jd, 28.61, 77.21, 1, 0, chart) == 0
        signs = [int(chart[1 + 2*i] // 30) for i in range(7)]
        for body in range(7):
            assert lib.vv_shodhya_pinda(jd, 28.61, 77.21, 1, body, result) == 0
            raw = bav[12*body:12*(body+1)]
            trines = [v - min(raw[i % 4::4]) for i, v in enumerate(raw)]
            assert result[:12] == trines
            reduced = trines.copy()
            for a, b in ((AR, SC), (TA, LI), (GE, VI), (SG, PI), (CP, AQ)):
                if not all((reduced[a], reduced[b])):
                    continue
                filled = set((a, b)) & set(signs)
                if not filled:
                    reduced[a] = reduced[b] = min(reduced[a], reduced[b]) if reduced[a] != reduced[b] else 0
                elif len(filled) == 1:
                    occupied = filled.pop()
                    vacant = a + b - occupied
                    reduced[vacant] = max(0, reduced[vacant] - reduced[occupied])
            rashi = sum(a*b for a, b in zip(reduced, (7, 10, 8, 4, 10, 6, 7, 8, 9, 5, 11, 12)))
            graha = sum(reduced[s] * w for s, w in zip(signs, (5, 5, 5, 7, 8, 10, 5)))
            assert result[12:] == reduced + [rashi, graha, rashi + graha]


if __name__ == '__main__':
    main(sys.argv[1])
    check_new_rules(ct.CDLL(sys.argv[1]))
