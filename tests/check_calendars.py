"""Check the civil calendars of phase 12 against published equivalences
and their own definitions: Indian national calendar (15 August 1947 =
Shravana 24, 1869; 26 January 1950 = Magha 6, 1871; Chaitra 1 on 22 or 21
March), tabular Hijri (epoch 16 July 622 Julian, 10631 days per 30 years),
Nanakshahi (Chet 1 = 14 March, Vaisakh 1 = 14 April), and the regional
switches from the Julian to the Gregorian calendar (Britain: 2 September
1752 followed by 14 September; Russia: 31 January 1918 by 14 February). No
network or third-party modules."""
import ctypes as ct
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER


def main(path):
    lib = ct.CDLL(path)
    for name in ('national', 'hijri', 'nanakshahi'):
        getattr(lib, f'vv_{name}_from_gregorian').argtypes = [I, I, I, D * 3]
        getattr(lib, f'vv_{name}_to_gregorian').argtypes = [I, I, I, D * 3]
    lib.vv_julday.argtypes = [I, I, I, D, I, P(D)]
    lib.vv_revjul.argtypes = [D, I, P(I), P(I), P(I), P(D)]
    out, back = (D * 3)(), (D * 3)()
    ints = lambda v: tuple(int(x) for x in v)

    for name in ('national', 'hijri', 'nanakshahi'):
        forward = getattr(lib, f'vv_{name}_from_gregorian')
        inverse = getattr(lib, f'vv_{name}_to_gregorian')
        for year in (-100000, 100000):
            for date in ((year, 1, 1), (year, 2, 29), (year, 12, 31)):
                assert forward(*date, out) == 0
                assert inverse(*ints(out), back) == 0 and ints(back) == date, (name, date)
        for year in (-2147483648, 2147483647):
            assert inverse(year, 12, 1, back) != 0

    # Indian national calendar.
    for g, want in (((1947, 8, 15), (1869, 5, 24)), ((1950, 1, 26), (1871, 11, 6)),
                    ((2026, 3, 22), (1948, 1, 1)), ((2024, 3, 21), (1946, 1, 1)),
                    ((2024, 3, 20), (1945, 12, 30)), ((2026, 12, 20), (1948, 9, 29))):
        assert lib.vv_national_from_gregorian(*g, out) == 0 and ints(out) == want, (g, ints(out))
        assert lib.vv_national_to_gregorian(*want, back) == 0 and ints(back) == g

    # Round trips, day by day, from 1900 to 2100.
    jd, y, m, d, h = D(), I(), I(), I(), D()
    lib.vv_julday(1900, 1, 1, 12, 1, ct.byref(jd))
    start = jd.value
    lengths = {'hijri': {}}
    for k in range(0, 73050):
        lib.vv_revjul(start + k, 1, y, m, d, h)
        g = (y.value, m.value, d.value)
        for name in ('national', 'hijri', 'nanakshahi'):
            assert getattr(lib, f'vv_{name}_from_gregorian')(*g, out) == 0
            assert getattr(lib, f'vv_{name}_to_gregorian')(*ints(out), back) == 0
            assert ints(back) == g, (name, g, ints(out), ints(back))
        lib.vv_hijri_from_gregorian(*g, out)
        key = ints(out)[:2]
        lengths['hijri'][key] = max(lengths['hijri'].get(key, 0), int(out[2]))
    # Hijri months of 29 or 30 days; Dhu al-Hijjah 30 in the leap years.
    leap_years = {2, 5, 7, 10, 13, 16, 18, 21, 24, 26, 29}
    for (year, month), n in lengths['hijri'].items():
        if (year, month) in (min(lengths['hijri']), max(lengths['hijri'])):
            continue
        want = 30 if month % 2 == 1 else 29
        if month == 12 and year % 30 in leap_years:
            want = 30
        assert n == want, (year, month, n)
    # Years before 1 AH follow the same 30-year cycle (found by fuzzing: the
    # leap test used C's negative remainder), and huge years are refused.
    for year in range(-89, 31):
        long_year = lib.vv_hijri_to_gregorian(year, 12, 30, out) == 0
        assert long_year == (year % 30 in leap_years), year
        if long_year:
            assert lib.vv_hijri_from_gregorian(*ints(out), back) == 0
            assert ints(back) == (year, 12, 30), (year, ints(back))
    for year in (687865855, -687865855, 2**31 - 1, -2**31):
        assert lib.vv_hijri_to_gregorian(year, 12, 1, out) == -1
        assert lib.vv_national_to_gregorian(year, 12, 1, out) == -1
    # Epoch: 1 Muharram 1 = 16 July 622 Julian = 19 July 622 Gregorian.
    assert lib.vv_hijri_to_gregorian(1, 1, 1, out) == 0 and ints(out) == (622, 7, 19)
    # 1 Muharram 1400 began on 21 November 1979.
    assert lib.vv_hijri_to_gregorian(1400, 1, 1, out) == 0 and ints(out) == (1979, 11, 21)
    lib.vv_julday(622, 7, 16, 12, 0, ct.byref(jd))
    lib.vv_revjul(jd.value, 1, y, m, d, h)
    assert (y.value, m.value, d.value) == (622, 7, 19)

    # Nanakshahi.
    for g, want in (((2026, 3, 14), (558, 1, 1)), ((2026, 4, 14), (558, 2, 1)),
                    ((2026, 3, 13), (557, 12, 30)), ((2024, 3, 13), (555, 12, 31))):
        assert lib.vv_nanakshahi_from_gregorian(*g, out) == 0 and ints(out) == want, \
            (g, ints(out))

    # Regional switches.
    lib.vv_gregorian_switch.argtypes = [I, P(D)]
    lib.vv_julday_switch.argtypes = [I, I, I, D, D, P(D)]
    lib.vv_revjul_switch.argtypes = [D, D, P(I), P(I), P(I), P(D)]
    first = D()
    a, b = D(), D()
    for region, before, after in ((2, (1752, 9, 2), (1752, 9, 14)),
                                  (6, (1918, 1, 31), (1918, 2, 14)),
                                  (0, (1582, 10, 4), (1582, 10, 15))):
        assert lib.vv_gregorian_switch(region, ct.byref(first)) == 0
        assert lib.vv_julday_switch(*before, 0, first.value, ct.byref(a)) == 0
        assert lib.vv_julday_switch(*after, 0, first.value, ct.byref(b)) == 0
        assert b.value - a.value == 1, region
        skipped = (after[0], after[1], after[2] - 1) if after[2] > 1 else (before[0], before[1],
                                                                            before[2] + 1)
        assert lib.vv_julday_switch(*skipped, 0, first.value, ct.byref(a)) != 0, region
        lib.vv_revjul_switch(b.value, first.value, y, m, d, h)
        assert (y.value, m.value, d.value) == after
        lib.vv_revjul_switch(b.value - 1, first.value, y, m, d, h)
        assert (y.value, m.value, d.value) == before
    lib.vv_julday(1582, 10, 15, 0, 1, ct.byref(jd))
    lib.vv_gregorian_switch(0, ct.byref(first))
    assert first.value == jd.value
    assert lib.vv_gregorian_switch(9, ct.byref(first)) != 0
    for bad in ((2026, 13, 1), (2026, 1, 32), (2026, 2, 0)):
        assert lib.vv_national_to_gregorian(*bad, out) != 0
    assert lib.vv_hijri_to_gregorian(1446, 2, 30, out) != 0     # Safar has 29 days
    print('Calendars: national, Hijri and Nanakshahi round trips 1900-2100 and published '
          'equivalences; Julian-Gregorian switches of Rome, Britain and Russia')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
