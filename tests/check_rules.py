"""Check the configurable Jyotish rules of phase 11 against their
definitions written out independently: combustion (asta) with the Surya
Siddhanta orbs and custom ones, and graha drishti (BPHS ch. 26) with and
without partial aspects and node aspects. No network or third-party
modules."""
import ctypes as ct
import random
import sys

D, I = ct.c_double, ct.c_int
SLOT = {'Moon': 1, 'Mars': 4, 'Mercury': 2, 'Jupiter': 5, 'Venus': 3, 'Saturn': 6}
ORDER = ['Moon', 'Mars', 'Mercury', 'Jupiter', 'Venus', 'Saturn']
ORB = {'Moon': (12, 12), 'Mars': (17, 17), 'Mercury': (14, 12), 'Jupiter': (11, 11),
       'Venus': (10, 8), 'Saturn': (15, 15)}


def main(path):
    lib = ct.CDLL(path)
    lib.vv_chart_ex.argtypes = [D, D, D, I, I, D * 17]
    lib.vv_combustion.argtypes = [D, D * 18]
    lib.vv_combustion_orbs.argtypes = [D] * 10 + [D * 18]
    lib.vv_graha_drishti.argtypes = [D, D, D, I, I, D * 108]
    rng = random.Random(20122026)
    chart, out = (D * 17)(), (D * 18)()
    combust = retro_seen = 0
    for _ in range(400):
        jd = rng.uniform(2415020.5, 2488070.5)
        assert lib.vv_chart_ex(jd, 0, 0, 0, 0, chart) == 0
        assert lib.vv_combustion(jd, out) == 0
        custom = (D * 18)()
        assert lib.vv_combustion_orbs(jd, 12, 17, 8, 14, 12, 11, 10, 8, 15, custom) == 0
        for i, name in enumerate(ORDER):
            lon, speed = chart[1 + 2 * SLOT[name]], chart[2 + 2 * SLOT[name]]
            d = abs((lon - chart[1] + 180) % 360 - 180)
            orb = ORB[name][1] if speed < 0 else ORB[name][0]
            assert abs(out[3 * i] - d) < 1e-9 and out[3 * i + 1] == orb
            assert out[3 * i + 2] == (1 if d < orb else 0), (name, d, orb)
            combust += out[3 * i + 2] == 1
            retro_seen += speed < 0
            if name == 'Mars' and speed < 0:
                assert custom[3 * i + 1] == 8
    assert combust > 50 and retro_seen > 50
    for bad in ((-1,) + (10,) * 8, (10,) * 8 + (181,)):
        assert lib.vv_combustion_orbs(2451545.0, *bad, out) != 0

    drishti = (D * 108)()
    special = {2: (4, 8), 4: (5, 9), 6: (3, 10)}       # Mars, Jupiter, Saturn
    partial = {3: 0.25, 10: 0.25, 5: 0.5, 9: 0.5, 4: 0.75, 8: 0.75}
    slots = [0, 1, 4, 2, 5, 3, 6]   # traditional Su Mo Ma Me Ju Ve Sa -> chart order
    for _ in range(200):
        jd = rng.uniform(2415020.5, 2488070.5)
        lat, lon, mode = rng.uniform(-60, 60), rng.uniform(-180, 180), rng.choice([0, 1, 3])
        lib.vv_chart_ex(jd, lat, lon, mode, 0, chart)
        signs = [int(chart[1 + 2 * s] // 30) for s in slots]
        signs += [int(chart[15] // 30), int(((chart[15] + 180) % 360) // 30)]
        for flags in range(4):
            assert lib.vv_graha_drishti(jd, lat, lon, mode, flags, drishti) == 0
            for p in range(9):
                for s in range(12):
                    h = (s - signs[p]) % 12 + 1
                    if p < 7:
                        want = 1 if h == 7 or h in special.get(p, ()) else (
                            partial.get(h, 0) if flags & 1 else 0)
                    else:
                        want = 1 if flags & 2 and h in (5, 7, 9) else 0
                    assert drishti[12 * p + s] == want, (flags, p, s, h)
    assert lib.vv_graha_drishti(2451545.0, 0, 0, 1, 4, drishti) != 0
    print(f'Combustion: 400 dates, {combust} combust, {retro_seen} retrograde; '
          'graha drishti: 200 charts x 4 rule sets')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
