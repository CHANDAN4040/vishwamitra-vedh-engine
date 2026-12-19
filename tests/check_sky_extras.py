"""Check star parallax and space motion (tools/generate_star_reference.py),
mutual planetary occultations against the published list, meteor shower
peaks against the IMO 2026 calendar, and IERS Earth orientation tables.
No network or third-party modules."""
import ctypes as ct
import json
import math
import sys
from pathlib import Path

D, I, P, S = ct.c_double, ct.c_int, ct.POINTER, ct.c_char_p


class Position(ct.Structure):
    _fields_ = [('longitude', D), ('latitude', D), ('distance', D)]


def julday(lib, y, m, d, hour=0.0):
    jd = D()
    assert lib.vv_julday(y, m, d, hour, 1, ct.byref(jd)) == 0
    return jd.value


def check_stars(lib):
    cases = json.loads(Path(__file__).with_name('star_cases.json').read_text())
    lib.vv_set_delta_t(0.0)   # the reference dates are TT
    a, b = Position(), Position()
    worst = 0.0
    for case in cases:
        jd = case['jd']
        assert lib.vv_star_position_full(jd, *case['catalogue'], ct.byref(a)) == 0
        assert lib.vv_star_position(jd, case['ra'], case['dec'], 0, 0, ct.byref(b)) == 0
        dlon = ((a.longitude - b.longitude + 180) % 360 - 180) * math.cos(math.radians(a.latitude))
        worst = max(worst, math.hypot(dlon, a.latitude - b.latitude) * 3600)
    # SOFA's rigorous space motion and parallax (tools/generate_star_reference.py);
    # the Earth's position there is DE440's.
    assert worst < 0.001, worst
    # Distance: Proxima at about 1.30 pc; no parallax gives no distance.
    proxima = cases[0]['catalogue']
    lib.vv_star_position_full(cases[0]['jd'], *proxima, ct.byref(a))
    assert abs(a.distance / 206264.806 - 1.302) < 0.01
    lib.vv_set_delta_t(math.nan)
    lib.vv_star_position_full(cases[0]['jd'], *proxima[:4], 0, 0, ct.byref(a))
    assert a.distance == 0
    return worst


# Published mutual occultations and transits (Wikipedia, "Planetary transits
# and occultations", after Albers 1979 and Project Pluto).
MUTUAL = [((1737, 5, 28), 3, 2), ((1808, 12, 9), 2, 6), ((1818, 1, 3), 3, 5),
          ((2065, 11, 22), 3, 5), ((2067, 7, 15), 2, 8), ((2079, 8, 11), 2, 4),
          ((2088, 10, 27), 2, 5), ((2094, 4, 7), 2, 5), ((2104, 8, 21), 3, 8),
          ((2123, 9, 14), 3, 5), ((2126, 7, 29), 2, 4), ((2133, 12, 3), 3, 2)]


def check_mutual(lib):
    out = (D * 6)()
    for (y, m, d), a, b in MUTUAL:
        day = julday(lib, y, m, d)
        assert lib.vv_next_planet_occultation(a, b, day - 30, day + 30, out) == 0, (y, m, d)
        assert day - 0.6 <= out[1] <= day + 1.6, (y, m, d, out[1] - day)
        assert out[4] in (a, b) and out[5] in (1, 2)
        if out[5] == 1:
            assert out[0] < out[1] < out[2]
    # 22 November 2065, about 12:43 UT: Venus in front of Jupiter.
    lib.vv_next_planet_occultation(3, 5, julday(lib, 2065, 11, 1), julday(lib, 2065, 12, 1), out)
    assert abs(out[1] - julday(lib, 2065, 11, 22, 12 + 43 / 60)) < 5 / 1440 and out[4] == 3
    assert out[5] == 1
    # 15 July 2067, 11:56 UT: Mercury occults Neptune.
    lib.vv_next_planet_occultation(2, 8, julday(lib, 2067, 7, 1), julday(lib, 2067, 8, 1), out)
    assert abs(out[1] - julday(lib, 2067, 7, 15, 11 + 56 / 60)) < 6 / 1440
    # None between 1819 and 2064.
    assert lib.vv_next_planet_occultation(3, 5, julday(lib, 1819, 1, 1),
                                          julday(lib, 1900, 1, 1), out) == -2


# IMO Meteor Shower Calendar 2026: maximum times (UT).
IMO_2026 = {'QUA': (1, 3, 21.0), 'LYR': (4, 22, 19 + 40 / 60), 'PER': (8, 13, 3.0),
            'LEO': (11, 17, 23 + 45 / 60), 'GEM': (12, 14, 14.0), 'URS': (12, 22, 22.0),
            'DRA': (10, 9, 1.0)}


