"""Check the NEO functions (phase 10) against independent computations:

- vv_moid_elements: a dense brute-force grid polished by coordinate
  descent (written here, nothing shared with the engine) on random orbit
  pairs; exact cases (coplanar nested orbits, crossing orbits, identical
  orbits, a hyperbola crossing a circle); the bound MOID <= the bodies'
  actual distance for vv_moid.
- vv_close_approach_uncertainty: the 2029 Apophis encounter with a
  covariance, against finite differences of the engine's own close-approach
  search over perturbed orbits (a different route: whole re-integrations
  and new searches, not the linear map), and against its definitions.
No network or third-party modules."""
import ctypes as ct
import gzip
import json
import math
import os
import random
import struct
import sys
import tempfile
from pathlib import Path

D, I = ct.c_double, ct.c_int
AU_KM = 149597870.7
USER, EARTH = 60, 10
HELIO_XYZ_J2000 = 1 | 32 | 16 | 4


def conic_point(el, f):
    q, e, inc, node, peri = el
    i, o, w = map(math.radians, (inc, node, peri))
    co, so, ci, si, cw, sw = math.cos(o), math.sin(o), math.cos(i), math.sin(i), math.cos(w), math.sin(w)
    P = (co * cw - so * sw * ci, so * cw + co * sw * ci, sw * si)
    Q = (-co * sw - so * cw * ci, -so * sw + co * cw * ci, cw * si)
    r = q * (1 + e) / (1 + e * math.cos(f))
    c, s = r * math.cos(f), r * math.sin(f)
    return [c * P[k] + s * Q[k] for k in range(3)]


def brute_moid(a, b, n=240):
    fa = [2 * math.pi * k / n for k in range(n)]
    pa = [conic_point(a, f) for f in fa]
    pb = [conic_point(b, f) for f in fa]
    cells = []
    for i, x in enumerate(pa):
        for j, y in enumerate(pb):
            cells.append((math.dist(x, y), fa[i], fa[j]))
    cells.sort()
    best = math.inf
    for d, f1, f2 in cells[:12]:
        step = 2 * math.pi / n
        while step > 1e-13:
            moved = False
            for d1, d2 in ((step, 0), (-step, 0), (0, step), (0, -step)):
                g = math.dist(conic_point(a, f1 + d1), conic_point(b, f2 + d2))
                if g < d:
                    d, f1, f2, moved = g, f1 + d1, f2 + d2, True
            if not moved:
                step /= 2
        best = min(best, d)
    return best


def check_moid(lib):
    out = (D * 5)()
    E = lambda *v: list(v)
    moid = lambda a, b, o: lib.vv_moid_elements(*a, *b, o)
    random.seed(10)
    worst = 0.0
    for _ in range(25):
        a = [random.uniform(0.3, 2), random.uniform(0, 0.9), random.uniform(0, 180),
             random.uniform(0, 360), random.uniform(0, 360)]
        b = [random.uniform(0.3, 2), random.uniform(0, 0.9), random.uniform(0, 40),
             random.uniform(0, 360), random.uniform(0, 360)]
        assert moid(a, b, out) == 0
        want = brute_moid(a, b)
        worst = max(worst, abs(out[0] - want))
        # The reported anomalies give the reported distance.
        assert abs(math.dist(conic_point(a, math.radians(out[1])),
                             conic_point(b, math.radians(out[2]))) - out[0]) < 1e-12
        assert 1 <= out[3] <= 4 and (math.isnan(out[4]) or out[4] >= out[0])
    assert worst < 1e-11, worst
    # Coplanar nested orbits: the gap at the inner perihelion line.
    assert moid(E(1, 0, 0, 0, 0), E(1.2, 0.1, 0, 0, 0), out) == 0
    assert abs(out[0] - 0.2) < 1e-14, out[0]
    # Concentric circles, inclined: closest along the line of nodes.
    assert moid(E(1, 0, 0, 0, 0), E(1.5, 0, 30, 0, 0), out) == 0
    assert abs(out[0] - 0.5) < 1e-12, out[0]
    # Coplanar concentric circles: every pair of points along a ray is a minimum.
    assert moid(E(1, 0, 0, 0, 0), E(1.5, 0, 0, 0, 0), out) == 0
    assert abs(out[0] - 0.5) < 1e-14
    # Crossing orbits: a perihelion on the other orbit, inclined.
    assert moid(E(1, 0, 0, 0, 0), E(1, 0.6, 25, 40, 0), out) == 0
    assert out[0] < 1e-12, out[0]
    # Identical orbits.
    assert moid(E(0.9, 0.3, 10, 20, 30), E(0.9, 0.3, 10, 20, 30), out) == 0
    assert out[0] < 1e-12
    # A hyperbola (perihelion 0.5 AU, coplanar) crosses the unit circle;
    # inclined by 90 degrees about its perihelion line it misses it by
    # the circle's distance from its plane at r = 1.
    assert moid(E(1, 0, 0, 0, 0), E(0.5, 1.5, 0, 0, 0), out) == 0
    assert out[0] < 1e-12 and -180 <= out[2] <= 180
    assert moid(E(1, 0, 0, 0, 0), E(0.5, 1.5, 90, 0, 90), out) == 0
    want = brute_moid([1, 0, 0, 0, 0], [0.5, 1.5, 90, 0, 90])
    assert abs(out[0] - want) < 1e-11, (out[0], want)
    # Invalid elements.
    for bad in (E(-1, 0, 0, 0, 0), E(1, -0.1, 0, 0, 0), E(1, 0, 181, 0, 0),
                E(1, 0, math.nan, 0, 0)):
        assert moid(bad, E(1, 0, 0, 0, 0), out) != 0
    return worst


