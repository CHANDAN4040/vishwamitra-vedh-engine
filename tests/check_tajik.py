#!/usr/bin/env python3
"""Tajika annual chart: sahams, Harsha bala, Pancha-vargiya bala, Tajika
yogas and the Mudda and Patyayini dashas.

Sahams are checked against Jagannatha Hora's values for 7 Dec 1996, 10:34
IST, Chennai, Lahiri (as recorded in PyJHora's tests). Harsha bala and
Patyayini dasha come from P. V. R. Narasimha Rao, Vedic Astrology: An
Integrated Approach, Examples 119 and 122; Mudda dasha periods from the
same chart's varsha Vimshottari. Random charts check the invariants.
No network or third-party modules.
"""
import ctypes as ct
import random
import re
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
LAHIRI = 1
SIGNS = 'Ar Ta Ge Cn Le Vi Li Sc Sg Cp Aq Pi'.split()
RAHU, KETU = 101, 102
SUN, MOON, MERCURY, VENUS, MARS, JUPITER, SATURN = range(7)

JHORA_SAHAMS = """7 Sg 50 17.20, 7 Ar 02 58.91, 10 Pi 26 01.98, 11 Sg 42 25.74,
4 Ge 44 32.03, 3 Le 42 41.16, 11 Le 10 34.95, 11 Sg 27 52.85, 10 Pi 26 01.98,
7 Ta 41 09.23, 7 Ta 41 09.23, 5 Cp 41 10.54, 11 Ta 18 44.88, 3 Ar 25 23.26,
8 Li 02 49.93, 7 Ta 55 41.81, 22 Ge 43 55.95, 28 Li 57 26.15, 25 Ar 25 15.11,
7 Sg 55 41.81, 4 Sc 57 04.75, 8 Cp 04 49.78, 24 Sg 35 44.72, 19 Sc 28 01.00,
10 Sg 46 54.41, 9 Li 21 13.54, 22 Sc 17 30.09, 20 Ar 37 16.64, 13 Sg 33 47.00,
28 Ge 40 08.25, 11 Le 10 34.95, 11 Le 10 34.95, 0 Cn 38 11.72, 23 Sc 28 28.92,
19 Cp 20 52.88, 19 Ta 20 52.88"""


def ut(lib, y, m, d, hours, tz):
    jd = D()
    assert lib.vv_julday(y, m, d, 0.0, 1, ct.byref(jd)) == 0
    return jd.value + (hours - tz) / 24


def sahams(lib):
    out = (D * 36)()
    jd = ut(lib, 1996, 12, 7, 10 + 34 / 60, 5.5)
    assert lib.vv_sahams(jd, 13.03862, 80.261818, LAHIRI, out) == 0
    for i, text in enumerate(JHORA_SAHAMS.replace('\n', ' ').split(',')):
        d, s, m, sec = re.match(r'\s*(\d+) (\w\w) (\d+) ([\d.]+)', text).groups()
        want = SIGNS.index(s) * 30 + int(d) + int(m) / 60 + float(sec) / 3600
        gap = abs((out[i] - want + 180) % 360 - 180) * 60
        assert gap < 2, (i + 1, out[i], want)
    print('sahams: 36 within 2\' of Jagannatha Hora')


def harsha(lib):
    out = (D * 7)()
    cases = [((2000, 3, 8, 4 + 41 / 60), (26.3, 73 + 4 / 60), [0, 15, 0, 10, 5, 10, 5]),
             ((1996, 12, 7, 10 + 34 / 60), (13.0878, 80.2785), [10, 0, 5, 0, 15, 5, 5])]
    for date, site, want in cases:
        assert lib.vv_harsha_bala(ut(lib, *date, 5.5), *site, LAHIRI, out) == 0
        assert list(out) == want, list(out)
    print('harsha bala: PVR Example 119 and the Chennai chart')