def check_meteors(lib):
    assert lib.vv_meteor_shower_count() == 37
    assert lib.vv_find_meteor_shower(b'perseids') == lib.vv_find_meteor_shower(b'PER') >= 0
    assert lib.vv_find_meteor_shower(b'nothing') == -1
    peak, out, info = D(), (D * 5)(), (D * 9)()
    name = ct.c_char_p()
    start = julday(lib, 2026, 1, 1)
    for code, (m, d, hour) in IMO_2026.items():
        i = lib.vv_find_meteor_shower(code.encode())
        assert lib.vv_next_meteor_shower_peak(i, start, ct.byref(peak)) == 0
        # The IMO quotes the hour (Quadrantids "close to 21h"); Perseids
        # span 02-04 h.
        tolerance = 1.1 if code == 'PER' else 0.5
        assert abs(peak.value - julday(lib, 2026, m, d, hour)) * 24 < tolerance, (code, peak.value)
        assert lib.vv_meteor_radiant(i, peak.value, 28.6, 77.2, out) == 0
        assert out[2] == 1 and abs(out[4]) < 1e-5
        assert lib.vv_meteor_shower_info(i, info, ct.byref(name)) == 0 and name.value
        zhr = info[7]
        assert (out[3] == 0) if out[1] <= 0 else abs(out[3] - zhr * math.sin(math.radians(out[1]))) < 1e-9
    # Perseids are not active in March.
    i = lib.vv_find_meteor_shower(b'PER')
    lib.vv_meteor_radiant(i, julday(lib, 2026, 3, 1), 28.6, 77.2, out)
    assert out[2] == 0 and out[3] == 0


def finals_line(mjd, xp, yp, dut1, lod):
    """A finals2000A line with Bulletin A columns filled."""
    line = [' '] * 187
    def put(col, text):
        for k, c in enumerate(text):
            line[col + k] = c
    put(7, f'{mjd:8.2f}')
    put(16, 'I')
    put(18, f'{xp:9.6f}')
    put(37, f'{yp:9.6f}')
    put(57, 'I')
    put(58, f'{dut1:10.7f}')
    put(79, f'{lod:7.4f}')
    return ''.join(line).rstrip()


def check_eop(lib):
    jd = 2457419.5   # 2016-02-01 0h UTC
    before = D()
    lib.vv_delta_t(jd, ct.byref(before))
    # Three days of IERS Bulletin A (2016 February 1-3) and the leap second
    # at the end of 2016 (UT1-UTC steps from -0.41 to +0.59 s).
    text = '\n'.join([
        finals_line(57419, -0.003225, 0.299494, 0.0262864, 1.3154),
        finals_line(57420, -0.004706, 0.301252, 0.0249911, 1.2412),
        finals_line(57421, -0.005690, 0.302711, 0.0238039, 1.1674),
        finals_line(57753, 0.010000, 0.300000, -0.4080000, 1.0000),
        finals_line(57754, 0.011000, 0.301000, 0.5910000, 1.0000),
    ]).encode()
    assert lib.vv_load_eop_memory(text, len(text)) == 0
    out = (D * 4)()
    assert lib.vv_eop(jd, out) == 0
    assert [round(x, 7) for x in out] == [-0.003225, 0.299494, 0.0262864, 1.3154]
    lib.vv_eop(jd + 0.5, out)
    assert abs(out[2] - (0.0262864 + 0.0249911) / 2) < 1e-12
    # TT - UT1 = 32.184 + 36 - (UT1 - UTC) while the table covers the date.
    dt = D()
    lib.vv_delta_t(jd, ct.byref(dt))
    assert abs(dt.value - (32.184 + 36 - 0.0262864)) < 1e-9 and abs(dt.value - before.value) > 0.5
    # Across the leap second UT1 runs on smoothly: Delta T has no jump.
    lib.vv_delta_t(2457753.5 + 0.999, ct.byref(dt))
    late = dt.value
    lib.vv_delta_t(2457754.5, ct.byref(dt))
    assert abs(dt.value - late) < 0.01, (late, dt.value)
    lib.vv_eop(2457754.0, out)
    assert abs(out[2] - (-0.408 + 0.5 * (0.591 - 1 + 0.408))) < 1e-9
    assert lib.vv_eop(2457800.5, out) == -2
    lib.vv_unload_eop()
    lib.vv_delta_t(jd, ct.byref(dt))
    assert dt.value == before.value
    assert lib.vv_load_eop_memory(b'not a table', 11) != 0


def main(path):
    lib = ct.CDLL(path)
    lib.vv_julday.argtypes = [I, I, I, D, I, P(D)]
    lib.vv_star_position_full.argtypes = [D, D, D, D, D, D, D, P(Position)]
    lib.vv_star_position.argtypes = [D, D, D, D, D, P(Position)]
    lib.vv_set_delta_t.argtypes = [D]
    lib.vv_next_planet_occultation.argtypes = [I, I, D, D, P(D)]
    lib.vv_find_meteor_shower.argtypes = [S]
    lib.vv_next_meteor_shower_peak.argtypes = [I, D, P(D)]
    lib.vv_meteor_radiant.argtypes = [I, D, D, D, P(D)]
    lib.vv_meteor_shower_info.argtypes = [I, P(D), P(S)]
    lib.vv_load_eop_memory.argtypes = [S, ct.c_size_t]
    lib.vv_eop.argtypes = [D, P(D)]
    lib.vv_delta_t.argtypes = [D, P(D)]
    worst = check_stars(lib)
    check_mutual(lib)
    check_meteors(lib)
    check_eop(lib)
    print(f'stars within {worst * 1000:.1f} mas; 12 mutual occultations; IMO peaks; IERS EOP')


if __name__ == '__main__':
    main(sys.argv[1])
