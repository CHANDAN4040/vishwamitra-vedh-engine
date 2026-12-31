"""Check natal houses, the Varshphal table, and the 35-year graha cycle."""

import ctypes as ct
import random
import sys
import zlib


def check_palm_and_property(lib):
    i, d = ct.c_int, ct.c_double
    palm = lib.vv_lal_kitab_palm_sign_chart
    direction = lib.vv_lal_kitab_house_direction
    palm.argtypes = [i, i, ct.POINTER(d)]
    direction.argtypes = [i, ct.POINTER(d)]
    out = (d * 12)()
    assert palm(12, 3, out) == 0
    assert tuple(out) == (4, 5, 6, 7, 8, 9, 10, 11, 12, 1, 2, 3)
    for house in range(1, 13):
        for sign in range(1, 13):
            assert palm(house, sign, out) == 0
            assert out[house - 1] == sign
            assert set(out) == set(range(1, 13))
            assert all(b == a % 12 + 1 for a, b in zip(out, out[1:]))

    compass, wall, courtyard = 0, 1, 2
    property_out = (d * 2)()
    for house, expected in enumerate((
        (compass, 90), (compass, 315), (compass, 180), (compass, 45),
        (wall, 90), (compass, 0), (compass, 225), (wall, 180),
        (courtyard, -1), (compass, 270), (wall, 270), (compass, 135),
    ), 1):
        assert direction(house, property_out) == 0
        assert tuple(property_out) == expected

    sentinel = (d * 12)(*([42] * 12))
    for house, sign in ((0, 1), (13, 1), (1, 0), (1, 13)):
        assert palm(house, sign, sentinel) == -1
        assert tuple(sentinel) == (42,) * 12
    assert palm(12, 3, None) == -1
    prop_sentinel = (d * 2)(42, 42)
    assert direction(0, prop_sentinel) == -1
    assert direction(13, prop_sentinel) == -1
    assert tuple(prop_sentinel) == (42, 42)
    assert direction(9, None) == -1


def check_palm_effect_classes(lib):
    i, d = ct.c_int, ct.c_double
    effects = lib.vv_lal_kitab_palm_effect_classes
    effects.argtypes = [i] * 5 + [ct.POINTER(d)]
    lord_masks = tuple(1 << g for g in (4, 3, 2, 1, 0, 2, 3, 4, 5, 6, 6, 5))
    grahas = (*range(7), 101, 102)
    out = (d * 3)()

    # Printed p. 155 gives Gemini in 12 and a separate Moon mark in 5.
    assert effects(12, 3, 5, 1, 5, out) == 0
    assert tuple(out) == (4, 2, 2)
    assert effects(12, 3, 5, 1, 6, out) == 0
    assert tuple(out) == (4, 2, 0)

    for house in range(1, 13):
        for sign in range(1, 13):
            ascendant = (sign - house) % 12 + 1
            assert effects(house, sign, 0, -1, 1, out) == 0
            assert tuple(out) == (ascendant, lord_masks[ascendant - 1], 0)
        for index, graha in enumerate(grahas):
            assert effects(12, 3, house, graha, house, out) == 0
            assert tuple(out) == (4, 2, 1 << index)

    out[:] = (42,) * 3
    for args in ((0, 3, 5, 1, 5), (12, 13, 5, 1, 5), (12, 3, -1, 1, 5),
                 (12, 3, 13, 1, 5), (12, 3, 5, 7, 5), (12, 3, 5, 1, 0)):
        assert effects(*args, out) == -1 and tuple(out) == (42,) * 3
    assert effects(12, 3, 5, 1, 5, None) == -1


def check_birth_and_upay(lib):
    i, d = ct.c_int, ct.c_double
    birth = lib.vv_lal_kitab_birth_rulers
    upay = lib.vv_lal_kitab_upay_reference
    birth.argtypes = upay.argtypes = [i, i, ct.POINTER(d)]
    birth_upay = lib.vv_lal_kitab_birth_upay
    birth_upay.argtypes = [i] * 4 + [ct.POINTER(i)]
    helper = i()
    sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu = (*range(7), 101, 102)

    # Printed p. 42, ordered Monday through Sunday to match day_of_week.
    weekday_refs = ((moon, 4), (mars, 3), (mercury, 7), (jupiter, 9),
                    (venus, 7), (saturn, 10), (sun, 1))
    printed_order = (jupiter, sun, moon, venus, mars, mercury, saturn, rahu, ketu)
    birth_out, upay_out = (d * 3)(), (d * 4)()
    for weekday, (graha, house) in enumerate(weekday_refs):
        for time in printed_order:
            assert birth(weekday, time, birth_out) == 0
            assert tuple(birth_out) == (graha, time, house)
            for affected in range(1, 13):
                for manda in (0, 1):
                    assert birth_upay(weekday, time, affected, manda, ct.byref(helper)) == 0
                    expected = 1 << graha if manda and affected == house else 0
                    assert helper.value == expected

    # The two examples on pp. 154–155.
    assert birth_upay(0, rahu, 4, 1, ct.byref(helper)) == 0 and helper.value == 1 << moon
    assert birth_upay(1, jupiter, 3, 1, ct.byref(helper)) == 0 and helper.value == 1 << mars
    helper.value = 42
    for args in ((-1, rahu, 4, 1), (7, rahu, 4, 1), (0, 7, 4, 1),
                 (0, rahu, 0, 1), (0, rahu, 13, 1), (0, rahu, 4, 2)):
        assert birth_upay(*args, ct.byref(helper)) == -1 and helper.value == 42
    assert birth_upay(0, rahu, 4, 1, None) == -1
    for row, graha in enumerate(printed_order, 1):
        assert upay(graha, 0, upay_out) == 0
        assert tuple(upay_out) == (row, 40, 43, 1)
        assert upay(graha, 1, upay_out) == 0
        assert tuple(upay_out) == (row, 40, 43, 7)

    for fn, args, size in (
        (birth, (-1, rahu), 3), (birth, (7, rahu), 3), (birth, (0, 7), 3),
        (upay, (7, 0), 4), (upay, (ketu, 2), 4), (upay, (ketu, -1), 4),
    ):
        sentinel = (d * size)(*([42] * size))
        assert fn(*args, sentinel) == -1
        assert tuple(sentinel) == (42,) * size
    assert birth(0, rahu, None) == -1
    assert upay(ketu, 0, None) == -1


def check_upay_helpers(lib):
    i = ct.c_int
    helper = lib.vv_lal_kitab_upay_helper_mask
    helper.argtypes = [i, i, i, i, ct.POINTER(i)]
    manda_rahu, manda_ketu, papi_pair, moon_venus = range(4)
    mercury, mars, rahu, ketu = (1 << bit for bit in (2, 4, 7, 8))
    out = i()
    for mars_house in range(1, 13):
        for mercury_house in range(1, 13):
            for context, candidate in (
                (manda_rahu, ketu), (manda_ketu, rahu),
                (papi_pair, mercury if mars_house in (1, 3, 8) else mars),
                (moon_venus, mars if mercury_house in (3, 6, 7, 9) else mercury),
            ):
                for eligible in (0, 511, mercury, mars, rahu, ketu, mercury | mars):
                    expected = candidate
                    if context == papi_pair and not eligible & mars:
                        expected = mercury
                    if context == moon_venus and not eligible & mercury:
                        expected = mars
                    assert helper(context, mars_house, mercury_house, eligible, ct.byref(out)) == 0
                    assert out.value == (expected & eligible)
    out.value = 42
    for args in ((-1, 1, 1, 511), (4, 1, 1, 511), (2, 0, 1, 511),
                 (3, 1, 13, 511), (1, 1, 1, -1), (1, 1, 1, 512)):
        assert helper(*args, ct.byref(out)) == -1
        assert out.value == 42
    assert helper(0, 1, 1, 511, None) == -1


def check_effect_classes(lib):
    i, d = ct.c_int, ct.c_double
    rule = lib.vv_lal_kitab_effect_classes
    rule.argtypes = [i] * 9 + [ct.POINTER(d)]
    house_info = lib.vv_lal_kitab_house_info
    house_info.argtypes = [i, ct.POINTER(d)]
    sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu = range(9)
    fixed = ((mars,), (rahu, ketu), (saturn,), (moon,), (jupiter, sun), (mercury, ketu),
             (venus,), (mars,), (jupiter,), (saturn,), (jupiter, saturn), (rahu,))
    rashiphal = ((rahu,), (), (saturn,), (mars,), (), (),
                 (), (venus, ketu), (saturn,), (mercury, ketu), (saturn,), (mercury, jupiter, rahu))
    wealth = {6: (sun, mars, jupiter), 7: (sun,)}
    out, dignity = (d * 4)(), (d * 5)()
    for house in range(1, 13):
        assert house_info(house, dignity) == 0
        assert rule(*([house] * 9), out) == 0
        assert tuple(out) == (
            sum(1 << g for g in fixed[house - 1]),
            sum(1 << g for g in rashiphal[house - 1]),
            sum(1 << g for g in wealth.get(house, ())),
            dignity[2],
        )
    # Saturn in 3 and Rahu in 12 have both labels.
    assert rule(7, 8, 10, 8, 6, 6, 3, 12, 10, out) == 0
    assert int(out[0]) & int(out[1]) == (1 << saturn) | (1 << rahu)
    assert out[2] == (1 << sun) | (1 << mars) | (1 << jupiter)
    sentinel = (d * 4)(*([42] * 4))
    assert rule(*([1] * 8), 13, sentinel) == -1
    assert tuple(sentinel) == (42,) * 4
    assert rule(*([1] * 9), None) == -1


def check_chart_upay(lib):
    i, d = ct.c_int, ct.c_double
    detect = lib.vv_lal_kitab_chart_upay
    detect.argtypes = [i] * 11 + [ct.POINTER(d)]
    helper = lib.vv_lal_kitab_upay_helper_mask
    helper.argtypes = [i] * 4 + [ct.POINTER(i)]
    out = (d * 5)()
    candidate = i()
    rng = random.Random(151153)
    observed = set()
    for _ in range(3000):
        chart = [rng.randrange(1, 13) for _ in range(9)]
        manda, eligible = rng.randrange(512), rng.randrange(512)
        active = (bool(manda & 128), bool(manda & 256),
                  len(set(chart[6:])) < 3, chart[1] == chart[3])
        context_mask = sum(1 << index for index, present in enumerate(active) if present)
        observed.add(context_mask)
        masks = []
        for index, present in enumerate(active):
            assert helper(index, chart[4], chart[2], eligible, ct.byref(candidate)) == 0
            masks.append(candidate.value if present else 0)
        assert detect(*chart, manda, eligible, out) == 0
        assert tuple(out) == (context_mask, *masks)
    assert observed == set(range(16))

    chart = [1, 2, 3, 2, 1, 6, 7, 7, 12]
    assert detect(*chart, 384, 0, out) == 0
    assert tuple(out) == (15, 0, 0, 0, 0)
    sentinel = (d * 5)(*([42] * 5))
    for args in ((*chart, 512, 0), (*chart, 0, -1), (*chart[:-1], 13, 0, 0)):
        assert detect(*args, sentinel) == -1
        assert tuple(sentinel) == (42,) * 5
    assert detect(*chart, 0, 0, None) == -1


def check_ninth_house_upay(lib):
    i, d = ct.c_int, ct.c_double
    lookup = lib.vv_lal_kitab_ninth_house_upay
    lookup.argtypes = [i] * 11 + [ct.POINTER(d)]
    out = (d * 10)()
    friend_masks = (
        32 | 16 | 2, 1 | 4, 1 | 8 | 128, 64 | 4 | 256, 1 | 2 | 32,
        1 | 16 | 2, 4 | 8 | 128, 4 | 64 | 256, 8 | 128,
    )
    for graha in range(9):
        chart = [4] * 9
        chart[graha] = 9
        for eligible in range(512):
            assert lookup(*chart, 511, eligible, out) == 0
            expected = [0] * 10
            expected[0] = 1 << graha
            expected[graha + 1] = friend_masks[graha] & eligible
            assert tuple(out) == tuple(expected)
    chart = [4, 4, 9, 9, 9, 5, 6, 7, 8]
    assert lookup(*chart, 4 | 8 | 128, 1 | 64 | 256, out) == 0
    assert tuple(out) == (12, 0, 0, 1, 64 | 256, 0, 0, 0, 0, 0)

    out[:] = (42,) * 10
    assert lookup(*chart, 512, 0, out) == -1 and tuple(out) == (42,) * 10
    assert lookup(*chart, 0, -1, out) == -1 and tuple(out) == (42,) * 10
    assert lookup(*chart[:-1], 13, 0, 0, out) == -1 and tuple(out) == (42,) * 10
    assert lookup(*chart, 0, 0, None) == -1


def check_cycle(lib):
    d, i, p = ct.c_double, ct.c_int, ct.POINTER
    lib.vv_lal_kitab_cycle.argtypes = [i, i, p(d)]

    # Rupchand Joshi, Lal Kitab (1952), printed pages 38–40.
    jupiter, sun, moon, venus, mars, mercury, saturn, rahu, ketu = (5, 0, 1, 3, 4, 2, 6, 101, 102)
    expected_order = (jupiter, sun, moon, venus, mars, mercury, saturn, rahu, ketu)
    expected_lengths = (72, 24, 12, 36, 72, 24, 72, 72, 36)
    expected_intermediaries = (
        (ketu, jupiter, sun), (sun, moon, mars), (jupiter, sun, moon),
        (mars, venus, mercury), (mars, saturn, venus), (moon, mars, jupiter),
        (rahu, mercury, saturn), (mars, ketu, rahu), (saturn, rahu, ketu),
    )
    timeline = []
    starts = []
    for graha, months, intermediaries in zip(expected_order, expected_lengths, expected_intermediaries):
        starts.append(len(timeline))
        third = months // 3
        for offset, intermediary in enumerate(intermediaries):
            timeline.extend(
                (graha, intermediary, offset * third + month, months, month, third)
                for month in range(third)
            )
    assert len(timeline) == 420

    out = (d * 6)()
    for first, start in zip(expected_order, starts):
        for elapsed in (*range(841), 2**31 - 1):
            assert lib.vv_lal_kitab_cycle(first, elapsed, out) == 0
            assert tuple(out) == timeline[(start + elapsed) % 420]

    anchored = lib.vv_lal_kitab_cycle_from_event
    anchored.argtypes = [i, i, i, i, p(d)]
    # Printed pp. 214–215: Venus starts in running year 17. The
    # regular periods in the worked example resolve on either side.
    periods = ((8, 13, jupiter), (14, 15, sun), (16, 16, moon),
               (17, 19, venus), (20, 25, mars), (26, 27, mercury),
               (28, 33, saturn), (34, 39, rahu), (40, 42, ketu),
               (43, 48, jupiter), (52, 54, venus))
    for first_year, last_year, graha in periods:
        for age in range((first_year - 1) * 12, last_year * 12):
            assert anchored(venus, 192, 0, age, out) == 0
            assert out[0] == graha
            assert anchored(venus, 228, 1, age, out) == 0
            assert out[0] == graha

    for graha, start, length in zip(expected_order, starts, expected_lengths):
        for age in (*range(841), 2**31 - 1):
            assert anchored(graha, 420, 0, age, out) == 0
            assert tuple(out) == timeline[(start + age - 420) % 420]
            assert anchored(graha, 420 + length, 1, age, out) == 0
            assert tuple(out) == timeline[(start + age - 420) % 420]
        assert anchored(graha, 2**31 - 1, 0, 0, out) == 0
        assert tuple(out) == timeline[(start - (2**31 - 1)) % 420]

    out = (d * 6)(*([42] * 6))
    for args in ((-1, 192, 0, 0), (venus, -1, 0, 0), (venus, 0, 2, 0),
                 (venus, 0, 0, -1)):
        assert anchored(*args, out) == -1
        assert tuple(out) == (42,) * 6
    assert anchored(venus, 0, 0, 0, None) == -1

    for graha, elapsed in ((-1, 0), (7, 0), (sun, -1)):
        assert lib.vv_lal_kitab_cycle(graha, elapsed, out) == -1
        assert tuple(out) == (42,) * 6
    assert lib.vv_lal_kitab_cycle(sun, 0, None) == -1


def check_varshphal(lib):
    d, i, p = ct.c_double, ct.c_int, ct.POINTER
    lib.vv_lal_kitab_varshphal_house.argtypes = [i, i, p(i)]
    lib.vv_lal_kitab_varshphal.argtypes = [d, d, d, i, i, i, p(d)]
    lib.vv_lal_kitab_varshphal_month.argtypes = [i, i, i, p(i)]
    lib.vv_lal_kitab_rotate_house.argtypes = [i, i, i, p(i)]

    def scalar(function, *args):
        result = i()
        assert function(*args, ct.byref(result)) == 0
        return result.value

    year_house = lib.vv_lal_kitab_varshphal_house
    table = [
        [scalar(year_house, year, house) for house in range(1, 13)]
        for year in range(1, 121)
    ]
    # Read from the printed table, pp. 222–225 of the Pancholi transcription,
    # with the eleven cells that break its structure corrected.
    assert table[0] == [1, 9, 10, 3, 5, 2, 11, 7, 6, 12, 4, 8]
    # Years 81–84 as in independent copies of the table (e.g. R. N.
    # Bhandari's Varshphal chart and the Astrostudents chart).
    assert table[80] == [12, 1, 7, 5, 11, 10, 9, 4, 8, 3, 2, 6]
    assert table[81] == [10, 12, 2, 7, 5, 3, 4, 9, 6, 8, 11, 1]
    assert table[82] == [8, 6, 12, 10, 3, 5, 11, 1, 9, 2, 4, 7]
    assert table[83][:9] == [6, 7, 8, 12, 10, 9, 3, 5, 4]
    assert table[50][4:6] == [8, 3] and table[51][4:6] == [11, 7]
    assert table[116][4] == 6 and table[119][0] == 6
    houses = set(range(1, 13))
    for year, row in enumerate(table):
        assert set(row) == houses, year + 1
        assert row[0] == table[year % 12][0], year + 1
    for start in range(0, 120, 12):
        for column in range(12):
            assert {table[start + k][column] for k in range(12)} == houses
    assert zlib.crc32(bytes(house for row in table for house in row)) == 0xF557EABE

    for node in (0, 1):
        birth = (2451545, 28.6, 77.2, 1, node)
        natal, annual = (d * 9)(), (d * 9)()
        assert lib.vv_lal_kitab_chart(*birth, natal) == 0
        for year, row in enumerate(table, 1):
            assert lib.vv_lal_kitab_varshphal(*birth, year, annual) == 0
            assert list(annual) == [row[int(house) - 1] for house in natal]

    # Printed pp. 218–221: Mars in an empty natal fourth house follows
    # the annual Sun's eighth month. The worked monthly chart sends the
    # annual Sun at house 12 to house 5 and Ketu at house 1 to house 6.
    month = lib.vv_lal_kitab_varshphal_month
    assert scalar(month, 4, 0, 8) == 8
    assert scalar(month, 2, 1, 8) == 2
    rotate = lib.vv_lal_kitab_rotate_house
    assert scalar(rotate, 12, 12, 5) == 5
    assert scalar(rotate, 1, 12, 5) == 6
    for anchor in range(1, 13):
        for target in range(1, 13):
            result = [scalar(rotate, h, anchor, target) for h in range(1, 13)]
            assert set(result) == set(range(1, 13))
            assert result[anchor - 1] == target

    sentinel = i(42)
    for function, args in (
        (year_house, (0, 1)), (year_house, (121, 1)), (year_house, (1, 13)),
        (month, (1, 2, 3)), (month, (1, 1, 13)), (rotate, (1, 0, 1)),
    ):
        assert function(*args, ct.byref(sentinel)) == -1
        assert sentinel.value == 42
    annual = (d * 9)(*([42] * 9))
    assert lib.vv_lal_kitab_varshphal(*birth, 121, annual) == -1
    assert lib.vv_lal_kitab_varshphal(1e6, *birth[1:], 1, annual) == -1
    assert list(annual) == [42] * 9


# ---- 1952 rules: an independent transcription checked against the engine.
SU, MO, ME, VE, MA, JU, SA, RA, KE = range(9)
BODY = (0, 1, 2, 3, 4, 5, 6, 101, 102)
FRIENDS = {SU: {JU, MA, MO}, MO: {SU, ME}, ME: {SU, VE, RA}, VE: {SA, ME, KE},
           MA: {SU, MO, JU}, JU: {SU, MA, MO}, SA: {ME, VE, RA}, RA: {ME, SA, KE},
           KE: {VE, RA}}
ENEMIES = {SU: {VE, SA, RA}, MO: {KE, RA}, ME: {MO}, VE: {SU, MO, RA}, MA: {ME, KE},
           JU: {VE, ME}, SA: {SU, MO, MA}, RA: {SU, VE, MA}, KE: {MO, MA}}
