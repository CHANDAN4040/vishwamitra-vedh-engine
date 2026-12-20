"""Generate tests/satellite_frames_cases.json: satellite states in the
ITRS and GCRS and topocentric observations, computed independently of the
engine with python-sgp4 2.24 (TEME) and pyerfa 2.0.1.5 (time scales, GMST
1982, polar motion with s', IAU 2006/2000A CIO-based matrix, WGS-84),
for an Earth orientation table that each case carries (linear in time, so
that the engine's four-point Lagrange interpolation reproduces it).

Light time is iterated to convergence here; the Sun comes from ERFA's
epv00 (a few km), used only for the sunlit fraction and the Sun's altitude.
Requires sgp4, pyerfa and numpy. Never run at app startup.
"""
import json
import math
from pathlib import Path

import erfa
import numpy as np
from sgp4.api import WGS72, Satrec

ROOT = Path(__file__).resolve().parents[1]
AS2R = math.pi / 180 / 3600
C_KM_S = 299792.458
OMEGA = 7.292115146706979e-5
SITES = [(28.61, 77.21, 216.0), (-33.95, 18.47, 10.0), (64.84, -147.72, 136.0),
         (0.0, -78.5, 2850.0)]
# ISS (Wikipedia's example) and SGP4-VER cases: an eccentric low orbit,
# GPS-like, Molniya, geostationary, a decaying low orbit.
ISS = ("1 25544U 98067A   08264.51782528 -.00002182  00000-0 -11606-4 0  2927",
       "2 25544  51.6416 247.4627 0006703 130.5360 325.0288 15.72125391563537")
PICK = ['00005', '28129', '21897', '28626', '28057', '06251']


def eop_rows(mjd0):
    """Daily rows (MJD, x, y, UT1-UTC, LOD ms, dX, dY mas) linear in time."""
    rows = []
    for k in range(-4, 7):
        m = mjd0 + k
        rows.append([m, 0.05 + 0.0011 * k, 0.31 - 0.0007 * k, -0.2 - 0.0008 * k, 1.1, 0.12, -0.08])
    return rows


def linear(rows, mjd, col):
    m0 = rows[0][0]
    a, b = rows[0][col], rows[1][col] - rows[0][col]
    return a + b * (mjd - m0)


def orientation(jd, rows):
    d1, d2 = math.floor(jd), jd - math.floor(jd)
    mjd = jd - 2400000.5
    xp, yp, dut1 = (linear(rows, mjd, c) for c in (1, 2, 3))
    lod = linear(rows, mjd, 4) / 1000
    dx, dy = linear(rows, mjd, 5) / 1000, linear(rows, mjd, 6) / 1000
    tai = erfa.utctai(d1, d2)
    tt = erfa.taitt(*tai)
    ut1 = erfa.utcut1(d1, d2, dut1)
    g = erfa.gmst82(*ut1)
    w = erfa.pom00(xp * AS2R, yp * AS2R, erfa.sp00(*tt))
    x, y, s = erfa.xys06a(*tt)
    c2i = erfa.c2ixys(x + dx * AS2R, y + dy * AS2R, s)
    c2t = erfa.c2tcio(c2i, erfa.era00(*ut1), w)
    r3 = erfa.rz(g, np.eye(3))
    omega = OMEGA * (1 - lod / 86400)
    return {'tt': tt, 'w': w, 'r3': r3, 'c2t': c2t, 'omega': omega,
            'teme_to_gcrs': c2t.T @ w @ r3}


def engine_epoch(l1):
    """The TLE epoch as the engine holds it: one double, Jan 1 - 1 + day."""
    year = int(l1[18:20])
    year += 2000 if year < 57 else 1900
    jan1 = sum(erfa.cal2jd(year, 1, 1))
    return jan1 - 1 + float(l1[20:32])


def teme(sat, jd, tau=0.0):
    """TEME state at jd less tau seconds (kept apart from jd for precision)."""
    sat, epoch = sat
    # Minutes from the epoch as the engine forms them from one double.
    e, r, v = sat.sgp4_tsince((jd - epoch) * 1440 - tau / 60)
    assert e == 0, e
    return np.array(r), np.array(v)


def to_itrs(o, r, v):
    p = o['r3'] @ r
    q = o['r3'] @ v - np.cross([0, 0, o['omega']], p)
    return o['w'] @ p, o['w'] @ q


def enu(lat, lon, d):
    sl, cl = math.sin(math.radians(lat)), math.cos(math.radians(lat))
    so, co = math.sin(math.radians(lon)), math.cos(math.radians(lon))
    return np.array([-so * d[0] + co * d[1], -sl * co * d[0] - sl * so * d[1] + cl * d[2],
                     cl * co * d[0] + cl * so * d[1] + sl * d[2]])