def check_uncertainty(lib, cases):
    e = cases['apophis']['elements']

    def set_orbit(slot, el):
        assert lib.vv_set_user_comet(slot, el['epoch'], el['q'], el['e'], el['i'], el['peri'],
                                     el['node'], el['tp'], 1) == 0
        assert lib.vv_set_nongrav_law(USER + slot, *e['nongrav'], *e['law']) == 0

    set_orbit(0, e)
    window = (2462230.5, 2462245.5)
    # MOID: never more than the actual distance at the same instant.
    moid, here, earth = (D * 5)(), (D * 6)(), (D * 6)()
    for t in (e['epoch'], 2461000.5, 2462240.4):
        assert lib.vv_moid(USER, EARTH, t, moid) == 0
        lib.vv_calc(t, USER, HELIO_XYZ_J2000, 0, here)
        lib.vv_calc(t, EARTH, HELIO_XYZ_J2000, 0, earth)
        assert moid[0] <= math.dist(here[:3], earth[:3]) + 1e-12, t
    assert lib.vv_moid(USER, 0, e['epoch'], moid) != 0   # Sun: not a planet orbit
    out = (D * 12)()
    lib.vv_clear_orbit_covariance(USER)
    assert lib.vv_close_approach_uncertainty(USER, EARTH, *window, out) != 0
    keys = ['e', 'q', 'tp', 'node', 'peri', 'i']
    sigma = [1e-8, 1e-8, 1e-6, 1e-6, 1e-6, 1e-7]
    for k, s in enumerate(sigma):
        assert lib.vv_set_orbit_covariance(USER, k, k, s * s) == 0
    assert lib.vv_close_approach_uncertainty(USER, EARTH, *window, out) == 0
    nominal = (D * 3)()
    lib.vv_next_close_approach(USER, EARTH, *window, nominal)
    # The same search; the integrator's cache of starting states moves it
    # by well under its 0.1 s bisection (measured 0.2 ms, 1.5 cm).
    assert abs(out[0] - nominal[0]) < 1e-6 and abs(out[1] - nominal[1]) < 0.1 / AU_KM
    # Finite differences of the whole search over perturbed orbits.
    var_t = var_d = var_plane = 0.0
    for key, s in zip(keys, sigma):
        ends = []
        for sign in (1, -1):
            el = dict(e)
            el[key] += sign * s
            set_orbit(1, el)
            ca = (D * 3)()
            assert lib.vv_next_close_approach(USER + 1, EARTH, *window, ca) == 0
            lib.vv_calc(ca[0], USER + 1, HELIO_XYZ_J2000, 0, here)
            lib.vv_calc(ca[0], EARTH, HELIO_XYZ_J2000, 0, earth)
            ends.append((ca[0], ca[1], [here[k] - earth[k] for k in range(3)]))
        var_t += ((ends[0][0] - ends[1][0]) / 2 * 86400) ** 2
        var_d += ((ends[0][1] - ends[1][1]) / 2) ** 2
        var_plane += sum(((ends[0][2][k] - ends[1][2][k]) / 2) ** 2 for k in range(3))
    lib.vv_clear_user_orbit(1)
    rel = lambda a, b: abs(a - b) / b
    assert rel(out[3], math.sqrt(var_t)) < 0.02, (out[3], math.sqrt(var_t))
    assert rel(out[4], math.sqrt(var_d)) < 0.02, (out[4], math.sqrt(var_d))
    assert rel(math.hypot(out[7], out[8]), math.sqrt(var_plane)) < 0.03
    # Definitions: the nominal point lies in the plane at the distance, the
    # correlation is a correlation, the 3-sigma ellipse brackets the
    # distance and its extremes are those of a sampled ellipse.
    assert abs(math.hypot(out[5], out[6]) - out[1]) < 1e-12 and -1 <= out[9] <= 1
    assert out[10] <= out[1] <= out[11]
    sx, sz, rho = out[7], out[8], out[9]
    cxx, czz, cxz = sx * sx, sz * sz, rho * sx * sz
    tr, det = cxx + czz, cxx * czz - cxz * cxz
    l1 = tr / 2 + math.sqrt(max(0, tr * tr / 4 - det))
    l2 = tr / 2 - math.sqrt(max(0, tr * tr / 4 - det))
    v1 = (l1 - czz, cxz) if cxz else ((1, 0) if cxx >= czz else (0, 1))
    n = math.hypot(*v1)
    v1 = (v1[0] / n, v1[1] / n)
    v2 = (-v1[1], v1[0])
    ds = [math.hypot(out[5] + 3 * (math.sqrt(l1) * math.cos(t) * v1[0] + math.sqrt(max(l2, 0)) * math.sin(t) * v2[0]),
                     out[6] + 3 * (math.sqrt(l1) * math.cos(t) * v1[1] + math.sqrt(max(l2, 0)) * math.sin(t) * v2[1]))
          for t in (2 * math.pi * k / 20000 for k in range(20000))]
    assert abs(min(ds) - out[10]) < 1e-12 and abs(max(ds) - out[11]) < 1e-12
    # The sigmas scale with the covariance.
    doubled = (D * 12)()
    for k, s in enumerate(sigma):
        lib.vv_set_orbit_covariance(USER, k, k, 4 * s * s)
    assert lib.vv_close_approach_uncertainty(USER, EARTH, *window, doubled) == 0
    for k in (3, 4, 7, 8):
        assert rel(doubled[k], 2 * out[k]) < 1e-3, (k, doubled[k] / out[k])
    lib.vv_clear_orbit_covariance(USER)
    lib.vv_clear_user_orbit(0)
    return out, math.sqrt(var_t)