# p. 51, houses 1..12
LORD = [{MA}, {VE}, {ME}, {MO}, {SU}, {ME}, {VE}, {MA}, {JU}, {SA}, {SA}, {JU}]
EXALTED = [{SU}, {MO}, {RA}, {JU}, set(), {ME, RA}, {SA}, set(), {KE}, {MA}, set(), {VE, KE}]
DEBILITATED = [{SA}, set(), {KE}, {MA}, set(), {VE, KE}, {SU}, {MO}, {RA}, {JU}, set(), {ME, RA}]
PAKKA = [{SU}, {JU}, {MA}, {MO}, {JU}, {KE}, {VE, ME}, {MA, SA}, {JU}, {SA}, {JU}, {RA}]
AWAKENER = [{MA}, {MO}, {ME}, {MO}, {SU}, {RA}, {VE}, {MO}, {JU}, {SA}, {JU}, {KE}]
ASPECT = {1: ([7], 100), 3: ([9, 11], 50), 4: ([10], 100), 5: ([9], 50), 6: ([12], 25), 8: ([2], 25)}
RIN = [({2, 5, 9, 12}, {VE, ME, RA}), ({5}, {VE, SA, RA, KE}), ({4}, {KE}),
       ({2, 7}, {SU, RA, MO}), ({1, 8}, {ME, KE}), ({3, 6}, {MO}),
       ({10, 11}, {SU, MO, MA}), ({12}, {SU, VE, MA}), ({6}, {MO, MA})]
BLIND = {ME: {JU, MO, MA}, VE: {JU, MO, RA}, SA: {SU, MO, MA}, RA: {SU, MO, MA, JU},
         KE: {SU, MO, MA}}
MASNUI = [{SU, VE}, {ME, VE}, {SU, JU}, {RA, KE}, {SU, ME}, {SU, SA}, {JU, RA}, {VE, JU},
          {MA, ME}, {MA, SA}, {SU, SA}, {VE, SA}, {MO, SA}]
WAKER = {2: [10], 7: [1], 9: [2, 3, 5], 10: [2], 11: [3], 12: [6]}


def mask(items, base=0):
    return sum(1 << (i - base) for i in items)


def expected_analysis(h):
    occ = {k: {g for g in range(9) if h[g] == k} for k in range(1, 13)}
    aspected = {t for f, (ts, _) in ASPECT.items() if occ[f] for t in ts}
    sleeping = set()
    for g in range(9):
        k = h[g]
        if g in PAKKA[k - 1]:
            continue
        houses = WAKER.get(k) or ASPECT[k][0]
        if not any(occ[t] for t in houses):
            sleeping.add(g)
    sleeping_houses = {k for k in range(1, 13) if not occ[k] and k not in aspected}
    rin = {r for r, (hs, en) in enumerate(RIN) if any(occ[k] & en for k in hs)}
    teva = 0
    if any(BLIND.get(g, set()) & occ[10] for g in occ[10]):
        teva |= 1
    if h[SU] == 4 and h[SA] == 7:
        teva |= 2
    fist = occ[1] | occ[4] | occ[7] | occ[10]
    if not fist or fist <= {SA, RA, KE} or fist == {ME}:
        teva |= 4
    papa = 4 in (h[RA], h[KE]) or h[MO] in (h[RA], h[KE])
    shani = h[SA] == 11 or h[SA] == h[JU]
    teva |= 16 * papa | 32 * shani | 8 * (papa and shani) | 64 * (h[JU] == h[VE])
    kayam = set()
    for g in range(9):
        k, en = h[g], ENEMIES[g]
        incoming = {f for f, (ts, _) in ASPECT.items() if k in ts}
        if not (occ[k] & en or LORD[k - 1] & en or PAKKA[k - 1] & en or g in DEBILITATED[k - 1]
                or any(occ[f] & en for f in incoming)):
            kayam.add(g)
    masnui = {m for m, pair in enumerate(MASNUI) if any(pair <= occ[k] for k in occ)}
    return [mask(sleeping), mask(sleeping_houses, 1), mask(rin), teva, mask(kayam), mask(masnui)]


def expected_dhokha(h, year):
    occ = {k: {g for g in range(9) if h[g] == k} for k in range(1, 13)}
    slots = [{SU}, {MO}, {KE}, {MA}, {ME}, {SA}, {RA}, occ[8] or {MA, SA}, occ[9] or {JU},
             {JU}, {VE}, occ[12] or {JU}]
    start = {6: 9, 9: 6}.get(h[SU], h[SU])
    if h[SU] == 7 and not occ[1]:
        start = 5
    column = (year - 1) % 12 + 1
    return mask(slots[(column - start) % 12])


def check_effect_houses(lib):
    i = ct.c_int
    individual = lib.vv_lal_kitab_individual_effect_house
    ordinary = lib.vv_lal_kitab_ordinary_effect_house
    individual.argtypes = [i, i, ct.POINTER(i)]
    ordinary.argtypes = [i, i, i, ct.POINTER(i)]

    def effect(function, *args):
        out = i(42)
        assert function(*args, ct.byref(out)) == 0
        return out.value

    assert effect(individual, 52, 11) == 8  # p. 219
    assert effect(individual, 25, 3) == 1
    assert effect(ordinary, 25, 3, 1 << 4) == 5  # p. 216 divisor 10
    for year in range(1, 121):
        for natal in range(1, 13):
            assert effect(individual, year, natal) == (year % natal or natal)
            divisor = {1: 12, 2: 11, 3: 10}.get(natal, natal)
            expected = year % divisor or natal
            assert effect(ordinary, year, natal, 0xfff) == expected
            assert effect(ordinary, year, natal, 0) == natal

    out = i(42)
    for year, house in ((0, 1), (121, 1), (1, 0), (1, 13)):
        assert individual(year, house, ct.byref(out)) == -1
        assert ordinary(year, house, 0, ct.byref(out)) == -1
        assert out.value == 42
    for mask in (-1, 0x1000):
        assert ordinary(25, 3, mask, ct.byref(out)) == -1
        assert out.value == 42
    assert individual(25, 3, None) == -1
    assert ordinary(25, 3, 0, None) == -1


def check_children_effect_house(lib):
    i, d = ct.c_int, ct.c_double
    children = lib.vv_lal_kitab_children_effect_house
    children.argtypes = [i, i, i, ct.POINTER(d)]
    annual_house = lib.vv_lal_kitab_varshphal_house
    annual_house.argtypes = [i, i, ct.POINTER(i)]

    house1, house5, house8 = 1, 1 << 4, 1 << 7
    out = (d * 2)()
    # Printed p. 217: year 25 has a zero remainder; year 26 only
    # uses house 1 when it is occupied in the natal chart.
    assert children(25, 8, house1 | house5 | house8, out) == 0
    assert tuple(out) == (5, 0)
    assert children(26, 8, house1 | house5 | house8, out) == 0
    assert tuple(out) == (1, 0)
    assert children(26, 8, house5 | house8, out) == 0
    assert tuple(out) == (5, 0)
    expected = i()
    for year in range(1, 121):
        for ketu in range(1, 13):
            if ketu == 5:
                continue
            assert annual_house(year, ketu, ct.byref(expected)) == 0
            assert children(year, ketu, 1 << (ketu - 1), out) == 0
            assert tuple(out) == (expected.value, 1)

    sentinel = (d * 2)(42, 42)
    for args in ((0, 8, house8), (121, 8, house8), (1, 0, house8),
                 (1, 8, house1), (1, 8, -1), (1, 8, house8 | 0x1000)):
        assert children(*args, sentinel) == -1
        assert tuple(sentinel) == (42, 42)
    assert children(1, 8, house8, None) == -1


def check_subcharts(lib):
    subchart = lib.vv_lal_kitab_subchart
    subchart.argtypes = [ct.c_int] * 11 + [ct.POINTER(ct.c_double)]
    month, day, hour, minute, second, night, daylight, week, degree = range(9)
    annual = (12, 5, 12, 8, 9, 11, 10, 5, 1)

    # Printed p. 221, all nine placements at each step of the worked chart.
    chart = annual
    for kind, ordinal, expected in (
        (month, 5, (5, 10, 5, 1, 2, 4, 3, 10, 6)),
        (day, 17, (9, 2, 9, 5, 6, 8, 7, 2, 10)),
        (hour, 23, (7, 12, 7, 3, 4, 6, 5, 12, 8)),
        (minute, 25, (3, 8, 3, 11, 12, 2, 1, 8, 4)),
        (second, 28, (6, 11, 6, 2, 3, 5, 4, 11, 7)),
    ):
        out = (ct.c_double * 9)()
        assert subchart(kind, ordinal, *chart, out) == 0
        assert tuple(out) == expected
        chart = tuple(map(int, out))

    # Printed p. 221: the degree example places the Moon in house 3.
    assert subchart(degree, 3, *chart, out) == 0
    assert tuple(out) == (10, 3, 10, 6, 7, 9, 8, 3, 11)

    assert subchart(night, 2, *annual, out) == 0
    assert tuple(out) == (9, 2, 9, 5, 6, 8, 7, 2, 10)
    # Printed p. 222 says Ketu goes to house 2, consistent with the
    # other eight placements. The diagram draws Ketu in house 4.
    assert subchart(daylight, 2, *annual, out) == 0
    assert tuple(out) == (1, 6, 1, 9, 10, 12, 11, 6, 2)

    for kind, anchor, limit, relative in (
        (month, 0, 12, False), (day, 4, 31, True), (hour, 5, 24, True),
        (minute, 6, 60, False), (second, 2, 60, True),
        (week, 3, 12, False), (degree, 1, 12, False),
    ):
        for ordinal in range(1, limit + 1):
            assert subchart(kind, ordinal, *annual, out) == 0
            start = annual[anchor] - 1 if relative else 0
            assert out[anchor] == (start + ordinal - 1) % 12 + 1
            assert (out[0] - out[7]) % 12 == (annual[0] - annual[7]) % 12

    sentinel = (ct.c_double * 9)(*([42] * 9))
    for kind, ordinal, houses in (
        (-1, 1, annual), (9, 1, annual), (month, 0, annual),
        (week, 0, annual), (week, 13, annual), (degree, 0, annual),
        (degree, 35, annual),
        (month, 13, annual), (day, 32, annual), (hour, 25, annual),
        (minute, 61, annual), (second, 61, annual), (night, 1, annual),
        (daylight, 3, annual), (month, 1, (*annual[:-1], 13)),
    ):
        assert subchart(kind, ordinal, *houses, sentinel) == -1
        assert tuple(sentinel) == (42,) * 9
    assert subchart(month, 1, *annual, None) == -1


def check_planet_references(lib):
    i = ct.c_int
    saturn = lib.vv_lal_kitab_saturn_eye_houses
    mercury = lib.vv_lal_kitab_mercury_reference
    d = ct.c_double
    saturn.argtypes = [i, ct.POINTER(i)]
    mercury.argtypes = [i, ct.POINTER(d)]
    saturn_targets = {1: (7,), 2: (8, 12), 3: (5, 9, 11),
                      4: (2, 8, 10, 11), 10: (2, 3, 4, 5)}
    sun, moon, me, venus, mars, jupiter, sa, rahu, ketu = range(9)
    mercury_targets = ((sun,), (jupiter,), (mars,), (moon,), (jupiter,),
                       (ketu,), (me, venus), (mars,), (), (sa,), (jupiter,), (rahu,))
    out = i()
    mercury_out = (d * 2)()
    for house, grahas in enumerate(mercury_targets, 1):
        assert mercury(house, mercury_out) == 0
        assert tuple(mercury_out) == (sum(1 << g for g in grahas), {3: 1, 8: -1}.get(house, 0))
        assert saturn(house, ct.byref(out)) == 0
        assert out.value == sum(1 << (h - 1) for h in saturn_targets.get(house, ()))

    out.value = 42
    mercury_out[:] = (42, 42)
    for house in (0, 13):
        assert saturn(house, ct.byref(out)) == -1 and out.value == 42
        assert mercury(house, mercury_out) == -1 and tuple(mercury_out) == (42, 42)
    assert saturn(1, None) == -1
    assert mercury(1, None) == -1


def check_pair_context(lib):
    from itertools import product
    f = lib.vv_lal_kitab_pair_context_flags
    f.argtypes = [ct.c_int] * 9 + [ct.POINTER(ct.c_int)]
    out = ct.c_int()
    def check(chart, expected):
        su, mo, me, ve, ma, ju, sa, ra, ke = chart
        tests = (
            ve == ma == 10 and 2 in chart,
            ve == me == 9 and bool({mo, ke, ju} & {1, 3, 6, 7, 9, 11}),
            ve == sa == 4 and su == 10,
            ve == ra == 3,
            ve == ke == 1 and ma == 4,
            ma == ra == 10 and (ke, su) == (4, 6),
            ma == ke and ve == sa,
            me == sa == mo == 4,
            me == ke and me in (3, 11),
            sa == ra == 7 and ve in (8, 9, 4),
            sa == ke == 8,
        )
        expected |= sum(128 << i for i, match in enumerate(tests) if match)
        assert f(*chart, ct.byref(out)) == 0
        assert out.value == expected, (chart, expected, out.value)

    by_house = (32, 8, 8, 32, 8, 8, 16, 32, 32, 16, 16, 64)
    # Vary every body in each example, including third-body exclusions.
    for example in (
        [2,5,6,10,10,5,5,5,5], [5,5,9,9,5,3,5,5,5],
        [10,5,6,4,5,5,4,5,5], [5,5,6,3,5,5,5,3,5],
        [5,5,6,1,4,5,5,5,1], [6,5,6,5,10,5,5,10,4],
        [5,5,6,4,7,5,4,5,7], [5,4,4,5,5,5,4,5,5],
        [5,5,11,5,5,5,5,5,11], [5,5,6,8,5,5,7,7,5],
        [5,5,6,5,5,5,8,5,8],
    ):
        for body, house in product(range(9), range(1, 13)):
            chart = example.copy()
            chart[body] = house
            su, mo, me, ve, ma, ju, sa, ra, ke = chart
            low = by_house[me-1] if me == ra else 0
            if me == ma == 2 and 8 not in chart:
                low |= 1
            if me == ma == 3 and ve == 9:
                low |= 2
            if ma == sa == 10 and mo == 4:
                low |= 4
            check(chart, low)
    # Independent per-house table, including separated pairs.
    for me, ra in product(range(1, 13), repeat=2):
        check([1, 1, me, 1, 1, 1, 1, ra, 1], by_house[me-1] if me == ra else 0)
    for me, ma, ve in product(range(1, 13), repeat=3):
        expected = int(me == ma == 2 and ve != 8) | (2 if me == ma == 3 and ve == 9 else 0)
        check([1, 1, me, ve, ma, 1, 1, me % 12 + 1, 1], expected)
    for ma, sa, mo in product(range(1, 13), repeat=3):
        check([1, mo, 1, 1, ma, 1, sa, 2, 1], 4 if ma == sa == 10 and mo == 4 else 0)
    for body in range(9):
        chart = [1, 1, 2, 1, 2, 1, 1, 3, 1]
        chart[body] = 8
        check(chart, 0)
        for invalid in (0, 13):
            chart[body] = invalid
            out.value = 42
            assert f(*chart, ct.byref(out)) == -1 and out.value == 42
    check([1, 4, 12, 1, 10, 1, 10, 12, 1], 4 | 64)
    check([1, 1, 3, 9, 3, 1, 1, 3, 1], 2 | 8)
    assert f(*([1] * 9), None) == -1

def check_pair_readings(lib):
    i = ct.c_int
    page = lib.vv_lal_kitab_pair_page
    endpoint = lib.vv_lal_kitab_sun_jupiter_year
    page.argtypes = [i, ct.POINTER(i)]
    endpoint.argtypes = [i, i, ct.POINTER(i)]
    sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu = range(9)
    sources = {
        jupiter: {sun: 750, moon: 755, venus: 763, mars: 769, mercury: 775, saturn: 780, rahu: 790, ketu: 797},
        sun: {moon: 801, venus: 804, mars: 808, mercury: 811, saturn: 820, rahu: 827, ketu: 831},
        moon: {venus: 833, mars: 837, mercury: 842, saturn: 846, rahu: 853, ketu: 856},
        venus: {mars: 858, mercury: 863, saturn: 869, rahu: 875, ketu: 877},
        mars: {mercury: 879, saturn: 885, rahu: 893, ketu: 894},
        mercury: {saturn: 897, rahu: 899, ketu: 902},
        saturn: {rahu: 903, ketu: 907},
        rahu: {ketu: 909},
    }
    pages = {(1 << a) | (1 << b): p for a, other in sources.items() for b, p in other.items()}
    assert len(pages) == 36
    for mask in range(512):
        out = i(42)
        assert page(mask, ct.byref(out)) == (0 if mask in pages else -1)
        assert out.value == pages.get(mask, 42)
    out = i(42)
    assert page(512 | 3, ct.byref(out)) == -1 and out.value == 42
    assert page(3, None) == -1
    placement = lib.vv_lal_kitab_pair_placement
    placement.argtypes = [i, i, i, ct.POINTER(ct.c_double)]
    headings = {
        858: {860:[3,7,8],861:[10],862:[4,9]},
        863: {864:[1,2,3,4,5,6],865:[7,9,10,12],867:[8],868:[11]},
        869: {870:[1,3],871:[4,9,10],872:[12],874:[7]},
        875: {875:[12],876:[1,3,7]}, 877: {878:[1,6,9,12]},
        879: {880:[1,2],881:[3,4,6,8],883:[7],884:[11]},
        885: {887:[1,2,3,4,5,6,8,9],888:[7,10],889:[12],892:[11]},
        893: {894:[10]}, 894: {895:[2,9,10],896:[4,6,8,11]},
        897: {897:[2,12],898:[4,7,9,11]}, 899: {901:[1,3,8,9,11,12]},
        902: {903:[3,5,6,11,12]}, 903: {905:[2,9,12],906:[7]}, 907: {907:[6],908:[8,9]},
    }
    buf = (ct.c_double * 3)()
    for mask, chapter in pages.items():
        if chapter not in headings:
            assert placement(mask, 1, 1, buf) == -1
            continue
        for a in range(1, 13):
            for b in range(1, 13):
                shared = a if a == b else 0
                target = next((p for p, houses in headings[chapter].items() if shared in houses), 0)
                assert placement(mask, a, b, buf) == 0 and buf[:] == [chapter, shared, target]
    mask = (1 << venus) | (1 << mars)
    before = buf[:]
    for args in [(0,1,1), (mask,0,1), (mask,1,13), (mask | 512,1,1)]:
        assert placement(*args, buf) == -1 and buf[:] == before
    assert placement(mask, 1, 1, None) == -1
    helper = lib.vv_lal_kitab_node_helper
    helper.argtypes = [i, i, ct.POINTER(i)]
    for house in range(1, 13):
        for adverse in (0, 1):
            assert helper(house, adverse, ct.byref(out)) == 0
            assert out.value == adverse * {1:1, 4:32, 7:64, 10:16}.get(house, 0)
    for args in [(0,1), (13,1), (1,-1), (1,2)]:
        assert helper(*args, ct.byref(out)) == -1
    assert helper(1, 1, None) == -1

    for a, year in enumerate(range(38, 50), 1):
        for b in range(1, 13):
            assert endpoint(a, b, ct.byref(out)) == 0
            assert out.value == (year if a == b else 0)
    out.value = 42
    assert endpoint(1, 13, ct.byref(out)) == -1 and out.value == 42
    assert endpoint(1, 1, None) == -1


