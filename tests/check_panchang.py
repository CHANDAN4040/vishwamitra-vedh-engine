"""Check the panchang (tithi, nakshatra, pada, yoga, karana, rashis and
their start and end times) against stored Swiss Ephemeris values
(tools/generate_panchang_reference.py) and fixed facts. No network or
third-party modules."""
import ctypes as ct
import json
import math
import sys
from pathlib import Path

D, I, P = ct.c_double, ct.c_int, ct.POINTER
SECOND = 1 / 86400
# Sun rashi boundaries move 1° a day, so 1″ of ephemeris difference is 24 s.
TOLERANCE = [15, 15, 15, 15, 15, 15, 45]
NAMES = ['tithi', 'nakshatra', 'pada', 'yoga', 'karana', 'moon rashi', 'sun rashi']


def angle(a, b):
    return abs((a - b + 180) % 360 - 180)


def main(path):
    lib = ct.CDLL(path)
    lib.vv_set_delta_t.argtypes = [D]
    lib.vv_panchang.argtypes = [D, I, P(D)]
    lib.vv_panchang_span.argtypes = [D, I, I, P(D)]
    lib.vv_next_panchang.argtypes = [I, I, I, D, D, P(D)]
    lib.vv_julday.argtypes = [I, I, I, D, I, P(D)]
    lib.vv_hindu_day.argtypes = [D, D, D, I, P(D)]
    lib.vv_lunar_month.argtypes = [D, I, P(D)]
    for name in ('vv_muhurta', 'vv_choghadiya', 'vv_hora'):
        getattr(lib, name).argtypes = [D, D, D, P(D)]
    cases = json.loads(Path(__file__).with_name('panchang_cases.json').read_text())
    worst = [0.0] * 7
    for case in cases:
        lib.vv_set_delta_t(case['delta_t'])
        jd, mode = case['jd'], case['mode']
        out = (D * 12)()
        assert lib.vv_panchang(jd, mode, out) == 0
        tithi, nak, pada, yoga, karana, sun, moon, elong = case['panchang']
        assert angle(out[9], sun) < 3 / 3600, ('sun', out[9], sun)
        assert angle(out[10], moon) < 5 / 3600, ('moon', out[10], moon)
        assert angle(out[11], elong) < 5 / 3600, ('elongation', out[11], elong)
        for limb, (number, start, end) in enumerate(case['spans']):
            span = (D * 3)()
            assert lib.vv_panchang_span(jd, limb, mode, span) == 0, NAMES[limb]
            assert int(span[0]) == number, (NAMES[limb], jd, span[0], number)
            for got, want in ((span[1], start), (span[2], end)):
                error = abs(got - want) / SECOND
                worst[limb] = max(worst[limb], error)
                assert error < TOLERANCE[limb], (NAMES[limb], jd, error)
            assert span[1] <= jd < span[2]
        # The moment value agrees with the span value away from boundaries.
        assert [int(out[0]), int(out[2]), int(out[4]), int(out[5]), int(out[7])] == \
            [tithi, nak, pada, yoga, karana] or any(
                min(jd - s, e - jd) < 60 * SECOND for _, s, e in case['spans'])
    lib.vv_set_delta_t(float('nan'))

    # Consecutive spans tile time without gaps: 400 tithis from 2025.
    jd = D()
    lib.vv_julday(2025, 1, 1, 0, 1, ct.byref(jd))
    span, before = (D * 3)(), None
    t = jd.value
    for _ in range(400):
        assert lib.vv_panchang_span(t, 0, 1, span) == 0
        if before is not None:
            assert abs(span[1] - before) < 1e-6 and int(span[0]) == nxt
        before, nxt = span[2], int(span[0]) % 30 + 1
        t = span[2] + 1e-5

    # Karana sequence over one lunar month starts with Kimstughna at the
    # new moon and ends with Shakuni, Chatushpada and Naga.
    nm = (D * 2)()
    assert lib.vv_next_panchang(0, 1, 1, jd.value, jd.value + 31, nm) == 0
    t, names = nm[0] + 1e-5, []
    for _ in range(60):
        assert lib.vv_panchang_span(t, 4, 1, span) == 0
        names.append(int(span[0]))
        t = span[2] + 1e-5
    assert names == [11] + [1 + i % 7 for i in range(56)] + [8, 9, 10], names

    # Next-span searches: start inside [start, end], value as asked.
    for limb, value in ((0, 11), (0, 30), (1, 8), (2, 100), (3, 27), (4, 7), (6, 10)):
        found = (D * 2)()
        assert lib.vv_next_panchang(limb, value, 1, jd.value, jd.value + 400, found) == 0
        assert jd.value <= found[0] < found[1]
        assert lib.vv_panchang_span((found[0] + found[1]) / 2, limb, 1, span) == 0
        assert int(span[0]) == value and abs(span[1] - found[0]) < 1e-6, (limb, value)
    assert lib.vv_next_panchang(0, 31, 1, jd.value, jd.value + 40, found) != 0
    assert lib.vv_next_panchang(6, 10, 1, jd.value, jd.value + 5, found) == -2

    # Makara sankranti 2025 (Lahiri) falls on the morning of 14 January IST:
    # Swiss Ephemeris gives 08:56, Drik Panchang 09:03 (its Lahiri value
    # differs by about 17").
    assert lib.vv_next_panchang(6, 10, 1, jd.value, jd.value + 40, found) == 0
    ist_hours = (found[0] + 0.5 - int(found[0] + 0.5)) * 24 + 5.5
    assert 8.5 < ist_hours < 9.5, ist_hours
    print(f'{len(cases)} cases; worst seconds:',
          ', '.join(f'{n} {w:.1f}' for n, w in zip(NAMES, worst)))
    check_calendar(lib)
    check_muhurta(lib)
    check_exact_boundaries(lib)
    check_published_days(lib)


