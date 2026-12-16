"""Check the Surya Siddhanta mode against the Siddhanta's rules restated
here with exact fractions, and against figures the text gives (the
sidereal year, the length of Mesha). No network or third-party modules."""
import ctypes as ct
import math
import random
import sys
from fractions import Fraction

D, P = ct.c_double, ct.POINTER
CIVIL = 1577917828          # days in a mahayuga
YEARS = 4320000
KALI = Fraction(588465) + Fraction(1, 2)
UJJAIN = Fraction(757683, 10000)
REV = {'sun': 4320000, 'moon': 57753336, 'mars': 2296832, 'mercury': 17937060,
       'jupiter': 364220, 'venus': 7022376, 'saturn': 146568, 'apogee': 488203, 'node': 232238}
# Apogees: revolutions in a kalpa and place at the Kali epoch, computed from
# the creation, 1,955,880,000 years earlier.
APOGEE_REV = {'sun': 387, 'mars': 204, 'mercury': 368, 'jupiter': 900, 'venus': 535,
              'saturn': 39}
MANDA = {'sun': (14, 13 + 2 / 3), 'moon': (32, 31 + 2 / 3), 'mars': (75, 72),
         'mercury': (30, 28), 'jupiter': (33, 32), 'venus': (12, 11), 'saturn': (49, 48)}
SHIGHRA = {'mars': (235, 232), 'mercury': (133, 132), 'jupiter': (70, 72),
           'venus': (262, 260), 'saturn': (39, 40)}


def kali_place(revs_per_kalpa):
    creation_days = Fraction(1955880000 * CIVIL, YEARS)
    return float((Fraction(revs_per_kalpa) * creation_days / (CIVIL * 1000)) % 1 * 360)


def mean(rev, days, start=0.0):
    return (start + float((Fraction(rev) * days / CIVIL) % 1) * 360) % 360


def periphery(pair, anomaly):
    even, odd = pair
    return even + (odd - even) * abs(math.sin(math.radians(anomaly)))


def manda_eq(planet, apogee, pair):
    k = (planet - apogee) % 360
    return -math.degrees(math.asin(periphery(pair, k) / 360 * math.sin(math.radians(k))))


def shighra_eq(planet, conj, pair):
    k = (conj - planet) % 360
    p = periphery(pair, k) / 360
    b, c = p * math.sin(math.radians(k)), p * math.cos(math.radians(k))
    return math.degrees(math.asin(b / math.hypot(1 + c, b)))


def siddhanta(jd):
    days = Fraction(jd) + UJJAIN / 360 - KALI
    sun = mean(REV['sun'], days)

    def apogee(name):
        return (kali_place(APOGEE_REV[name]) +
                float(Fraction(APOGEE_REV[name]) * days / (CIVIL * 1000)) * 360) % 360

    out = {'sun': (sun + manda_eq(sun, apogee('sun'), MANDA['sun'])) % 360}
    moon = mean(REV['moon'], days)
    moon_apogee = mean(REV['apogee'], days, 90)
    out['moon'] = (moon + manda_eq(moon, moon_apogee, MANDA['moon'])) % 360
    for name in ('mars', 'mercury', 'jupiter', 'venus', 'saturn'):
        own = mean(REV[name], days)
        inner = name in ('mercury', 'venus')
        m, conj = (sun, own) if inner else (own, sun)
        ap = apogee(name)
        p1 = m + shighra_eq(m, conj, SHIGHRA[name]) / 2
        p2 = p1 + manda_eq(p1, ap, MANDA[name]) / 2
        p3 = m + manda_eq(p2, ap, MANDA[name])
        out[name] = (p3 + shighra_eq(p3, conj, SHIGHRA[name])) % 360
    out['rahu'] = (180 - float((Fraction(REV['node']) * days / CIVIL) % 1) * 360) % 360
    return out, days


def main(path):
    lib = ct.CDLL(path)
    lib.vv_surya_siddhanta.argtypes = [D, P(D)]
    out = (D * 11)()
    order = ['sun', 'moon', 'mercury', 'venus', 'mars', 'jupiter', 'saturn', 'rahu']
    # At the creation every mean planet started at 0° Mesha; at the Kali
    # epoch they are together there again, the Moon's apogee at 90° and its
    # node at 180°.
    for name in ('sun', 'moon', 'mars', 'mercury', 'jupiter', 'venus', 'saturn'):
        assert kali_place(REV[name] * 1000) == 0
    assert kali_place(REV['apogee'] * 1000) == 90 and kali_place(REV['node'] * 1000) == 180
    rng = random.Random(3102)
    for _ in range(300):
        jd = 588466 + rng.uniform(0, 1.9e6)
        assert lib.vv_surya_siddhanta(jd, out) == 0
        want, days = siddhanta(jd)
        for i, name in enumerate(order):
            assert abs((out[i] - want[name] + 180) % 360 - 180) < 1e-7, (jd, name, out[i],
                                                                         want[name])
        assert abs((out[8] - out[7]) % 360 - 180) < 1e-9
        assert abs(out[10] - float(days)) < 1e-6
    # The sidereal year: 1,577,917,828 / 4,320,000 days brings the Sun back.
    year = CIVIL / YEARS
    for jd in (1721424.5, 2451545.0):
        lib.vv_surya_siddhanta(jd, out)
        a = out[0]
        lib.vv_surya_siddhanta(jd + year, out)
        assert abs((out[0] - a + 180) % 360 - 180) < 1e-4

    def sun(jd):
        lib.vv_surya_siddhanta(jd, out)
        return out[0]

    def enter(target, guess):
        for _ in range(60):
            guess -= ((sun(guess) - target + 180) % 360 - 180) / 0.9856
        return guess

    # Mesha lasts 30 days 22 h 26 min 48 s by the Siddhanta (about 1100 CE).
    start = enter(0, 2122859.5)
    length = enter(30, start + 31) - start
    expect = 30 + (22 * 3600 + 26 * 60 + 48) / 86400
    assert abs(length - expect) * 86400 < 30, length
    # Ayanamsa: zero 3,600 years into the Kali yuga (499 CE), about 22°54'
    # in 2026, never beyond 27°.
    lib.vv_surya_siddhanta(588465.5 - 0.2105 + 3600 * year, out)
    assert abs(out[9]) < 1e-6
    lib.vv_surya_siddhanta(2461390.5, out)
    assert 22.8 < out[9] < 23.0
    assert lib.vv_surya_siddhanta(588000, out) != 0  # before the Kali yuga
    print('300 dates match the Siddhanta restated exactly; year and Mesha length as the text')


if __name__ == '__main__':
    main(sys.argv[1])