def check_sun_house_flags(lib):
    i = ct.c_int
    fn = lib.vv_lal_kitab_sun_house_flags
    fn.argtypes = [i] * 14 + [ct.POINTER(i)]
    annual_fn = lib.vv_lal_kitab_varshphal_house
    annual_fn.argtypes = [i, i, ct.POINTER(i)]
    rng = random.Random(1952317)
    expected_counts = (6, 14, 6, 8, 5, 10, 6, 6, 2, 6, 2, 6)
    # Independent placement, context and age oracle; every bit must occur.
    for sun, count in enumerate(expected_counts, 1):
        covered = 0
        for n in range(12000):
            chart = [sun] + [rng.randint(1, 12) for _ in range(8)]
            _, mo, me, ve, ma, ju, sa, ra, ke = chart
            year = n % 120 + 1
            bad, good, fixed = [rng.randrange(512) for _ in range(3)]
            bad_houses = rng.randrange(4096)
            papi = (sa, ra, ke)
            friends = (mo, ma, ju)
            alone = chart.count(sun) == 1
            ann = i()
            assert annual_fn(year, ke if sun == 6 else 8, ct.byref(ann)) == 0
            if sun == 1:
                rules = [me == 7, ve == 7, ma == 5, sa == 8, 7 not in chart, (mo, sa) == (2, 11)]
            elif sun == 2:
                rules = [8 not in chart, mo == 6, me == 8, ra == 8, ke == 8,
                         me in (9, 10), ra == 9, ke == 9, ma == 9,
                         sa in (10, 11), alone, mo == 8, (ma, mo) == (1, 12), ma == 8]
            elif sun == 3:
                rules = [good & 2, me == 3, bad & 2, bad_houses & 256,
                         bad_houses & 1024, bad & 452]
            elif sun == 4:
                rules = [ju == 10, ve == mo == 4, me == 4, bad & 448, sa == 7,
                         bad & 128 and (sa, ju) == (1, 10), ma == 10,
                         mo in (1, 2) and (ve, sa) == (5, 7)]
            elif sun == 5:
                rules = [ve in (2, 7), sa == 11, mo == 4, good & 32,
                         ju in (9, 12) and mo == 4 and fixed & 1]
            elif sun == 6:
                rules = [1 in (ra, sa), ke in (1, 7), ma == 4, alone,
                         2 not in chart and year == 22, ma == 10, me == 12,
                         (ra, sa) == (2, 8), (mo, ra) == (12, 1), ann.value in (1, 7)]
            elif sun == 7:
                rules = [1 not in chart, alone, 2 in (ve, *papi), me == 9,
                         8 in chart and ann.value == 2, sa == 1]
            elif sun == 8:
                rules = [1 in friends, 8 in friends, alone, ve in (1, 5, 10),
                         bad & 32, me == 2]
            elif sun == 9:
                rules = [me in (3, 5), ra in (1, 3, 5)]
            elif sun == 10:
                rules = [alone, mo == 4, ve == 4 and bad & 64,
                         year <= 34 and any(h in (6, 7) for h in papi),
                         bad & 64, 4 not in chart]
            elif sun == 11:
                rules = [alone, (mo, me) == (8, 3) and bad & 64]
            else:
                rules = [ve == me, sa == 6, ke == 2 and year > 24, alone,
                         1 in papi, mo == 6]
            expected = sum(1 << b for b, v in enumerate(rules) if v)
            out = i(-1)
            assert fn(year, *chart, bad, good, fixed, bad_houses, ct.byref(out)) == 0
            assert out.value == expected, (sun, year, chart, out.value, expected)
            covered |= out.value
        assert covered == (1 << count) - 1, (sun, covered)
    # Validation must leave the output untouched.
    valid = [1] * 10 + [0] * 4
    for index, value in [(0, 0), (0, 121)] + [
        (n, v) for n in range(1, 10) for v in (0, 13)
    ] + [(n, v) for n in range(10, 14) for v in (-1, 4096 if n == 13 else 512)]:
        args = valid.copy()
        args[index] = value
        out = i(42)
        assert fn(*args, ct.byref(out)) == -1 and out.value == 42
    assert fn(*valid, None) == -1


def check_moon_house_flags(lib):
    i = ct.c_int
    fn = lib.vv_lal_kitab_moon_house_flags
    fn.argtypes = [i] * 14 + [ct.POINTER(i)]
    ann_fn = lib.vv_lal_kitab_varshphal_house
    ann_fn.argtypes = [i, i, ct.POINTER(i)]
    rng = random.Random(1952372)
    counts = (8, 11, 7, 8, 5, 5, 6, 11, 5, 12, 4, 5)
    specific = {
        3: [1, 3, 5, 2, 4, 9, 11, 6, 7],
        10: [6, 10, 8, 7, 1, 5, 3, 2, 4],
    }
    for moon, count in enumerate(counts, 1):
        covered = 0
        for n in range(12000):
            chart = [rng.randint(1, 12) for _ in range(9)]
            chart[1] = moon
            if n == 0 and moon in specific:
                chart = specific[moon]
            su, _, me, ve, ma, ju, sa, ra, ke = chart
            year = n % 120 + 1
            bad, good, fixed = [rng.randrange(512) for _ in range(3)]
            bad_houses = rng.randrange(4096)
            papi = (sa, ra, ke)
            named = (me, ve, *papi)
            ann = i()
            assert ann_fn(year, moon, ct.byref(ann)) == 0
            if moon == 1:
                rules = [(ju, sa) == (4, 10), ve == 7, me == 7,
                         7 not in chart and year < 24, bad_houses & 128, ann.value == 1,
                         ve == me == 7, ma == me == 7]
            elif moon == 2:
                rules = [me == 6, (su, sa) == (1, 11), good & 32, good & 8,
                         ke == 12, (su, sa) == (1, 10), ju == 11,
                         any(h in (9, 10, 12) for h in papi),
                         1 in (me, ve, ra, ke), (me, ju) == (3, 9), ann.value == 1]
            elif moon == 3:
                rules = [good & 4 or fixed & 2, bad & 4 and (ann.value == 1 or me == 11),
                         (su, sa, me, ju) == (1, 11, 5, 9), ma == 4, me == 11,
                         ke == 11, year == 8 and any(h == 8 and bad & (1 << g)
                                                   for g, h in enumerate(chart))]
            elif moon == 4:
                rules = [chart.count(4) == 1, ju == 6, sa in (9, 11), (su, ju) == (5, 5),
                         ju in (2, 9) and su == 5, ra == 10, chart.count(4) == 3, ju == 10]
            elif moon == 5:
                rules = [su == 10, su == 11, me in (7, 11), 9 not in chart, bad & 2]
            elif moon == 6:
                rules = [ju == 2, me in (2, 12), su == 12, ma in (4, 8) and me == 6,
                         ma in (6, 12) and me == 8]
            elif moon == 7:
                rules = [good & 4, 8 not in chart, sa == 3, ju == 7, bad & 2,
                         (ve, me) == (1, 1)]
            elif moon == 8:
                rules = [good & 9, bad & 68 == 68, ju == 4, (ju, sa) == (2, 2), good & 4,
                         me == 2 and ju in (9, 12), 2 not in chart, me in (4, 12),
                         ra == 12, bad & 33, bad_houses & 2]
            elif moon == 9:
                rules = [5 in (su, me), any(h in (3, 9) for h in papi), 4 in chart,
                         me == 5, ve == 3]
            elif moon == 10:
                rules = [su not in (1, 7, 10), su == 7, sa in (1, 4), sa == 3,
                         bad_houses & 4, 3 in (ra, ke), 4 in papi and ve == 7,
                         any(h in (2, 3) for h in papi), any(h in (5, 8) for h in named),
                         sa == 4 or ve == 1, (ke, ju, su, me) == (4, 5, 6, 8) and ra in (2, 10),
                         2 not in chart]
            elif moon == 11:
                rules = [(su, me) == (4, 4), me == 5, ann.value == 2, sa == 3]
            else:
                rules = [any(h in (2, 12) for h in named), ma == 4, me == 4,
                         (su, me) == (3, 3), good & 32]
            expected = sum(1 << b for b, v in enumerate(rules) if v)
            out = i(-1)
            assert fn(year, *chart, bad, good, fixed, bad_houses, ct.byref(out)) == 0
            assert out.value == expected, (moon, year, chart, out.value, expected)
            covered |= out.value
        assert covered == (1 << count) - 1, (moon, covered)
    valid = [1] * 10 + [0] * 4
    for index, value in [(0, 0), (0, 121)] + [
            (n, v) for n in range(1, 10) for v in (0, 13)] + [
            (n, v) for n in range(10, 14) for v in (-1, 4096 if n == 13 else 512)]:
        args = valid.copy()
        args[index] = value
        out = i(42)
        assert fn(*args, ct.byref(out)) == -1 and out.value == 42
    assert fn(*valid, None) == -1


def check_mars_house_flags(lib):
    i = ct.c_int
    fn = lib.vv_lal_kitab_mars_house_flags
    fn.argtypes = [i] * 11 + [ct.POINTER(i)]
    rnd = random.Random(1952489)
    counts = (4, 4, 9, 9, 3, 8, 4, 9, 4, 12, 4, 8)
    for h, count in enumerate(counts, 1):
        seen = 0
        for _ in range(12000):
            chart = [rnd.randint(1, 12) for _ in range(9)]
            chart[4] = h
            su, mo, me, ve, ma, ju, sa, ra, ke = chart
            bad, fixed = [rnd.randrange(512) for _ in range(2)]
            if h == 1:
                rules = [me == 3 and 2 not in chart, me == 3 and all(h not in chart for h in (7,9,11)), {su, mo} == {2, 12},
                         me == 7 and 7 in (su, mo, ju)]
            elif h == 2:
                rules = [fixed & 16, me == 2, ke == 2, bool({su,ju,sa,me} & {8,9,10,12})]
            elif h == 3:
                rules = [ju == 9, sa == 9,
                         me == 3 and ju == 11,
                         ju == 11,
                         any(p in (3, 9, 11) for p in (me, sa)),
                         sa == 11, (ju, su, mo) == (9, 7, 11), (me, sa) == (7, 3), bool({su,mo,ju} & {7,9,11})]
            elif h == 4:
                rules = [su == 6,
                         su in (7, 10, 12) and chart.count(su) == 1,
                         su == ke and su in (5, 9),
                         su == ra and su in (6, 12),
                         su == ve == 7,
                         su == sa == 10,
                         su == me == 12,
                         all(p not in (3, 4, 8) for p in (su, mo, ju)), bool({su,mo,ju} & {3,4,8,9})]
            elif h == 5:
                rules = [10 not in chart,
                         9 in chart and 10 not in chart and not bad & 16, {me, ke} == {9, 10}]
            elif h == 6:
                rules = [me == 12,
                         bad & (32 | 1 | 4),
                         bad & 256,
                         me == 8,
                         me == 4, (ke, sa) == (8, 5), bool(fixed & 16) and 12 in chart, sa == me == ke == 7]
            elif h == 7:
                rules = [bad & 4,
                         me in (1, 7, 8),
                         1 in (ju, ve),
                         me == 6 and sa == 7]
            elif h == 8:
                rules = [2 not in chart, me == 2 and ke == 2,
                         2 in (mo, ju),
                         mo in (1, 3, 4, 8),
                         bad & 4,
                         chart.count(8) == 1 and 2 in chart,
                         me == 6,
                         all(p not in (1, 3, 4, 8) for p in (su, mo, ju)),
                         me not in (6, 8)]
            elif h == 9:
                rules = [mo == ma or ve == ma,
                         chart.count(9) == 1,
                         bad & 4, bool({mo, ve} & {3, 5})]
            elif h == 10:
                rules = [mo == 4, sa == 3, 5 not in chart,
                         sa == 10,
                         2 in (ve, mo, sa, ra, ke),
                         su == 4 or mo == 6,
                         sa == 4,
                         5 in chart,
                         su == 6, chart.count(10) == 1, chart.count(10) == 1 and 4 not in chart, {su,mo,ju} <= {3,6}]
            elif h == 11:
                rules = [ju == 12,
                         ju <= 10,
                         ju == 11,
                         3 not in chart]
            elif h == 12:
                rules = [ju == 2, ke == 3,
                         ju == 12,
                         me in (3, 8, 9, 12),
                         su in (3, 11),
                         me in (4, 8), all(p in (1, 3, 8, 11) for p in (ju, ve, ke)), ke == 1]
            expected = sum(1 << b for b, yes in enumerate(rules) if yes)
            out = i(-1)
            assert fn(*chart, bad, fixed, ct.byref(out)) == 0
            assert out.value == expected, (h, chart, out.value, expected)
            seen |= out.value
        assert seen == (1 << count) - 1, (h, seen)
    # Printed p. 508 requires an occupied ninth, not merely an occupied first.
    for chart, expected in (([1, 2, 3, 4, 5, 6, 7, 8, 12], 1),
                            ([9, 2, 3, 4, 5, 6, 7, 8, 12], 3),
                            ([9, 2, 3, 4, 5, 6, 7, 10, 12], 0)):
        out = i(-1)
        assert fn(*chart, 0, 0, ct.byref(out)) == 0 and out.value == expected
    valid = [1] * 9 + [0, 0]
    for index, value in [(n, v) for n in range(9) for v in (0, 13)] + [
            (n, v) for n in range(9, 11) for v in (-1, 512)]:
        args = valid.copy()
        args[index] = value
        out = i(42)
        assert fn(*args, ct.byref(out)) == -1 and out.value == 42
    assert fn(*valid, None) == -1


def check_mars_assessed_house_flags(lib):
    fn = lib.vv_lal_kitab_mars_assessed_house_flags
    i = ct.c_int
    fn.argtypes = [i, i, i, ct.POINTER(i)]
    for house in range(1, 13):
        for good in range(512):
            for bad_house in (0, 4, 4095):
                bits = {g for g in range(9) if good & (1 << g)}
                if house == 6:
                    expected = 1 * (3 in bits) + 2 * bool(bits & {0,2,5}) + 4 * ({0,2,5} <= bits)
                elif house == 11:
                    expected = 8 * ({2,6} <= bits) + 16 * bool(bad_house & 4)
                else:
                    expected = 0
                out = i(-1)
                assert fn(house, good, bad_house, ct.byref(out)) == 0
                assert out.value == expected
    for args in ((0,0,0),(13,0,0),(6,-1,0),(6,512,0),(11,0,-1),(11,0,4096)):
        out = i(42)
        assert fn(*args, ct.byref(out)) == -1 and out.value == 42
    assert fn(6,0,0,None) == -1


def check_mars5_drishti_reference(lib):
    fn = lib.vv_lal_kitab_mars5_drishti_reference
    fn.argtypes = [ct.c_int, ct.POINTER(ct.c_double)]
    # p. 506 table, transcribed independently in source-house order.
    expected = {1: (1, 12), 2: (0, 0), 3: (2, 0), 4: (1, 3),
                5: (1, 4), 6: (1, 7), 7: (1, 10), 8: (1, 9),
                9: (2, 0), 10: (1, 11), 11: (0, 0), 12: (0, 0)}
    for house, pair in expected.items():
        out = (ct.c_double * 2)(42, 42)
        assert fn(house, out) == 0 and tuple(out) == pair
    for house in (-1, 0, 13, 100):
        out = (ct.c_double * 2)(42, 42)
        assert fn(house, out) == -1 and tuple(out) == (42, 42)
    assert fn(1, None) == -1


def check_venus_house_flags(lib):
    i = ct.c_int
    fn = lib.vv_lal_kitab_venus_house_flags
    fn.argtypes = [i] * 14 + [ct.POINTER(i)]
    annual_fn = lib.vv_lal_kitab_varshphal_house
    annual_fn.argtypes = [i, i, ct.POINTER(i)]
    rnd = random.Random(1952433)
    counts = (7, 4, 8, 7, 4, 11, 12, 6, 6, 8, 4, 6)
    for ve, count in enumerate(counts, 1):
        seen = 0
        for n in range(12000):
            chart = [rnd.randint(1, 12) for _ in range(9)]
            chart[3] = ve
            su, mo, me, _, ma, ju, sa, ra, ke = chart
            year = n % 120 + 1
            bad, good, fixed = [rnd.randrange(512) for _ in range(3)]
            bad_houses = rnd.randrange(4096)
            enemy = (su, mo, ra)
            papi = (sa, ra, ke)
            def annual(h):
                out = i()
                assert annual_fn(year, h, ct.byref(out)) == 0
                return out.value
            if ve == 1:
                rules = [bad & 64, good & 64,
                         all(h not in (7, 10) for h in (su, mo, ve, ma, ju)),
                         ma in (6, 7, 12), me in (3, 6), ra == 7,
                         any(h in (1, 7) for h in enemy) and bad & 4 and me != 3]
            elif ve == 2:
                rules = [sa in (2, 9), sa == 9, ju in (6, 12), 2 in papi]
            elif ve == 3:
                rules = [good & 256, sa == 9,
                         good & 4 and any(h in (2, 7) for h in (sa, me, ke, ma)),
                         good & 2 and not bad_houses & 128, ju == 9, me == 11,
                         any(h in (9, 11) for h in enemy), bad & 20 == 20]
            elif ve == 4:
                rules = [chart.count(4) == 1 and 2 not in chart and 7 not in chart,
                         sa == 4, mo == 4, bad & 64, bad & 10 == 10, ju == 1,
                         me == 6 or bad & 6]
            elif ve == 5:
                rules = [(su, ma) == (1, 3), bad & 8, any(h in (1, 7) for h in enemy),
                         bad & 2]
            elif ve == 6:
                rules = [any(h in (2, 8) for h in enemy), bad_houses & 130,
                         (fixed | good) & 2, ma == 6,
                         (su in (2, 6) or ju in (2, 6)) and 12 in chart,
                         2 not in chart, (ke, ju) == (6, 12), ra == 2,
                         me == 8, bad & 64, ke == 6 or bad & 256]
            elif ve == 7:
                rules = [chart.count(7) == 1, annual(7) == 1, sa == 11, me in (2, 4, 6),
                         chart.count(7) == 1 and mo == 4 and chart.count(4) == 1,
                         ju == 7 or bad & 32, mo == 1, (su, mo, sa) == (4, 1, 7),
                         8 in (su, me), ra == 7 or bad & 128, 1 not in chart,
                         8 not in chart]
            elif ve == 8:
                rules = [2 in chart, annual(8) == 12, fixed & 22, 2 not in chart,
                         8 in enemy, bad & 8]
            elif ve == 9:
                rules = [bad & 34, 4 in enemy,
                         annual(4) == 1 and (4 in enemy or any(
                             h == 4 and bad & (1 << g) for g, h in enumerate(chart))),
                         mo == 7 or bad & 2, 1 not in chart, ju == 9 or bad & 32]
            elif ve == 10:
                rules = [sa in (1, 10), 4 not in chart, good & 64,
                         sa in (9, 11) and sa not in (su, mo, ma),
                         1 in chart or 5 in chart, mo in (2, 4, 7) and chart.count(mo) == 1,
                         annual(10) in (1, 7), annual(sa) == sa]
            elif ve == 11:
                rules = [fixed & 6, ra == 12, me in (3, 11), 3 not in chart]
            else:
                rules = [ju == sa, me in (2, 6) and fixed & 4,
                         2 not in chart or 7 not in chart, bad_houses & 66, bad & 4,
                         ra in (2, 6, 7, 12)]
            expected = sum(1 << b for b, yes in enumerate(rules) if yes)
            out = i(-1)
            assert fn(year, *chart, bad, good, fixed, bad_houses, ct.byref(out)) == 0
            assert out.value == expected, (ve, year, chart, out.value, expected)
            seen |= out.value
        assert seen == (1 << count) - 1, (ve, seen)
    valid = [1] * 10 + [0] * 4
    for index, value in [(0, 0), (0, 121)] + [
            (n, v) for n in range(1, 10) for v in (0, 13)] + [
            (n, v) for n in range(10, 14) for v in (-1, 4096 if n == 13 else 512)]:
        args = valid.copy()
        args[index] = value
        out = i(42)
        assert fn(*args, ct.byref(out)) == -1 and out.value == 42
    assert fn(*valid, None) == -1


