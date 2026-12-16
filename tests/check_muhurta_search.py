"""Check vv_muhurta_search: window edges against Drik Panchang's published
Vivah muhurat for New Delhi (2026, with a rule close to its panchang
shuddhi), and every window against an independent evaluation of the rule
just inside and just outside its edges. No network or third-party
modules."""
import ctypes as ct
import math
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
LAHIRI = 1
BHADRA, RAHU, PANCHAK, KHARMAS, ASTA, CHATURMAS, SHUDDHI, DAYTIME, ADHIK = \
    1, 2, 4, 8, 16, 32, 64, 128, 256
DELHI = (28.61, 77.21)


def jd_of(y, m, d, hours=0.0):
    a = (14 - m) // 12
    yy, mm = y + 4800 - a, m + 12 * a - 3
    return d + (153 * mm + 2) // 5 + 365 * yy + yy // 4 - yy // 100 + yy // 400 - 32045.5 + hours / 24


def ist(y, m, d, hh, mi):
    return jd_of(y, m, d, hh + mi / 60 - 5.5)


def call(lib, name, size, types, *args):
    f = getattr(lib, name)
    f.argtypes = types + [P(D)]
    out = (D * size)()
    status = f(*args, out)
    assert status == 0, (name, status)
    return list(out)


def search(lib, start, end, lat, lon, rule):
    out = call(lib, 'vv_muhurta_search', 200, [D, D, D, D, I, I, I, I, I, I],
               start, end, lat, lon, LAHIRI, *rule)
    return [(out[2 * i], out[2 * i + 1]) for i in range(100) if not math.isnan(out[2 * i])]


