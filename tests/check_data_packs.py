"""Data pack integrity: the SHA-256 trailer, truncation, corruption,
check policies, pack information, memory loads and tools/check_data_pack.py."""
import ctypes as ct
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import time

TOOLS = Path(__file__).resolve().parents[1] / 'tools'
sys.path.insert(0, str(TOOLS))
from make_data_pack import ENTRY, HEADER, seal, unseal  # noqa: E402

D = ct.c_double
OK, INVALID, NO_EVENT = 0, -1, -2
NONE, PRESENT, REQUIRED = 0, 1, 2


def synthetic(terms):
    """A one-channel 'moon' pack whose sealed body is 16 + 64 + 24 + 4 * terms
    bytes, padded to 8: exercises every SHA-256 tail length class."""
    blob = HEADER.pack(2451545.0, 1.0, 1, terms) + struct.pack(f'<{terms}i', *range(terms))
    return bytes(bytearray(b'VVDATA01' + struct.pack('<II', 1, 0)
                           + ENTRY.pack(b'moon', 16 + ENTRY.size, len(blob))) + blob)


def main(library, full):
    lib = ct.CDLL(library)
    lib.vv_load_data.argtypes = [ct.c_char_p]
    lib.vv_add_data.argtypes = [ct.c_char_p]
    lib.vv_load_data_memory.argtypes = [ct.c_void_p, ct.c_size_t]
    lib.vv_add_data_memory.argtypes = [ct.c_void_p, ct.c_size_t]
    lib.vv_data_pack_info.argtypes = [ct.c_int, ct.POINTER(D)]
    info = (D * 6)()

    def load(path):
        return lib.vv_load_data(os.fsencode(path))

    payload = Path(full).read_bytes()
    body, digest = unseal(payload)
    assert digest == hashlib.sha256(body).digest()

    # The built pack: sealed, memory-mapped (POSIX and Windows), verified.
    assert lib.vv_set_data_check(NONE) == OK
    assert load(full) == OK and lib.vv_data_pack_count() == 1
    assert lib.vv_data_pack_info(0, info) == OK
    assert info[0] == len(payload) and info[1] > 40 and info[4] == 1
    assert info[5] == (2 if os.name != 'wasi' else 1)
    assert info[2] < 2287200 and info[3] > 2688900
    start = time.perf_counter()
    assert lib.vv_data_verify(0) == OK
    seconds = time.perf_counter() - start
    assert lib.vv_data_verify(1) == INVALID and lib.vv_data_verify(-1) == INVALID
    assert lib.vv_data_pack_info(1, info) == INVALID
    assert lib.vv_set_data_check(3) == INVALID and lib.vv_set_data_check(-1) == INVALID

    # The C SHA-256 against hashlib at every tail length (multiples of 8).
    for terms in range(1, 40):
        pack = seal(synthetic(terms))
        buffer = ct.create_string_buffer(pack, len(pack))
        assert lib.vv_load_data_memory(buffer, len(pack)) == OK, terms
        assert lib.vv_data_verify(0) == OK, terms
        assert lib.vv_data_pack_info(0, info) == OK and info[5] == 0 and info[1] == 1

    # A subsecond gap still contains instants without coefficients.
    for gap in (0.0, 5e-7, 2e-6):
        buffers = []
        for j in range(2):
            raw = bytearray(synthetic(4))
            struct.pack_into('<d', raw, 16 + ENTRY.size, 2451545.0 + j * (1 + gap))
            pack = seal(bytes(raw))
            buffers.append(ct.create_string_buffer(pack))
            attach = lib.vv_add_data_memory if j else lib.vv_load_data_memory
            assert attach(buffers[-1], len(pack)) == OK
        lo, hi = D(), D()
        assert lib.vv_data_range(ct.byref(lo), ct.byref(hi)) == OK
        assert (lo.value, hi.value) == (2451545, 2451546 if gap else 2451547)
        lib.vv_unload_data()
    assert load(full) == OK

    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        plain = folder / 'plain.vvd'
        flags = struct.unpack_from('<I', body, 12)[0] & ~1
        plain.write_bytes(body[:12] + struct.pack('<I', flags) + body[16:])
        truncated = folder / 'truncated.vvd'
        truncated.write_bytes(payload[:-1])
        corrupt = folder / 'corrupt.vvd'
        damaged = bytearray(payload)
        damaged[len(payload) // 2] ^= 0x10
        corrupt.write_bytes(damaged)

        # Unsealed (older) packs still load; verify reports no trailer.
        assert load(plain) == OK and lib.vv_data_verify(0) == NO_EVENT
        assert lib.vv_data_pack_info(0, info) == OK and info[4] == 0
        # A truncated sealed pack is always refused, without reading it all.
        for mode in (NONE, PRESENT, REQUIRED):
            assert lib.vv_set_data_check(mode) == OK
            assert load(truncated) == INVALID
        # A flipped bit: loads unchecked, verify finds it; checked loads refuse it.
        assert lib.vv_set_data_check(NONE) == OK
        assert load(corrupt) == OK and lib.vv_data_verify(0) == INVALID
        assert lib.vv_set_data_check(PRESENT) == OK
        assert load(corrupt) == INVALID
        assert lib.vv_data_pack_count() == 1    # a refused load keeps the last pack
        assert load(plain) == OK                 # nothing to check: accepted
        assert lib.vv_set_data_check(REQUIRED) == OK
        assert load(plain) == INVALID and load(full) == OK
        assert lib.vv_add_data(os.fsencode(plain)) == INVALID
        assert lib.vv_add_data(os.fsencode(full)) == OK and lib.vv_data_pack_count() == 2
        assert lib.vv_data_verify(1) == OK
        assert lib.vv_set_data_check(NONE) == OK

        # The command-line checker agrees.
        def check(path):
            return subprocess.run([sys.executable, str(TOOLS / 'check_data_pack.py'), str(path)],
                                  capture_output=True, text=True)
        assert check(full).returncode == 0
        warned = check(plain)
        assert warned.returncode == 0 and 'no integrity trailer' in warned.stdout
        assert check(truncated).returncode == 1 and 'truncated' in check(truncated).stdout
        assert check(corrupt).returncode == 1 and 'corrupted' in check(corrupt).stdout
        subprocess.run([sys.executable, str(TOOLS / 'make_data_pack.py'),
                        str(TOOLS.parent / 'data'), str(folder / 'small.vvd'),
                        '--start-year', '2000', '--end-year', '2001', '--manifest'], check=True)
        assert check(folder / 'small.vvd').returncode == 0
        sidecar = folder / 'small.vvd.json'
        sidecar.write_text(sidecar.read_text().replace('"terms"', '"terms_"', 1)
                           .replace('"start_jd": ', '"start_jd": 1', 1))
        assert check(folder / 'small.vvd').returncode == 1

    assert load(full) == OK
    print(f'Data packs verified: SHA-256 of {len(payload)} bytes in {seconds * 1000:.0f} ms')


if __name__ == '__main__':
    main(*sys.argv[1:])