def check_mercury_house_flags(lib):
    i, d = ct.c_int, ct.c_double
    fn = lib.vv_lal_kitab_mercury_house_flags
    fn.argtypes = [i] * 15 + [ct.POINTER(i)]
    annual_fn = lib.vv_lal_kitab_varshphal_house
    rnd = random.Random(542)
    counts = [7, 12, 9, 7, 7, 8, 8, 11, 8, 6, 3, 15]
    for me, count in enumerate(counts, 1):
        seen = 0
        for n in range(12000):
            chart = [rnd.randint(1, 12) for _ in range(9)]
            chart[2] = me
            su, mo, _, ve, ma, ju, sa, ra, ke = chart
            year = n % 120 + 1
            bad, good, fixed = [rnd.randrange(512) for _ in range(3)]
            bad_houses, good_houses = [rnd.randrange(4096) for _ in range(2)]
            def annual(h):
                out = i()
                assert annual_fn(year, h, ct.byref(out)) == 0
                return out.value
            if me == 1:
                rules = [
                    7 in chart,
                    sa == 7,
                    ve == 7,
                    ma == 12,
                    chart.count(1) == 1 and 7 not in chart,
                    mo == 7,
                    bad & 4,
                ]
            elif me == 2:
                rules = [
                    ra in (8,9),
                    ma in (8,9),
                    chart.count(2) == 1,
                    6 not in chart and 8 not in chart,
                    mo in (8,12),
                    ke in (8,9),
                    ju in (9,12),
                    ma == 6 and (chart.count(6) == 1 or (ju == 6 and chart.count(6) == 2)),
                    su == 8,
                    sa == 6,
                    ju == 8,
                    sa == 12,
                ]
            elif me == 3:
                rules = [
                    ma == 1,
                    ju in (9,11),
                    ve == 7,
                    su == 11,
                    9 not in chart and 11 not in chart,
                    fixed & 8,
                    ve == 4,
                    mo == 8,
                    any(h in (6,7) for h in (sa,ra,ke)),
                ]
            elif me == 4:
                rules = [
                    chart.count(4) == 1,
                    mo == 2,
                    mo in (3,6),
                    2 not in chart,
                    good & 32,
                    bad & 384,
                    mo == 6 and bad & 2,
                ]
            elif me == 5:
                rules = [
                    mo in (3,9) or ju in (3,9),
                    su in (3,9),
                    9 not in chart,
                    all(h in (3,9) for h in (su,mo,ju)),
                    mo in (1,2,4),
                    mo in (6,12) and bad & 2,
                    bad & 34 == 34,
                ]
            elif me == 6:
                rules = [
                    chart.count(6) == 1,
                    12 not in chart,
                    sa in (9,11),
                    1 in (ju,su,sa),
                    fixed & 32,
                    ma in (4,8),
                    ve == 4 and bad & 256,
                    mo == 2 and ju in (2,11),
                ]
            elif me == 7:
                rules = [
                    1 not in chart,
                    1 in chart,
                    ma in (1,7,8),
                    mo == 7,
                    mo == 1,
                    sa == 3,
                    ke in (1,8),
                    ju == 9,
                ]
            elif me == 8:
                rules = [
                    good & 3 or good_houses & 8,
                    ma in (8,12),
                    chart.count(8) == 1,
                    2 not in chart,
                    2 in chart,
                    ju == 2,
                    mo == 2,
                    annual(8) == 8,
                    bad_houses & 32,
                    6 in (su,ma,ju),
                    12 not in chart,
                ]
            elif me == 9:
                rules = [
                    11 not in chart,
                    9 in (ma,su),
                    11 not in (mo,ke),
                    ju in (6,8,10,11) and chart.count(ju) == 1,
                    mo in (3,6,7) or ju in (3,6,7),
                    1 not in chart,
                    chart.count(9) == 1,
                    annual(9) == 11,
                ]
            elif me == 10:
                rules = [
                    mo in (1,3,4,5),
                    2 not in chart,
                    good & 64,
                    bad & 64,
                    good_houses & 2,
                    bad_houses & 128,
                ]
            elif me == 11:
                rules = [
                    11 in (ju,mo),
                    2 not in chart,
                    annual(11) == 1 and bad_houses & 4,
                ]
            elif me == 12:
                rules = [
                    12 in (su,sa),
                    ju in (2,12),
                    ju == sa == 7,
                    6 in (su,ma),
                    ju == 6,
                    ma == 6,
                    6 in (ra,ke),
                    2 not in chart,
                    ra in (8,12),
                    mo == 6,
                    sa == 6,
                    mo == 2,
                    ra == 2,
                    su == 6,
                    mo == 5 and sa == 9,
                ]
            expected = sum(1 << b for b, yes in enumerate(rules) if yes)
            out = i(-1)
            assert fn(year, *chart, bad, good, fixed, bad_houses, good_houses, ct.byref(out)) == 0
            assert out.value == expected, (me, year, chart, out.value, expected)
            seen |= out.value
        assert seen == (1 << count) - 1, (me, seen, count)
    valid = [1] * 10 + [0] * 5
    for index, value in [(0, 0), (0, 121)] + [
            (n, v) for n in range(1, 10) for v in (0, 13)] + [
            (n, v) for n in range(10, 15) for v in (-1, 4096 if n >= 13 else 512)]:
        args = valid.copy()
        args[index] = value
        out = i(42)
        assert fn(*args, ct.byref(out)) == -1 and out.value == 42
    assert fn(*valid, None) == -1

    nature = lib.vv_lal_kitab_mercury_nature
    nature.argtypes = [i] * 9 + [ct.POINTER(d)]
    out = (d * 3)()
    assert nature(3, 6, 3, 5, 5, 4, 12, 2, 8, out) == 0
    assert list(out) == [219, 3, 64]
    weights = [9, 8, 4, 7, 5, 6, 3, 2, 1]
    for chart in [[1]*9, [5]*9] + [[rnd.randint(1,12) for _ in range(9)] for _ in range(12000)]:
        numerator = sum(h*w for h,w in zip(chart, weights))
        remainder = numerator % 9
        mask = 1 << weights.index(remainder) if remainder else sum(1 << k for k,h in enumerate(chart) if h == 5) or 1
        assert nature(*chart, out) == 0
        assert list(out) == [numerator, remainder, mask]
    for n in range(9):
        for v in (0, 13):
            chart = [1]*9
            chart[n] = v
            out = (d*3)(42,42,42)
            assert nature(*chart, out) == -1 and list(out) == [42]*3
    assert nature(*([1]*9), None) == -1


def check_saturn_house_flags(lib):
    i = ct.c_int
    fn = lib.vv_lal_kitab_saturn_house_flags
    fn.argtypes = [i] * 14 + [ct.POINTER(i)]
    annual_fn = lib.vv_lal_kitab_varshphal_house
    rnd = random.Random(644)
    counts = [8, 21, 5, 3, 14, 7, 16, 4, 9, 6, 8, 6]
    for sa, count in enumerate(counts, 1):
        seen = 0
        for n in range(16000):
            chart = [rnd.randint(1, 12) for _ in range(9)]
            chart[6] = sa
            su, mo, me, ve, ma, ju, _, ra, ke = chart
            year = n % 120 + 1
            bad, good, fixed = [rnd.randrange(512) for _ in range(3)]
            bad_houses = rnd.randrange(4096)
            def annual(h):
                out = i()
                assert annual_fn(year, h, ct.byref(out)) == 0
                return out.value
            if sa == 1:
                rules = [
                    me == 7,
                    any(h in (4,10) for h in (ra,ke)) and ma >= 6,
                    bad & 384 == 384,
                    7 not in chart,
                    bad & 4,
                    su == 7,
                    su in (10,11),
                    bad & 16,
                ]
            elif sa == 2:
                rules = [
                    fixed & 64,
                    any(h in chart for h in (8,10,12)),
                    good & 2,
                    ju == 4,
                    ke in (8,9),
                    ma == 8,
                    me == 8,
                    ju == 10,
                    su == 10,
                    ju == 11,
                    su == 12,
                    me == 12,
                    ra in (8,12) and bad & 64,
                    su == 11,
                    bad & 16,
                    ra == 9,
                    ma == 9,
                    me == 9,
                    ju == 8,
                    su == me == ju == 8,
                    su == 8,
                ]
            elif sa == 3:
                rules = [
                    ke in (3,10),
                    bad & 16,
                    su in (1,3,5),
                    mo == 10,
                    3 in (su,mo,ma),
                ]
            elif sa == 4:
                rules = [
                    mo in (2,3),
                    ju == 3,
                    mo in (4,10),
                ]
            elif sa == 5:
                rules = [
                    good & 256,
                    good & 128,
                    ve in (7,12),
                    su in (5,9,10) or mo in (5,9,10),
                    ma in (7,10) or ju in (7,10),
                    11 not in chart,
                    ju == 9,
                    ke == 4,
                    7 in (annual(su),annual(mo),annual(ma)),
                    annual(5) == 5,
                    10 in (ra,ke),
                    ma == me,
                    10 not in chart,
                    1 in (annual(su),annual(5)),
                ]
            elif sa == 6:
                rules = [
                    2 in chart,
                    ra == 8,
                    ra in (3,6) or annual(ra) in (3,6),
                    ke == 10 or good & 256,
                    su == 12,
                    annual(6) == 6,
                    2 not in chart,
                ]
            elif sa == 7:
                rules = [
                    any(h in (3,5,7,11) for h in (me,ve,ra)),
                    good & 16,
                    me == 11,
                    ma == ve == 7,
                    7 in (annual(su),annual(mo),annual(ma)),
                    bad & 26 == 26,
                    bad & 32,
                    ma == me or ju == ve,
                    bad & 2,
                    any(h in (3,5,7,10) for h in (me,su,mo,ma)),
                    ve == 7,
                    1 not in chart,
                    me == 1,
                    annual(me) == 7,
                    su == 4,
                    bad & 16,
                ]
            elif sa == 8:
                rules = [
                    chart.count(8) == 1,
                    8 in (su,mo,ma),
                    12 not in chart,
                    ke < ra,
                ]
            elif sa == 9:
                rules = [
                    me == 6 or ve == 7,
                    3 in (su,mo,ma),
                    2 not in chart,
                    ju == 5,
                    mo == 4,
                    su == 5,
                    ju == 12,
                    ke == 5,
                    ma == 4,
                ]
            elif sa == 10:
                rules = [
                    chart.count(10) == 1,
                    mo == 1 and ju == 4,
                    annual(me) == 7,
                    2 not in chart,
                    any(h == 10 and (k in (0,1,4) or bad & (1 << k)) for k,h in enumerate(chart) if k != 6),
                    bad_houses & 8,
                ]
            elif sa == 11:
                rules = [
                    me == 3,
                    ju == 11,
                    bad & 32 and 3 not in chart,
                    su == ma == 10 and mo == 6,
                    su == 1 and mo == 2,
                    ve == 7,
                    annual(11) == 1,
                    me == 3 and ju == 9,
                ]
            elif sa == 12:
                rules = [
                    2 not in (su,mo,ma),
                    ra in (3,6) and ke in (9,12) and ma >= 6,
                    ra == 12,
                    su == 6,
                    mo == ra == 12,
                    bad & 4,
                ]
            expected = sum(1 << b for b, yes in enumerate(rules) if yes)
            out = i(-1)
            assert fn(year, *chart, bad, good, fixed, bad_houses, ct.byref(out)) == 0
            assert out.value == expected, (sa, year, chart, out.value, expected)
            seen |= out.value
        assert seen == (1 << count) - 1, (sa, seen, count)
    valid = [1] * 10 + [0] * 4
    for index, value in [(0, 0), (0, 121)] + [
            (n, v) for n in range(1, 10) for v in (0, 13)] + [
            (n, v) for n in range(10, 14) for v in (-1, 4096 if n == 13 else 512)]:
        args = valid.copy()
        args[index] = value
        out = i(42)
        assert fn(*args, ct.byref(out)) == -1 and out.value == 42
    assert fn(*valid, None) == -1


def check_rahu_house_flags(lib):
    i = ct.c_int
    fn = lib.vv_lal_kitab_rahu_house_flags
    fn.argtypes = [i] * 13 + [ct.POINTER(i)]
    annual_fn = lib.vv_lal_kitab_varshphal_house
    rnd = random.Random(693)
    counts = [6, 4, 5, 7, 3, 3, 5, 7, 4, 6, 5, 5]
    for ra, count in enumerate(counts, 1):
        seen = 0
        for n in range(16000):
            chart = [rnd.randint(1, 12) for _ in range(9)]
            chart[7] = ra
            su, mo, me, ve, ma, ju, sa, _, ke = chart
            year = n % 120 + 1
            bad, good = [rnd.randrange(512) for _ in range(2)]
            bad_houses = rnd.randrange(4096)
            def annual(h):
                out = i()
                assert annual_fn(year, h, ct.byref(out)) == 0
                return out.value
            if ra == 1:
                rules = [
                    su == me == 3,
                    good & 12 == 12,
                    ma == 12,
                    ve == 7,
                    su == 9,
                    bad_houses & (1 << (su-1)),
                ]
            elif ra == 2:
                rules = [
                    good & 64,
                    good & 32,
                    annual(sa) == 1 and good & 32,
                    bad & 64,
                ]
            elif ra == 3:
                rules = [
                    chart.count(3) == 1,
                    ma == 3,
                    3 in (su,ve,ma),
                    any(h in (3,12) for h in (su,mo,me,ve,ju,sa,ke)),
                    su == me == 3,
                ]
            elif ra == 4:
                rules = [
                    all(h != 4 for h in (su,me,ve,ma,ju,sa,ke)),
                    mo == 1 or good & 2,
                    mo == 1 and me == 10,
                    good & 8,
                    2 in (su,ma),
                    good & 256,
                    mo == 4 or 10 in (mo,su,ma,ju),
                ]
            elif ra == 5:
                rules = [
                    mo == 5 or su in (1,5,11),
                    any(h in (4,6,12) for h in (su,mo,ma)),
                    ju == 5,
                ]
            elif ra == 6:
                rules = [
                    chart.count(6) == 1,
                    ma == 11,
                    me == 12 and su == 2,
                ]
            elif ra == 7:
                rules = [
                    me in (2,11) and ve in (2,11),
                    11 in (me,sa,ke),
                    ma == sa,
                    5 in (ma,sa),
                    annual(7) == 7,
                ]
            elif ra == 8:
                rules = [
                    ma == 12 and good & 16,
                    good & 16 or annual(ma) in (1,8),
                    good & 64 or annual(sa) == 8,
                    annual(8) == 8,
                    bad & 20 and ma != 12,
                    sa in (2,3),
                    sa == 6,
                ]
            elif ra == 9:
                rules = [
                    ju in (5,11),
                    4 in chart and annual(4) == 1,
                    1 not in chart,
                    sa == 5,
                ]
            elif ra == 10:
                rules = [
                    good & 64,
                    bad & 64,
                    bad & 16,
                    good & 16,
                    mo == 4 and chart.count(4) == 1,
                    2 not in chart,
                ]
            elif ra == 11:
                rules = [
                    sa in (3,5),
                    2 in chart,
                    ju in (3,11),
                    ma == 3,
                    ke == 5,
                ]
            elif ra == 12:
                rules = [
                    ma == 12,
                    good & 64,
                    ve == 11,
                    bad & 64,
                    12 in (su,ve),
                ]
            expected = sum(1 << b for b, yes in enumerate(rules) if yes)
            out = i(-1)
            assert fn(year, *chart, bad, good, bad_houses, ct.byref(out)) == 0
            assert out.value == expected, (ra, year, chart, out.value, expected)
            seen |= out.value
        assert seen == (1 << count) - 1, (ra, seen, count)
    valid = [1] * 10 + [0] * 3
    for index, value in [(0, 0), (0, 121)] + [
            (n, v) for n in range(1, 10) for v in (0, 13)] + [
            (n, v) for n in range(10, 13) for v in (-1, 4096 if n == 12 else 512)]:
        args = valid.copy()
        args[index] = value
        out = i(42)
        assert fn(*args, ct.byref(out)) == -1 and out.value == 42
    assert fn(*valid, None) == -1


def check_ketu_house_flags(lib):
    i = ct.c_int
    fn = lib.vv_lal_kitab_ketu_house_flags
    fn.argtypes = [i] * 13 + [ct.POINTER(i)]
    annual_fn = lib.vv_lal_kitab_varshphal_house
    rnd = random.Random(748)
    counts = [6, 4, 3, 3, 6, 10, 3, 10, 3, 5, 5, 9]
    for ke, count in enumerate(counts, 1):
        seen = 0
        for n in range(16000):
            chart = [rnd.randint(1, 12) for _ in range(9)]
            chart[8] = ke
            su, mo, me, ve, ma, ju, sa, ra, _ = chart
            year = n % 120 + 1
            bad, good, fixed = [rnd.randrange(512) for _ in range(3)]
            def annual(h):
                out = i()
                assert annual_fn(year, h, ct.byref(out)) == 0
                return out.value
            if ke == 1:
                rules = [
                    ma == 12,
                    su in (6,7),
                    annual(1) == 1,
                    6 not in chart and 7 not in chart,
                    2 not in chart and 7 not in chart,
                    su == 7,
                ]
            elif ke == 2:
                rules = [
                    chart.count(2) == 1 and all(h != 8 for h in (su,mo,me,ve,ma,ju,sa)),
                    su == 12,
                    8 in (su,mo,me,ve,ma,ju,sa,ke),
                    1 in chart,
                ]
            elif ke == 3:
                rules = [
                    ma == 12,
                    8 in (mo,ma),
                    mo in (3,4) or ma in (3,4),
                ]
            elif ke == 4:
                rules = [
                    good & 32,
                    mo not in (3,4) and ma not in (3,4),
                    mo in (3,4) or ma in (3,4),
                ]
            elif ke == 5:
                rules = [
                    any(h in (4,6,12) for h in (ju,su,mo)),
                    sa == 9,
                    ve == 4,
                    bad & 32,
                    mo in (3,4) or ma in (3,4),
                    sa in (5,9) and mo in (3,4) and ma in (3,4),
                ]
            elif ke == 6:
                rules = [
                    chart.count(6) == 1,
                    me == 6,
                    good & 32,
                    (good | fixed) & 8,
                    ju not in (6,12) and ma not in (6,12) and me != 12,
                    bad & 32,
                    mo == 2,
                    6 in (su,mo,ve,ma,ju,sa,ra),
                    bad & 40,
                    ve == 6,
                ]
            elif ke == 7:
                rules = [
                    annual(7) == 1,
                    bad & 4,
                    me == 7,
                ]
            elif ke == 8:
                rules = [
                    good & 4,
                    good & 8,
                    ju in (1,2) or mo == 2,
                    2 not in (su,mo,me,ve,ma,ju,sa,ke),
                    chart.count(8) > 1,
                    bad & 32,
                    ju in (6,12) or ma in (6,12),
                    ma == 4,
                    7 in (sa,ma),
                    ma == 12 and sa == 1,
                ]
            elif ke == 9:
                rules = [
                    7 in chart,
                    good & 2,
                    good & 160,
                ]
            elif ke == 10:
                rules = [
                    good & 64,
                    bad & 64,
                    ma == 10,
                    sa == 6 and chart.count(6) == 1,
                    sa == 4,
                ]
            elif ke == 11:
                rules = [
                    me == 3,
                    sa == 3,
                    annual(11) == 1,
                    bad & 64,
                    ra == 5,
                ]
            elif ke == 12:
                rules = [
                    fixed & 256,
                    6 not in (su,mo,me,ve,ma,ju,sa,ke),
                    ra == ma == 6,
                    ra == mo == 6,
                    ra == su == 6,
                    ra == ve == 6,
                    ra == me == 6,
                    mo == 2,
                    2 in (ma,ve),
                ]
            expected = sum(1 << b for b, yes in enumerate(rules) if yes)
            out = i(-1)
            assert fn(year, *chart, bad, good, fixed, ct.byref(out)) == 0
            assert out.value == expected, (ke, year, chart, out.value, expected)
            seen |= out.value
        assert seen == (1 << count) - 1, (ke, seen, count)
    valid = [1] * 10 + [0] * 3
    for index, value in [(0, 0), (0, 121)] + [
            (n, v) for n in range(1, 10) for v in (0, 13)] + [
            (n, v) for n in range(10, 13) for v in (-1, 512)]:
        args = valid.copy()
        args[index] = value
        out = i(42)
        assert fn(*args, ct.byref(out)) == -1 and out.value == 42
    assert fn(*valid, None) == -1


def check_jupiter_pair_flags(lib):
    i, d = ct.c_int, ct.c_double
    fn = lib.vv_lal_kitab_jupiter_pair_flags
    fn.argtypes = [i] * 15 + [ct.POINTER(d)]
    annual_fn = lib.vv_lal_kitab_varshphal_house
    annual = {}
    for year in range(1, 121):
        for house in range(1, 13):
            result = i()
            assert annual_fn(year, house, ct.byref(result)) == 0
            annual[year, house] = result.value
    rng = random.Random(1952755)
    counts = {1: 9, 3: 2, 4: 3, 2: 5, 6: 8, 7: 4, 8: 4}

    def expected(companion, year, chart, manda, uttam, kayam, bad_houses):
        su, mo, me, ve, ma, ju, sa, ra, ke = chart
        if chart[companion] != ju:
            return 0, 0
        a = lambda house: annual[year, house]
        bad = lambda g: bool(manda & (1 << g))
        good = lambda g: bool(uttam & (1 << g))
        fixed = lambda g: bool(kayam & (1 << g))
        bad_house = lambda h: bool(bad_houses & (1 << (h - 1)))
        conditions = {
            1: [good(1), ju < me, ju > 6 and min(su, ma, me) <= 6,
                ju < 7 and max(su, ma, me) >= 7, good(6),
                ju == 11 and 3 not in chart, ju > me, bad(6),
                ju == 11 and (me, ve, ra) == (3, 3, 3)],
            3: [ju == 7 and ma == 4, ju == 11 and 3 not in chart],
            4: [good(4), ju in (2, 3, 4, 5), ju == 10 and not {4, 6}.intersection(chart)],
            2: [a(ju) in (5, 10, 11), any(a(h) in (2, 5, 9, 12) for h in (sa, su)),
                ju in (2, 6), ju == 8 and 2 not in chart,
                ju == 11 and bad_house(3) and a(ju) == 1],
            6: [bad(5) and fixed(6), good(5) and good(6),
                ju == 6 and fixed(6) and 2 in (ra, ke), ju == 11 and 3 not in chart,
                ju == 1 and bad(6), ju == 2 and a(ju) == 2,
                ju == 6 and fixed(5) and bad_house(2), ju == 10 and su == 4],
            7: [ju in range(1, 7), ju in range(7, 13), ju == 12 and bad(6),
                ju == 2 and any(h == 8 and bad(g) for g, h in enumerate(chart))],
            8: [ju == 2 and 8 not in chart, ju == 4 and bad(8), ju == 6 and 2 not in chart,
                ju in (7, 8, 12)],
        }[companion]
        return ju, sum(1 << bit for bit, yes in enumerate(conditions) if yes)

    out = (d * 2)()
    for companion, count in counts.items():
        seen = 0
        for case in range(12000):
            chart = [rng.randint(1, 12) for _ in range(9)]
            if case % 4 != 0:
                chart[companion] = chart[5]
            if companion == 1 and case == 1:
                chart = [1, 11, 3, 3, 4, 11, 5, 3, 9]
            year = rng.randint(1, 120)
            masks = [rng.randrange(512) for _ in range(3)] + [rng.randrange(4096)]
            assert fn(1 << companion, year, *chart, *masks, out) == 0
            want = expected(companion, year, chart, *masks)
            assert tuple(out) == want, (companion, year, chart, masks, tuple(out), want)
            seen |= int(out[1])
        assert seen == (1 << count) - 1, (companion, seen)
    valid = [2, 1] + [1] * 9 + [0] * 4
    for idx, bad in [(0, 0), (0, 1), (0, 32), (0, 3), (0, -1), (0, 512),
                     (1, 0), (1, 121), (2, 0), (10, 13),
                     (11, 512), (12, -1), (13, 512), (14, 4096)]:
        args = valid.copy()
        args[idx] = bad
        out[:] = (123, 456)
        assert fn(*args, out) == -1 and tuple(out) == (123, 456)
    assert fn(*valid, None) == -1
    print("Jupiter pair premises: 84,000 comparisons, all 35 bits exercised")


