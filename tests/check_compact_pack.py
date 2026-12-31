"""Verify the small DE440 pack through the public C library."""
import ctypes as ct
import gzip
import hashlib
import json
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from make_data_pack import year_jd

D = ct.c_double
I = ct.c_int
P = ct.POINTER


def main(library, full, source, *options):
    lib = ct.CDLL(library)
    lib.vv_load_data.argtypes = [ct.c_char_p]
    lib.vv_data_range.argtypes = [P(D), P(D)]
    lib.vv_calc.argtypes = [D, I, I, I, P(D)]
    lib.vv_set_delta_t.argtypes = [D]
    lib.vv_asteroid_position.argtypes = [D, I, P(D)]
    lib.vv_data_pack_info.argtypes = [I, P(D)]
    assert lib.vv_set_delta_t(0) == 0

    def load(path):
        assert lib.vv_load_data(os.fsencode(path)) == 0
        first, last = D(), D()
        assert lib.vv_data_range(ct.byref(first), ct.byref(last)) == 0
        return first.value, last.value

    def states(epochs):
        state = (D * 6)()
        result = []
        for jd in epochs:
            for body in range(10):
                assert lib.vv_calc(jd, body, 4096 | 16 | 32 | 2048, 0, state) == 0
                result.append(state[:])
        return result

    with tempfile.TemporaryDirectory() as directory:
        compact = Path(directory) / 'modern.vvd'
        tool = Path(source) / 'tools/make_data_pack.py'
        subprocess.run([sys.executable, str(tool), str(Path(source) / 'data'), str(compact),
                        '--start-year', '1950', '--end-year', '2101', '--manifest', *options], check=True)
        payload = compact.read_bytes()
        manifest = json.loads(compact.with_suffix('.vvd.json').read_text(encoding='utf-8'))
        assert len(payload) == manifest['bytes'] < Path(full).stat().st_size / 3
        assert manifest['sha256'] == hashlib.sha256(payload).hexdigest()
        assert manifest['requested_gregorian_years'] == {'start_inclusive': 1950, 'end_exclusive': 2101}
        assert 'moon' in manifest['coefficient_channels']

        epochs = [year_jd(1950) + .05, 2451545.0, year_jd(2101) - .05]
        load(full)
        expected = states(epochs)
        first, last = load(compact)
        assert first <= year_jd(1950) - 2 and last >= year_jd(2101) + 2
        moon = manifest['coefficient_channels']['moon']
        assert (moon['start_jd'], moon['end_jd_exclusive']) == (first, last)
        assert abs(moon['records'] * moon['record_days'] - (last - first)) < 1e-6 and moon['terms'] > 0
        assert manifest['manifest_version'] == 2
        trailer = manifest['integrity_trailer']
        assert trailer['bytes_covered'] == len(payload) - 48
        assert trailer['sha256'] == hashlib.sha256(payload[:-48]).hexdigest()
        info = (D * 6)()
        assert lib.vv_data_pack_count() == 1 and lib.vv_data_pack_info(0, info) == 0
        assert info[0] == len(payload) and info[4] == 1 and lib.vv_data_verify(0) == 0
        for actual, reference in zip(states(epochs), expected):
            assert math.dist(actual[:3], reference[:3]) < 2e-10
            assert math.dist(actual[3:], reference[3:]) < 2e-10
        assert lib.vv_calc(year_jd(1949), 0, 4096 | 16 | 32, 0, (D * 6)()) != 0
        assert lib.vv_calc(year_jd(2102), 0, 4096 | 16 | 32, 0, (D * 6)()) != 0
        asteroid = (D * 3)()
        assert lib.vv_asteroid_position(year_jd(2025), 0, asteroid) == 0
        assert all(map(math.isfinite, asteroid))
        print(f'Compact pack verified: {len(payload)} bytes, '
              f'{len(gzip.compress(payload, mtime=0))} compressed.')


if __name__ == '__main__':
    main(*sys.argv[1:])
