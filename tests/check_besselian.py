"""Check vv_besselian_elements against NASA's published Besselian elements
(tests/besselian_cases.json: the total solar eclipses of 2017 August 21,
2024 April 8 and 2026 August 12), from t0 - 2 h to t0 + 2 h, with Delta T
set to the value NASA used. No network or third-party modules.

Limits are about 1.5 times what was measured. The largest, about 600 m in
x for 2024 and 2026, has not been traced; NASA's bulletins predate DE440,
so different lunar ephemerides are a likely cause."""
import ctypes as ct
import json
import math
import os
import sys
from pathlib import Path

D = ct.c_double
LIMITS = {'x': 1.5e-4, 'y': 4e-5, 'd': 2.5e-5, 'l1': 2.5e-5, 'l2': 8e-6, 'mu': 7e-5}
NAMES = ('x', 'y', 'd', 'l1', 'l2', 'mu')


def main(path):
    lib = ct.CDLL(path)
    lib.vv_load_data.argtypes = [ct.c_char_p]
    pack = os.environ.get('VISHWAMITRA_VEDH_DATA')
    if pack:
        assert lib.vv_load_data(pack.encode()) == 0
    lib.vv_set_delta_t.argtypes = [D]
    lib.vv_besselian_elements.argtypes = [D, D * 9]
    cases = json.loads(Path(__file__).with_name('besselian_cases.json').read_text())
    out, worst = (D * 9)(), dict.fromkeys(NAMES, 0.0)
    try:
        for case in cases['eclipses']:
            lib.vv_set_delta_t(case['delta_t'])
            for hours in (-2, -1, -0.5, 0, 0.5, 1, 2):
                assert lib.vv_besselian_elements(case['t0_tt'] + hours / 24, out) == 0
                for i, name in enumerate(NAMES):
                    a = case[name]
                    want = a[0] + a[1] * hours + a[2] * hours ** 2 + a[3] * hours ** 3
                    diff = out[i] - want
                    if name == 'mu':
                        diff = (diff + 180) % 360 - 180
                    worst[name] = max(worst[name], abs(diff))
                    assert abs(diff) < LIMITS[name], (case['date'], hours, name, diff)
                assert abs(out[6] - case['tan_f1']) < 3e-7 and abs(out[7] - case['tan_f2']) < 3e-7
                # The UT of the instant is TT less Delta T.
                assert abs((case['t0_tt'] + hours / 24 - out[8]) * 86400 - case['delta_t']) < 1e-4
            # Total eclipses: the umbra's radius is negative near t0.
            lib.vv_besselian_elements(case['t0_tt'], out)
            assert out[4] < 0
    finally:
        lib.vv_set_delta_t(math.nan)
    assert lib.vv_besselian_elements(math.nan, out) == -1
    print('Besselian elements against NASA (3 eclipses, +-2 h):',
          ', '.join(f'{n} {worst[n]:.1e}' for n in NAMES))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'build/libvishwamitra_vedh.so')