def check_sun_jupiter_reading(lib):
    i, d = ct.c_int, ct.c_double
    reading = lib.vv_lal_kitab_sun_jupiter_reading
    reading.argtypes = [i] * 5 + [ct.POINTER(d)]
    out = (d * 3)()
    cases = (
        ((4, 4, 10, 4, 10), (4, 41, 11)),
        ((5, 5, 4, 3, 8), (5, 42, 4)),
        ((2, 2, 5, 3, 6), (2, 39, 8)),
        ((7, 7, 3, 5, 1), (7, 44, 8)),
        ((3, 3, 11, 9, 12), (3, 40, 2)),
        ((3, 4, 11, 3, 12), (0, 0, 0)),
    )
    for houses, expected in cases:
        assert reading(*houses, out) == 0
        assert tuple(out) == expected
    sentinel = (d * 3)(42, 42, 42)
    for graha in range(5):
        for invalid in (0, 13):
            houses = [1] * 5
            houses[graha] = invalid
            assert reading(*houses, sentinel) == -1
            assert tuple(sentinel) == (42, 42, 42)
    assert reading(1, 1, 1, 1, 1, None) == -1


def check_group_match(lib):
    from itertools import combinations
    f = lib.vv_lal_kitab_group_match
    f.argtypes = [ct.c_int] * 15 + [ct.POINTER(ct.c_double)]
    page = ct.c_int()
    out = (ct.c_double * 4)()
    totals = [0, 0, 0]
    for size in (3, 4, 5):
        for bodies in combinations(range(9), size):
            mask = sum(1 << i for i in bodies)
            assert lib.vv_lal_kitab_group_page(mask, ct.byref(page)) == 0
            if page.value:
                totals[size-3] += 1
            for house in range(1, 13):
                other = house % 12 + 1
                chart = [house if i in bodies else other for i in range(9)]
                def run():
                    assert f(mask, 120, *chart, 0, 0, 0, 0, out) == 0
                    return out[:3] + [int(out[3]) & 3]
                assert run() == ([page.value, house, 0, 1] if page.value else [0]*4)
                for body in bodies:
                    chart[body] = other
                    assert run() == [page.value, 0, 0, 0] and out[3] == 0
                    chart[body] = house
                chart[:] = [house]*9
                assert run() == ([page.value, house, 511-mask, 2] if page.value else [0]*4)
    assert totals == [59, 17, 1]

    def check(mask, expected, age=50, house=3, bad=0, houses=0, nasht=0, kayam=0, nodes=(11,5)):
        chart = [house if mask & (1 << i) else (12 if house != 12 else 1) for i in range(9)]
        if mask == 52:
            chart[7:] = nodes
        assert f(mask, age, *chart, bad, houses, nasht, kayam, out) == 0
        assert int(out[3]) == (1 | expected), (mask, expected, out[:])

    for shared in range(1, 12):
        if shared not in (5, 11):
            check(52, 4 if shared == 8 else 0, house=shared)
        check(196, 64 if shared == 7 else 0, house=shared)
    check(52, 0, house=8, nodes=(10,5))
    check(52, 0, house=8, nodes=(11,6))
    for age in range(1,121):
        check(304, 8 if age <= 45 else 0, age)
        check(274, 16 if age <= 48 else 0, age)
        check(194, 8192 if 33 <= age <= 36 else 16384 if age == 39 else 0, age)
        check(166, 32768 if age <= 42 else 0, age)
    for house in range(1, 13):
        for bad, lost in ((0,0), (1,16), (4,8), (5,16)):
            check(42, 1024 if house == 7 and bad & 1 else
                  2048 if house == 2 and lost & 16 else 0, house=house, bad=bad, nasht=lost)
            check(100, 4096 if house != 12 and bad & 4 else 0, house=house, bad=bad)
    # The selected four remain present with a fifth occupant.
    assert f(166, 42, 3,3,3,4,4,3,4,3,4, 0,0,0,0,out) == 0
    assert out[:] == [945, 3, 1, 32770]
    check(274, 32, bad=8)
    check(274, 48, age=48, houses=64)
    check(274, 0, bad=4, houses=32)
    for mask in range(512):
        check(85, 128 if mask & 85 == 85 else 0, nasht=mask)
        check(85, 256 if mask & 85 == 85 else 0, kayam=mask)
        check(212, 512 if mask & 4 else 0, bad=mask)
    args = [7,1] + [1]*9 + [0]*4
    for index, invalid in enumerate(((0,3,63,512,-1),(0,121)) + ((0,13),)*9 +
                                    ((-1,512),(-1,4096),(-1,512),(-1,512))):
        for value in invalid:
            bad = args.copy()
            bad[index] = value
            out[:] = [42]*4
            assert f(*bad, out) == -1 and out[:] == [42]*4
    assert f(*args[:-2], 1, 1, out) == -1 and out[:] == [42]*4
    assert f(*args, None) == -1


def check_group_reading_pages(lib):
    import struct
    import zlib

    i, d = ct.c_int, ct.c_double
    lookup = lib.vv_lal_kitab_group_page
    lookup.argtypes = [i, ct.POINTER(i)]
    chart = lib.vv_lal_kitab_chart_reading_pages
    chart.argtypes = [i] * 9 + [ct.POINTER(d)]
    value = i()
    pages = []
    for mask in range(512):
        value.value = 42
        if bin(mask).count("1") < 3:
            assert lookup(mask, ct.byref(value)) == -1 and value.value == 42
            pages.append(0)
        else:
            assert lookup(mask, ct.byref(value)) == 0
            pages.append(value.value)
    assert sum(bool(page) for page in pages) == 77
    assert zlib.crc32(b''.join(struct.pack('<H', page) for page in pages)) == 0xb7eaeb8d
    assert lookup(512 | 7, ct.byref(value)) == -1
    assert lookup(7, None) == -1

    out = (d * 12)()
    # House 1 Sun/Jupiter/Moon, house 2 Mars/Mercury, house 3 Venus,
    # and house 4 Saturn/Rahu/Ketu.
    assert chart(1, 1, 2, 3, 2, 1, 4, 4, 4, out) == 0
    assert tuple(out) == (917, 879, 442, 942, 0, 0, 0, 0, 0, 0, 0, 0)
    assert chart(5, 5, 2, 3, 5, 5, 4, 6, 7, out) == 0 and out[4] == 944
    assert chart(*([1] * 9), out) == 0 and tuple(out) == (0,) * 12
    sentinel = (d * 12)(*([42] * 12))
    assert chart(*([1] * 8), 13, sentinel) == -1
    assert tuple(sentinel) == (42,) * 12
    assert chart(*([1] * 9), None) == -1


def check_chart_index_parity(lib):
    """Cross-check every multi-occupant house against its exact index."""
    from itertools import combinations
    i = ct.c_int
    pair = lib.vv_lal_kitab_pair_page
    group = lib.vv_lal_kitab_group_page
    pair.argtypes = group.argtypes = [i, ct.POINTER(i)]
    chart = lib.vv_lal_kitab_chart_reading_pages
    chart.argtypes = [i] * 9 + [ct.POINTER(ct.c_double)]
    page, out = i(), (ct.c_double * 12)()
    for size, expected in enumerate((36, 59, 17, 1, 0, 0, 0, 0), 2):
        indexed = 0
        lookup = pair if size == 2 else group
        for members in combinations(range(9), size):
            mask = sum(1 << body for body in members)
            assert lookup(mask, ct.byref(page)) == 0
            indexed += bool(page.value)
            for house in range(1, 13):
                other = house % 12 + 1
                houses = [house if body in members else other for body in range(9)]
                assert chart(*houses, out) == 0
                assert out[house - 1] == page.value, (mask, house)
        assert indexed == expected, (size, indexed)


def check_large_group_readings(lib):
    from itertools import permutations
    i, d = ct.c_int, ct.c_double
    lookup = lib.vv_lal_kitab_group_page
    lookup.argtypes = [i, ct.POINTER(i)]
    chart_lookup = lib.vv_lal_kitab_chart_reading_pages
    chart_lookup.argtypes = [i] * 9 + [ct.POINTER(d)]
    flags = lib.vv_lal_kitab_large_group_flags
    flags.argtypes = [i] * 9 + [ct.POINTER(i)]
    su, mo, me, ve, ma, ju, sa, ra, ke = range(9)
    out, chart_out = i(), (d * 12)()

    for page, groups in (
        (944, ((ju, su, mo, ma),)),
        (945, ((ju, su, ve, ma), (ju, su, ve, me), (ju, mo, me, sa), (ju, mo, me, ra))),
        (946, ((ju, me, sa, ra), (su, mo, ve, me), (su, mo, ma, sa), (su, mo, me, ke))),
        (947, ((su, ve, me, sa), (su, ma, me, sa), (mo, ve, ma, me), (mo, ve, ma, sa))),
        (948, ((mo, ve, me, sa), (ve, ma, me, ra), (ve, ma, me, ke), (ma, me, sa, ra))),
        (949, ((ju, su, ve, me, sa),)),
    ):
        for group in groups:
            assert lookup(sum(1 << g for g in group), ct.byref(out)) == 0
            assert out.value == page
            chart = [6] * 9
            for g in group:
                chart[g] = 7
            assert chart_lookup(*chart, chart_out) == 0 and chart_out[6] == page

    for group, house, expected in (
        ((ju, su, ve, me), 3, 1), ((ju, mo, me, sa), 2, 2),
        ((ju, mo, me, sa), 6, 4), ((ju, me, sa, ra), 12, 8),
        ((su, ve, me, sa), 4, 32), ((mo, ve, ma, sa), 2, 64),
        ((ve, ma, me, ra), 7, 128), ((ve, ma, me, ke), 7, 128),
        ((ju, su, ve, me, sa), 6, 256), ((ju, su, ve, me, sa), 7, 512),
    ):
        chart = [1] * 9
        for g in group:
            chart[g] = house
        assert flags(*chart, ct.byref(out)) == 0 and out.value & expected
        if expected == 1:
            chart[ra] = 11
            assert flags(*chart, ct.byref(out)) == 0 and not out.value & expected
        extra = next(g for g in range(9) if g not in group)
        chart[extra] = house
        assert flags(*chart, ct.byref(out)) == 0 and not out.value & expected

    for sun_house, moon_house, mars_house, saturn_house in permutations((2, 6, 8, 12)):
        chart = [sun_house, moon_house, 1, 1, mars_house, 1, saturn_house, 1, 1]
        assert flags(*chart, ct.byref(out)) == 0 and out.value == 16
        chart[0] = moon_house
        assert flags(*chart, ct.byref(out)) == 0 and out.value == 0
    out.value = 42
    assert flags(*([1] * 8), 13, ct.byref(out)) == -1 and out.value == 42
    assert flags(*([1] * 9), None) == -1


def check_group_context(lib):
    from itertools import combinations
    f = lib.vv_lal_kitab_group_context
    f.argtypes = [ct.c_int] * 10 + [ct.POINTER(ct.c_double)]
    out = (ct.c_double * 4)()
    for group in combinations(range(9), 5):
        for house in range(1, 13):
            chart = [house if g in group else house % 12 + 1 for g in range(9)]
            four = not set(group).intersection({1,2,5,7})
            special = 2 not in group and len(set(group).intersection({7,8})) == 1
            for year, phase in [(1,1), (42,1), (43,2), (120,2)]:
                assert f(year, *chart, out) == 0
                assert out[:] == [chart[5] if four else 0, phase if four else 0, house, special]
    assert f(42, *([3]*9), out) == 0 and out[:] == [0]*4
    for args in [[0]+[1]*9, [121]+[1]*9, [1]*9+[13], [1,0]+[1]*8]:
        assert f(*args, out) == -1 and out[:] == [0]*4
    assert f(*([1]*10), None) == -1


def check_extra_triples(lib):
    import itertools
    f = lib.vv_lal_kitab_extra_triple_flags
    f.argtypes = [ct.c_int]*9 + [ct.POINTER(ct.c_int)]
    # Independent chart-order indices. Each entry is a placement component.
    rules = [
        ((5,0,7),[5]), ((5,0,8),[5]), ((5,1,3),[7]), ((5,1,2),[2,3,4]),
        ((5,1,6),[2,9,11]), ((5,1,7),[12]), ((5,6,7),[2,12]),
        ((0,1,3),[9]), ((0,1,2),[]), ((0,1,2),[1,2,7,10]), ((0,1,7),[5]),
        ((0,3,2),[8]), ((0,3,2),[]), ((0,3,2),[9,10]), ((0,3,7),[1]),
        ((0,3,8),[1]), ((1,4,2),[1,4,5]), ((1,4,6),[11]), ((1,4,6),[3,4,8]),
        ((1,2,6),[4]), ((1,6,7),[12]), ((3,4,2),[3]), ((3,2,7),[7]),
        ((3,2,8),[7]), ((4,2,6),[6]), ((4,2,6),[2,12]), ((2,7,8),[1])]
    value = ct.c_int()
    seen = 0
    for count in (3,4,9):
        for subset in itertools.combinations(range(9), count):
            for house in range(1,13):
                chart = [house if g in subset else (house+g)%12+1 for g in range(9)]
                want = sum(1<<i for i,(group,allowed) in enumerate(rules)
                           if house in allowed and set(group).issubset(subset))
                if {0,1,2}.issubset(subset) and 3 in (chart[5],chart[6],chart[7]):
                    want |= 256
                if {0,3,2}.issubset(subset) and house == 3 and chart[6] == 12:
                    want |= 4096
                assert f(*chart, ct.byref(value)) == 0 and value.value == want
                seen |= want
    for sa in (11,12):
        assert f(3,1,3,3,4,5,sa,7,8,ct.byref(value)) == 0
        assert value.value == (4096 if sa == 12 else 0)
        seen |= value.value
    assert seen == (1<<len(rules))-1
    for slot in range(9):
        for bad in (0,13):
            chart = [1]*9
            chart[slot] = bad
            value.value = 42
            assert f(*chart, ct.byref(value)) == -1 and value.value == 42
    assert f(*([1]*9), None) == -1


def check_triple_flags(lib):
    i = ct.c_int
    flags = lib.vv_lal_kitab_triple_flags
    flags.argtypes = [i] * 9 + [ct.POINTER(i)]
    su, mo, me, ve, ma, ju, sa, ra, ke = range(9)
    criteria = (
        ((ju, ve, me), (7,)), ((ju, ve, sa), (9,)), ((ju, ma, sa), (2,)),
        ((ju, me, sa), (12,)), ((ju, me, ra), (12,)), ((ju, me, ke), (2,)),
        ((su, ma, sa), (11,)), ((su, me, sa), (2, 5, 9, 12)),
        None,  # bit 8 requires Jupiter separately in house 2
        ((ju, su, ma), (8,)), ((ju, su, me), (5,)),
        None,  # Saturn in 2 with Jupiter, Sun and Mercury in 8
        ((ju, su, sa), (6,)),
        ((ju, me, sa), (7,)),
        ((mo, ve, me), (4,)),
        ((mo, ve, me), (5,)),
        ((sa, ra, ke), (8,)),
        None, None,  # contextual bits 17 and 18 are tested below
        ((su, mo, ke), (5,)),
    )
    out = i()
    for bit, criterion in enumerate(criteria):
        if criterion is None:
            continue
        grahas, houses = criterion
        for house in range(1, 13):
            chart = [1 if house != 1 else 3] * 9
            for body in grahas:
                chart[body] = house
            assert flags(*chart, ct.byref(out)) == 0
            assert bool(out.value & (1 << bit)) == (house in houses)
            chart[grahas[0]] = 1 if house != 1 else 3
            assert flags(*chart, ct.byref(out)) == 0
            assert not out.value & (1 << bit)
    for bodies, shared, companion, required, bit in (
        ((ju, su, me), 2, ve, 3, 17),
        ((me, ra, ke), 1, sa, 8, 18),
    ):
        for house in range(1, 13):
            chart = [11] * 9
            for body in bodies:
                chart[body] = shared
            chart[companion] = house
            assert flags(*chart, ct.byref(out)) == 0
            assert bool(out.value & (1 << bit)) == (house == required)
            for body in bodies:
                chart[body] = 11
                assert flags(*chart, ct.byref(out)) == 0 and not out.value & (1 << bit)
                chart[body] = shared
    for saturn in range(1, 13):
        chart = [8, 8, 8, 1, 1, 8, saturn, 1, 7]
        assert flags(*chart, ct.byref(out)) == 0
        assert out.value == (2048 if saturn == 2 else 0)
        for body in (ju, su, me):
            chart[body] = 6
            assert flags(*chart, ct.byref(out)) == 0 and not out.value & 2048
            chart[body] = 8
    chart = [8, 1, 8, 1, 1, 2, 8, 1, 1]
    assert flags(*chart, ct.byref(out)) == 0 and out.value == 256
    chart[ju] = 3
    assert flags(*chart, ct.byref(out)) == 0 and out.value == 0
    chart = [1, 1, 12, 1, 1, 12, 12, 12, 1]
    assert flags(*chart, ct.byref(out)) == 0 and out.value == 24
    out.value = 42
    assert flags(*chart[:-1], 13, ct.byref(out)) == -1 and out.value == 42
    assert flags(*chart, None) == -1


def check_saturn_eye_conditions(lib):
    i, d = ct.c_int, ct.c_double
    evaluate = lib.vv_lal_kitab_saturn_eye_conditions
    evaluate.argtypes = [i] * 9 + [ct.POINTER(d)]
    analysis = lib.vv_lal_kitab_analysis
    analysis.argtypes = [i] * 9 + [ct.POINTER(d)]
    targets = lib.vv_lal_kitab_saturn_eye_houses
    targets.argtypes = [i, ct.POINTER(i)]
    out, summary, target_mask = (d * 2)(), (d * 6)(), i()
    rng = random.Random(597)
    seen = set()
    for h in range(1, 13):
        for _ in range(500):
            chart = [rng.randrange(1, 13) for _ in range(9)]
            chart[6] = h
            assert analysis(*chart, summary) == 0
            assert targets(h, ct.byref(target_mask)) == 0
            friend2 = any(chart[g] == 2 for g in (2, 3, 7))
            expected = 0
            if h == 5:
                expected = 1 if 10 not in chart else 2 if chart[5] == 10 or chart[8] == 10 else 0
            elif h == 6 and 2 not in chart:
                expected = 4
            elif h == 7 and (int(summary[4]) & 64 or not int(summary[0]) & 64):
                expected = 8
            elif h == 8 and (3 not in chart or chart[7] == 3 or chart[8] == 3):
                expected = 16
            elif h == 9 and friend2:
                expected = 32
            elif h == 11 and (chart[7] == 3 or chart[8] == 3 or any(chart[g] == 1 for g in (2, 3, 7))):
                expected = 64
            elif h == 12 and (friend2 or int(summary[4]) & 24 == 24):
                expected = 128
            assert evaluate(*chart, out) == 0
            assert tuple(out) == (target_mask.value, expected)
            seen.add(expected)
    assert seen == {0, 1, 2, 4, 8, 16, 32, 64, 128}
    sentinel = (d * 2)(42, 42)
    assert evaluate(*([1] * 8), 0, sentinel) == -1
    assert tuple(sentinel) == (42, 42)
    assert evaluate(*([1] * 9), None) == -1