def t_sigma(text):
    """CAD's 3-sigma time "d_hh:mm" or "hh:mm" in seconds; None for "< 00:01"."""
    text = text.strip()
    if text.startswith('<'):
        return None
    days = 0
    if '_' in text:
        days, text = text.split('_')
    hours, minutes = map(int, text.split(':'))
    return ((int(days) * 24 + hours) * 60 + minutes) * 60


def check_jpl(lib, cases):
    out = (D * 5)()
    worst_earth = worst_jupiter = 0.0
    for case in cases['moid']:
        e = case['elements']
        assert lib.vv_set_user_comet(0, e['epoch'], e['q'], e['e'], e['i'], e['peri'], e['node'],
                                     e['tp'], 0) == 0
        assert lib.vv_moid(USER, EARTH, e['epoch'], out) == 0
        worst_earth = max(worst_earth, abs(out[0] - case['moid_earth']))
        if case['moid_jupiter'] is not None:
            assert lib.vv_moid(USER, 5, e['epoch'], out) == 0
            worst_jupiter = max(worst_jupiter, abs(out[0] - case['moid_jupiter']))
    # JPL rounds to six figures; the rest is the data pack's Earth velocity
    # (up to 2e-7 AU/day from DE440: with Horizons' Earth state the same
    # MOIDs agree within 4e-7 AU).
    assert worst_earth < 2e-5 and worst_jupiter < 4e-5, (worst_earth, worst_jupiter)
    ca = (D * 12)()
    halfwidth = []
    for case in cases['approaches']:
        e = case['elements']
        assert lib.vv_set_user_comet(0, e['epoch'], e['q'], e['e'], e['i'], e['peri'], e['node'],
                                     e['tp'], 1) == 0
        assert lib.vv_set_nongrav_law(USER, *case['nongrav'], *case['law']) == 0
        for i in range(9):
            for j in range(9):
                assert lib.vv_set_orbit_covariance(USER, i, j, case['covariance'][i][j]) == 0
        assert lib.vv_close_approach_uncertainty(USER, EARTH, case['jd'] - 5, case['jd'] + 5,
                                                 ca) == 0, case['des']
        lib.vv_clear_orbit_covariance(USER)
        lib.vv_set_nongrav(USER, 0, 0, 0)
        # The nominal approach: within half a sigma, or the integrator's
        # model limits (no big asteroids without a pack, no Earth J2).
        dt, dd = (ca[0] - case['jd']) * 86400, (ca[1] - case['dist']) * AU_KM
        assert abs(dt) < max(15, 0.5 * ca[3]) and abs(dd) < max(60, 0.5 * ca[4] * AU_KM), \
            (case['des'], dt, dd)
        assert abs(ca[2] - case['v_rel']) < 0.003, case['des']
        ours, jpl = (ca[11] - ca[10]) / 2, (case['dist_max'] - case['dist_min']) / 2
        assert abs(ours / jpl - 1) < 0.02, (case['des'], ours * AU_KM, jpl * AU_KM)
        halfwidth.append(abs(ours / jpl - 1))
        want = t_sigma(case['t_sigma_f'])
        if want is None:
            assert 3 * ca[3] < 60, case['des']
        else:   # CAD rounds to the minute
            assert abs(3 * ca[3] - want) < max(60, 0.1 * want), (case['des'], 3 * ca[3], want)
    lib.vv_clear_user_orbit(0)
    return worst_earth, worst_jupiter, halfwidth