def dashas(lib):
    # PVR Example 122: annual chart 1 Jun 1993, 13:30:04 IST, 16 N 15, 81 E 12.
    annual = ut(lib, 1993, 6, 1, 13.5 + 4 / 3600, 5.5)
    out = (D * 24)()
    assert lib.vv_patyayini_dasha(annual, 16.25, 81.2, LAHIRI, 0.0, out) == 0
    book = [(VENUS, 24.98), (MERCURY, 48.17), (MOON, 0.51), (SATURN, 25.74), (-1, 11.24),
            (JUPITER, 57.35), (SUN, 93.29), (MARS, 103.99)]
    assert out[1] == annual and abs(out[23] - annual - 365.25) < 1e-6
    for i, (lord, days) in enumerate(book):
        assert out[3 * i] == lord and abs(out[3 * i + 2] - out[3 * i + 1] - days) < 0.5
    sub = (D * 24)()
    assert lib.vv_patyayini_antardasha(annual, 16.25, 81.2, LAHIRI, 0.0, 6, sub) == 0
    assert sub[0] == SUN and sub[1] == out[19] and abs(sub[23] - out[20]) < 1e-6
    birth = ut(lib, 1972, 6, 1, 4 + 16 / 60, 5.5)
    m = (D * 27)()
    assert lib.vv_mudda_dasha(birth, annual, LAHIRI, 0.0, m) == 0
    lords = [RAHU, JUPITER, SATURN, MERCURY, KETU, VENUS, SUN, MOON, MARS]
    days = [54.79, 48.7, 57.83, 51.74, 21.31, 60.87, 18.26, 30.44, 21.31]
    assert [int(m[3 * i]) for i in range(9)] == lords
    for i in range(9):
        assert abs(m[3 * i + 2] - m[3 * i + 1] - days[i]) < 0.01
    assert m[1] < annual < m[2] and abs(m[26] - m[1] - 365.25) < 1e-6
    a = (D * 27)()
    assert lib.vv_mudda_antardasha(birth, annual, LAHIRI, 0.0, 0, a) == 0
    assert a[0] == RAHU and a[1] == m[1] and abs(a[26] - m[2]) < 1e-6
    assert abs(a[2] - a[1] - 8.22) < 0.01
    print('dashas: Patyayini PVR Example 122, Mudda periods')


def invariants(lib):
    random.seed(7)
    pv, yo, ha, vp = (D * 42)(), (D * 51)(), (D * 7)(), (D * 61)()
    for _ in range(150):
        jd = 2415020 + random.random() * 73000
        lat, lon = random.uniform(-55, 60), random.uniform(-180, 180)
        assert lib.vv_pancha_vargiya_bala(jd, lat, lon, LAHIRI, pv) == 0
        for p in range(7):
            k, u, h, d3, d9, total = pv[6 * p:6 * p + 6]
            assert k in (7.5, 15, 22.5, 30) and 0 <= u <= 20 and h in (3.75, 7.5, 11.25, 15)
            assert d3 in (2.5, 5, 7.5, 10) and d9 in (1.25, 2.5, 3.75, 5)
            assert abs(total - (k + u + h + d3 + d9) / 4) < 1e-9
        assert lib.vv_harsha_bala(jd, lat, lon, LAHIRI, ha) == 0
        assert all(v in (0, 5, 10, 15, 20) for v in ha)
        assert lib.vv_tajik_yogas(jd, lat, lon, LAHIRI, yo) == 0
        assert not (yo[0] and yo[1])
        for a in range(7):
            assert yo[2 + 8 * a] == 0
            for b in range(7):
                bits = int(yo[2 + 7 * a + b])
                assert bits == yo[2 + 7 * b + a] and bits < 16384
                assert not (bits & 1 and bits & 2)
                # Yogas built on an Ithasala need one.
                assert bits & 1 or not bits & (16 | 32 | 64 | 128 | 256 | 512 | 1024 | 4096 | 8192)
        # Ithasala and Isharapha agree with the varshphal table.
        assert lib.vv_varshphal(jd - 3650, lat, lon, lat, lon, LAHIRI, 10, vp) == 0
        assert lib.vv_tajik_yogas(vp[0], lat, lon, LAHIRI, yo) == 0
        assert yo[0] == vp[10] and yo[1] == vp[11]
        for a in range(7):
            for b in range(a + 1, 7):
                rel = int(vp[12 + 7 * a + b])
                assert int(yo[2 + 7 * a + b]) & 3 == rel
    print('pancha-vargiya, harsha and yogas: rules over 150 charts')


def main(path):
    lib = ct.CDLL(path)
    lib.vv_julday.argtypes = [I, I, I, D, I, P(D)]
    for name in ('vv_sahams', 'vv_harsha_bala', 'vv_pancha_vargiya_bala', 'vv_tajik_yogas'):
        getattr(lib, name).argtypes = [D, D, D, I, P(D)]
    lib.vv_patyayini_dasha.argtypes = [D, D, D, I, D, P(D)]
    lib.vv_patyayini_antardasha.argtypes = [D, D, D, I, D, I, P(D)]
    lib.vv_mudda_dasha.argtypes = [D, D, I, D, P(D)]
    lib.vv_mudda_antardasha.argtypes = [D, D, I, D, I, P(D)]
    lib.vv_varshphal.argtypes = [D, D, D, D, D, I, I, P(D)]
    sahams(lib)
    harsha(lib)
    dashas(lib)
    invariants(lib)


if __name__ == '__main__':
    main(sys.argv[1])
