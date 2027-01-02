"""Check festival days against Drik Panchang's published dates for New
Delhi (1983 Magha observances, 2026 Hindu festival calendar and 2025 Indian calendar pages, read
December 2026), the 2026 Ekadashis (Smarta and the gauna days),
vv_tithi_observance against its own rule, and the regional solar months
of 2026 against published calendars (Tamil, Chennai: ishvaram.com; Malayalam,
Thiruvananthapuram: Drik Panchang and dekhopanchang.com; Bengali, Kolkata:
Pohela Boishakh 15 April; Odia: Pana Sankranti 14 April). No network or
third-party modules."""
import ctypes as ct
import os
import sys

D, I = ct.c_double, ct.c_int
DELHI = (28.6139, 77.209, 5.5)
LAHIRI = 1
NAMES = ['VASANT_PANCHAMI', 'MAHA_SHIVARATRI', 'HOLIKA_DAHAN', 'HOLI', 'CHAITRA_NAVRATRI',
         'RAMA_NAVAMI', 'HANUMAN_JAYANTI', 'AKSHAYA_TRITIYA', 'BUDDHA_PURNIMA', 'GURU_PURNIMA',
         'NAG_PANCHAMI', 'RAKSHA_BANDHAN', 'JANMASHTAMI', 'GANESH_CHATURTHI', 'ANANT_CHATURDASHI',
         'SHARAD_NAVRATRI', 'DURGA_ASHTAMI', 'DUSSEHRA', 'SHARAD_PURNIMA', 'KARWA_CHAUTH',
         'DHANTERAS', 'DIWALI', 'GOVARDHAN_PUJA', 'BHAI_DOOJ', 'CHHATH', 'KARTIKA_PURNIMA']
DRIK = {
    1983: {'VASANT_PANCHAMI': (1, 19), 'MAHA_SHIVARATRI': (2, 11)},
    2026: {'VASANT_PANCHAMI': (1, 23), 'MAHA_SHIVARATRI': (2, 15), 'HOLIKA_DAHAN': (3, 3),
           'HOLI': (3, 4), 'CHAITRA_NAVRATRI': (3, 19), 'RAMA_NAVAMI': (3, 26),
           'HANUMAN_JAYANTI': (4, 2), 'AKSHAYA_TRITIYA': (4, 19), 'BUDDHA_PURNIMA': (5, 1),
           'GURU_PURNIMA': (7, 29), 'NAG_PANCHAMI': (8, 17), 'RAKSHA_BANDHAN': (8, 28),
           'JANMASHTAMI': (9, 4), 'GANESH_CHATURTHI': (9, 14), 'ANANT_CHATURDASHI': (9, 25),
           'SHARAD_NAVRATRI': (10, 11), 'DURGA_ASHTAMI': (10, 19), 'DUSSEHRA': (10, 20),
           'SHARAD_PURNIMA': (10, 25), 'KARWA_CHAUTH': (10, 29), 'DHANTERAS': (11, 6),
           'DIWALI': (11, 8), 'GOVARDHAN_PUJA': (11, 10), 'BHAI_DOOJ': (11, 11),
           'CHHATH': (11, 15), 'KARTIKA_PURNIMA': (11, 24)},
    2025: {'VASANT_PANCHAMI': (2, 2), 'MAHA_SHIVARATRI': (2, 26), 'HOLIKA_DAHAN': (3, 13),
           'HOLI': (3, 14), 'CHAITRA_NAVRATRI': (3, 30), 'RAMA_NAVAMI': (4, 6),
           'BUDDHA_PURNIMA': (5, 12), 'GURU_PURNIMA': (7, 10), 'RAKSHA_BANDHAN': (8, 9),
           'JANMASHTAMI': (8, 15), 'GANESH_CHATURTHI': (8, 27), 'DURGA_ASHTAMI': (9, 30),
           'DUSSEHRA': (10, 2), 'KARWA_CHAUTH': (10, 10), 'DIWALI': (10, 20),
           'GOVARDHAN_PUJA': (10, 22), 'BHAI_DOOJ': (10, 23), 'CHHATH': (10, 27)},
}
EKADASHI_2026 = [(1, 14), (1, 29), (2, 13), (2, 27), (3, 15), (3, 29), (4, 13), (4, 27),
                 (5, 13), (5, 27), (6, 11), (6, 25), (7, 10), (7, 25), (8, 9), (8, 23), (9, 7),
                 (9, 22), (10, 6), (10, 22), (11, 5), (11, 20), (12, 4), (12, 20)]
GAUNA_2026 = {(7, 10): (7, 11), (11, 20): (11, 21)}   # Yogini, Devutthana