def check_earth_pack(lib, core_pack):
    # Use a known circular Earth state with a measurable residual term.
    # The epochs outside the extra pack must still use the existing core.
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
    import make_data_pack

    lib.vv_add_data.argtypes = [ct.c_char_p]
    epoch = 2451545.0
    radius = .75000000025
    speed = .01720209895 / math.sqrt(radius)
    out = (D * 5)()
    def distance(tt):
        assert lib.vv_moid(USER, EARTH, tt, out) == 0
        return out[0]

    assert lib.vv_set_user_comet(0, epoch, 1.0, 0, 0, 0, 0, epoch, 0) == 0
    before, after = distance(epoch), distance(epoch + 3)
    header = make_data_pack.HEADER.pack(epoch - 2, 4, 1, 2)
    with tempfile.TemporaryDirectory() as tmp:
        directory = Path(tmp)
        for axis, coefficients in zip('xyz', ((radius, 0), (0, 2 * speed), (0, 0))):
            coarse = [round(x * 1e9) for x in coefficients]
            residual = [round((x - c / 1e9) * 1e16) for x, c in zip(coefficients, coarse)]
            (directory / f'neo_earth_{axis}_coarse.gz').write_bytes(
                gzip.compress(header + struct.pack('<ii', *coarse)))
            (directory / f'neo_earth_{axis}_residual.gz').write_bytes(
                gzip.compress(header + struct.pack('<ii', *residual)))
        payload = directory / 'earth.vvd'
        payload.write_bytes(make_data_pack.build(directory))
        missing = directory / 'neo_earth_y_residual.gz'
        missing.unlink()
        incomplete = directory / 'incomplete.vvd'
        incomplete.write_bytes(make_data_pack.build(directory))
        assert lib.vv_add_data(os.fsencode(incomplete)) == -1
        assert distance(epoch) == before
        assert lib.vv_add_data(os.fsencode(payload)) == 0
        assert abs(distance(epoch) - (1 - radius)) < 1e-10
        assert distance(epoch + 3) == after
        assert lib.vv_load_data(os.fsencode(core_pack)) == 0
        assert distance(epoch) == before
    lib.vv_clear_user_orbit(0)


def main(path):
    lib = ct.CDLL(path)
    lib.vv_load_data.argtypes = [ct.c_char_p]
    pack = os.environ.get('VISHWAMITRA_VEDH_DATA')
    if pack:
        assert lib.vv_load_data(pack.encode()) == 0
    lib.vv_moid_elements.argtypes = [D] * 10 + [D * 5]
    lib.vv_moid.argtypes = [I, I, D, D * 5]
    lib.vv_close_approach_uncertainty.argtypes = [I, I, D, D, D * 12]
    lib.vv_next_close_approach.argtypes = [I, I, D, D, D * 3]
    lib.vv_set_user_comet.argtypes = [I] + [D] * 7 + [I]
    lib.vv_set_nongrav_law.argtypes = [I] + [D] * 8
    lib.vv_set_orbit_covariance.argtypes = [I, I, I, D]
    lib.vv_set_nongrav.argtypes = [I, D, D, D]
    lib.vv_calc.argtypes = [D, I, I, I, D * 6]
    worst = check_moid(lib)
    cases = json.loads(Path(__file__).with_name('nbody_cases.json').read_text())
    out, fd = check_uncertainty(lib, cases)
    jpl = json.loads(Path(__file__).with_name('neo_cases.json').read_text())
    earth, jupiter, widths = check_jpl(lib, jpl)
    if pack:
        check_earth_pack(lib, pack)
    print(f'MOID: 25 random pairs within {worst:.1e} AU of a polished brute force; '
          f'JPL Earth {earth:.1e} AU, Jupiter {jupiter:.1e} AU over {len(jpl["moid"])} bodies. '
          f'Apophis 2029: sigma t {out[3]:.3f} s (finite differences {fd:.3f} s). '
          f'CAD 3-sigma ranges: ' + ', '.join(f'{w * 100:.1f}%' for w in widths))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
