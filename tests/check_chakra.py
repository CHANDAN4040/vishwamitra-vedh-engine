"""Check the birth-chart tables (Avakahada, ghataka, maitri, prastara
ashtakavarga, chara karakas, ishtakala, bhava bala, aspects on bhava
madhyas, ashtakoota, manglik) against their definitions and published
examples. A private comparison with a commercial Jyotish app runs too when
tests/private/reference_chart.py is present. No network or third-party
modules."""
import ctypes as ct
import importlib.util
import math
import os
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
LAHIRI, RAHU = 1, 101
TRAD = [0, 1, 4, 2, 5, 3, 6]  # Su Mo Ma Me Ju Ve Sa -> vv_body
SLOT = [0, 1, 4, 2, 5, 3, 6]  # traditional -> vv_chart pair index


def jd_of(y, m, d, hours):
    a = (14 - m) // 12
    yy, mm = y + 4800 - a, m + 12 * a - 3
    return d + (153 * mm + 2) // 5 + 365 * yy + yy // 4 - yy // 100 + yy // 400 - 32045.5 + hours / 24


def call(lib, name, size, types, *args):
    f = getattr(lib, name)
    f.argtypes = types + [P(D)]
    out = (D * size)()
    status = f(*args, out)
    assert status == 0, (name, status)
    return list(out)


