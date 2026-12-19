"""Check vv_star_position_epoch (catalogues at Gaia DR3's J2016.0) against
SOFA's apparent places (tests/gaia_cases.json, tools/generate_gaia_reference.py):
rigorous space motion with Doppler and light-time terms, parallax, light
deflection, aberration and precession, 1600-2600. Also the catalogue's
parallax and radial velocity. No network or third-party modules."""
import ctypes as ct
import json
import math
import os
import sys
from pathlib import Path

D = ct.c_double


class Position(ct.Structure):
    _fields_ = [('longitude', D), ('latitude', D), ('distance', D)]


def main(path):
    lib = ct.CDLL(path)
    lib.vv_load_data.argtypes = [ct.c_char_p]
    pack = os.environ.get('VISHWAMITRA_VEDH_DATA')
    if pack:
        assert lib.vv_load_data(pack.encode()) == 0
    lib.vv_set_delta_t.argtypes = [D]
    lib.vv_star_position_epoch.argtypes = [D] * 8 + [ct.POINTER(Position)]
    lib.vv_star_catalogue_motion.argtypes = [ct.c_int, D * 2]
    lib.vv_find_star.argtypes = [ct.c_char_p]
    cases = json.loads(Path(__file__).with_name('gaia_cases.json').read_text())
    p, worst = Position(), 0.0
    lib.vv_set_delta_t(0.0)
    try:
        for case in cases['cases']:
            assert lib.vv_star_position_epoch(case['tt'], *case['catalogue'], cases['epoch'],
                                              ct.byref(p)) == 0
            dlon = ((p.longitude - case['longitude'] + 180) % 360 - 180)
            dlon *= math.cos(math.radians(case['latitude']))
            miss = math.hypot(dlon, p.latitude - case['latitude']) * 3.6e6
            worst = max(worst, miss)
            assert miss < 0.5, (case['star'], case['tt'], miss)
    finally:
        lib.vv_set_delta_t(math.nan)
    assert lib.vv_star_position_epoch(2451545.0, 10, 10, 0, 0, 0, 0, math.nan, ct.byref(p)) == -1
    # The catalogue carries HYG's parallax and radial velocity.
    motion = (D * 2)()
    sirius = lib.vv_find_star(b'Sirius')
    assert lib.vv_star_catalogue_motion(sirius, motion) == 0
    assert abs(motion[0] - 379.2) < 1 and abs(motion[1] + 9.4) < 0.5, list(motion)
    assert lib.vv_star_catalogue_motion(-1, motion) == -1
    print(f'stars at epoch J2016.0 within {worst:.3f} mas of SOFA, 1600-2600')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