def main(path):
    lib = ct.CDLL(path)
    lib.vv_load_data.argtypes = [ct.c_char_p]
    pack = os.environ.get('VISHWAMITRA_VEDH_DATA')
    if pack:
        assert lib.vv_load_data(pack.encode()) == 0
    lib.vv_festival.argtypes = [I, I, D, D, D, I, D * 8]
    lib.vv_next_ekadashi.argtypes = [D, D, D, D, I, I, D * 8]
    lib.vv_tithi_observance.argtypes = [I, I, I, I, I, I, D, D, D, I, D * 8]
    lib.vv_julday.argtypes = [I, I, I, D, I, ct.POINTER(D)]
    out = (D * 8)()
    checked = 0
    # Separate fasting profiles, with the original Nishita preset intact.
    for year, smarta, fasting in [
            (2025, (8, 15), (8, 16)), (2026, (9, 4), (9, 4)),
            (2027, (8, 24), (8, 25)), (2029, (8, 31), (9, 1)),
            (2030, (8, 20), (8, 21))]:
        assert lib.vv_festival(13, year, *DELHI, LAHIRI, out) == 0
        assert tuple(out[1:3]) == smarta
        span = out[4:6]
        for preset in (33, 34):
            assert lib.vv_festival(preset, year, *DELHI, LAHIRI, out) == 0
            assert tuple(out[1:3]) == fasting and out[4:6] == span
            assert out[6] == out[7] == out[3] and out[4] <= out[3] < out[5]
    # Regression cases for two sunrises and no sunrise during Ashtami.
    for preset, date in [(33, 8), (34, 7)]:
        assert lib.vv_festival(preset, 1985, *DELHI, LAHIRI, out) == 0
        assert tuple(out[1:3]) == (9, date) and out[4] <= out[3] < out[5]
        assert lib.vv_festival(preset, 2034, *DELHI, LAHIRI, out) == 0
        assert tuple(out[1:3]) == (9, 6) and out[3] >= out[5]
    for year, table in DRIK.items():
        for number, name in enumerate(NAMES, 1):
            if name not in table:
                continue
            assert lib.vv_festival(number, year, *DELHI, LAHIRI, out) == 0, (year, name)
            assert int(out[0]) == year and (int(out[1]), int(out[2])) == table[name], \
                (year, name, out[1], out[2], table[name])
            checked += 1
    # A two-ingress month retains both names for regular observances.
    # Verify the same underlying span, including its original name.
    lib.vv_lunar_month.argtypes = [D, I, D * 12]
    lunar = (D * 12)()
    for year, primary, dropped, tithi, kala in [
            (1963, 8, 9, 5, 1), (1983, 10, 11, 5, 1), (1983, 10, 11, 29, 5)]:
        assert lib.vv_tithi_observance(year, primary, tithi, kala, 0, 0, *DELHI, LAHIRI, out) == 0
        original = list(out)
        assert lib.vv_tithi_observance(year, dropped, tithi, kala, 0, 0, *DELHI, LAHIRI, out) == 0
        assert original == list(out)
        assert lib.vv_lunar_month((out[4] + out[5]) / 2, LAHIRI, lunar) == 0
        assert (lunar[0], lunar[1], lunar[4]) == (primary, 0, dropped)
        assert lib.vv_tithi_observance(year, dropped, tithi, kala, 0, 1, *DELHI, LAHIRI, out) == -2

    # The first ordinary match can be in January and the dropped one in December.
    for year, january in [(2123, 2), (2584, 9)]:
        assert lib.vv_tithi_observance(year, 10, 5, 1, 0, 0, *DELHI, LAHIRI, out) == 0
        assert tuple(out[:3]) == (year, 1, january)
        assert lib.vv_tithi_observance(year, 10, 5, 1, 0, 4, *DELHI, LAHIRI, out) == 0
        assert tuple(out[:2]) == (year, 12)
        assert lib.vv_lunar_month((out[4] + out[5]) / 2, LAHIRI, lunar) == 0
        assert (lunar[0], lunar[1], lunar[4]) == (9, 0, 10)
    assert lib.vv_tithi_observance(2026, 3, 5, 1, 0, 4, *DELHI, LAHIRI, out) == -2
    assert lib.vv_tithi_observance(1983, 11, 5, 1, 0, 5, *DELHI, LAHIRI, out) == -1

    # Intercalary Phalguna following kshaya Magha, Shravana and Jyeshtha.
    for year, month, extra, regular in [(1983, 12, (2, 17), (3, 19)),
                                        (2023, 5, (7, 22), (8, 21)),
                                        (2026, 3, (5, 20), (6, 19))]:
        for flag, expected in [(1, extra), (0, regular)]:
            assert lib.vv_tithi_observance(year, month, 5, 1, 0, flag, *DELHI, LAHIRI, out) == 0
            assert tuple(out[:3]) == (year, *expected)
            assert lib.vv_lunar_month((out[4] + out[5]) / 2, LAHIRI, lunar) == 0
            assert (lunar[0], lunar[1], lunar[4]) == (month, flag, 0)
    # Ekadashis of 2026, Smarta, and the Vaishnava (gauna) second days.
    jd = D()
    lib.vv_julday(2026, 1, 1, 0, 1, ct.byref(jd))
    t, days = jd.value, []
    while True:
        assert lib.vv_next_ekadashi(t, *DELHI, LAHIRI, 0, out) == 0
        if out[0] > 2026:
            break
        days.append((int(out[1]), int(out[2])))
        vaishnava = (D * 8)()
        assert lib.vv_next_ekadashi(t, *DELHI, LAHIRI, 1, vaishnava) == 0
        want = GAUNA_2026.get(days[-1], days[-1])
        if days[-1] in GAUNA_2026 or days[-1] == (5, 27):
            assert (int(vaishnava[1]), int(vaishnava[2])) == want, (days[-1], vaishnava[2])
        t = out[5] + 0.5
    assert days == EKADASHI_2026, days
    # The rule itself: a tithi that covers the chosen day's karmakala, and
    # the tithi span and karmakala reported consistently.
    for month in range(1, 13):
        for tithi in (1, 5, 11, 15, 20, 30):
            for kala in range(8):
                status = lib.vv_tithi_observance(2026, month, tithi, kala, 0, 0, *DELHI, LAHIRI,
                                                 out)
                if status:
                    assert status == -2
                    continue
                ts, te, k0, k1 = out[4], out[5], out[6], out[7]
                assert ts < te and k0 <= k1 and te - ts < 1.2
                covered = (ts <= k0 < te) if k0 == k1 else (min(te, k1) > max(ts, k0))
                # Covered, or the day holds the tithi at sunrise or its start.
                assert covered or ts <= out[3] < te or out[3] <= ts < out[3] + 1.01, \
                    (month, tithi, kala)
    for bad in ((2026, 0, 1, 0, 0, 0), (2026, 1, 31, 0, 0, 0), (2026, 1, 1, 8, 0, 0),
                (2026, 1, 1, 0, 3, 0), (2026, 1, 1, 0, 0, 2)):
        assert lib.vv_tithi_observance(*bad, *DELHI, LAHIRI, out) == -1, bad
    assert lib.vv_festival(0, 2026, *DELHI, LAHIRI, out) == -1
    assert lib.vv_festival(35, 2026, *DELHI, LAHIRI, out) == -1
    # Regional solar months of 2026: (scheme, site, first days: month, day,
    # rashi).
    lib.vv_solar_date.argtypes = [D, D, D, D, I, I, D * 7]
    solar = (D * 7)()
    months = {
        0: ((13.0827, 80.2707), [(1, 14, 10), (2, 13, 11), (3, 15, 12), (4, 14, 1), (5, 15, 2),
                                 (6, 15, 3), (7, 17, 4), (8, 17, 5), (9, 17, 6), (10, 18, 7),
                                 (11, 17, 8), (12, 16, 9)]),
        1: ((8.5241, 76.9366), [(4, 14, 1), (5, 15, 2), (6, 15, 3), (8, 17, 5), (9, 17, 6),
                                (10, 18, 7)]),
        2: ((20.2961, 85.8245), [(4, 14, 1)]),
        3: ((22.5726, 88.3639), [(4, 15, 1)]),
    }
    years = {0: 1948, 2: 1948, 3: 1433}
    for scheme, (site, firsts) in months.items():
        for month, day, rashi in firsts:
            for offset, want_day in ((0, 1), (-1, None)):
                lib.vv_julday(2026, month, day + offset, 6.5, 1, ct.byref(jd))
                assert lib.vv_solar_date(jd.value, *site, 5.5, LAHIRI, scheme, solar) == 0
                if want_day:
                    assert (int(solar[1]), int(solar[2])) == (rashi, 1), \
                        (scheme, month, day, solar[1], solar[2])
                    assert (int(solar[4]), int(solar[5])) == (month, day)
                    if rashi == 1 and scheme in years:
                        assert int(solar[0]) == years[scheme]
                else:   # the day before ends the previous month
                    assert int(solar[1]) == (rashi - 2) % 12 + 1 and int(solar[2]) == solar[6]
    lib.vv_julday(2026, 8, 17, 6.5, 1, ct.byref(jd))
    lib.vv_solar_date(jd.value, *months[1][0], 5.5, LAHIRI, 1, solar)
    assert int(solar[0]) == 1202   # Kollam era 1202 from Chingam 1, 2026
    # Regional references: Drik Panchang for Thiruvananthapuram, Chennai,
    # and Kolkata. Thai in 2025 has two Pushya spans.
    kerala, chennai, kolkata = (8.5241, 76.9366), (13.0827, 80.2707), (22.5726, 88.3639)
    regional = ((27, 2025, kerala, 9, 5), (27, 2026, kerala, 8, 26),
                (28, 2025, chennai, 1, 14), (28, 2026, chennai, 1, 14),
                (29, 2025, chennai, 2, 11), (29, 2026, chennai, 2, 1),
                (30, 2026, kolkata, 10, 16), (31, 2026, kolkata, 10, 18),
                (32, 2026, kolkata, 10, 20))
    regional_out = (D * 8)()
    for festival, year, site, month, day in regional:
        assert lib.vv_festival(festival, year, *site, 5.5, LAHIRI, regional_out) == 0
        assert list(regional_out[:3]) == [year, month, day], (festival, list(regional_out))
    print(f'Festivals: {checked} Drik Panchang dates (1983 and 2025-2026, New Delhi); '
          f'{len(days)} Ekadashis of 2026 with their gauna days; regional solar months of 2026')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
