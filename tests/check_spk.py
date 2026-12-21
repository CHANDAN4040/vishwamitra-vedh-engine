"""Small deterministic DAF/SPK files for black-box state checks."""

import ctypes as ct
import os
import sys
from dataclasses import dataclass, replace
from pathlib import Path
from tempfile import TemporaryDirectory
from struct import pack, pack_into


@dataclass(frozen=True)
class Segment:
    target: int
    center: int
    first: float
    last: float
    kind: int
    words: tuple
    frame: int = 1


def write_kernel(path, segments, endian):
    """Build up to two summary records, followed by the segment arrays."""
    first_summary = 2
    summaries = [segments[i:i + 25] for i in range(0, len(segments), 25)]
    first_word = (1 + 2 * len(summaries)) * 128 + 1
    file_record = bytearray(1024)
    pack_into(endian + '8sii60siii8s', file_record, 0, b'DAF/SPK ', 2, 6,
              b'Analytical test ephemeris'.ljust(60), first_summary,
              first_summary + 2 * (len(summaries) - 1), 0,
              b'LTL-IEEE' if endian == '<' else b'BIG-IEEE')
    ftp = b'FTPSTR:\r:\n:\r\n:\r\0:\x81:\x10\xce:ENDFTP'
    file_record[699:699 + len(ftp)] = ftp
    records = []
    arrays = bytearray()
    address = first_word
    for i, group in enumerate(summaries):
        record, names = bytearray(1024), bytearray(b' ' * 1024)
        current = first_summary + 2 * i
        following = current + 2 if i + 1 < len(summaries) else 0
        previous = current - 2 if i else 0
        pack_into(endian + 'ddd', record, 0, following, previous, len(group))
        for slot, segment in enumerate(group):
            count = len(segment.words)
            pack_into(endian + 'ddiiiiii', record, 24 + 40 * slot,
                      segment.first, segment.last, segment.target, segment.center,
                      segment.frame, segment.kind, address, address + count - 1)
            names[40 * slot:40 * slot + 40] = f'Reference {segment.target}'.encode().ljust(40)
            arrays.extend(pack(endian + 'd' * count, *segment.words))
            address += count
        records += [record, names]
    pack_into(endian + 'i', file_record, 84, address)
    arrays.extend(b'\0' * (-len(arrays) % 1024))
    path.write_bytes(b''.join([file_record, *records, arrays]))


def chebyshev(target, center, first, width, coefficients, kind=2):
    midpoint = first + width / 2
    arrays = (midpoint, width / 2, *coefficients)
    return Segment(target, center, first, first + width, kind,
                   (*arrays, first, width, len(arrays), 1))


def fixture_segments():
    parent = chebyshev(1001, 0, 0, 100, [100, 10, 0, 200, 0, 5, 300, -1, 0])
    child = chebyshev(1002, 1001, 0, 100, [2, 3, 4, 5, 6, 7], kind=3)
    override = chebyshev(1001, 0, 20, 20, [1000, 2000, 3000])
    fillers = [chebyshev(3000 + i, 0, 0, 100, [0, 0, 0]) for i in range(23)]
    # A Type 21 record with constant acceleration and an epoch at the end
    # of the segment. The highest used difference order is one.
    ref = (100, 50, 0, 2, 3, 4, 5, 6, 7)
    diffs = (0.5, 0, -0.1, 0, 0, 0)
    line = (*ref, *diffs, 3, 1, 1, 1)
    mda = Segment(20000433, 1002, 0, 100, 21, (*line, 100, 2, 1))
    return [parent, child, *fillers, override, mda]