def check_jupiter_first_flags(lib):
    i = ct.c_int
    flags = lib.vv_lal_kitab_jupiter_first_flags
    flags.argtypes = [i] * 11 + [ct.POINTER(i)]
    out = i()
    chart = [9, 4, 2, 5, 7, 1, 3, 12, 6]
    for year in range(1, 121):
        expected = 1 | 4 | 8
        if 8 <= year <= 12:
            expected |= 16
        if 13 <= year <= 15:
            expected |= 32
        if 16 <= year <= 19:
            expected |= 64
        if 20 <= year <= 21:
            expected |= 128
        assert flags(year, *chart, 0, ct.byref(out)) == 0 and out.value == expected
    for h, marked_year in enumerate((19, 20, 24, 22, 23, 26, 25, 27, 0, 0, 21, 18), 1):
        chart[6] = h
        for year in range(18, 28):
            assert flags(year, *chart, 1, ct.byref(out)) == 0
            assert bool(out.value & 512) == (h == 9)
            assert bool(out.value & 256) == (year == marked_year)
            assert flags(year, *chart, 0, ct.byref(out)) == 0 and not out.value & 256
    chart[4], chart[6] = 4, 6
    assert flags(1, *chart, 0, ct.byref(out)) == 0 and out.value == 10
    chart[4], chart[3] = 7, 1
    assert flags(1, *chart, 0, ct.byref(out)) == 0 and out.value == 12
    chart[5] = 2
    assert flags(10, *chart, 1, ct.byref(out)) == 0 and out.value == 0
    out.value = 42
    assert flags(0, *chart, 0, ct.byref(out)) == -1 and out.value == 42
    assert flags(10, *chart, 2, ct.byref(out)) == -1 and out.value == 42
    assert flags(10, *chart, 0, None) == -1


def check_jupiter_second_flags(lib):
    i = ct.c_int
    flags = lib.vv_lal_kitab_jupiter_second_flags
    flags.argtypes = [i] * 13 + [ct.POINTER(i)]
    annual = lib.vv_lal_kitab_varshphal_house
    annual.argtypes = [i, i, ct.POINTER(i)]
    out, saturn_annual = i(), i()
    chart = [6, 3, 4, 5, 7, 2, 11, 1, 12]
    for year in range(1, 121):
        assert annual(year, chart[6], ct.byref(saturn_annual)) == 0
        expected = 1 | 32
        if year == 27:
            expected |= 2
        if 16 <= year <= 32:
            expected |= 4
        if saturn_annual.value == 2:
            expected |= 128
        assert flags(year, *chart, 0, 0, 0, ct.byref(out)) == 0
        assert out.value == expected

    beneficial = [4, 3, 6, 7, 5, 2, 11, 1, 12]
    assert flags(1, *beneficial, 0, 32, 32, ct.byref(out)) == 0 and out.value & 8
    assert flags(1, *beneficial, 0, 0, 32, ct.byref(out)) == 0 and not out.value & 8
    assert flags(1, *beneficial, 0, 32, 0, ct.byref(out)) == 0 and not out.value & 8
    beneficial[1] = 9
    assert flags(1, *beneficial, 2, 32, 32, ct.byref(out)) == 0 and not out.value & 8

    chart = [9, 8, 4, 5, 8, 2, 10, 1, 12]
    assert flags(20, *chart, 16, 0, 0, ct.byref(out)) == 0
    assert out.value & (4 | 16 | 64 | 256) == (4 | 16 | 64 | 256)
    chart[5] = 3
    assert flags(27, *chart, 16, 0, 0, ct.byref(out)) == 0 and out.value == 0
    out.value = 42
    assert flags(0, *chart, 0, 0, 0, ct.byref(out)) == -1 and out.value == 42
    assert flags(1, *chart, 512, 0, 0, ct.byref(out)) == -1 and out.value == 42
    assert flags(1, *chart, 0, -1, 0, ct.byref(out)) == -1 and out.value == 42
    assert flags(1, *chart, 0, 0, 0, None) == -1


def check_jupiter_third_flags(lib):
    i, d = ct.c_int, ct.c_double
    flags = lib.vv_lal_kitab_jupiter_third_flags
    flags.argtypes = [i] * 11 + [ct.POINTER(i)]
    annual = lib.vv_lal_kitab_varshphal_house
    annual.argtypes = [i, i, ct.POINTER(i)]
    analysis = lib.vv_lal_kitab_analysis
    analysis.argtypes = [i] * 9 + [ct.POINTER(d)]
    out, yearly, general = i(), i(), (d * 6)()

    # Sun in 5, Mars in 2, and occupied houses 9 and 11.
    chart = [5, 12, 7, 11, 2, 3, 9, 6, 8]
    assert analysis(*chart, general) == 0
    sleeping = 1024 if int(general[0]) & 32 else 0
    seen_return = False
    for year in range(1, 121):
        assert annual(year, 3, ct.byref(yearly)) == 0
        expected = 1 | 2 | 4 | 8 | 16 | 64 | 128 | 4096 | 8192 | sleeping
        if year >= 26 and yearly.value == 3:
            expected |= 2048
            seen_return = True
        assert flags(year, *chart, 33, ct.byref(out)) == 0
        assert out.value == expected
    assert seen_return
    chart[6] = 2
    assert flags(1, *chart, 0, ct.byref(out)) == 0 and out.value & 32 and not out.value & 8192
    chart[6] = 4
    assert flags(1, *chart, 24, ct.byref(out)) == 0
    assert out.value & (256 | 512) == (256 | 512)
    assert flags(1, *chart, 0, ct.byref(out)) == 0 and not out.value & (256 | 512)

    # Alternate annual-return path relies on the two contextual inputs.
    chart[4] = 6
    for year in range(26, 121):
        assert annual(year, 3, ct.byref(yearly)) == 0
        if yearly.value == 3:
            assert flags(year, *chart, 6, ct.byref(out)) == 0 and out.value & 2048
            assert flags(year, *chart, 2, ct.byref(out)) == 0 and not out.value & 2048
            break
    else:
        raise AssertionError('expected a Jupiter return after year 26')

    chart[5] = 4
    assert flags(26, *chart, 63, ct.byref(out)) == 0 and out.value == 0
    out.value = 42
    for year, context in ((0, 0), (121, 0), (26, 64), (26, -1)):
        assert flags(year, *chart, context, ct.byref(out)) == -1 and out.value == 42
    assert flags(26, *chart[:-1], 13, 0, ct.byref(out)) == -1 and out.value == 42
    assert flags(26, *chart, 0, None) == -1


def check_jupiter_fourth_flags(lib):
    i = ct.c_int
    flags = lib.vv_lal_kitab_jupiter_fourth_flags
    flags.argtypes = [i] * 13 + [ct.POINTER(i)]
    out = i()

    # The p. 270 list agrees with the Varshphal table at all 120 ages.
    chart = [3, 1, 10, 8, 6, 4, 10, 7, 1]
    return_years = {11, 23, 34, 48, 55, 71, 75, 85, 97, 119}
    baseline = 1 | 2 | 32 | 512 | 8192
    for year in range(1, 121):
        assert flags(year, *chart, 0, 0, 0, ct.byref(out)) == 0
        assert out.value == baseline | (2048 if year in return_years else 0)

    chart = [10, 2, 3, 8, 6, 4, 9, 7, 1]
    assert flags(1, *chart, 64 | 128 | 256, 16 | 128 | 256, 1, ct.byref(out)) == 0
    assert out.value == 1 | 4 | 8 | 64 | 128 | 256 | 512 | 1024 | 4096 | 16384 | 32768
    assert flags(1, *chart, 0, 0, 2, ct.byref(out)) == 0
    assert out.value == 8 | 256 | 512
    chart[0] = 1
    assert flags(1, *chart, 0, 4, 0, ct.byref(out)) == 0
    assert out.value == 1 | 8 | 16 | 256 | 512
    chart[7] = 12
    assert flags(1, *chart, 0, 0, 0, ct.byref(out)) == 0
    assert out.value == 8 | 16 | 512
    chart[6] = 10
    chart[7] = 7
    assert flags(1, *chart, 0, 0, 2, ct.byref(out)) == 0
    assert out.value == 1 | 8 | 512 | 8192

    chart[5] = 5
    assert flags(1, *chart, 511, 511, 3, ct.byref(out)) == 0 and out.value == 0
    out.value = 42
    for year, manda, uttam, context in ((0, 0, 0, 0), (121, 0, 0, 0), (1, 512, 0, 0),
                                        (1, 0, -1, 0), (1, 0, 0, 4)):
        assert flags(year, *chart, manda, uttam, context, ct.byref(out)) == -1
        assert out.value == 42
    assert flags(1, *chart[:-1], 13, 0, 0, 0, ct.byref(out)) == -1 and out.value == 42
    assert flags(1, *chart, 0, 0, 0, None) == -1


def check_jupiter_fifth_sixth_flags(lib):
    i = ct.c_int
    flags = lib.vv_lal_kitab_jupiter_fifth_sixth_flags
    flags.argtypes = [i] * 13 + [ct.POINTER(i)]
    annual = lib.vv_lal_kitab_varshphal_house
    annual.argtypes = [i, i, ct.POINTER(i)]
    out, annual_house = i(), i()

    # Printed pp. 271–274 distinguish natal Saturn from its annual return.
    fifth = [2, 9, 3, 4, 8, 5, 9, 7, 11]
    base = 1 | 2 | 4 | 8 | 32 | 64 | 128 | 256 | 512 | 2048
    for year in range(1, 121):
        assert annual(year, 9, ct.byref(annual_house)) == 0
        assert flags(year, *fifth, 384, 68, 0, ct.byref(out)) == 0
        assert out.value == (base | (16 if annual_house.value == 9 else 0))
    fifth[7] = 9
    fifth[8] = 5
    assert flags(1, *fifth, 0, 0, 1, ct.byref(out)) == 0
    assert out.value == 1 | 2 | 8 | 1024

    # The introductory and later passages use different reference houses.
    sixth = [2, 3, 4, 7, 8, 6, 11, 10, 1]
    assert flags(1, *sixth, 260, 260, 2, ct.byref(out)) == 0
    assert out.value == 4096 | 8192 | 16384 | 32768 | 65536 | 131072 | 262144
    assert flags(1, *sixth, 0, 0, 3, ct.byref(out)) == 0
    assert out.value == 8192 | 16384
    sixth[0] = 1
    assert flags(1, *sixth, 0, 0, 2, ct.byref(out)) == 0 and out.value == 4096 | 8192
    sixth[0] = 2
    sixth[2] = 6
    assert flags(1, *sixth, 0, 0, 2, ct.byref(out)) == 0 and out.value == 4096 | 8192
    sixth[2] = 12
    assert flags(1, *sixth, 0, 0, 2, ct.byref(out)) == 0 and out.value == 0
    sixth[5] = 7
    assert flags(1, *sixth, 511, 511, 3, ct.byref(out)) == 0 and out.value == 0
    out.value = 42
    for year, manda, uttam, context in ((0, 0, 0, 0), (121, 0, 0, 0), (1, -1, 0, 0),
                                        (1, 0, 512, 0), (1, 0, 0, 4)):
        assert flags(year, *sixth, manda, uttam, context, ct.byref(out)) == -1
        assert out.value == 42
    assert flags(1, *sixth[:-1], 13, 0, 0, 0, ct.byref(out)) == -1 and out.value == 42
    assert flags(1, *sixth, 0, 0, 0, None) == -1


def check_jupiter_seventh_eighth_flags(lib):
    i = ct.c_int
    flags = lib.vv_lal_kitab_jupiter_seventh_eighth_flags
    flags.argtypes = [i] * 13 + [ct.POINTER(i)]
    out = i()
    seventh = [1, 3, 11, 5, 4, 7, 9, 8, 10]
    assert flags(*seventh, 44, 388, 0, 1, ct.byref(out)) == 0
    assert out.value == 1 | 2 | 4 | 8 | 16 | 32 | 128 | 256 | 512 | 2048 | 4096
    seventh[:] = [3, 3, 6, 4, 4, 7, 10, 8, 10]
    assert flags(*seventh, 0, 0, 0, 0, ct.byref(out)) == 0
    assert out.value == 64 | 128 | 1024

    eighth = [3, 3, 9, 6, 2, 8, 7, 12, 1]
    uttam_houses = sum(1 << (h - 1) for h in (2, 4, 5, 9, 12))
    assert flags(*eighth, 20, 2, uttam_houses, 24, ct.byref(out)) == 0
    assert out.value == 8192 | 16384 | 32768 | 131072 | 262144 | 524288 | 1048576 | 2097152 | 4194304
    eighth[:] = [3, 3, 10, 11, 3, 8, 10, 11, 1]
    assert flags(*eighth, 0, 0, 0, 6, ct.byref(out)) == 0
    assert out.value == 65536 | 131072 | 1048576 | 8388608
    for sa in range(1, 13):
        for ra in range(1, 13):
            for bad in (0, 128, 256, 384):
                eighth[6:8] = [sa, ra]
                assert flags(*eighth, bad, 0, 0, 0, ct.byref(out)) == 0
                assert out.value >> 23 == ((12 not in eighth) | ((bad >> 7) << 1) | ((sa == 2) << 3))
    eighth[5] = 6
    assert flags(*eighth, 511, 511, 4095, 31, ct.byref(out)) == 0 and out.value == 0

    out.value = 42
    for rest in ((512, 0, 0, 0), (0, -1, 0, 0), (0, 0, 4096, 0), (0, 0, 0, 32)):
        assert flags(*eighth, *rest, ct.byref(out)) == -1 and out.value == 42
    assert flags(*eighth[:-1], 13, 0, 0, 0, 0, ct.byref(out)) == -1 and out.value == 42
    assert flags(*eighth, 0, 0, 0, 0, None) == -1


def check_jupiter_ninth_twelfth_flags(lib):
    from random import Random
    i = ct.c_int
    flags = lib.vv_lal_kitab_jupiter_ninth_twelfth_flags
    flags.argtypes = [i] * 13 + [ct.POINTER(i)]
    out = i()
    rng = Random(286)

    for jupiter, count in ((9, 9), (10, 14), (11, 10), (12, 10)):
        covered = 0
        for _ in range(1500):
            chart = [rng.randrange(1, 13) for _ in range(9)]
            chart[5] = jupiter
            masks = [rng.randrange(512) for _ in range(3)]
            assert flags(rng.randrange(1, 121), *chart, *masks, ct.byref(out)) == 0
            assert out.value < (1 << count)
            covered |= out.value
        assert covered == (1 << count) - 1

    common_years = {11, 19, 31, 42, 53, 67, 84, 101, 114}
    later_years = common_years | {9, 89}
    twelfth = [3, 4, 6, 3, 6, 12, 7, 6, 12]
    for year in range(1, 121):
        assert flags(year, *twelfth, 0, 0, 0, ct.byref(out)) == 0
        assert out.value == (year in common_years) | (2 * (year in later_years)) | 4 | 16 | 64
    twelfth[8] = 5
    assert flags(1, *twelfth, 0, 0, 0, ct.byref(out)) == 0
    assert out.value == 4 | 64 | 512

    tenth = [4, 6, 8, 1, 4, 10, 11, 7, 8]
    assert flags(1, *tenth, 0, 64, 3, ct.byref(out)) == 0
    assert out.value == 1 | 4 | 8 | 32 | 512 | 4096 | 8192
    ninth = [3, 5, 4, 3, 6, 9, 5, 7, 8]
    assert flags(1, *ninth, 0, 1, 1, ct.byref(out)) == 0
    assert out.value == 4 | 8 | 16 | 32 | 64 | 128 | 256

    ninth[5] = 8
    assert flags(1, *ninth, 511, 511, 511, ct.byref(out)) == 0 and out.value == 0
    out.value = 42
    assert flags(0, *ninth, 0, 0, 0, ct.byref(out)) == -1 and out.value == 42
    assert flags(121, *ninth, 0, 0, 0, ct.byref(out)) == -1 and out.value == 42
    assert flags(1, *ninth, 0, 0, 512, ct.byref(out)) == -1 and out.value == 42
    assert flags(1, *ninth[:-1], 13, 0, 0, 0, ct.byref(out)) == -1 and out.value == 42
    assert flags(1, *ninth, 0, 0, 0, None) == -1


def check_phaladesh_pages(lib):
    i = ct.c_int
    lookup = lib.vv_lal_kitab_phaladesh_page
    lookup.argtypes = [i, i, ct.POINTER(i)]
    out = i()
    all_pages = []
    for graha, first, last in (
        (0, 317, 356), (1, 372, 418), (2, 544, 581), (3, 433, 479),
        (4, 489, 527), (5, 246, 299), (6, 599, 641),
        (101, 651, 690), (102, 701, 744),
    ):
        row = []
        for house in range(1, 13):
            assert lookup(graha, house, ct.byref(out)) == 0
            row.append(out.value)
        assert row[0] == first and row[-1] == last
        assert all(a < b for a, b in zip(row, row[1:]))
        all_pages.extend(row)
    assert len(set(all_pages)) == 108
    for graha, house, expected in ((2, 6, 562), (6, 6, 616), (102, 9, 732), (5, 9, 286)):
        assert lookup(graha, house, ct.byref(out)) == 0
        assert out.value == expected
    out.value = 42
    for graha, house in ((7, 1), (0, 0), (0, 13)):
        assert lookup(graha, house, ct.byref(out)) == -1
        assert out.value == 42
    assert lookup(0, 1, None) == -1


def check_sun_pair_flags(lib):
    i, d = ct.c_int, ct.c_double
    fn = lib.vv_lal_kitab_sun_pair_flags
    fn.argtypes = [i] * 15 + [ct.POINTER(d)]
    annual_fn = lib.vv_lal_kitab_varshphal_house
    annual = {}
    for year in range(1, 121):
        for house in range(1, 13):
            result = i()
            assert annual_fn(year, house, ct.byref(result)) == 0
            annual[year, house] = result.value
    # Independently transcribed normal drishti and the two reverse exceptions.
    targets = {1: {7}, 3: {9, 11}, 4: {10}, 5: {9}, 6: {12}, 8: {2}}
    rng = random.Random(1952804)
    counts = {3: 4, 4: 5, 2: 14, 6: 11, 7: 8, 8: 2}

    def expected(companion, year, chart, manda, uttam, kayam, mars_bad):
        su, mo, me, ve, ma, ju, sa, ra, ke = chart
        if chart[companion] != su:
            return 0, 0
        bad = lambda g: bool(manda & (1 << g))
        good = lambda g: bool(uttam & (1 << g))
        fixed = lambda g: bool(kayam & (1 << g))
        friend = su in (mo, ma, ju)
        conditions = {
            3: [friend, su == 10 and 4 not in chart, su == 10 and 4 in chart,
                year in (22, 25)],
            4: [good(4), su in (1, 2), (su, sa, mo) == (10, 11, 6),
                su in (1, 2) and mars_bad, su in (9, 10) and mars_bad],
            2: [su in targets.get(sa, set()) or (sa, su) == (6, 2),
                sa in (3, 4, 5), su == 1 and bad(6), (su, sa) == (5, 9),
                su == 6 and 2 not in chart, su == 6 and fixed(0) and bad(2),
                su == 7 and fixed(3), su == 8 and 2 not in chart,
                su == 10 and not {1, 2}.intersection(chart),
                sa in targets.get(su, set()) or (su, sa) == (12, 6),
                su == 6 and fixed(2) and bad(0), su == 7 and bad(3),
                su == 8 and mars_bad, su == 9 and bad(2) and 17 <= year <= 34],
            6: [friend, me == su, su == 1 or su in targets.get(ma, set()),
                su == 6 and fixed(1) and fixed(2), su == 1 and annual[year, su] == 7,
                su == 5 and bad(6), su == 6 and good(1) and good(2),
                su == 6 and bad(0) and fixed(6),
                su == 7 and me == 5 and mo < 7,
                (su, ra, ju) == (8, 11, 12), (su, me) == (10, 8)],
            7: [friend, ve == me, su in (9, 12), bad(4),
                su == 1 and bool({5, 9}.intersection((sa, ma))),
                (su, mo) == (5, 4), su in (10, 11), bad(6)],
            8: [friend, su == 2],
        }[companion]
        return su, sum(1 << bit for bit, yes in enumerate(conditions) if yes)

    out = (d * 2)()
    for companion, count in counts.items():
        seen = 0
        for case in range(12000):
            chart = [rng.randint(1, 12) for _ in range(9)]
            if case % 4 != 0:
                chart[companion] = chart[0]
            year = rng.randint(1, 120)
            masks = [rng.randrange(512) for _ in range(3)] + [rng.randrange(2)]
            assert fn(1 << companion, year, *chart, *masks, out) == 0
            want = expected(companion, year, chart, *masks)
            assert tuple(out) == want, (companion, year, chart, masks, tuple(out), want)
            seen |= int(out[1])
        assert seen == (1 << count) - 1, (companion, seen)
    valid = [4, 1] + [1] * 9 + [0] * 4
    for idx, bad in [(0, 0), (0, 1), (0, 2), (0, 32), (0, 12), (0, -1), (0, 512),
                     (1, 0), (1, 121), (2, 0), (10, 13),
                     (11, 512), (12, -1), (13, 512), (14, 2), (14, -1)]:
        args = valid.copy()
        args[idx] = bad
        out[:] = (123, 456)
        assert fn(*args, out) == -1 and tuple(out) == (123, 456)
    assert fn(*valid, None) == -1
    print("Sun pair premises: 72,000 comparisons, all 44 bits exercised")


