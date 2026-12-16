"""Check shadbala components against their definitions and fixed rules.
Reference values from other programs will be added when available; until
then these checks pin the rules, not a particular program's totals.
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
            assert 14 <= r[1] <= 7 * 45 and r[2] in (0, 15, 30) and r[3] in (15, 30, 60)
            assert r[4] in (0, 15) and abs(r[5] - sum(r[0:5])) < 1e-9
            assert 0 <= r[6] <= 60 and 0 <= r[7] <= 60
            assert abs(r[16] - sum(r[7:16])) < 1e-9  # yuddha (r[15]): check_jyotish.py
            assert abs(r[18] - NAISARGIKA[p]) < 1e-9
            assert abs(r[20] - (r[5] + r[6] + r[16] + r[17] + r[18] + r[19])) < 1e-9
            assert abs(r[21] - r[20] / 60) < 1e-12 and r[22] == REQUIRED[p]
            assert 0 <= r[14] <= 60 and 0 <= r[17] <= 120
        # Day and night strength are complementary; Mercury always 60.
        assert abs(rows[SU][7] + rows[MO][7] - 60) < 1e-9 and rows[ME][7] == 60
        assert rows[SU][7] == rows[JU][7] == rows[VE][7]
        assert rows[MO][7] == rows[MA][7] == rows[SA][7]
        # Paksha: benefics and malefics complementary; the Moon doubled.
        assert abs(rows[JU][8] + rows[SU][8] - 60) < 1e-9
        assert rows[JU][8] == rows[VE][8] == rows[ME][8] and rows[SU][8] == rows[MA][8]
        assert 0 <= rows[MO][8] <= 120
        # One lord each for the year, month, day and hora; tribhaga goes to
        # Jupiter and one other planet.
        for k, value in ((10, 15), (11, 30), (12, 45), (13, 60)):
            assert sorted(r[k] for r in rows) == [0] * 6 + [value], k
        assert rows[JU][9] == 60 and sum(r[9] for r in rows) == 120
        # Chesta: the Sun's is its ayana bala, the Moon's its paksha bala.
        assert rows[SU][17] == rows[SU][14] and rows[MO][17] == rows[MO][8]
        # Ayana: Mercury is never below the middle value.
        assert rows[ME][14] >= 30 - 1e-9
    # Polar day: no sunset, no shadbala.
    assert lib.vv_shadbala(2461212.5, 80, 0, 1, out) == -2
    print('150 charts: shadbala components follow their rules')


if __name__ == '__main__':
    main(sys.argv[1])