def check_exact_boundaries(lib):
    # Tropical, Lahiri, Raman and Lahiri VP285. For all seven limbs, the
    # immediately preceding representable JD must still be in the old span.
    span, before, after = (D * 3)(), (D * 3)(), (D * 3)()
    found = (D * 2)()
    for mode in (0, 1, 3, 17):
        for limb in range(7):
            for month in range(1, 13):
                jd = date_jd(lib, 2025, month, 10, 7)
                assert lib.vv_panchang_span(jd, limb, mode, span) == 0
                edge = span[2]
                assert lib.vv_panchang_span(math.nextafter(edge, -math.inf), limb, mode, before) == 0
                assert before[:] == span[:], (mode, NAMES[limb], month, before[:], span[:])
                assert lib.vv_panchang_span(edge, limb, mode, after) == 0
                assert after[1] == edge < after[2] and after[0] != span[0], (mode, NAMES[limb], month)
                assert lib.vv_next_panchang(limb, int(after[0]), mode, edge, edge, found) == 0
                assert found[:] == after[1:]
                next_instant = math.nextafter(edge, math.inf)
                assert lib.vv_next_panchang(limb, int(after[0]), mode,
                                            next_instant, next_instant, found) == -2


def check_published_days(lib):
    # Drik Panchang, New Delhi and Arni, 10 March 2025 (Lahiri).
    # Compare printed IST times with a two-minute allowance for rounding
    # and differences in the ephemeris and sunrise models.
    # https://www.drikpanchang.com/panchang/day-panchang.html?date=10%2F03%2F2025
    # https://www.drikpanchang.com/telugu/panchanga/telugu-day-panchanga.html?date=10%2F03%2F2025&lang=en
    mode = 1
    moment = date_jd(lib, 2025, 3, 10, 1.5)
    day, span = (D * 12)(), (D * 3)()

    def reference(y, m, d, hour, minute):
        return date_jd(lib, y, m, d, 0) + (hour + minute / 60 - 5.5) / 24

    for lat, lon, sunrise, sunset in ((28.6139, 77.209, (6, 36), (18, 27)),
                                      (12.66771, 79.28529, (6, 23), (18, 23))):
        assert lib.vv_hindu_day(moment, lat, lon, mode, day) == 0
        assert (day[4], day[7]) == (11, 8), list(day)
        assert abs(day[0] - reference(2025, 3, 10, *sunrise)) < 120 * SECOND
        assert abs(day[1] - reference(2025, 3, 10, *sunset)) < 120 * SECOND

    for limb, value, date in ((0, 11, (10, 7, 44)), (1, 8, (11, 0, 51)),
                              (3, 5, (10, 13, 57)), (4, 7, (10, 7, 44))):
        assert lib.vv_panchang_span(moment, limb, mode, span) == 0
        assert span[0] == value and abs(span[2] - reference(2025, 3, *date)) < 120 * SECOND, date

    for ayanamsa in (mode, 17):
        # Krishna Dwitiya has different published Amanta and Purnimanta names.
        # https://www.drikpanchang.com/panchang/month-panchang.html?date=16%2F03%2F2025&time-format=24hour
        assert lib.vv_lunar_month(date_jd(lib, 2025, 3, 16, 2.5), ayanamsa, day) == 0
        assert (day[0], day[5]) == (12, 1), list(day)  # Phalguna and Chaitra.


