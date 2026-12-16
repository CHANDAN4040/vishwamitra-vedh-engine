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
    assert lib.vv_dasha(birth, 7, 1, 0, birth, out) != 0
    assert lib.vv_dasha(birth, 0, 1, -1, birth, out) != 0
    print('300 births: Vimshottari and Yogini chains and lists match the textbook arithmetic')


if __name__ == '__main__':
    main(sys.argv[1])
