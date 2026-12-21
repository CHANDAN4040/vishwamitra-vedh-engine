"""Check Vimshottari and Yogini dashas against the textbook arithmetic
(balance at birth, then sub-periods of M x A / total years, and so on),
computed independently here. No network or third-party modules."""
import ctypes as ct
import math
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
SUN, MOON, MERCURY, VENUS, MARS, JUPITER, SATURN = range(7)
RAHU, KETU = 101, 102
VIMSHOTTARI = [(KETU, 7), (VENUS, 20), (SUN, 6), (MOON, 10), (MARS, 7), (RAHU, 18),
               (JUPITER, 16), (SATURN, 19), (MERCURY, 17)]
YOGINI = [(201 + i, i + 1) for i in range(8)]  # Mangala 1 ... Sankata 8


def textbook(order, total, first, balance_years, birth, jd, year):
    """Running chain at jd: mahadasha by walking the years from the
    balance, then sub-periods of M*A/total, M*A*P/total^2 ..."""
    n = len(order)
    # Mahadasha: the first runs only its balance after birth.
    i, t = first, birth + balance_years * year - order[first][1] * year
    while t + order[i][1] * year <= jd:
        t += order[i][1] * year
        i = (i + 1) % n
    chain = [(order[i][0], t, t + order[i][1] * year)]
    product, start, lord = order[i][1], t, i
    for depth in range(1, 5):
        k = lord
        while True:
            years = product * order[k][1] / total ** depth
            if start + years * year > jd:
                break
            start += years * year
            k = (k + 1) % n
        chain.append((order[k][0], start, start + years * year))
        product, lord = product * order[k][1], k
    return chain


def check_conditional(lib):
    # BPHS 46.24–43. Tables are listed here in the published order.
    systems = [
        (116, [SUN, MARS, JUPITER, SATURN, KETU, MOON, MERCURY, VENUS], list(range(11, 19)), 8),
        (112, [SUN, JUPITER, KETU, MERCURY, RAHU, MARS, SATURN, MOON], list(range(7, 22, 2)), 27),
        (105, [SUN, MERCURY, SATURN, MARS, VENUS, MOON, JUPITER], list(range(12, 19)), 17),
        (100, [SUN, MOON, VENUS, MERCURY, JUPITER, MARS, SATURN], [5, 5, 10, 10, 20, 20, 30], 27),
        (84, [SUN, MOON, MARS, MERCURY, JUPITER, VENUS, SATURN], [12] * 7, 15),
        (72, [SUN, MOON, MARS, MERCURY, JUPITER, VENUS, SATURN, RAHU], [9] * 8, 19),
        (60, [JUPITER, SUN, MARS, MOON, MERCURY, VENUS, SATURN, RAHU], [10] * 3 + [6] * 5, 1),
        (36, [MOON, SUN, JUPITER, MARS, MERCURY, SATURN, VENUS, RAHU], list(range(1, 9)), 22),
    ]
    rng = random.Random(4624)
    p, out, periods = (D * 12)(), (D * 15)(), (D * 27)()
    for _ in range(150):
        birth = 2451545 + rng.uniform(-30000, 30000)
        jd = birth + rng.uniform(0, 105) * 365.25
        assert lib.vv_panchang(birth, 1, p) == 0
        nak = int(p[2])
        for system, (total, lords, years, anchor) in enumerate(systems, 4):
            if system == 10:
                groups = tuple(map(int, "000111122233344445556667777"))
                first = groups[nak - 1]
                elapsed = (groups[:nak - 1].count(first) + p[3]) / groups.count(first)
            else:
                cycle = list(range(anchor, 28)) + list(range(1, anchor))
                if system == 5:
                    cycle = list(range(27, 0, -1))
                first = cycle.index(nak) % len(lords)
                elapsed = p[3]
            expected = textbook(list(zip(lords, years)), total, first, (1 - elapsed) * years[first],
                                birth, jd, 365.25)
            assert lib.vv_dasha(birth, system, 1, 0, jd, out) == 0
            for k, (lord, start, end) in enumerate(expected):
                assert out[3*k] == lord and abs(out[3*k+1] - start) < 1e-6
                assert abs(out[3*k+2] - end) < 1e-6
            assert lib.vv_dasha_list(birth, system, 1, 0, jd, 1, periods) == 0
            assert abs(periods[3 * len(lords) - 1] - periods[1] - total * 365.25) < 1e-6

    # Alternate 28-slot table as used by PyJHora, with an Abhijit slot.
    alternate = (JUPITER,) * 3 + (SUN,) * 4 + (MARS,) * 3 + (MOON,) * 4 + \
                (MERCURY,) * 3 + (VENUS,) * 3 + (SATURN,) * 3 + (RAHU,) * 4
    for j in range(150):
        birth = 2451545.0 + .347 * j
        assert lib.vv_panchang(birth, 1, p) == 0
        assert lib.vv_dasha(birth, 12, 1, 0, birth, out) == 0
        assert out[0] == alternate[int(p[2]) - 1]

    # Check eligibility on real charts, including the choice of Cancer D12.
    lib.vv_dasha_applicable.argtypes = [D, D, D, I, I, I, P(I)]
    lib.vv_chart_ex.argtypes = [D, D, D, I, I, P(D)]
    lib.vv_hindu_day.argtypes = [D, D, D, I, P(D)]
    chart, day, flag = (D * 17)(), (D * 12)(), I()
    sign_lords = (MARS, VENUS, MERCURY, MOON, SUN, MERCURY,
                  VENUS, MARS, JUPITER, SATURN, SATURN, JUPITER)
    cases = [set() for _ in systems]
    for i in range(480):
        birth = 2451580 + i * .371
        assert lib.vv_chart_ex(birth, 28.61, 77.21, 1, 0, chart) == 0
        assert lib.vv_hindu_day(birth, 28.61, 77.21, 1, day) == 0
        sign = lambda x: int((x % 360) / 30)
        asc, angle = sign(chart[0]), chart[0] % 30
        rising_lord = sign_lords[asc]
        opposite, tenth = (asc + 6) % 12, (asc + 9) % 12
        pos = lambda planet: sign(chart[1 + 2 * planet])
        navamsa = int((chart[0] % 360) * 9 / 30) % 12
        solar_hora = (asc % 2 == 0) == (angle < 15)
        waxing = (chart[3] - chart[1]) % 360 < 180
        daylight = day[0] <= birth < day[1]
        expected = (solar_hora == waxing, navamsa in (1, 6), asc == 3 and navamsa == 4,
                    asc == navamsa, pos(sign_lords[tenth]) == tenth,
                    pos(rising_lord) == opposite or pos(sign_lords[opposite]) == asc,
                    pos(SUN) == asc, solar_hora == daylight)
        for system, want in enumerate(expected, 4):
            assert lib.vv_dasha_applicable(birth, 28.61, 77.21, 1, system, 0, ct.byref(flag)) == 0
            assert bool(flag.value) == want, (birth, system)
            cases[system - 4].add(want)
        assert lib.vv_dasha_applicable(birth, 28.61, 77.21, 1, 6, 1, ct.byref(flag)) == 0
        assert bool(flag.value) == (asc == 3 and angle < 2.5)
    assert all(states == {True, False} for states in cases), cases


