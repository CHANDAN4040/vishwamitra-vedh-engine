#!/usr/bin/env python3
"""Special lagnas (vv_special_lagnas) and avasthas (vv_avasthas).

Special lagnas are checked against Jagannatha Hora's values for 7 Dec
1996, 10:34 IST, Chennai, Lahiri (as recorded in PyJHora's tests), and the
Bhrigu bindu for a second chart. The avasthas of B. V. Raman's chart
(16 Oct 1918, 14:22:16 IST, 13 N 77 35 E, Raman ayanamsa) were worked by
hand from BPHS 45; random charts check the rules' invariants.
No network or third-party modules.
"""
import ctypes as ct
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
LAHIRI, RAMAN, SUN_AT_BIRTH = 1, 3, 131072


def dms(sign, d, m, s):
    return sign * 30 + d + m / 60 + s / 3600


def close(a, b, arcmin):
    return abs((a - b + 180) % 360 - 180) * 60 <= arcmin


def ut(lib, y, m, d, hours, tz):
    jd = D()
    assert lib.vv_julday(y, m, d, 0.0, 1, ct.byref(jd)) == 0
    return jd.value + (hours - tz) / 24


def special(lib):
    lib.vv_special_lagnas.argtypes = [D, D, D, I, P(D)]
    out = (D * 15)()
    jd = ut(lib, 1996, 12, 7, 10 + 34 / 60, 5.5)
    chennai = (13.0878, 80.2785)
    # Jagannatha Hora counts the time-based lagnas from the Sun at birth.
    assert lib.vv_special_lagnas(jd, *chennai, LAHIRI | SUN_AT_BIRTH, out) == 0
    jhora = {0: dms(9, 24, 23, 46), 1: dms(11, 27, 17, 37), 2: dms(6, 5, 53, 11),
             3: dms(1, 18, 50, 59)}
    for k, want in jhora.items():
        assert close(out[k], want, 2.0), (k, out[k], want)
    assert lib.vv_special_lagnas(jd, *chennai, LAHIRI, out) == 0
    jhora = {5: dms(10, 0, 20, 25),   # Sree lagna
             6: dms(9, 6, 57, 34),    # Indu lagna (Capricorn, the Moon's degree)
             7: dms(8, 22, 25, 59),   # Varnada lagna
             8: dms(5, 23, 45, 24),   # Bhrigu bindu
             9: dms(5, 1, 51, 29),    # Yogi point
             10: dms(11, 8, 31, 29)}  # Avayogi point
    for k, want in jhora.items():
        assert close(out[k], want, 1.0), (k, out[k], want)
    # Yogi point in Uttara Phalguni (Sun), sign Virgo (Mercury); avayogi in
    # Uttara Bhadrapada (Saturn).
    assert out[11:14] == [0, 2, 6]
    # Classical: from the Sun at sunrise, so 10.6' (the Sun's motion since
    # sunrise) behind for every time-based lagna.
    at_birth = (D * 15)()
    assert lib.vv_special_lagnas(jd, *chennai, LAHIRI | SUN_AT_BIRTH, at_birth) == 0
    for k in range(5):
        assert 0.15 < (at_birth[k] - out[k]) % 360 < 0.2
    jd = ut(lib, 2024, 12, 7, 14 + 51 / 60 + 1 / 3600, 5.5)
    assert lib.vv_special_lagnas(jd, *chennai, LAHIRI, out) == 0
    assert close(out[8], dms(4, 22, 3, 48), 0.5), out[8]
    # Rates: across an hour the bhava, hora, ghati and vighati lagnas move
    # 15, 30, 75 and 300 degrees (all from the same sunrise Sun).
    later = (D * 15)()
    jd = ut(lib, 2001, 3, 3, 15.0, 5.5)
    assert lib.vv_special_lagnas(jd, 28.6, 77.2, LAHIRI, out) == 0
    assert lib.vv_special_lagnas(jd + 1 / 24, 28.6, 77.2, LAHIRI, later) == 0
    for k, rate in enumerate((15, 30, 75, 300)):
        assert abs((later[k] - out[k] - rate + 180) % 360 - 180) < 1e-4, k
    assert lib.vv_special_lagnas(jd, 89.5, 0, LAHIRI, out) in (0, -2)
    print("special lagnas: Jagannatha Hora's values within 2'")


def avasthas(lib):
    lib.vv_avasthas.argtypes = [D, D, D, I, P(D)]
    lib.vv_chart_ex.argtypes = [D, D, D, I, I, P(D)]
    out = (D * 28)()
    jd = ut(lib, 1918, 10, 16, 14 + 22 / 60 + 16 / 3600, 5.5)
    assert lib.vv_avasthas(jd, 13.0, 77 + 35 / 60, RAMAN, out) == 0
    by_hand = [[1, 3, 16, 20], [2, 2, 32, 0], [2, 1, 66, 1], [1, 2, 260, 49],
               [5, 3, 128, 20], [2, 3, 4, 16], [1, 3, 16, 4]]
    assert [[int(x) for x in out[4 * p:4 * p + 4]] for p in range(7)] == by_hand
    rng, chart = random.Random(45), (D * 17)()
    slot = [0, 1, 4, 2, 5, 3, 6]
    for _ in range(200):
        jd = 2415020.5 + rng.uniform(0, 73000)
        lat, lon = rng.uniform(-55, 55), rng.uniform(-180, 180)
        assert lib.vv_avasthas(jd, lat, lon, LAHIRI, out) == 0
        assert lib.vv_chart_ex(jd, lat, lon, LAHIRI, 0, chart) == 0
        for p in range(7):
            bal, jag, deep, lajja = (int(x) for x in out[4 * p:4 * p + 4])
            lon_p = chart[1 + 2 * slot[p]] % 360
            sign, deg = int(lon_p // 30), lon_p % 30
            span = min(int(deg // 6), 4)
            assert bal == 1 + (span if sign % 2 == 0 else 4 - span)
            assert jag in (1, 2, 3) and 0 < deep < 512 and 0 <= lajja < 64
            # Exactly one of the sign states (own or one compound relation).
            assert bin(deep & (2 | 4 | 8 | 16 | 32 | 128)).count('1') == 1
            assert (jag == 1) == bool(deep & (1 | 2))
            assert not (deep & 256) or p != 0
    print('avasthas: Raman chart by hand, rules over 200 charts')


def main(path):
    lib = ct.CDLL(path)
    lib.vv_julday.argtypes = [I, I, I, D, I, P(D)]
    special(lib)
    avasthas(lib)


if __name__ == '__main__':
    main(sys.argv[1])