def ist_minutes(jd):
    """Minutes after IST midnight, rounded as panchangs print them."""
    return round(((jd + 0.5 + 5.5 / 24) % 1) * 1440) % 1440


def check_muhurta(lib):
    delhi = (28.6139, 77.209)
    # Drik Panchang, New Delhi: Rahu kalam, Yamaganda, Gulikai, Abhijit,
    # Brahma, Vijaya and Nishita muhurtas (None where not compared).
    drik = {
        (2026, 1, 14): ['12:30', '13:49', None, None, None, None, None, None, None, None,
                        None, None, None, None],
        (2026, 1, 19): ['08:34', '09:53', '11:13', '12:32', '13:51', '15:11', '12:11', '12:53',
                        '05:27', '06:21', '14:18', '15:00', '00:05', '00:59'],
        (2027, 1, 21): ['13:52', '15:12', '07:14', '08:34', '09:53', '11:13', None, None,
                        None, None, None, None, '00:06', '00:59'],
    }
    out = (D * 14)()
    for (y, m, d), expected in drik.items():
        assert lib.vv_muhurta(date_jd(lib, y, m, d), *delhi, out) == 0
        for got, want in zip(out, expected):
            if want is None:
                continue
            h, mi = map(int, want.split(':'))
            error = (ist_minutes(got) - (h * 60 + mi) + 720) % 1440 - 720
            assert abs(error) <= 1, ((y, m, d), want, ist_minutes(got))
    day = (D * 12)()
    chog, hora = (D * 48)(), (D * 72)()
    jd = date_jd(lib, 2026, 1, 14)
    assert lib.vv_hindu_day(jd, *delhi, 1, day) == 0
    assert lib.vv_choghadiya(jd, *delhi, chog) == 0
    assert lib.vv_hora(jd, *delhi, hora) == 0
    # Budhavara: the day begins with Labh, the night with Udveg (published
    # choghadiya for New Delhi: Amrit 08:34-09:52, Udveg 05:34-07:15).
    kinds = [int(chog[3 * i]) for i in range(16)]
    assert kinds == [3, 4, 5, 6, 7, 1, 2, 3, 1, 6, 4, 2, 7, 5, 3, 1], kinds
    assert abs(ist_minutes(chog[4]) - (8 * 60 + 34)) <= 1
    assert abs(ist_minutes(chog[3 * 15 + 1]) - (5 * 60 + 34)) <= 1
    # The first hora is the vara lord's (Mercury), in Chaldean order.
    lords = [int(hora[3 * i]) for i in range(24)]
    assert lords[:8] == [2, 1, 6, 5, 4, 0, 3, 2], lords
    for periods, count in ((chog, 16), (hora, 24)):
        assert abs(periods[1] - day[0]) < 1e-9 and abs(periods[3 * count - 1] - day[2]) < 1e-9
        for i in range(1, count):
            assert abs(periods[3 * i + 1] - periods[3 * i - 1]) < 1e-9
    # Every vara: day and night choghadiyas start and end with the same kind.
    for k in range(7):
        assert lib.vv_choghadiya(jd + k, *delhi, chog) == 0
        assert chog[0] == chog[21] and chog[24] == chog[45]
    assert lib.vv_muhurta(date_jd(lib, 2026, 12, 21), 80, 0, out) == -2
    print('muhurta, choghadiya and hora: Drik Panchang within 1 minute')


def date_jd(lib, y, m, d, hour=6.5):
    jd = D()
    assert lib.vv_julday(y, m, d, hour, 1, ct.byref(jd)) == 0
    return jd.value