def main(path):
    lib = ct.CDLL(path)
    lib.vv_dasha.argtypes = [D, I, I, D, D, P(D)]
    lib.vv_dasha_list.argtypes = [D, I, I, D, D, I, P(D)]
    lib.vv_panchang.argtypes = [D, I, P(D)]
    lib.vv_julday.argtypes = [I, I, I, D, I, P(D)]
    rng = random.Random(1512)
    out, lst, p = (D * 15)(), (D * 27)(), (D * 12)()
    for _ in range(300):
        birth = 2415020.5 + rng.uniform(0, 73000)
        mode = rng.choice([1, 2, 3])
        year = rng.choice([0, 365.2425, 365.25636, 360])
        jd = birth + rng.uniform(0, 110) * 365.25
        assert lib.vv_panchang(birth, mode, p) == 0
        nak, elapsed = int(p[2]) - 1, p[3]
        for system, order, total, first in ((0, VIMSHOTTARI, 120, nak % 9),
                                            (1, YOGINI, 36, (nak + 3) % 8)):
            days = year or 365.25
            balance = (1 - elapsed) * order[first][1]
            expect = textbook(order, total, first, balance, birth, jd, days)
            assert lib.vv_dasha(birth, system, mode, year, jd, out) == 0
            for level, (lord, start, end) in enumerate(expect):
                got = (int(out[3 * level]), out[3 * level + 1], out[3 * level + 2])
                assert got[0] == lord, (system, level, got, lord)
                assert abs(got[1] - start) < 1e-6 and abs(got[2] - end) < 1e-6, (got, start, end)
                assert got[1] <= jd < got[2]
            # Lists: every level tiles its parent, from the parent's lord.
            for level in range(1, 6):
                assert lib.vv_dasha_list(birth, system, mode, year, jd, level, lst) == 0
                count = len(order)
                assert all(math.isnan(lst[3 * k]) for k in range(count, 9))
                if level > 1:
                    assert int(lst[0]) == int(out[3 * (level - 2)])
                    assert abs(lst[1] - out[3 * (level - 2) + 1]) < 1e-6
                    assert abs(lst[3 * count - 1] - out[3 * (level - 2) + 2]) < 1e-6
                for k in range(1, count):
                    assert abs(lst[3 * k + 1] - lst[3 * k - 1]) < 1e-9
                running = [k for k in range(count) if lst[3 * k + 1] <= jd < lst[3 * k + 2]]
                assert len(running) == 1 and int(lst[3 * running[0]]) == int(out[3 * (level - 1)])
    # A Moon at the middle of Rohini leaves 5 years of the Moon's 10, and
    # Rohini's yogini is Siddha (Ashwini's is Bhramari).
    jd = D()
    lib.vv_julday(2000, 1, 1, 0, 1, ct.byref(jd))
    birth = jd.value
    while True:
        lib.vv_panchang(birth, 1, p)
        if int(p[2]) == 4 and abs(p[3] - 0.5) < 1e-3:
            break
        birth += (((4 - 0.5 + 27) * 360 / 27 - p[10]) % 360) / 13.2 or 0.001
    assert lib.vv_dasha(birth, 0, 1, 0, birth, out) == 0
    assert int(out[0]) == MOON and abs((out[2] - birth) / 365.25 - 5) < 0.02
    assert lib.vv_dasha(birth, 1, 1, 0, birth, out) == 0 and int(out[0]) == 207  # Siddha
    assert lib.vv_dasha(birth, 0, 1, 0, birth - 1e4, out) != 0  # before the first dasha
    assert lib.vv_dasha(birth, 13, 1, 0, birth, out) != 0
    assert lib.vv_dasha(birth, 0, 1, -1, birth, out) != 0
    check_conditional(lib)
    print('300 births: Vimshottari and Yogini chains and lists match the textbook arithmetic')


if __name__ == '__main__':
    main(sys.argv[1])