def check_multiple_kernels(lib, directory):
    D, I, P = ct.c_double, ct.c_int, ct.POINTER
    tail = [ct.c_size_t, I, I, D, P(D)]
    lib.vv_spk_state_files.argtypes = [P(ct.c_char_p), *tail]
    lib.vv_spk_state_buffers.argtypes = [P(ct.c_char_p), P(ct.c_size_t), *tail]
    planet, minor, invalid, cycle = [Path(directory, name + '.bsp')
                                    for name in ('planet', 'minor', 'invalid', 'cycle')]
    segments = fixture_segments()
    write_kernel(planet, [segments[0], segments[1]], '<')
    write_kernel(minor, [segments[-2], segments[-1]], '>')
    write_kernel(invalid, [replace(segments[-2], frame=2)], '<')
    write_kernel(cycle, [chebyshev(0, 20000433, 0, 100, [1, 2, 3])], '>')

    def compare(files, target, center, et, expected_status, expected=None):
        paths = [os.fsencode(path) for path in files]
        data = [path.read_bytes() for path in files]
        count = len(files)
        cases = [
            (lib.vv_spk_state_files, ((ct.c_char_p * count)(*paths),)),
            (lib.vv_spk_state_buffers, ((ct.c_char_p * count)(*data),
                                        (ct.c_size_t * count)(*map(len, data)))),
        ]
        for fn, args in cases:
            state = (D * 6)(*([42] * 6))
            assert fn(*args, count, target, center, et, state) == expected_status
            values = expected if expected_status == 0 else [42] * 6
            assert all(abs(a - b) < 1e-11 for a, b in zip(state, values)), list(state)

    compare([planet, minor], 20000433, 0, 30, 0, [2019, 1412, 2520, -27, 18, 14])
    compare([planet, minor], 0, 20000433, 30, 0, [-2019, -1412, -2520, 27, -18, -14])
    compare([planet, minor], 20000433, 0, 100, 0, [114, 212, 309, 8.2, 11.4, 13.98])
    compare([minor, planet], 1001, 0, 30, 0, [96, 196.6, 300.4, 0.2, -0.16, -0.02])
    compare([planet, minor], 1001, 0, 20, 0, [1000, 2000, 3000, 0, 0, 0])
    compare([planet, minor], 1001, 0, 40, 0, [1000, 2000, 3000, 0, 0, 0])
    compare([minor], 20000433, 0, 30, -2)
    compare([planet, minor], 20000433, 0, 101, -2)
    compare([planet, minor, invalid], 20000433, 0, 30, -1)
    compare([planet, minor, cycle], 20000433, -333, 30, -1)
    compare([], 1001, 0, 30, -1)
    invalid.write_bytes(b'not a DAF')
    compare([planet, invalid], 1001, 0, 30, -1)
    sentinel = (D * 6)(*([42] * 6))
    paths = (ct.c_char_p * 2)(os.fsencode(planet), os.fsencode(directory / 'absent.bsp'))
    assert lib.vv_spk_state_files(paths, 2, 1001, 0, 30, sentinel) == -1
    assert list(sentinel) == [42] * 6


def main(library):
    lib = ct.CDLL(library)
    D, I, P = ct.c_double, ct.c_int, ct.POINTER
    lib.vv_spk_state.argtypes = [ct.c_char_p, I, I, D, P(D)]
    lib.vv_spk_state_memory.argtypes = [ct.c_void_p, ct.c_size_t, I, I, D, P(D)]
    with TemporaryDirectory() as temp:
        file = Path(temp, 'test.bsp')
        for endian in ('<', '>'):
            write_kernel(file, fixture_segments(), endian)
            data = file.read_bytes()

            def compare(target, center, et, expected):
                for fn, args in ((lib.vv_spk_state, (os.fsencode(file),)),
                                 (lib.vv_spk_state_memory, (data, len(data)))):
                    state = (D * 6)()
                    assert fn(*args, target, center, et, state) == 0
                    assert all(abs(a - b) < 1e-11 for a, b in zip(state, expected)), list(state)

            compare(1001, 0, 0, [90, 205, 301, 0.2, -0.4, -0.02])
            compare(1001, 0, 100, [110, 205, 299, 0.2, 0.4, -0.02])
            compare(1002, 1001, 30, [2, 3, 4, 5, 6, 7])
            compare(1002, 0, 30, [1002, 2003, 3004, 5, 6, 7])
            compare(0, 1002, 30, [-1002, -2003, -3004, -5, -6, -7])
            compare(20000433, 0, 30, [2019, 1412, 2520, -27, 18, 14])
            compare(20000433, 20000433, 30, [0] * 6)

            sentinel = (D * 6)(*([42] * 6))
            assert lib.vv_spk_state_memory(data, len(data), 1002, -333, 30, sentinel) == -2
            assert lib.vv_spk_state_memory(data, len(data), 1002, 0, 101, sentinel) == -2
            assert lib.vv_spk_state_memory(data, len(data), 1002, 0, float('nan'), sentinel) == -1

            broken = bytearray(data)
            pack_into(endian + 'd', broken, 1024, 2)  # summary record points to itself
            bad_files = [data[:-1024], b'NOT/SPK!' + data[8:], bytes(broken)]
            broken = bytearray(data)
            pack_into(endian + 'I', broken, 1024 + 24 + 36, len(data))  # out-of-bounds segment
            bad_files.append(bytes(broken))
            broken = bytearray(data)
            broken[701] = 0  # damaged FTP marker
            bad_files.append(bytes(broken))
            for bad in bad_files:
                assert lib.vv_spk_state_memory(bad, len(bad), 1002, 0, 30, sentinel) == -1
            assert list(sentinel) == [42] * 6

        segments = fixture_segments()
        write_kernel(file, [*segments, replace(segments[0], frame=2)], '<')
        assert lib.vv_spk_state(os.fsencode(file), 1002, 0, 30, sentinel) == -1
        assert lib.vv_spk_state(os.fsencode(file), 1002, 1001, 30, sentinel) == 0
        assert list(sentinel) == [2, 3, 4, 5, 6, 7]
        assert lib.vv_spk_state(os.fsencode(file.with_name('absent.bsp')), 1002, 0, 30, sentinel) == -1

        check_multiple_kernels(lib, file.parent)

    print('DAF/SPK: endian variants, types 2/3/21, priority and multi-kernel state chains')


if __name__ == '__main__':
    main(sys.argv[1])