def sun_gcrs(o):
    """Geocentric Sun (km) with light time, from epv00."""
    tt = o['tt']
    pvh, pvb = erfa.epv00(*tt)
    earth_b = pvb[0]
    tau = 0
    for _ in range(3):
        h, b = erfa.epv00(tt[0], tt[1] - tau / 86400)
        sun_b = b[0] - h[0]
        tau = np.linalg.norm(sun_b - earth_b) * 149597870.7 / C_KM_S
    return (sun_b - earth_b) * 149597870.7


def illumination(r, sun):
    rs, re = 696000.0, 6378.137
    d = sun - r
    a, b = math.asin(rs / np.linalg.norm(d)), math.asin(re / np.linalg.norm(r))
    c = math.acos(max(-1, min(1, -r @ d / (np.linalg.norm(r) * np.linalg.norm(d)))))
    if c >= a + b:
        return 1.0
    if c <= b - a:
        return 0.0
    if c <= a - b:
        return 1 - b * b / (a * a)
    x = (c * c + a * a - b * b) / (2 * c)
    y = math.sqrt(max(0, a * a - x * x))
    area = a * a * math.acos(x / a) + b * b * math.acos((c - x) / b) - c * y
    return 1 - area / (math.pi * a * a)


def observe(sat, jd, o, site, light_time):
    lat, lon, h = site
    obs = np.array(erfa.gd2gc(1, math.radians(lon), math.radians(lat), h)) / 1000
    obs_teme = o['r3'].T @ (o['w'].T @ obs)
    tau = 0.0
    for _ in range(6 if light_time else 1):
        r, v = teme(sat, jd, tau)
        tau = np.linalg.norm(r - obs_teme) / C_KM_S if light_time else 0.0
    if light_time:
        r, v = teme(sat, jd, tau)
    d = o['w'] @ (o['r3'] @ (r - obs_teme))
    e = enu(lat, lon, d)
    rng = np.linalg.norm(d)
    ri, vi = to_itrs(o, r, v)
    tg = o['teme_to_gcrs'] @ (r - obs_teme)
    sub = erfa.gc2gd(1, ri * 1000)
    sun = sun_gcrs(o)
    obs_g = o['teme_to_gcrs'] @ obs_teme
    sat_g = o['teme_to_gcrs'] @ r
    se = enu(lat, lon, o['c2t'] @ (sun - obs_g))
    ss, so = sun - sat_g, -tg
    phase = math.degrees(math.acos(ss @ so / (np.linalg.norm(ss) * np.linalg.norm(so))))
    return [math.degrees(math.atan2(e[0], e[1])) % 360, math.degrees(math.asin(e[2] / rng)),
            rng, float(d @ vi / rng), math.degrees(math.atan2(tg[1], tg[0])) % 360,
            math.degrees(math.asin(tg[2] / np.linalg.norm(tg))), math.degrees(sub[1]),
            math.degrees(sub[0]), sub[2] / 1000, illumination(sat_g, sun),
            math.degrees(math.asin(se[2] / np.linalg.norm(se))), phase]


def main():
    verification = json.loads((ROOT / 'tests' / 'satellite_cases.json').read_text())
    sets = [ISS] + [(c['line1'], c['line2']) for c in verification
                    if c['line1'][2:7] in PICK][:len(PICK)]
    cases = []
    for n, (l1, l2) in enumerate(sets):
        epoch = engine_epoch(l1)
        sat = (Satrec.twoline2rv(l1, l2, WGS72), epoch)
        rows = eop_rows(math.floor(epoch - 2400000.5) + 1)
        states = []
        for offset in (0.13, 0.71, 1.37):
            jd = epoch + offset
            o = orientation(jd, rows)
            r, v = teme(sat, jd)
            ri, vi = to_itrs(o, r, v)
            m = o['teme_to_gcrs']
            looks = [[observe(sat, jd, o, site, lt) for lt in (False, True)]
                     for site in SITES[n % 2::2]]
            states.append({'jd': jd, 'itrs': list(ri) + list(vi),
                           'gcrs': list(m @ r) + list(m @ v), 'sites': SITES[n % 2::2],
                           'look': looks})
        cases.append({'line1': l1, 'line2': l2, 'eop': rows, 'states': states})
    path = ROOT / 'tests' / 'satellite_frames_cases.json'
    path.write_text(json.dumps(cases, indent=None, default=float) + '\n')
    print(path, len(cases))


if __name__ == '__main__':
    main()
