"""Generate tests/panchang_cases.json (panchang limbs and their start and
end times) and tests/hindu_calendar_cases.json (Hindu days at sites and
every lunar month of 1950-2050) from pyswisseph 2.10 (Moshier, sidereal,
Lahiri for the calendar), found independently by bisection. Delta T is stored with each case so that the native check fixes
it to the reference value. Requires pyswisseph. Never run at app startup.
"""
import json
import random
from pathlib import Path

import swisseph as swe

ROOT = Path(__file__).resolve().parents[1]
FLAGS = swe.FLG_MOSEPH | swe.FLG_SIDEREAL
# Engine ayanamsa mode -> Swiss sidereal mode.
MODES = {1: swe.SIDM_LAHIRI, 2: swe.SIDM_KRISHNAMURTI, 3: swe.SIDM_RAMAN,
         4: swe.SIDM_FAGAN_BRADLEY}
WIDTH = [12, 360 / 27, 360 / 108, 360 / 27, 6, 30, 30]
RATE = [12.19, 13.18, 13.18, 14.17, 12.19, 13.18, 0.9856]


def longitudes(jd):
    sun = swe.calc_ut(jd, swe.SUN, FLAGS)[0][0]
    moon = swe.calc_ut(jd, swe.MOON, FLAGS)[0][0]
    return sun, moon


def angle(jd, limb):
    sun, moon = longitudes(jd)
    if limb in (0, 4):
        return (moon - sun) % 360
    if limb == 3:
        return (moon + sun) % 360
    if limb == 6:
        return sun
    return moon


def index(jd, limb):
    return int(angle(jd, limb) // WIDTH[limb]) % round(360 / WIDTH[limb])


def boundary(jd, limb, forward):
    """Bisect for the moment the limb's part changes, before or after jd."""
    i = index(jd, limb)
    step = WIDTH[limb] / RATE[limb] * 0.25
    far = jd
    while index(far, limb) == i:
        far += step if forward else -step
    near = jd
    for _ in range(60):
        mid = (near + far) / 2
        if index(mid, limb) == i:
            near = mid
        else:
            far = mid
    return (near + far) / 2


def karana(half):
    if half == 0:
        return 11
    if half >= 57:
        return 8 + half - 57
    return 1 + (half - 1) % 7


def main():
    rng = random.Random(20261215)
    cases = []
    for n in range(60):
        jd = swe.julday(rng.randint(1800, 2199), 1, 1, 0) + rng.uniform(0, 365)
        mode = rng.choice(sorted(MODES))
        swe.set_sid_mode(MODES[mode])
        sun, moon = longitudes(jd)
        elong = (moon - sun) % 360
        nak = 360 / 27
        case = {
            'jd': jd, 'mode': mode, 'delta_t': swe.deltat(jd) * 86400,
            'panchang': [int(elong // 12) + 1, int(moon // nak) + 1,
                         int(moon // (nak / 4)) % 4 + 1, int(((sun + moon) % 360) // nak) + 1,
                         karana(int(elong // 6)), sun, moon, elong],
            'spans': [],
        }
        for limb in range(7):
            i = index(jd, limb)
            number = karana(i) if limb == 4 else i + 1
            case['spans'].append([number, boundary(jd, limb, False), boundary(jd, limb, True)])
        cases.append(case)
    path = ROOT / 'tests' / 'panchang_cases.json'
    path.write_text(json.dumps(cases, indent=1) + '\n')
    print(f'{len(cases)} cases -> {path}')
    calendar(rng)


def new_moon_after(jd):
    """First moment after jd at which the elongation passes 0 (bisection)."""
    step, t = 1.0, jd
    while (angle(t + step, 0) >= angle(t, 0)):
        t += step
    low, high = t, t + step
    for _ in range(60):
        mid = (low + high) / 2
        if angle(mid, 0) >= angle(low, 0):
            low = mid
        else:
            high = mid
    return (low + high) / 2


def sun_rashi(jd):
    return int(longitudes(jd)[0] // 30) + 1


def calendar(rng):
    swe.set_sid_mode(swe.SIDM_LAHIRI)
    months = []
    start = new_moon_after(swe.julday(1949, 12, 1, 0))
    end_of_range = swe.julday(2051, 1, 1, 0)
    while start < end_of_range:
        end = new_moon_after(start + 25)
        r0, r1 = sun_rashi(start), sun_rashi(end)
        entered = (r1 - r0) % 12
        name = r0 % 12 + 1
        months.append({'start': start, 'end': end, 'name': name, 'adhik': int(entered == 0),
                       'kshaya': name % 12 + 1 if entered == 2 else 0,
                       'delta_t': swe.deltat(start) * 86400})
        start = end
    days = []
    for _ in range(60):
        jd = swe.julday(rng.randint(1900, 2100), 1, 1, 0) + rng.uniform(0, 365)
        lat, lon = rng.uniform(-50, 60), rng.uniform(-180, 180)
        geo = (lon, lat, 0)
        rise = swe.rise_trans(jd - 1.2, swe.SUN, swe.CALC_RISE, geo, flags=swe.FLG_MOSEPH)[1][0]
        while True:
            nxt = swe.rise_trans(rise + 0.01, swe.SUN, swe.CALC_RISE, geo,
                                 flags=swe.FLG_MOSEPH)[1][0]
            if nxt > jd:
                break
            rise = nxt
        sun, moon = longitudes(rise)
        weekday = int(swe.day_of_week(int(rise + 0.5 + lon / 360) - 0.5 + 1e-9))
        days.append({'jd': jd, 'lat': lat, 'lon': lon, 'sunrise': rise, 'next_sunrise': nxt,
                     'vara': (weekday + 1) % 7 + 1, 'tithi': int(((moon - sun) % 360) // 12) + 1,
                     'nakshatra': int(moon // (360 / 27)) + 1,
                     'delta_t': swe.deltat(jd) * 86400})
    path = ROOT / 'tests' / 'hindu_calendar_cases.json'
    path.write_text(json.dumps({'months': months, 'days': days}, indent=0) + '\n')
    print(f'{len(months)} months, {len(days)} days -> {path}')


if __name__ == '__main__':
    main()
