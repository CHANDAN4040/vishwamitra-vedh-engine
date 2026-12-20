"""Check the minor-body integrator against JPL Horizons
(tests/nbody_cases.json, tools/generate_nbody_reference.py): 2P/Encke with
and without its non-gravitational forces over 2.2 years either side of the
epoch, 99942 Apophis with its Yarkovsky drift over 8 years, and the
Apophis-Earth encounter of 2029 April 13 found by vv_next_close_approach.
Then the covariance propagation: a pure time-of-perihelion variance on a
fixed conic must give sigma^2 (v, a)(v, a)^T, and the result scales with
the input. No network or third-party modules.

Limits are about 1.5 times what was measured. What remains comes from
models the engine leaves out: the big asteroids when no asteroid pack is
loaded, the optional Earth's oblateness term during the 2029 flyby, and the
comets’ delay term DT (zero for Encke)."""
import ctypes as ct
import json
import math
import os
import sys
from pathlib import Path

D, I = ct.c_double, ct.c_int
AU_KM = 149597870.7
USER = 60
HELIO_XYZ_J2000 = 1 | 32 | 16 | 4        # heliocentric, geometric, x y z, J2000 ecliptic
EARTH = 10


def setup(path):
    lib = ct.CDLL(path)
    lib.vv_load_data.argtypes = [ct.c_char_p]
    pack = os.environ.get('VISHWAMITRA_VEDH_DATA')
    if pack:
        assert lib.vv_load_data(pack.encode()) == 0
    lib.vv_set_delta_t.argtypes = [D]
    lib.vv_set_user_comet.argtypes = [I] + [D] * 7 + [I]
    lib.vv_set_nongrav.argtypes = [I, D, D, D]
    lib.vv_set_nongrav_lag.argtypes = [I, D]
    lib.vv_set_nongrav_law.argtypes = [I] + [D] * 8
    lib.vv_set_user_barycentric_state.argtypes = [I] + [D] * 7
    lib.vv_next_close_approach.argtypes = [I, I, D, D, D * 3]
    lib.vv_calc.argtypes = [D, I, I, I, D * 6]
    lib.vv_set_orbit_covariance.argtypes = [I, I, I, D]
    lib.vv_orbit_covariance_at.argtypes = [I, D, D * 21]
    lib.vv_orbit_covariance_monte_carlo.argtypes = [I, D, I, I, D * 27]
    lib.vv_close_approach_monte_carlo.argtypes = [I, I, D, D, I, I, D * 11]
    return lib


def worst_miss(lib, case, nongrav):
    e = case['elements']
    assert lib.vv_set_user_comet(0, e['epoch'], e['q'], e['e'], e['i'], e['peri'], e['node'],
                                 e['tp'], 1) == 0
    a = e['nongrav'] if nongrav else [0, 0, 0]
    assert lib.vv_set_nongrav_law(USER, *a, *e['law']) == 0
    out, worst = (D * 6)(), 0.0
    for t, x, y, z in case['helio_ecliptic_j2000']:
        assert lib.vv_calc(t, USER, HELIO_XYZ_J2000, 0, out) == 0
        worst = max(worst, math.dist(out[:3], (x, y, z)) * AU_KM)
    lib.vv_set_nongrav(USER, 0, 0, 0)
    return worst


