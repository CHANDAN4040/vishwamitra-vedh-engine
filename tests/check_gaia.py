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
import subprocess
import tempfile
from pathlib import Path

D = ct.c_double


class Position(ct.Structure):
    _fields_ = [('longitude', D), ('latitude', D), ('distance', D)]


def check_catalogue(lib):
    lib.vv_gaia_catalogue_row.argtypes = [ct.c_char_p, ct.c_char_p, D * 7]
    lib.vv_gaia_star_position.argtypes = [D, ct.c_char_p, ct.c_char_p, ct.POINTER(Position)]
    root = Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory() as directory:
        source = Path(directory) / "gaia.csv"
        pack = source.with_suffix(".vvg")
        source.write_text("source_id,ra,dec,pmra,pmdec,parallax,radial_velocity,phot_g_mean_mag\n"
                          "1234567898765432112,10,-20,3,4,5,,5.5\n"
                          "9137549265445216,120,30,,,,,6\n")
        subprocess.run([sys.executable, str(root / "tools" / "make_gaia_pack.py"), str(source), str(pack)],
                       check=True, capture_output=True)
        path, source_id = os.fsencode(pack), b"1234567898765432112"
        row = (D * 7)()
        assert lib.vv_gaia_catalogue_row(path, source_id, row) == 0
        assert list(row[:5]) == [10, -20, 3, 4, 5] and math.isnan(row[5]) and row[6] == 5.5
        actual, expected = Position(), Position()
        jd = 2461000.0
        assert lib.vv_gaia_star_position(jd, path, source_id, ct.byref(actual)) == 0
        assert lib.vv_star_position_epoch(jd, *row[:5], 0, 2457389, ct.byref(expected)) == 0
        assert bytes(actual) == bytes(expected)
        assert lib.vv_gaia_star_position(jd, path, b"9137549265445216", ct.byref(actual)) == -1
        assert lib.vv_gaia_catalogue_row(path, b"567", row) == -2
        assert lib.vv_gaia_catalogue_row(path, b"9223372036854775808", row) == -1
        pack.write_bytes(pack.read_bytes()[:-1])
        assert lib.vv_gaia_catalogue_row(path, source_id, row) == -1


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
    lib.vv_star_covariance_epoch.argtypes = [D] * 8 + [ct.POINTER(D), D * 3]
    covariance, projected = (D * 15)(), (D * 3)()
    covariance[0] = covariance[5] = 1
    args = (2457389., 45., 22., 0., 0., 25., 0., 2457389.)
    assert lib.vv_star_covariance_epoch(*args, covariance, projected) == 0
    assert all(abs(a - b) < .002 for a, b in zip(projected, (1, 0, 1)))
    covariance[1] = 0.5
    assert lib.vv_star_covariance_epoch(*args, covariance, projected) == 0
    assert abs(projected[0] + projected[2] - 2) < .002
    assert abs(projected[0] * projected[2] - projected[1] ** 2 - .75) < .002
    covariance[1] = 2
    assert lib.vv_star_covariance_epoch(*args, covariance, projected) == -1
    check_catalogue(lib)
    print(f'stars at epoch J2016.0 within {worst:.3f} mas of SOFA, 1600-2600')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