def passes(lib, jd, lat, lon, rule):
    nak, tit, var, lag, flags = rule
    day = call(lib, 'vv_hindu_day', 12, [D, D, D, I], jd, lat, lon, LAHIRI)
    if not var >> (int(day[3]) - 1) & 1:
        return False
    if flags & DAYTIME and not day[0] <= jd < day[1]:
        return False
    if flags & RAHU:
        m = call(lib, 'vv_muhurta', 14, [D, D, D], jd, lat, lon)
        if m[0] <= jd < m[1]:
            return False
    c = call(lib, 'vv_chart_ex', 17, [D, D, D, I, I], jd, lat, lon, LAHIRI, 0)
    sun, moon = c[1] % 360, c[3] % 360
    el = (moon - sun) % 360
    t, n, L = int(el // 12) + 1, int(moon // (360 / 27)) + 1, int(c[0] % 360 // 30)
    if not (tit >> (t - 1) & 1 and nak >> (n - 1) & 1 and lag >> L & 1):
        return False
    half = int(el // 6)
    if flags & BHADRA and 1 <= half <= 56 and (half - 1) % 7 == 6:
        return False
    if flags & PANCHAK and moon >= 300:
        return False
    if flags & KHARMAS and (240 <= sun < 270 or sun >= 330):
        return False
    sep = lambda a: abs((a - c[1] + 180) % 360 - 180)
    if flags & ASTA and (sep(c[11]) < 11 or sep(c[7]) < (8 if c[8] < 0 else 10)):
        return False
    if flags & (CHATURMAS | ADHIK):
        mo = call(lib, 'vv_lunar_month', 12, [D, I], jd, LAHIRI)
        if flags & ADHIK and mo[1]:
            return False
        if flags & CHATURMAS and ((mo[0] == 4 and t >= 11) or mo[0] in (5, 6, 7) or
                                  (mo[0] == 8 and t < 11)):
            return False
    if flags & SHUDDHI:
        for x in (c[1], c[9], c[13], c[15], c[15] + 180):
            if (int(x % 360 // 30) - L) % 12 + 1 in (7, 8):
                return False
        if (int(moon // 30) - L) % 12 + 1 in (6, 8, 12):
            return False
    return True


def main(path):
    lib = ct.CDLL(path)
    presets = [[int(x) for x in call(lib, 'vv_muhurta_preset', 5, [I], k)] for k in range(1, 7)]
    vivah = presets[0]
    # Rohini, Mrigashira, Magha, Uttara Phalguni, Hasta, Swati, Anuradha,
    # Mula, Uttara Ashadha, Uttara Bhadrapada, Revati.
    assert [n for n in range(1, 28) if vivah[0] >> (n - 1) & 1] == \
        [4, 5, 10, 12, 13, 15, 17, 19, 21, 26, 27]
    # Drik Panchang's 2026 list checks the nakshatra and doshas but not the
    # tithi or vara; with the same relaxation the window edges agree.
    drik = [vivah[0], (1 << 29) - 1, 0x7F, 0xFFF, BHADRA | KHARMAS | ASTA | CHATURMAS | ADHIK]
    windows = search(lib, ist(2026, 2, 1, 0, 0), ist(2026, 7, 15, 0, 0), *DELHI, drik)
    windows += search(lib, ist(2026, 11, 1, 0, 0), ist(2026, 11, 30, 0, 0), *DELHI, drik)
    edges = [e for w in windows for e in w]
    published = [(2026, 2, 19, 20, 52), (2026, 2, 21, 1, 51), (2026, 2, 21, 13, 0),
                 (2026, 2, 26, 12, 11), (2026, 3, 3, 5, 28), (2026, 3, 3, 7, 31),
                 (2026, 3, 4, 7, 39), (2026, 3, 7, 11, 15), (2026, 3, 9, 16, 11),
                 (2026, 3, 9, 23, 27), (2026, 4, 15, 15, 22), (2026, 4, 15, 22, 31),
                 (2026, 4, 20, 17, 49), (2026, 4, 27, 21, 18), (2026, 5, 1, 10, 0),
                 (2026, 5, 3, 7, 10), (2026, 5, 7, 18, 46), (2026, 5, 8, 12, 21),
                 (2026, 6, 21, 9, 31), (2026, 6, 24, 13, 59), (2026, 6, 25, 7, 8),
                 (2026, 6, 26, 19, 16), (2026, 6, 29, 16, 16), (2026, 6, 30, 4, 3),
                 (2026, 7, 1, 6, 51), (2026, 7, 7, 1, 41), (2026, 11, 24, 23, 25),
                 (2026, 11, 26, 17, 47)]
    for p in published:
        t = ist(*p)
        assert min(abs(e - t) for e in edges) < 2.5 / 1440, p
    # No window in the adhik Jyeshtha of 2026 (17 May to 15 June).
    assert not any(ist(2026, 5, 18, 0, 0) < a < ist(2026, 6, 14, 0, 0) for a, b in windows)
    # Every preset and some random rules: just inside each window the rule
    # holds, just outside it does not.
    rng = random.Random(9)
    cases = [(presets[k], ist(2026, 1 + 2 * k, 1, 0, 0), 30) for k in range(6)]
    for _ in range(4):
        rule = [rng.getrandbits(27), rng.getrandbits(30), rng.getrandbits(7) | 1,
                rng.getrandbits(12) | 1, rng.getrandbits(9)]
        cases.append((rule, jd_of(1960, 1, 1) + rng.uniform(0, 30000), 20))
    for rule, start, days in cases:
        lat, lon = DELHI
        found = search(lib, start, start + days, lat, lon, rule)
        for a, b in found:
            if b - a < 10 / 86400:
                continue
            assert passes(lib, a + 3 / 86400, lat, lon, rule)
            assert passes(lib, b - 3 / 86400, lat, lon, rule)
            if a > start + 1e-6:
                assert not passes(lib, a - 3 / 86400, lat, lon, rule)
            if b < start + days - 1e-6:
                assert not passes(lib, b + 3 / 86400, lat, lon, rule)
        # Random moments agree with the windows.
        for _ in range(40):
            t = start + rng.uniform(0, days)
            inside = any(a <= t < b for a, b in found)
            near = any(min(abs(t - a), abs(t - b)) < 5 / 86400 for a, b in found)
            if not near:
                assert passes(lib, t, lat, lon, rule) == inside, (rule, t)
    print('muhurta search: ok,', len(windows), 'Drik-rule windows in 2026')


if __name__ == '__main__':
    main(sys.argv[1])