def check_sun_moon_reading(lib):
    i, d = ct.c_int, ct.c_double
    reading = lib.vv_lal_kitab_sun_moon_reading
    reading.argtypes = [i] * 9 + [ct.POINTER(d)]
    out = (d * 3)()

    # Printed p. 801: house group and shared endpoint.
    for sun in range(1, 13):
        for moon in range(1, 13):
            assert reading(sun, moon, 8, 8, 8, 8, 8, 9, 3, out) == 0
            expected = (0, 0, 0)
            if sun == moon:
                flags = (1 if sun <= 6 else 0) | {4: 2, 6: 8 | 16}.get(sun, 0)
                expected = (sun, 40, flags)
            assert tuple(out) == expected

    assert reading(4, 4, 8, 8, 8, 8, 10, 9, 3, out) == 0
    assert tuple(out) == (4, 40, 1 | 4)
    assert reading(6, 6, 8, 5, 8, 8, 2, 9, 3, out) == 0
    assert tuple(out) == (6, 40, 1 | 8 | 64)
    for rahu, ketu in ((2, 8), (8, 2)):
        assert reading(6, 6, 8, 5, 8, 8, 6, rahu, ketu, out) == 0
        assert tuple(out) == (6, 40, 1 | 32 | 64)
    out[:] = (42,) * 3
    assert reading(*([1] * 8), 13, out) == -1 and tuple(out) == (42,) * 3
    assert reading(*([1] * 9), None) == -1


def check_mars_flags(lib):
    i = ct.c_int
    flags = lib.vv_lal_kitab_mars_flags
    flags.argtypes = [i] * 9 + [ct.POINTER(i)]
    sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu = range(9)
    out = i()
    base = [1, 2, 3, 4, 10, 6, 7, 8, 9]
    for pairs in ((saturn, rahu), (saturn, ketu), (mercury, ketu), (sun, venus)):
        chart = base.copy()
        for companion in pairs:
            chart[companion] = chart[mars]
        assert flags(*chart, ct.byref(out)) == 0 and out.value == 4

    assert flags(*base, ct.byref(out)) == 0 and out.value == 8
    chart = base.copy()
    chart[saturn] = 10
    assert flags(*chart, ct.byref(out)) == 0 and out.value == 8
    chart[moon] = 10
    assert flags(*chart, ct.byref(out)) == 0 and out.value == 0

    chart = base.copy()
    chart[sun] = chart[saturn] = chart[mercury] = 12
    assert flags(*chart, ct.byref(out)) == 0 and out.value == 11
    out.value = 42
    assert flags(*base[:-1], 0, ct.byref(out)) == -1 and out.value == 42
    assert flags(*base, None) == -1


def check_moon_pair_flags(lib):
    i, d = ct.c_int, ct.c_double
    fn = lib.vv_lal_kitab_moon_pair_flags
    fn.argtypes = [i] * 15 + [ct.POINTER(d)]
    rng = random.Random(1952833)
    counts = {3: 6, 4: 14, 2: 9, 6: 8, 7: 5, 8: 8}
    # Normal aspect targets, with the two specific reverse aspects.
    targets = {1: {7}, 3: {9, 11}, 4: {10}, 5: {9}, 6: {12}, 8: {2}}
    reverse = {(2, 12): 6, (6, 6): 2}

    def expected(companion, year, chart, manda, uttam, bad_houses, mars_bad):
        su, mo, me, ve, ma, ju, sa, ra, ke = chart
        if chart[companion] != mo:
            return 0, 0
        other = set(range(9)) - {1, companion}
        bad = lambda g: bool(manda & (1 << g))
        good = lambda g: bool(uttam & (1 << g))
        def aspect(g, dest):
            return dest in targets.get(chart[g], set()) or reverse.get((g, chart[g])) == dest
        incoming = {g for g in other if aspect(g, mo)}
        outgoing = {g for g in other if aspect(1, chart[g]) or aspect(companion, chart[g])}
        links = incoming | outgoing
        together = {g for g in other if chart[g] == mo}
        conditions = {
            3: [(mo, sa) == (4, 10), (mo, su) == (4, 10), (mo, su) == (4, 5),
                mo == 4 and 10 not in chart, (mo, su) == (4, 3), (mo, su) == (7, 1)],
            4: [good(1), good(4), mars_bad, mo in (3, 4, 8), 5 in links, 0 in links,
                3 in links, 2 in links, sa not in (10, 11), 8 in links,
                mo == 4 and me == sa and me in (4, 10),
                mo == 10 and 4 in (me, ra, ke), mo == 11 and good(6),
                (mo, sa) == (7, 1)],
            2: [good(2), bad(1) != bad(2), mo not in (4, 7) and not (links | together),
                bool({0, 5, 6} & incoming), mo == 6 and ma in (4, 8), bad(2),
                mars_bad and 4 in incoming, mo == 3 and 6 not in (su, ve, ra),
                mo == 10 and bool(bad_houses & 128)],
            6: [bad(0), good(6), good(1), (mo, me) == (4, 4), 1 in (ra, ke),
                mo == 3 and bad(8), mo == 4 and su in (1, 7, 10),
                mo == 4 and 10 in (ra, ke)],
            7: [mo <= 6, mo >= 7, good(6), (mo, su) == (7, 11),
                (mo, me, ju) == (11, 2, 2)],
            8: [mo == 8, mo == 6, good(2), all(good(g) for g in (0, 4, 5)),
                ma == mo or 4 in incoming, year == 28 and (ma == mo or 4 in incoming),
                mo in (1, 8), mo == 2],
        }[companion]
        return mo, sum(1 << bit for bit, yes in enumerate(conditions) if yes)

    out = (d * 2)()
    for companion, count in counts.items():
        seen = 0
        for case in range(12000):
            chart = [rng.randint(1, 12) for _ in range(9)]
            if case % 4 != 0:
                chart[companion] = chart[1]
            year = rng.randint(1, 120)
            masks = [rng.randrange(512) for _ in range(2)] + [rng.randrange(4096), rng.randrange(2)]
            assert fn(1 << companion, year, *chart, *masks, out) == 0
            want = expected(companion, year, chart, *masks)
            assert tuple(out) == want, (companion, year, chart, masks, tuple(out), want)
            seen |= int(out[1])
        assert seen == (1 << count) - 1, (companion, seen)
    valid = [4, 1] + [1] * 9 + [0] * 4
    for idx, bad in [(0, 0), (0, 1), (0, 2), (0, 32), (0, 12), (0, -1), (0, 512),
                     (1, 0), (1, 121), (2, 0), (10, 13),
                     (11, 512), (12, -1), (13, 4096), (14, 2), (14, -1)]:
        args = valid.copy()
        args[idx] = bad
        out[:] = (123, 456)
        assert fn(*args, out) == -1 and tuple(out) == (123, 456)
    assert fn(*valid, None) == -1
    print("Moon pair premises: 72,000 comparisons, all 50 bits exercised")


def check_sun_saturn_state(lib):
    state = lib.vv_lal_kitab_sun_saturn_state
    i = ct.c_int
    state.argtypes = [i] * 4 + [ct.POINTER(i)]
    out = i()

    # Printed p. 43 gives separate age limits for the Sun and Saturn.
    for year in range(1, 121):
        expected = 4 | 8
        if year <= 22:
            expected |= 1
        if year <= 36:
            expected |= 2
        for manda in (1, 64, 65):
            assert state(year, 5, 5, manda, ct.byref(out)) == 0
            assert out.value == expected

    for sun in range(1, 13):
        for saturn in range(1, 13):
            assert state(22, sun, saturn, 65, ct.byref(out)) == 0
            assert out.value == (15 if sun == saturn else 0)
    assert state(1, 5, 5, 0, ct.byref(out)) == 0 and out.value == 0
    assert state(1, 5, 5, 4 | 16 | 128, ct.byref(out)) == 0 and out.value == 0

    out.value = 42
    for invalid in ((0, 5, 5, 1), (121, 5, 5, 1), (1, 0, 5, 1),
                    (1, 5, 13, 1), (1, 5, 5, -1), (1, 5, 5, 512)):
        assert state(*invalid, ct.byref(out)) == -1 and out.value == 42
    assert state(1, 5, 5, 1, None) == -1


def check_mars_context_flags(lib):
    i = ct.c_int
    flags = lib.vv_lal_kitab_mars_context_flags
    flags.argtypes = [i] * 9 + [ct.POINTER(i)]
    from itertools import permutations

    out = i()
    # Isolate Moon or Venus, then add Mars and a second companion.
    for body, bit in ((1, 1), (3, 2)):
        for house in (3, 4, 8):
            chart = [11] * 9
            chart[body] = house
            assert flags(*chart, ct.byref(out)) == 0 and out.value & bit
            chart[4] = house
            assert flags(*chart, ct.byref(out)) == 0 and out.value & bit
            chart[0] = house
            assert flags(*chart, ct.byref(out)) == 0 and not out.value & bit

    for mars, mercury, ketu in permutations((3, 4, 8)):
        chart = [11, 11, mercury, 11, mars, 11, 11, 11, ketu]
        assert flags(*chart, ct.byref(out)) == 0 and out.value & 4
        chart[0] = mars
        assert flags(*chart, ct.byref(out)) == 0 and not out.value & 4

    aspects = {1: (7,), 3: (9, 11), 4: (10,), 5: (9,), 6: (12,), 8: (2,)}
    for mars in range(1, 13):
        for saturn in range(1, 13):
            chart = [11, 11, 11, 11, mars, 11, saturn, 11, 11]
            assert flags(*chart, ct.byref(out)) == 0
            expected = 8 if saturn in aspects.get(mars, ()) else 0
            if mars in aspects.get(saturn, ()) or (saturn, mars) == (6, 2):
                expected |= 16
            assert out.value & 24 == expected
    out.value = 42
    assert flags(*([1] * 8), 13, ct.byref(out)) == -1 and out.value == 42
    assert flags(*([1] * 9), None) == -1


def check_reference_context(lib):
    avg = lib.vv_lal_kitab_wealth_average
    avg.argtypes = [ct.c_int, ct.c_int, ct.POINTER(ct.c_double)]
    out = (ct.c_double * 5)()
    for good in range(512):
        n = bin(good).count('1')
        assert avg(good, 511-good, out) == 0
        assert out[:] == [n, 9-n, 2*n-9, 4.5+n, (9+2*n)/24]
    assert avg(31, 480, out) == 0 and out[:] == [5,4,1,9.5,19/24]
    for a,b in [(1,1),(1,0),(512,511),(-1,0),(511,511)]:
        assert avg(a,b,out) == -1 and out[3] == 9.5
    assert avg(31,480,None) == -1
    f = lib.vv_lal_kitab_marriage_placements
    f.argtypes = [ct.c_int]*10 + [ct.POINTER(ct.c_int)]
    value = ct.c_int()
    seen = 0
    for year in (1,20,21,22,23,24,25,26,120):
        for v in range(1,13):
            for s in range(1,13):
                for r in range(1,13):
                    me = s if r == s else 8
                    offsets = {(g-v)%12 for g in (s,3,10)}
                    conditions = [year == 21 and r in (1,7), year == 21 and r == v,
                                  year in (22,23,24,25) and s == v, year in (22,25) and s == v,
                                  s == me == r, me == 8, 3 in offsets, 7 in offsets,
                                  v == 7 and 7 not in (s, me, r), False,
                                  s == 1 and 7 not in (v, r, me)]
                    want = sum(1<<i for i,c in enumerate(conditions) if c)
                    assert f(year,s,2,me,v,3,4,10,r,11,ct.byref(value)) == 0
                    assert value.value == want
                    seen |= want
    for me in range(1, 13):
        for v in range(1, 13):
            for other in range(1, 13):
                chart = [1, other, me, v, 3, 6, 10, 8, 11]
                assert f(31, *chart, ct.byref(value)) == 0
                assert bool(value.value & 256) == (v in (2, 4, 7) and chart.count(v) == 1)
                assert bool(value.value & 512) == (me in (1, 5, 9, 12) and chart.count(me) == 1)
                assert bool(value.value & 1024) == (7 not in chart)
                seen |= value.value
    assert seen == 2047
    for args in [[0]+[1]*9,[121]+[1]*9,[21]*10,[1]*9+[0]]:
        value.value = -1
        assert f(*args,ct.byref(value)) == -1 and value.value == -1
    assert f(*([1]*10),None) == -1


def check_wealth_references(lib):
    i, d = ct.c_int, ct.c_double
    lookup = lib.vv_lal_kitab_wealth_references
    lookup.argtypes = [i] * 9 + [ct.POINTER(d)]
    analysis = lib.vv_lal_kitab_analysis
    analysis.argtypes = [i] * 9 + [ct.POINTER(d)]
    out, chart_analysis = (d * 7)(), (d * 6)()
    sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu = range(9)
    kayam_pairs = ((jupiter, sun), (sun, mercury), (jupiter, saturn), (mercury, saturn))
    isolated_pairs = ((mercury, jupiter), (venus, jupiter), (saturn, sun))
    rng = random.Random(11111114)
    seen_kayam, seen_isolated = 0, 0
    for _ in range(2750):
        houses = [rng.randrange(1, 13) for _ in range(9)]
        assert analysis(*houses, chart_analysis) == 0
        assert lookup(*houses, out) == 0
        assert list(out[:5]) == [
            sum(1 << g for g, placed in enumerate(houses) if placed == house)
            for house in (11, 12, 9, 2, 5)
        ]
        kayam = int(chart_analysis[4])
        separate = sum(1 << p for p, (a, b) in enumerate(kayam_pairs)
                       if houses[a] != houses[b] and kayam & (1 << a) and kayam & (1 << b))
        isolated = sum(1 << p for p, (a, b) in enumerate(isolated_pairs)
                       if houses[a] == houses[b] and houses.count(houses[a]) == 2)
        assert tuple(out[5:]) == (separate, isolated)
        seen_kayam |= separate
        seen_isolated |= isolated
    assert seen_kayam == 15 and seen_isolated == 7

    sentinel = (d * 7)(*([42] * 7))
    assert lookup(*([1] * 8), 13, sentinel) == -1
    assert tuple(sentinel) == (42,) * 7
    assert lookup(*([1] * 9), None) == -1


def check_wealth_savings_pairs(lib):
    from random import Random
    i, d = ct.c_int, ct.c_double
    savings = lib.vv_lal_kitab_wealth_savings_pairs
    savings.argtypes = [i] * 11 + [ct.POINTER(d)]
    references = lib.vv_lal_kitab_wealth_references
    references.argtypes = [i] * 9 + [ct.POINTER(d)]
    relation = lib.vv_lal_kitab_relation
    relation.argtypes = [i, i, ct.POINTER(i)]
    chart_ids = (0, 1, 2, 3, 4, 5, 6, 101, 102)
    friends = []
    state = i()
    for graha in chart_ids:
        matching = set()
        for index, other in enumerate(chart_ids):
            assert relation(graha, other, ct.byref(state)) == 0
            if state.value == 1:
                matching.add(index)
        friends.append(matching)

    pairs = ((5, 0), (0, 2), (5, 6), (2, 6))
    rng = Random(1113)
    out, old = (d * 4)(), (d * 7)()
    covered = [0] * 4
    for _ in range(1500):
        chart = [rng.randint(1, 12) for _ in chart_ids]
        nek, companions = rng.randrange(4096), rng.randrange(16)
        assert savings(*chart, nek, companions, out) == 0
        assert references(*chart, old) == 0
        shared, separate = 0, 0
        for bit, (first, second) in enumerate(pairs):
            a, b = chart[first], chart[second]
            if a == b and nek & (1 << (a - 1)):
                shared |= 1 << bit
            if a != b and a in (chart[g] for g in friends[first]) and b in (chart[g] for g in friends[second]):
                separate |= 1 << bit
        assert tuple(out) == (shared, companions, old[5], separate)
        for index in range(4):
            covered[index] |= int(out[index])
    assert covered == [15] * 4

    chart = [12] * 9
    assert savings(*chart, 2048, 0, out) == 0 and tuple(out) == (15, 0, 0, 0)
    out[:] = (42,) * 4
    for houses, nek, companions in ((chart, 4096, 0), (chart, 0, 16),
                                     (chart[:-1] + [13], 0, 0), (chart, -1, 0)):
        assert savings(*houses, nek, companions, out) == -1
        assert tuple(out) == (42,) * 4
    assert savings(*chart, 0, 0, None) == -1


def check_marriage_flags(lib):
    i = ct.c_int
    flags = lib.vv_lal_kitab_marriage_flags
    flags.argtypes = [i] * 10 + [ct.POINTER(i)]
    annual_house = lib.vv_lal_kitab_varshphal_house
    annual_house.argtypes = [i, i, ct.POINTER(i)]
    out, annual = i(), i()
    candidate_years = {22, 24, 29, 32, 39, 47, 51, 60}
    seen = set()
    for year in range(1, 121):
        mapping = {}
        for house in range(1, 13):
            assert annual_house(year, house, ct.byref(annual)) == 0
            mapping[house] = annual.value
        for target in (2, 7, 10):
            natal = [next(h for h in mapping if mapping[h] == target), 1, 3, 4, 5, 6, 7, 8, 9]
            expected = 0
            if year in candidate_years:
                expected = 1
                if any(mapping[natal[g]] in (2, 7) for g in (0, 1, 7)):
                    expected |= 2
            assert flags(year, *natal, ct.byref(out)) == 0
            assert out.value == expected
            seen.add(expected)
        if year in (18, 19):
            inverse = {placed: natal for natal, placed in mapping.items()}
            for venus in (2, 12, 7):
                natal = [inverse[h] for h in (1, 3, 4, venus, 5, 8, 6, 9, 10)]
                assert flags(year, *natal, ct.byref(out)) == 0
                assert out.value == (4 if venus in (2, 12) else 0)
                natal[2] = natal[6]
                assert flags(year, *natal, ct.byref(out)) == 0
                assert out.value == 0
    assert seen == {0, 1, 3}
    out.value = 42
    for year, natal in ((0, [1] * 9), (121, [1] * 9), (22, [1] * 8 + [13])):
        assert flags(year, *natal, ct.byref(out)) == -1
        assert out.value == 42
    assert flags(22, *([1] * 9), None) == -1


def check_marriage_annual_flags(lib):
    i = ct.c_int
    flags = lib.vv_lal_kitab_marriage_annual_flags
    flags.argtypes = [i] * 10 + [ct.POINTER(i)]
    varshphal = lib.vv_lal_kitab_varshphal_house
    varshphal.argtypes = [i, i, ct.POINTER(i)]
    out = i()

    # Apply the criteria on pp. 1079–1080 to varied charts in every year.
    from random import Random
    rng = Random(1080)
    matched = 0
    for year in range(1, 121):
        mapped = {}
        for natal_house in range(1, 13):
            assert varshphal(year, natal_house, ct.byref(out)) == 0
            mapped[natal_house] = out.value
        for _ in range(70):
            natal = [rng.randint(1, 12) for _ in range(9)]
            sun, moon, mercury, venus, _, _, _, rahu, ketu = (mapped[h] for h in natal)
            expected = (venus == natal[3]) + 2 * (mercury == natal[2])
            if natal[3] >= 7 and {mercury, venus} <= {1, 7} and not {sun, moon, rahu} & {3, 11}:
                expected |= 4
            if mercury in (9, 10, 12):
                expected |= 8
                if {rahu, ketu} & {1, 7}:
                    expected |= 16
            if moon == 1 and year in (24, 27):
                expected |= 32
            if rahu == 7 and year == 21:
                expected |= 64
            if sun == 6 and mapped[natal[6]] == 12:
                expected |= 128
            assert flags(year, *natal, ct.byref(out)) == 0
            assert out.value == expected
            matched |= out.value
    assert matched == 255

    natal = [1] * 9
    out.value = 42
    for year, houses in ((0, natal), (121, natal), (1, natal[:-1] + [13])):
        assert flags(year, *houses, ct.byref(out)) == -1 and out.value == 42
    assert flags(1, *natal, None) == -1


def check_marriage_table_flags(lib):
    i = ct.c_int
    flags = lib.vv_lal_kitab_marriage_table_flags
    flags.argtypes = [i] * 6 + [ct.POINTER(i)]
    out = i()
    # Printed p. 1080, Saturn columns and the Mercury exclusions.
    saturn_columns = {1: ({5, 9}, 7), 2: ({6, 10}, 8), 10: ({2, 6}, 4),
                      11: ({3, 7}, 5), 12: ({4, 8}, 6)}
    common = {1, 2, 7, 10, 12}
    for mercury in range(1, 13):
        for venus in range(1, 13):
            for saturn in range(1, 13):
                expected = 0
                for bit, house in ((1, venus), (2, mercury)):
                    if house in saturn_columns:
                        extras, excluded = saturn_columns[house]
                        if saturn in extras | common and mercury != excluded:
                            expected |= bit
                assert flags(1, mercury, venus, 1, 1, saturn, ct.byref(out)) == 0
                assert out.value == expected
    support = {3: 3, 4: 0, 5: 4, 6: 3, 8: 3, 9: 3}
    for house, planet in support.items():
        for helper_house in range(1, 13):
            chart = [1, house, house, 1, 1, 1]
            chart[planet] = helper_house
            candidates = {2, 10, 11, 12} | {0: {4}, 3: {3, 8}, 4: {2, 5, 9, 11}}[planet]
            expected = 0 if helper_house not in candidates else 12 | (16 if house == 4 else 0)
            assert flags(*chart, ct.byref(out)) == 0
            assert out.value == expected

    out.value = 42
    for index in range(6):
        chart = [1] * 6
        chart[index] = 13
        assert flags(*chart, ct.byref(out)) == -1 and out.value == 42
    assert flags(*([1] * 6), None) == -1