def check_calendar(lib):
    reference = json.loads(Path(__file__).with_name('hindu_calendar_cases.json').read_text())
    out = (D * 12)()
    worst_month = 0.0
    for month in reference['months']:
        lib.vv_set_delta_t(month['delta_t'])
        middle = (month['start'] + month['end']) / 2
        assert lib.vv_lunar_month(middle, 1, out) == 0
        got = [int(out[0]), int(out[1]), int(out[4])]
        assert got == [month['name'], month['adhik'], month['kshaya']], (month, got)
        for a, b in ((out[2], month['start']), (out[3], month['end'])):
            worst_month = max(worst_month, abs(a - b) / SECOND)
        assert worst_month < 15, (month, worst_month)
    worst_rise = 0.0
    for day in reference['days']:
        lib.vv_set_delta_t(day['delta_t'])
        assert lib.vv_hindu_day(day['jd'], day['lat'], day['lon'], 1, out) == 0
        worst_rise = max(worst_rise, abs(out[0] - day['sunrise']) / SECOND,
                         abs(out[2] - day['next_sunrise']) / SECOND)
        assert worst_rise < 30, (day, worst_rise)
        assert out[0] <= day['jd'] < out[2] and out[0] < out[1] < out[2]
        assert int(out[3]) == day['vara'], (day, out[3])
        assert int(out[4]) == day['tithi'] and int(out[7]) == day['nakshatra'], day
        assert abs(out[10] + out[11] - (out[2] - out[0]) * 24) < 1e-9
    lib.vv_set_delta_t(float('nan'))
    kshaya = [m for m in reference['months'] if m['kshaya']]

    # Fixed facts from published panchangs (Lahiri).
    # Adhik months 2004-2026 (Shravana 2004 ... Jyeshtha 2026).
    found = []
    for m in reference['months']:
        if m['adhik'] and date_jd(lib, 2004, 1, 1) < m['start'] < date_jd(lib, 2027, 1, 1):
            assert lib.vv_lunar_month(m['start'] + 10, 1, out) == 0 and out[1] == 1
            found.append(int(out[0]))
    assert found == [5, 3, 2, 6, 4, 3, 7, 5, 3], found
    # The kshaya month of 1982-83 (Pausha, dropping Magha), between Adhik
    # Ashvina 1982 and Adhik Phalguna 1983.
    assert lib.vv_lunar_month(date_jd(lib, 1983, 2, 1), 1, out) == 0
    assert [int(out[0]), int(out[1]), int(out[4])] == [10, 0, 11]
    # Kshaya months of 1950-2050: 1963-64 and 1982-83 only.
    assert [int(m['start'] // 1) for m in kshaya] == [2438349, 2445348], kshaya
    # Adhik Shravana 2023: 18 July to 16 August (new moons, IST dates).
    assert lib.vv_lunar_month(date_jd(lib, 2023, 7, 25), 1, out) == 0
    assert [int(out[0]), int(out[1]), int(out[5]), int(out[6])] == [5, 1, 5, 1]
    # Krishna paksha of Ashadha 2023 is purnimanta (nija) Shravana.
    assert lib.vv_lunar_month(date_jd(lib, 2023, 7, 10), 1, out) == 0
    assert [int(out[0]), int(out[5]), int(out[6])] == [4, 5, 0]
    # Vikram samvat 2083, Shaka 1948 (Parabhava) begin at Chaitra Shukla
    # Pratipada, 19 March 2026; Margashirsha reaching into January keeps the
    # old year.
    assert lib.vv_lunar_month(date_jd(lib, 2026, 3, 17), 1, out) == 0
    assert [int(out[0]), int(out[7]), int(out[8]), int(out[9])] == [12, 2082, 1947, 39]
    assert lib.vv_lunar_month(date_jd(lib, 2026, 3, 20), 1, out) == 0
    assert [int(out[0]), int(out[7]), int(out[8]), int(out[9]), int(out[10]),
            int(out[11])] == [1, 2083, 1948, 40, 1, 5127]
    assert lib.vv_lunar_month(date_jd(lib, 1983, 1, 5), 1, out) == 0
    assert [int(out[0]), int(out[7])] == [9, 2039]
    # 14 January 2026, New Delhi: sunrise 07:15 IST, Budhavara, Krishna
    # Ekadashi at sunrise (Shattila Ekadashi), Dwadashi the next day.
    assert lib.vv_hindu_day(date_jd(lib, 2026, 1, 14), 28.61, 77.21, 1, out) == 0
    ist = (out[0] + 0.5 - int(out[0] + 0.5)) * 24 + 5.5
    assert abs(ist - (7 + 15 / 60)) < 1.5 / 60, ist
    assert [int(out[3]), int(out[4])] == [4, 26]
    assert lib.vv_hindu_day(date_jd(lib, 2026, 1, 15), 28.61, 77.21, 1, out) == 0
    assert [int(out[3]), int(out[4])] == [5, 27]
    # No sunrise in polar night.
    assert lib.vv_hindu_day(date_jd(lib, 2026, 12, 21), 80, 0, 1, out) == -2
    print(f"{len(reference['months'])} months (worst {worst_month:.1f} s), "
          f"{len(reference['days'])} days (sunrise worst {worst_rise:.1f} s)")


if __name__ == '__main__':
    main(sys.argv[1])