def check_horizons(lib, cases):
    encke = worst_miss(lib, cases['encke'], True)
    encke_gravity = worst_miss(lib, cases['encke'], False)
    apophis = worst_miss(lib, cases['apophis'], True)
    apophis_gravity = worst_miss(lib, cases['apophis'], False)
    # The forces matter: Encke misses by ~200 km without them.
    assert encke < 16 and encke_gravity > 150, (encke, encke_gravity)
    assert apophis < 85 and apophis < apophis_gravity, (apophis, apophis_gravity)
    enc = cases['apophis_encounter']
    assert lib.vv_set_user_barycentric_state(1, enc['start_tdb'],
                                             *enc['barycentric_icrf_state']) == 0
    out = (D * 3)()
    assert lib.vv_next_close_approach(USER + 1, EARTH, enc['start_tdb'],
                                      enc['start_tdb'] + 15, out) == 0
    dt = (out[0] - enc['closest_tdb']) * 86400
    dd = (out[1] - enc['distance_au']) * AU_KM
    dv = out[2] - enc['speed_km_s']
    assert abs(dt) < 5 and abs(dd) < 10 and abs(dv) < 0.001, (dt, dd, dv)
    # J2 is optional. Toggling it changes the encounter and discards the
    # previous integration cache; disabling it recovers the original result.
    baseline = list(out)
    assert lib.vv_set_earth_j2(-1) == -1
    assert lib.vv_set_earth_j2(1) == 0
    try:
        assert lib.vv_next_close_approach(USER + 1, EARTH, enc['start_tdb'],
                                         enc['start_tdb'] + 15, out) == 0
        # The analytic target rate and finer root search resolve the
        # subsample effect instead of quantizing it to the old time bracket.
        assert 0.009 < (out[0] - baseline[0]) * 86400 < 0.019
        assert 0.05 < (baseline[1] - out[1]) * AU_KM < 0.16
    finally:
        assert lib.vv_set_earth_j2(0) == 0
    assert lib.vv_next_close_approach(USER + 1, EARTH, enc['start_tdb'],
                                     enc['start_tdb'] + 15, out) == 0
    assert list(out) == baseline
    # No approach in an interval where the distance only grows.
    assert lib.vv_next_close_approach(USER + 1, EARTH, enc['closest_tdb'] + 0.01,
                                      enc['closest_tdb'] + 1, out) == -2
    lib.vv_clear_user_orbit(1)
    return encke, encke_gravity, apophis, apophis_gravity, dt, dd


def upper(i, j):
    i, j = min(i, j), max(i, j)
    return i * 6 - i * (i - 1) // 2 + (j - i)


def check_covariance(lib):
    # Fixed conic (unperturbed): shifting tp shifts the orbit in time, so
    # d state / d tp = -(v, a) exactly.
    epoch, tt, sigma = 2460000.5, 2460300.5, 0.1
    assert lib.vv_set_user_comet(2, epoch, 0.9, 0.3, 12.0, 80.0, 40.0, epoch - 50, 0) == 0
    body = USER + 2
    assert lib.vv_set_orbit_covariance(body, 2, 2, sigma ** 2) == 0
    out, state = (D * 21)(), (D * 6)()
    assert lib.vv_orbit_covariance_at(body, tt, out) == 0
    assert lib.vv_calc(tt, body, HELIO_XYZ_J2000 | 2048, 0, state) == 0
    v = state[3:6]
    scale = sigma ** 2 * sum(x * x for x in v)
    for i in range(3):
        for j in range(3):
            want = sigma ** 2 * v[i] * v[j]
            # Both sides are numerical derivatives (vv_calc speed, the Jacobian).
            assert abs(out[upper(i, j)] - want) < 2e-5 * scale, (i, j, out[upper(i, j)], want)
    sampled, repeat = (D * 27)(), (D * 27)()
    assert lib.vv_orbit_covariance_monte_carlo(body, tt, 1024, 42, sampled) == 0
    assert lib.vv_orbit_covariance_monte_carlo(body, tt, 1024, 42, repeat) == 0
    assert list(sampled) == list(repeat)
    sampled_scale = sum(sampled[6 + upper(i, i)] for i in range(3))
    assert abs(sampled_scale / scale - 1) < 0.15

    # For a fixed conic, the close approach to the Sun occurs at perihelion.
    perihelion = epoch - 50
    encounters = (D * 11)()
    assert lib.vv_close_approach_monte_carlo(body, 0, perihelion - .5, perihelion + .5,
                                            128, 42, encounters) == 0
    assert encounters[:2] == [128, 128]
    assert encounters[2] < perihelion - .1 < encounters[3] < perihelion + .1 < encounters[4]
    assert all(abs(x - .9) < 1e-10 for x in encounters[5:8])
    assert lib.vv_close_approach_monte_carlo(body, 0, perihelion, perihelion + .5,
                                            128, 42, encounters) == 0
    assert 40 < encounters[0] < 88 and encounters[1] == 128
    assert lib.vv_close_approach_monte_carlo(body, 0, epoch, epoch + 1,
                                            128, 42, encounters) == 0
    assert encounters[:2] == [0, 128] and all(map(math.isnan, encounters[2:]))

    # Linear in the input; the symmetric entry set once fills both.
    assert lib.vv_set_orbit_covariance(body, 0, 1, 1e-10) == 0
    assert lib.vv_orbit_covariance_monte_carlo(body, tt, 2, 42, repeat) == -1
    lib.vv_orbit_covariance_at(body, tt, out)
    first = list(out)
    for row, col, value in ((2, 2, 4 * sigma ** 2), (0, 1, 4e-10)):
        lib.vv_set_orbit_covariance(body, row, col, value)
    lib.vv_orbit_covariance_at(body, tt, out)
    assert all(abs(b - 4 * a) <= 1e-9 * max(1e-20, abs(a)) + 1e-25 for a, b in zip(first, out))
    # Position variances are non-negative.
    assert all(out[upper(k, k)] >= 0 for k in range(6))
    lib.vv_clear_orbit_covariance(body)
    assert lib.vv_orbit_covariance_at(body, tt, out) == -1
    # Rows 6-8 are A1-A3, row 9 is DT.
    assert lib.vv_set_orbit_covariance(body, 10, 0, 1.0) == -1
    lib.vv_clear_orbit_covariance(body)
    lib.vv_clear_user_orbit(2)


