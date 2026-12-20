"""Public functions the rest of the suite never called (found by the phase
01 coverage audit, docs/ADVANCED_SCIENTIFIC_CORE.md), each checked against
a published value, another engine function, or a physical invariant. No
network or third-party modules."""
import ctypes as ct
import math
import os
from pathlib import Path
import struct
import sys
import tempfile

D, I, P = ct.c_double, ct.c_int, ct.POINTER


class Position(ct.Structure):
    _fields_ = [('longitude', D), ('latitude', D), ('distance', D)]


def jd_of(lib, y, m, d, h=0.0):
    jd = D()
    assert lib.vv_julday(y, m, d, h, 1, ct.byref(jd)) == 0
    return jd.value


def date_of(lib, jd):
    y, m, d, h = I(), I(), I(), D()
    lib.vv_revjul(jd, 1, ct.byref(y), ct.byref(m), ct.byref(d), ct.byref(h))
    return y.value, m.value, d.value


def main(path):
    lib = ct.CDLL(path)
    lib.vv_load_data.argtypes = [ct.c_char_p]
    assert lib.vv_load_data(os.environ['VISHWAMITRA_VEDH_DATA'].encode()) == 0
    lib.vv_julday.argtypes = [I, I, I, D, I, P(D)]
    lib.vv_revjul.argtypes = [D, I, P(I), P(I), P(I), P(D)]
    lib.vv_version.restype = ct.c_char_p
    out, ev = (D * 12)(), D()

    # Version string agrees with the header's.
    header = (Path(__file__).resolve().parents[1] / 'include' / 'vishwamitra_vedh.h').read_text()
    assert f'#define VV_VERSION_STRING "{lib.vv_version().decode()}"' in header

    # Geocentric frames: the dedicated calls equal vv_calc with the flags.
    lib.vv_calc.argtypes = [D, I, I, I, D * 12]
    lib.vv_equatorial_j2000.argtypes = [D, I, D * 12]
    lib.vv_barycentric_position.argtypes = [D, I, P(Position)]
    pos, ref = Position(), (D * 12)()
    for body in (0, 1, 4, 5):
        assert lib.vv_equatorial_j2000(2451545.0 + 1000, body, out) == 0
        assert lib.vv_calc(2451545.0 + 1000, body, 4 | 8, 0, ref) == 0       # J2000 | EQUATORIAL
        assert max(abs(out[i] - ref[i]) for i in range(3)) < 1e-9, (body, list(out[:3]), list(ref[:3]))
    for body in (0, 4, 5):
        assert lib.vv_barycentric_position(2451545.0 + 1000, body, ct.byref(pos)) == 0
        assert lib.vv_calc(2451545.0 + 1000, body, 2 | 32, 0, ref) == 0     # BARYCENTRIC | TRUEPOS
        assert abs(math.remainder(pos.longitude - ref[0], 360)) < 1e-6 and abs(pos.distance - ref[2]) < 1e-8

    # Mars: perihelion 3 August 2020, aphelion 13 July 2021 (JPL); stations
    # retrograde 30 October 2022 and direct 12 January 2023.
    lib.vv_next_planet_apsis.argtypes = [I, I, D, D, D * 12]
    assert lib.vv_next_planet_apsis(4, 0, jd_of(lib, 2020, 1, 1), jd_of(lib, 2021, 12, 1), out) == 0
    assert abs(out[0] - jd_of(lib, 2020, 8, 3, 12)) < 1.5 and abs(out[1] - 1.3814) < 0.001, list(out[:2])
    assert lib.vv_next_planet_apsis(4, 1, jd_of(lib, 2020, 9, 1), jd_of(lib, 2022, 12, 1), out) == 0
    assert abs(out[0] - jd_of(lib, 2021, 7, 13, 12)) < 1.5 and abs(out[1] - 1.6660) < 0.001, list(out[:2])
    lib.vv_next_station.argtypes = [I, D, D, P(D), P(I)]
    kind, kind2 = I(), I()
    assert lib.vv_next_station(4, jd_of(lib, 2022, 9, 1), jd_of(lib, 2023, 6, 1), ct.byref(ev), ct.byref(kind)) == 0
    assert date_of(lib, ev.value) == (2022, 10, 30), date_of(lib, ev.value)
    first = ev.value
    assert lib.vv_next_station(4, first + 1, jd_of(lib, 2023, 6, 1), ct.byref(ev), ct.byref(kind2)) == 0
    assert date_of(lib, ev.value) == (2023, 1, 12) and kind.value != kind2.value

    # The Sun reaching -6 degrees (civil dawn), against the rise search with
    # the same horizon, geometric, centre of the disc.
    lib.vv_next_altitude.argtypes = [I, D, D, D, I, D, D, P(D)]
    lib.vv_rise_transit.argtypes = [D, D, D, I, I, D, I, P(D)]
    lib.vv_horizontal.argtypes = [D, D, D, I, I, D * 12]
    start = jd_of(lib, 2024, 3, 20)
    assert lib.vv_next_altitude(0, 28.6139, 77.209, -6.0, 1, start, start + 2, ct.byref(ev)) == 0
    altitude = (D * 12)()
    assert lib.vv_horizontal(ev.value, 28.6139, 77.209, 0, 0, altitude) == 0
    assert abs(altitude[1] + 6.0) < 0.01, altitude[1]
    rise = D()
    assert lib.vv_rise_transit(start, 28.6139, 77.209, 0, 0, -6.0, 3, ct.byref(rise)) == 0
    assert abs(rise.value - ev.value) * 1440 < 2, (rise.value - ev.value) * 1440

    # Stars: the catalogue, Sirius' constellation, transits a sidereal day
    # apart, its heliacal rising at Cairo (late July to mid August), and a
    # lunar occultation of Spica (occulted monthly in 2024-2025).
    lib.vv_star_catalogue_entry.argtypes = [I, D * 12, I * 2, P(ct.c_char_p)]
    lib.vv_find_star.argtypes = [ct.c_char_p]
    lib.vv_constellation.argtypes = [D, D, P(I)]
    lib.vv_constellation_name.restype = ct.c_char_p
    count = lib.vv_star_catalogue_count()
    assert count > 1000
    sirius, ids, name = lib.vv_find_star(b'Sirius'), (I * 2)(), ct.c_char_p()
    assert sirius == 0                                   # sorted by magnitude
    assert lib.vv_star_catalogue_entry(sirius, out, ids, ct.byref(name)) == 0
    assert name.value == b'Sirius' and ids[0] == 2491 and ids[1] == 32349 and out[4] < -1.4
    assert lib.vv_star_catalogue_entry(count, out, ids, ct.byref(name)) != 0
    ra, dec, pmra, pmdec, mag = out[0], out[1], out[2], out[3], out[4]
    index = I()
    assert lib.vv_constellation(ra, dec, ct.byref(index)) == 0
    assert lib.vv_constellation_name(index.value) == b'Canis Major'
    lib.vv_star_rise_transit.argtypes = [D, D, D, D, D, D, D, I, D, I, P(D)]
    t1, t2 = D(), D()
    assert lib.vv_star_rise_transit(start, 30.0, 31.2, ra, dec, pmra, pmdec, 2, 0.0, 0, ct.byref(t1)) == 0
    assert lib.vv_star_rise_transit(t1.value + 0.5, 30.0, 31.2, ra, dec, pmra, pmdec, 2, 0.0, 0, ct.byref(t2)) == 0
    assert abs(t2.value - t1.value - 0.99727) < 2e-4, t2.value - t1.value
    lib.vv_next_star_heliacal.argtypes = [D, D, D, D, D, D, D, D, D, I, P(D)]
    lib.vv_star_heliacal_event.argtypes = [D, D, D, D, D, D, D, D, D, D, D, D, I, P(D)]
    assert lib.vv_next_star_heliacal(ra, dec, pmra, pmdec, mag, 30.0, 31.2, jd_of(lib, 2024, 6, 1),
                                     jd_of(lib, 2024, 10, 1), 0, ct.byref(ev)) == 0
    y, m, d = date_of(lib, ev.value)
    assert (m, d) >= (7, 20) and (m, d) <= (8, 20), (y, m, d)
    same = D()
    assert lib.vv_star_heliacal_event(ra, dec, pmra, pmdec, mag, 30.0, 31.2, 0, 15, 40,
                                      jd_of(lib, 2024, 6, 1), jd_of(lib, 2024, 10, 1), 0,
                                      ct.byref(same)) == 0 and same.value == ev.value
    spica = lib.vv_find_star(b'Spica')
    assert lib.vv_star_catalogue_entry(spica, out, ids, ct.byref(name)) == 0
    lib.vv_next_star_occultation.argtypes = [D, D, D, D, D, D, D * 12]
    occ = (D * 12)()
    assert lib.vv_next_star_occultation(out[0], out[1], out[2], out[3], jd_of(lib, 2024, 6, 1),
                                        jd_of(lib, 2024, 9, 1), occ) == 0
    assert occ[1] < 1.6, occ[1]       # within the Moon's radius plus its horizontal parallax

    # Gravity (WGS-84 Somigliana): 9.7803 m/s^2 at the equator, 9.8322 at the
    # poles, minus about 3.09e-6 per metre of height.
    lib.vv_observer_gravity.argtypes = [D, D, P(D)]
    g = D()
    assert lib.vv_observer_gravity(0, 0, ct.byref(g)) == 0 and abs(g.value - 9.7803) < 1e-3
    assert lib.vv_observer_gravity(90, 0, ct.byref(g)) == 0 and abs(g.value - 9.8322) < 1e-3
    low = g.value
    assert lib.vv_observer_gravity(90, 1000, ct.byref(g)) == 0 and abs(low - g.value - 3.09e-3) < 2e-4

    # Delta T model per thread: SMH2016 differs from Espenak and Meeus in
    # 1700, applies to this thread only, and -1 clears it.
    lib.vv_delta_t.argtypes = [D, P(D)]
    lib.vv_set_thread_delta_t_model.argtypes = [I]
    em, smh = D(), D()
    jd1700 = jd_of(lib, 1700, 1, 1)
    lib.vv_delta_t(jd1700, ct.byref(em))
    try:
        assert lib.vv_set_thread_delta_t_model(1) == 0
        lib.vv_delta_t(jd1700, ct.byref(smh))
        assert abs(smh.value - em.value) > 0.5, (smh.value, em.value)
        assert lib.vv_set_thread_delta_t_model(7) != 0
    finally:
        assert lib.vv_set_thread_delta_t_model(-1) == 0
    lib.vv_delta_t(jd1700, ct.byref(smh))
    assert smh.value == em.value

    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        # IERS table from a file, and its span (MJD 57419-57420).
        line = ' ' * 7 + '57419.00 I -0.003225 0.000031  0.299494 0.000025  I 0.0262864 0.0000042  1.3154'
        (folder / 'finals.txt').write_text(line + '\n' + line.replace('57419.00', '57420.00') + '\n')
        lib.vv_load_eop.argtypes = [ct.c_char_p]
        lib.vv_eop_range.argtypes = [P(D), P(D)]
        a, b = D(), D()
        assert lib.vv_load_eop(os.fsencode(folder / 'finals.txt')) == 0
        try:
            assert lib.vv_eop_range(ct.byref(a), ct.byref(b)) == 0
            assert (a.value, b.value) == (2457419.5, 2457420.5)
        finally:
            lib.vv_unload_eop()
        assert lib.vv_eop_range(ct.byref(a), ct.byref(b)) != 0
        assert lib.vv_load_eop(os.fsencode(folder / 'missing.txt')) != 0

        # Asteroid element packs from files: load, add, count, elements.
        def record(number, name, q, e):
            return struct.pack('<IIff24s7d', number, 0, 3.34, 0.12, name.encode(), 2460600.5, q, e,
                               10.59, 73.3, 80.25, 2461000.5)
        pack = b'VVAST002' + struct.pack('<IIII', 2, 96, 1, 0) + record(1, 'Ceres', 2.55, 0.0789) \
            + record(0, 'Unnumbered', 1.2, 0.3)
        (folder / 'a.vva').write_bytes(pack)
        lib.vv_load_asteroids.argtypes = lib.vv_add_asteroids.argtypes = [ct.c_char_p]
        lib.vv_add_asteroids_memory.argtypes = [ct.c_void_p, ct.c_size_t]
        lib.vv_asteroid_info.argtypes = lib.vv_minor_info.argtypes = [I, D * 12]
        try:
            assert lib.vv_load_asteroids(os.fsencode(folder / 'a.vva')) == 0
            assert lib.vv_asteroid_count() == 2
            assert lib.vv_add_asteroids(os.fsencode(folder / 'a.vva')) == 0 and lib.vv_asteroid_count() == 4
            buffer = ct.create_string_buffer(pack, len(pack))
            assert lib.vv_add_asteroids_memory(buffer, len(pack)) == 0 and lib.vv_asteroid_count() == 6
            assert lib.vv_asteroid_info(1, out) == 0
            assert abs(out[1] - 2.55 / (1 - 0.0789)) < 1e-12 and out[2] == 0.0789   # a, e
            assert 0 <= out[6] < 360                                                  # mean anomaly
            assert lib.vv_minor_info(10001, out) == 0 and out[1] == 2.55 and out[6] == 2461000.5
            assert lib.vv_minor_info(100000001, out) == 0 and out[1] == 1.2          # unnumbered
            assert lib.vv_asteroid_info(2, out) != 0
            assert lib.vv_load_asteroids(os.fsencode(folder / 'missing.vva')) != 0
            assert lib.vv_asteroid_count() == 6                                       # kept on failure
        finally:
            lib.vv_unload_asteroids()

    # Moons of Mars to Neptune need their optional pack: refused without it.
    lib.vv_planet_moon_position.argtypes = [D, I, D * 12]
    assert lib.vv_planet_moon_position(2451545.0, 0, out) != 0
    # The pre-1.0 bd_ names (VV_BD_COMPAT, on by default): every function in
    # src/compat.c is exported and forwards to its vv_ counterpart.
    compat = (Path(__file__).resolve().parents[1] / 'src' / 'compat.c').read_text()
    import re
    names = re.findall(r'VV_EXPORT [^(]*?\b(bd_\w+)\(', compat)
    assert len(names) > 240
    for bd in names:
        getattr(lib, bd)                                   # exported
    lib.bd_chart.argtypes = lib.vv_chart.argtypes = [D, D, D, D * 17]
    a17, b17 = (D * 17)(), (D * 17)()
    assert lib.bd_chart(2451545.0, 28.6, 77.2, a17) == lib.vv_chart(2451545.0, 28.6, 77.2, b17) == 0
    assert list(a17) == list(b17)
    lib.bd_julday.argtypes = [I, I, I, D, I, P(D)]
    j = D()
    assert lib.bd_julday(2000, 1, 1, 12.0, 1, ct.byref(j)) == 0 and j.value == 2451545.0
    print(f'coverage gaps: 24 previously untested public functions checked; {len(names)} bd_ aliases exported')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