def check_dhokha_detail(lib):
    i, d = ct.c_int, ct.c_double
    detail = lib.vv_lal_kitab_dhokha_detail
    table = lib.vv_lal_kitab_dhokha
    detail.argtypes = table.argtypes = [i] * 10 + [ct.POINTER(d)]
    annual = lib.vv_lal_kitab_varshphal_house
    annual.argtypes = [i, i, ct.POINTER(i)]
    result, slot, annual_house = (d * 3)(), (d * 1)(), i()
    chart = [11, 10, 10, 7, 10, 4, 10, 5, 11]
    returned, confirmed = False, False
    for year in range(1, 121):
        assert annual(year, 10, ct.byref(annual_house)) == 0
        assert table(*chart, year, slot) == 0
        assert detail(*chart, year, result) == 0
        annual_mask = 2 | 4 | 16 | 64 if annual_house.value == 10 else 0
        assert tuple(result) == (slot[0], annual_mask, int(slot[0]) & annual_mask)
        returned |= bool(result[1])
        confirmed |= bool(result[2])
    assert returned and confirmed

    chart = [1] * 9
    assert detail(*chart, 1, result) == 0 and tuple(result)[1:] == (0, 0)
    result[:] = (42,) * 3
    assert detail(*chart, 0, result) == -1 and tuple(result) == (42,) * 3
    assert detail(*chart, 121, result) == -1 and tuple(result) == (42,) * 3
    assert detail(*chart[:-1], 13, 1, result) == -1 and tuple(result) == (42,) * 3
    assert detail(*chart, 1, None) == -1


def check_rajayoga(lib):
    # Original Urdu p. 976. Transcribed by house, in contrast to the C table's
    # graha order. Names below index the nine Lal Kitab chart positions.
    sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu = range(9)
    upper = {
        1: {1: (mercury, venus), 2: (sun,), 10: (moon, jupiter), 11: (mars,)},
        2: {1: (mercury, venus), 4: (moon, jupiter), 5: (mars,), 12: (sun,)},
        3: {1: (mercury,), 4: (moon, jupiter), 5: (mars, saturn)},
        4: {1: (sun,), 4: (jupiter,), 7: (saturn,), 10: (mars,)},
        5: {1: (jupiter,), 4: (saturn,), 7: (mars,), 10: (sun,)},
        6: {1: (saturn,), 4: (mars,), 7: (sun,), 10: (jupiter,)},
        7: {1: (mars,), 4: (sun,), 7: (jupiter,), 10: (saturn,)},
        8: {1: (sun,), 2: (moon,), 3: (mercury,), 5: (jupiter,), 7: (venus,), 8: (mars,), 11: (saturn,)},
        9: {1: (moon,), 2: (jupiter,), 11: (mercury, sun, venus)},
        10: {1: (mars, saturn), 12: (sun, moon)},
        11: {1: (moon, saturn, mars), 12: (sun,)},
        12: {1: (sun,), 7: (moon, saturn), 9: (jupiter,)},
        13: {1: (moon,), 4: (sun,), 7: (jupiter,), 10: (saturn,)},
        14: {1: (saturn,), 3: (moon,), 6: (mars,), 9: (mercury,), 12: (jupiter,)},
        15: {1: (moon,), 6: (sun,), 11: (mars,), 12: (saturn,)},
        16: {1: (mars,), 4: (jupiter,), 5: (sun,), 6: (mercury,), 11: (saturn,), 12: (moon,)},
    }
    lower = {
        1: {1: (jupiter,), 10: (sun,), 11: (mercury, moon, venus)},
        2: {1: (saturn,), 4: (mars,), 6: (mercury,), 7: (moon,), 8: (sun,), 10: (venus,)},
        3: {1: (mercury,), 5: (mars, saturn), 7: (moon, jupiter), 10: (venus,), 12: (sun,)},
        4: {1: (moon, sun), 9: (jupiter,), 10: (mars,), 11: (saturn,)},
        5: {1: (saturn,), 3: (sun,), 4: (venus,), 9: (moon,), 11: (jupiter,)},
        7: {1: (saturn,), 4: (jupiter,), 10: (moon, sun), 11: (mercury, mars, venus)},
        8: {1: (mars, saturn), 4: (moon,), 7: (jupiter,), 9: (venus,), 10: (sun,), 11: (mercury,)},
        9: {1: (jupiter,), 2: (mercury, mars), 4: (venus, sun), 10: (moon,), 11: (saturn,)},
        10: {1: (venus, mercury, jupiter), 7: (saturn,), 10: (sun,)},
    }
    rajayoga = lib.vv_lal_kitab_rajayoga
    rajayoga.argtypes = [ct.c_int] * 9 + [ct.POINTER(ct.c_double)]
    out = (ct.c_double * 2)()
    status = lib.vv_lal_kitab_rajayoga_status
    status.argtypes = rajayoga.argtypes
    detail = (ct.c_double * 4)()
    unresolved = (0, 0)
    assert set(upper) == set(range(1, 17))
    assert set(lower) == set(range(1, 11)) - {6}

    def expected(chart, table):
        mask = sum(1 << (row - 1) for row, rules in table.items()
                   if all(chart[g] == h for h, grahas in rules.items() for g in grahas))
        if table is lower and chart[mercury] == 1 and chart[venus] == chart[jupiter] == 9:
            if all(chart[g] in (2, 3, 6, 10, 11) for g in (sun, moon, mars, saturn, rahu, ketu)):
                mask |= 1 << 5
        return mask

    for rows in (upper, lower):
        for row, rules in rows.items():
            chart = [8] * 9
            chart[rahu], chart[ketu] = 3, 9
            for house, grahas in rules.items():
                for graha in grahas:
                    chart[graha] = house
            assert rajayoga(*chart, out) == 0
            assert tuple(out) == (expected(chart, upper), expected(chart, lower))
            section = 0 if rows is upper else 1
            assert int(out[section]) & (1 << (row - 1))
            assert status(*chart, detail) == 0
            assert tuple(detail) == (*out, *unresolved)
            assert not int(detail[0]) & unresolved[0]
            assert not int(detail[1]) & unresolved[1]
            for house, grahas in rules.items():
                for graha in grahas:
                    changed = chart.copy()
                    changed[graha] = house % 12 + 1
                    assert rajayoga(*changed, out) == 0
                    assert tuple(out) == (expected(changed, upper), expected(changed, lower))
                    assert not int(out[section]) & (1 << (row - 1))

    # Original Urdu p. 976, lower row 6. Each A-marked house is allowed
    # for any remaining graha, including Rahu and Ketu.
    chart = [2, 3, 1, 9, 6, 9, 10, 11, 2]
    for graha in range(9):
        for house in range(1, 13):
            changed = chart.copy()
            changed[graha] = house
            assert status(*changed, detail) == 0
            assert tuple(detail) == (expected(changed, upper), expected(changed, lower), *unresolved)
    assert status(*chart, detail) == 0 and int(detail[1]) & (1 << 5)

    sentinel = (ct.c_double * 2)(42, 42)
    assert rajayoga(*([1] * 8), 13, sentinel) == -1
    assert tuple(sentinel) == (42, 42)
    assert rajayoga(*([1] * 9), None) == -1
    detail[:] = (42,) * 4
    assert status(*([1] * 8), 13, detail) == -1 and tuple(detail) == (42,) * 4
    assert status(*([1] * 9), None) == -1


def check_conditional_rules(lib):
    i, d = ct.c_int, ct.c_double
    general = lib.vv_lal_kitab_drishti
    general.argtypes = [i, ct.POINTER(d)]
    specific = lib.vv_lal_kitab_graha_drishti
    specific.argtypes = [i, i, ct.POINTER(d)]
    for graha in (*range(7), 101, 102):
        for house in range(1, 13):
            ordinary, detailed = (d * 3)(), (d * 4)()
            assert general(house, ordinary) == 0
            assert specific(graha, house, detailed) == 0
            assert list(detailed[:3]) == list(ordinary)
            assert detailed[3] == {(2, 12): 6, (6, 6): 2}.get((graha, house), 0)
    sentinel = (d * 4)(42, 42, 42, 42)
    assert specific(7, 1, sentinel) == -1
    assert specific(2, 0, sentinel) == -1
    assert tuple(sentinel) == (42,) * 4
    assert specific(2, 12, None) == -1

    confirmed = lib.vv_lal_kitab_rin_confirmed
    confirmed.argtypes = [i, i, ct.POINTER(i)]
    afflicted = (5, 0, 1, 3, 4, 2, 6, 7, 8)
    out = i()
    for placement in range(512):
        for r, graha in enumerate(afflicted):
            assert confirmed(placement, 1 << graha, ct.byref(out)) == 0
            assert out.value == (placement & (1 << r))
        assert confirmed(placement, 511, ct.byref(out)) == 0
        assert out.value == placement
    assert confirmed(511, 0, ct.byref(out)) == 0 and out.value == 0
    out.value = 42
    for placement, manda in ((-1, 0), (512, 0), (0, -1), (0, 512)):
        assert confirmed(placement, manda, ct.byref(out)) == -1
        assert out.value == 42
    assert confirmed(1, 1 << 5, None) == -1


def check_rules(lib):
    d, i, p = ct.c_double, ct.c_int, ct.POINTER
    lib.vv_lal_kitab_relation.argtypes = [i, i, p(i)]
    lib.vv_lal_kitab_house_info.argtypes = [i, p(d)]
    lib.vv_lal_kitab_drishti.argtypes = [i, p(d)]
    lib.vv_lal_kitab_analysis.argtypes = [i] * 9 + [p(d)]
    lib.vv_lal_kitab_dhokha.argtypes = [i] * 10 + [p(d)]
    lib.vv_lal_kitab_minor_house.argtypes = [i, p(i)]

    value = i()
    for a in range(9):
        for b in range(9):
            assert lib.vv_lal_kitab_relation(BODY[a], BODY[b], ct.byref(value)) == 0
            assert value.value == (1 if b in FRIENDS[a] else -1 if b in ENEMIES[a] else 0)
    value.value = 42
    for bad in ((7, 0), (0, 103), (-1, 0)):
        assert lib.vv_lal_kitab_relation(*bad, ct.byref(value)) == -1 and value.value == 42

    out = (d * 5)()
    for k in range(1, 13):
        assert lib.vv_lal_kitab_house_info(k, out) == 0
        assert list(out) == [mask(t[k - 1]) for t in (LORD, EXALTED, DEBILITATED, PAKKA, AWAKENER)]
    # p. 52: a graha exalted in one house is debilitated in the seventh from it.
    for k in range(1, 13):
        if k not in (6, 12):
            assert EXALTED[k - 1] == DEBILITATED[(k + 5) % 12]
    out3 = (d * 3)()
    for k in range(1, 13):
        targets, pct = ASPECT.get(k, ([], 0))
        assert lib.vv_lal_kitab_drishti(k, out3) == 0
        assert list(out3) == (targets + [0, 0])[:2] + [pct]
    for bad in (0, 13):
        assert lib.vv_lal_kitab_house_info(bad, out) == -1
        assert lib.vv_lal_kitab_drishti(bad, out3) == -1

    six = (d * 6)()
    # Worked statements of the book.
    # p. 124: Jupiter 9 and Rahu 2 is a Pitri rin.
    chart = [1, 3, 4, 5, 6, 9, 10, 2, 8]
    assert lib.vv_lal_kitab_analysis(*chart, six) == 0 and int(six[2]) & 1
    # p. 226: Sun 4 and Saturn 7 make a half-blind chart; Sun-Saturn together in 10 a blind one.
    assert lib.vv_lal_kitab_analysis(4, 1, 2, 3, 5, 6, 7, 8, 2, six) == 0 and int(six[3]) & 2
    assert lib.vv_lal_kitab_analysis(10, 1, 2, 3, 5, 6, 10, 8, 2, six) == 0 and int(six[3]) & 1
    # p. 98: Venus 11 with house 3 empty sleeps; a graha in its pakka ghar never sleeps.
    assert lib.vv_lal_kitab_analysis(1, 2, 4, 11, 5, 6, 8, 9, 3, six) == 0 and not int(six[0]) & 8
    assert lib.vv_lal_kitab_analysis(1, 2, 4, 11, 5, 6, 8, 10, 4, six) == 0 and int(six[0]) & 8
    assert lib.vv_lal_kitab_analysis(1, 4, 7, 7, 3, 2, 10, 12, 6, six) == 0 and int(six[0]) == 0
    # p. 48: houses 1, 4, 7 and 10 empty make a minor chart.
    assert lib.vv_lal_kitab_analysis(2, 3, 5, 6, 8, 9, 11, 12, 6, six) == 0 and int(six[3]) & 4

    rng = random.Random(1952)
    for _ in range(20000):
        rahu = rng.randint(1, 12)
        chart = [rng.randint(1, 12) for _ in range(7)] + [rahu, (rahu + 5) % 12 + 1]
        assert lib.vv_lal_kitab_analysis(*chart, six) == 0
        assert list(six) == expected_analysis(chart), chart
        year = rng.randint(1, 120)
        one = (d * 1)()
        assert lib.vv_lal_kitab_dhokha(*chart, year, one) == 0
        assert one[0] == expected_dhokha(chart, year), (chart, year)

    # pp. 148-149: the two printed dhokha tables (Sun in 12 and in 11).
    one = (d * 1)()
    for chart, row in (
        ([12, 9, 1, 3, 4, 9, 5, 2, 8],
         [{MO}, {KE}, {MA}, {ME}, {SA}, {RA}, {KE}, {MO, JU}, {JU}, {VE}, {SU}, {SU}]),
        ([11, 9, 12, 3, 4, 9, 5, 2, 8],
         [{KE}, {MA}, {ME}, {SA}, {RA}, {KE}, {MO, JU}, {JU}, {VE}, {ME}, {SU}, {MO}]),
    ):
        for year in range(1, 121):
            assert lib.vv_lal_kitab_dhokha(*chart, year, one) == 0
            assert one[0] == mask(row[(year - 1) % 12])

    house = i()
    assert [lib.vv_lal_kitab_minor_house(y, ct.byref(house)) == 0 and house.value
            for y in range(1, 13)] == [7, 4, 9, 10, 11, 3, 2, 5, 6, 12, 1, 8]
    house.value = 42
    for bad in (0, 13):
        assert lib.vv_lal_kitab_minor_house(bad, ct.byref(house)) == -1 and house.value == 42
    sentinel = (d * 6)(*([42] * 6))
    for bad in ([0] + [1] * 8, [1] * 8 + [13]):
        assert lib.vv_lal_kitab_analysis(*bad, sentinel) == -1
        assert lib.vv_lal_kitab_dhokha(*bad, 1, sentinel) == -1
    assert lib.vv_lal_kitab_dhokha(*([1] * 9), 0, sentinel) == -1
    assert lib.vv_lal_kitab_dhokha(*([1] * 9), 121, sentinel) == -1
    assert list(sentinel) == [42] * 6


def main(library):
    lib = ct.CDLL(library)
    d, i, p = ct.c_double, ct.c_int, ct.POINTER
    lib.vv_lal_kitab_house.argtypes = [i, i, p(i)]
    args = [d, d, d, i, i, p(d)]
    lib.vv_lal_kitab_chart.argtypes = args
    lib.vv_chart_ex.argtypes = args

    def house(lagna, sign):
        out = i()
        assert lib.vv_lal_kitab_house(lagna, sign, ct.byref(out)) == 0
        return out.value

    # Vashisth and Goswami, Lal Kitab, Volume 1, Example C-II (Aquarius
    # rising). The example gives each graha’s numbered house; these are
    # the corresponding signs under the printed Aquarius mapping.
    # https://www.everand.com/book/616801664/Lal-Kitab
    signs = [6, 12, 5, 7, 5, 7, 1, 11, 5]
    assert [house(11, sign) for sign in signs] == [8, 2, 7, 9, 7, 9, 3, 1, 7]

    all_signs = list(range(1, 13))
    for lagna in all_signs:
        ordered = all_signs[lagna - 1:] + all_signs[:lagna - 1]
        assert [house(lagna, sign) for sign in ordered] == all_signs

    out = i(42)
    for lagna, sign in ((0, 1), (13, 1), (1, 0), (1, 13)):
        assert lib.vv_lal_kitab_house(lagna, sign, ct.byref(out)) == -1
        assert out.value == 42
    assert lib.vv_lal_kitab_house(1, 1, None) == -1

    rng = random.Random(5941)
    mode_choices = (1, 2, 3)  # Lahiri, Krishnamurti, Raman
    seen_lagnas = set()
    for n in range(144):
        jd = rng.uniform(2300000, 2650000)
        lat = rng.uniform(-80, 80)
        lon = rng.uniform(-180, 180)
        mode = mode_choices[n % len(mode_choices)]
        for node in (0, 1):
            raw, houses = (d * 17)(), (d * 9)()
            assert lib.vv_chart_ex(jd, lat, lon, mode, node, raw) == 0
            assert lib.vv_lal_kitab_chart(jd, lat, lon, mode, node, houses) == 0
            lagna = int(raw[0] // 30)
            seen_lagnas.add(lagna)
            ordered = all_signs[lagna:] + all_signs[:lagna]
            longitude = list(raw[1::2]) + [(raw[15] + 180) % 360]
            expected = [1 + ordered.index(1 + int(angle // 30)) for angle in longitude]
            assert list(houses) == expected
    assert len(seen_lagnas) == 12

    sentinel = (d * 9)(*([42] * 9))
    for inputs in (
        (float('nan'), 28.6, 77.2, 1, 0),
        (2451545, 91, 77.2, 1, 0),
        (2451545, 28.6, 181, 1, 0),
        (2451545, 28.6, 77.2, -1, 0),
        (2451545, 28.6, 77.2, 1, 2),
        (1000000, 28.6, 77.2, 1, 0),
    ):
        assert lib.vv_lal_kitab_chart(*inputs, sentinel) == -1
        assert list(sentinel) == [42] * 9
    assert lib.vv_lal_kitab_chart(2451545, 28.6, 77.2, 1, 0, None) == -1

    check_palm_and_property(lib)
    check_palm_effect_classes(lib)
    check_birth_and_upay(lib)
    check_upay_helpers(lib)
    check_effect_classes(lib)
    check_chart_upay(lib)
    check_ninth_house_upay(lib)
    check_cycle(lib)
    check_varshphal(lib)
    check_effect_houses(lib)
    check_children_effect_house(lib)
    check_subcharts(lib)
    check_conditional_rules(lib)
    check_sun_moon_reading(lib)
    check_sun_pair_flags(lib)
    check_mars_flags(lib)
    check_sun_saturn_state(lib)
    check_moon_pair_flags(lib)
    check_mars_context_flags(lib)
    check_reference_context(lib)
    check_wealth_references(lib)
    check_wealth_savings_pairs(lib)
    check_marriage_flags(lib)
    check_marriage_annual_flags(lib)
    check_marriage_table_flags(lib)
    check_dhokha_detail(lib)
    check_rajayoga(lib)
    check_planet_references(lib)
    check_saturn_eye_conditions(lib)
    check_phaladesh_pages(lib)
    check_pair_context(lib)
    check_pair_readings(lib)
    check_jupiter_pair_flags(lib)
    check_group_reading_pages(lib)
    check_group_match(lib)
    check_chart_index_parity(lib)
    check_large_group_readings(lib)
    check_group_context(lib)
    check_extra_triples(lib)
    check_triple_flags(lib)
    check_jupiter_first_flags(lib)
    check_jupiter_second_flags(lib)
    check_jupiter_fifth_sixth_flags(lib)
    check_jupiter_seventh_eighth_flags(lib)
    check_jupiter_ninth_twelfth_flags(lib)
    check_jupiter_fourth_flags(lib)
    check_jupiter_third_flags(lib)
    check_sun_house_flags(lib)
    check_moon_house_flags(lib)
    check_venus_house_flags(lib)
    check_mercury_house_flags(lib)
    check_saturn_house_flags(lib)
    check_rahu_house_flags(lib)
    check_ketu_house_flags(lib)
    check_mars_house_flags(lib)
    check_mars5_drishti_reference(lib)
    check_mars_assessed_house_flags(lib)
    check_sun_jupiter_reading(lib)
    check_rules(lib)

    print('Lal Kitab: published Aquarius example, all sign pairs, 144 natal charts with both node modes, 1952 rules and Varshphal subcharts')


if __name__ == '__main__':
    main(sys.argv[1])