def check_nongrav_lag(lib):
    epoch = 2460000.5
    assert lib.vv_set_user_comet(2, epoch, .8, .6, 12, 80, 40, epoch - 45, 1) == 0
    body = USER + 2
    assert lib.vv_set_nongrav_lag(body, 30) == -1
    assert lib.vv_set_nongrav(body, 0, 1e-7, 0) == 0
    state = (D * 6)()

    def offset(lag):
        assert lib.vv_set_nongrav_lag(body, lag) == 0
        assert lib.vv_calc(epoch + 45, body, HELIO_XYZ_J2000, 0, state) == 0
        return state[:3]

    base = offset(0)
    early, late = offset(-30), offset(30)
    assert math.dist(early, base) > 1e-6 and math.dist(late, base) > 1e-6
    assert math.dist(early, late) > max(math.dist(early, base), math.dist(late, base))
    assert lib.vv_set_orbit_covariance(body, 9, 9, 1) == 0
    covariance = (D * 21)()
    assert lib.vv_orbit_covariance_at(body, epoch + 45, covariance) == 0
    assert sum(covariance[upper(i, i)] for i in range(3)) > 0
    sampled = (D * 27)()
    assert lib.vv_orbit_covariance_monte_carlo(body, epoch + 45, 32, 42, sampled) == 0
    assert sum(sampled[6 + upper(i, i)] for i in range(3)) > 0
    encounters = (D * 11)()
    assert lib.vv_close_approach_monte_carlo(body, 0, epoch - 46, epoch - 44,
                                            16, 42, encounters) == 0
    assert encounters[:2] == [16, 16]
    assert abs(encounters[3] - (epoch - 45)) < .1
    assert abs(encounters[6] - .8) < .001
    lib.vv_clear_orbit_covariance(body)
    assert lib.vv_set_nongrav(body, 0, 0, 0) == 0
    assert lib.vv_set_nongrav(body, 0, 1e-7, 0) == 0
    assert lib.vv_calc(epoch + 45, body, HELIO_XYZ_J2000, 0, state) == 0
    assert state[:3] == base
    lib.vv_set_nongrav(body, 0, 0, 0)
    lib.vv_clear_user_orbit(2)


def main(path):
    lib = setup(path)
    lib.vv_set_delta_t(0.0)   # all dates TDB (TT within 2 ms)
    try:
        cases = json.loads(Path(__file__).with_name('nbody_cases.json').read_text())
        encke, encke_g, apophis, apophis_g, dt, dd = check_horizons(lib, cases)
        check_covariance(lib)
        check_nongrav_lag(lib)
    finally:
        lib.vv_set_delta_t(math.nan)
        lib.vv_clear_user_orbit(0)
    print(f'Encke {encke:.1f} km (gravity only {encke_g:.0f}); Apophis {apophis:.1f} km '
          f'(gravity only {apophis_g:.0f}) over 8 y; 2029 flyby {dt:+.1f} s, {dd:+.1f} km; '
          'covariance matches sigma^2 (v, a)(v, a)^T on a fixed conic')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