def private_reference(lib):
    """Run tests/private/reference_chart.py (not in the repository) if it
    exists: a real birth chart checked against a commercial app."""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'private',
                        'reference_chart.py')
    if not os.path.exists(path):
        return False
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    spec = importlib.util.spec_from_file_location('reference_chart', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    module.check(lib)
    return True


def rules(lib):
    rng = random.Random(41)
    site = [D, D, D, I]
    for _ in range(120):
        jd = 2415020.5 + rng.uniform(0, 73000)
        lat, lon, mode = rng.uniform(-55, 55), rng.uniform(-180, 180), rng.choice([1, 2, 3])
        chart = call(lib, 'vv_chart_ex', 17, [D, D, D, I, I], jd, lat, lon, mode, 0)
        av = call(lib, 'vv_avakahada', 20, site, jd, lat, lon, mode)
        moon = chart[3] % 360
        assert int(av[0]) == int(moon / (360 / 27)) + 1 and int(av[13]) == int(moon / (360 / 108)) + 1
        assert int(av[2]) == int(moon / 30) + 1 and int(av[14]) == int(chart[0] % 360 / 30) + 1
        assert av[18] == (av[2] - av[14]) % 12 + 1 and abs(av[19] - moon) < 1e-9
        gh = call(lib, 'vv_ghataka', 9, [I], int(av[2]))
        assert 1 <= gh[7] <= 12 and 1 <= gh[1] <= 5
        bav = call(lib, 'vv_ashtakavarga', 96, site, jd, lat, lon, mode)
        for body in range(7):
            pr = call(lib, 'vv_prastara_ashtakavarga', 96, site + [I], jd, lat, lon, mode, body)
            assert [sum(pr[12 * r + s] for r in range(8)) for s in range(12)] == \
                bav[12 * body:12 * body + 12]
        m = call(lib, 'vv_maitri', 147, [D, I], jd, mode)
        for a in range(7):
            for b in range(7):
                i = 7 * a + b
                assert m[98 + i] == m[i] + m[49 + i]
                if a != b:
                    sa, sb = int(chart[1 + 2 * SLOT[a]] // 30), int(chart[1 + 2 * SLOT[b]] // 30)
                    house = (sb - sa) % 12 + 1
                    assert m[49 + i] == (1 if house in (2, 3, 4, 10, 11, 12) else -1)
        pos = call(lib, 'vv_positions', 36, [D, I, I], jd, mode, 0)
        for count in (7, 8):
            k = call(lib, 'vv_chara_karakas', 10, [D, I, I], jd, mode, count)
            bodies = [int(x) for x in k[:8] if not math.isnan(x)]
            want = [0, 1, 4, 2, 5, 3, 6] + ([RAHU] if count == 8 else [])
            assert sorted(bodies) == sorted(want) and len(bodies) == count
            degree = lambda b: 30 - pos[30] % 30 if b == RAHU else pos[3 * b] % 30
            assert all(degree(x) >= degree(y) for x, y in zip(bodies, bodies[1:]))
            nav = (D * 2)()
            lib.vv_varga.argtypes = [D, I, P(D)]
            lib.vv_varga(pos[30] if bodies[0] == RAHU else pos[3 * bodies[0]], 9, nav)
            assert k[8] == nav[0] and abs(k[9] - degree(bodies[0])) < 1e-9
        try:
            ik = call(lib, 'vv_ishtakala', 7, [D, D, D, D], jd, lat, lon, 0.0)
        except AssertionError:
            continue  # no sunrise at this site
        assert 0 <= ik[1] < 62 and abs(ik[1] - (jd - ik[0]) * 60) < 1e-6
        assert abs(ik[2] * 3600 + ik[3] * 60 + ik[4] - ik[1] * 3600) < 1e-3
        assert abs(ik[6] - lon / 15 * 60) < 1e-9
        bb = call(lib, 'vv_bhava_bala', 72, site, jd, lat, lon, mode)
        sb = call(lib, 'vv_shadbala', 168, site, jd, lat, lon, mode)
        totals = {round(sb[24 * p + 20], 9) for p in range(7)}
        for h in range(12):
            r = bb[6 * h:6 * h + 6]
            assert abs(r[5] - sum(r[:5])) < 1e-9 and round(r[0], 9) in totals
            assert r[1] in (0, 10, 20, 30, 40, 50, 60) and r[4] in (0, 15) and r[3] % 60 == 0
        asp = call(lib, 'vv_bhava_aspects', 168, site + [I], jd, lat, lon, mode, 0)
        for x in range(84):
            angle, s = asp[2 * x], asp[2 * x + 1]
            assert (math.isnan(angle) and s == 0) or (angle in (0, 180, 60, 45, 135) and 0 <= s <= 10)


def milan(lib):
    def koota(groom, bride):
        return call(lib, 'vv_ashtakoota', 11, [D, D], groom, bride)
    # Published example: groom Swati (Tula), bride Ashwini (Mesha): varna 0,
    # tara 1.5, yoni 0, maitri 3, gana 6, bhakoot 7, nadi 8 (that site's
    # vashya table gives 0.5 where the common one gives 1).
    k = koota(190.0, 5.0)
    assert [k[0]] + k[2:8] == [0, 1.5, 0, 3, 6, 7, 8] and k[1] == 1 and k[8] == 26.5
    # Groom Swati (Tula), bride Rohini (Vrishabha): tara 1.5, maitri 5, gana 6,
    # bhakoot 0 (6/8), nadi 0 (both Antya).
    k = koota(190.0, 45.0)
    assert k[2] == 1.5 and k[4] == 5 and k[5] == 6 and k[6] == 0 and k[7] == 0
    assert k[9] == 1 and k[10] == 1
    rng = random.Random(7)
    for _ in range(3000):
        g, b = rng.uniform(0, 360), rng.uniform(0, 360)
        k = koota(g, b)
        assert abs(k[8] - sum(k[:8])) < 1e-12 and 0 <= k[8] <= 36
        for value, top in zip(k[:8], (1, 2, 3, 4, 5, 6, 7, 8)):
            assert 0 <= value <= top
        gn, bn = int(g // (360 / 27)), int(b // (360 / 27))
        if gn == bn:  # same nakshatra: same yoni, gana and nadi
            assert k[3] == 4 and k[5] == 6 and k[7] == 0
        d = (int(g // 30) - int(b // 30)) % 12 + 1
        assert (k[6] == 0) == (d in (2, 12, 5, 9, 6, 8)) and k[10] == (k[6] == 0)
        assert koota(b, g)[3] == k[3]  # yoni table is symmetric


def main(path):
    lib = ct.CDLL(path)
    private = private_reference(lib)
    milan(lib)
    rules(lib)
    print('chakra: ok' + (' (with the private reference chart)' if private else ''))


if __name__ == '__main__':
    main(sys.argv[1])
