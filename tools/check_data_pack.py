#!/usr/bin/env python3
"""Check a data pack before shipping or loading it: structure, the
integrity trailer, and the JSON sidecar written by --manifest when one is
next to it (size, SHA-256 and each channel's span and digest).

    python3 tools/check_data_pack.py vishwamitra-vedh-de440.vvd [more.vvd ...]

Exits 1 with the reasons when any pack fails. Needs only the standard library.
"""
import hashlib
import json
import math
import struct
import sys
from pathlib import Path

from make_data_pack import ENTRY, HEADER, manifest_path, unseal


def problems(path):
    payload = path.read_bytes()
    if len(payload) < 16 or payload[:8] != b'VVDATA01':
        return ['not a VVDATA01 pack']
    try:
        body, digest = unseal(payload)
    except ValueError as error:
        return [str(error)]
    found = []
    if digest is None:
        found.append('no integrity trailer (warning)')
    elif hashlib.sha256(body).digest() != digest:
        found.append('SHA-256 differs from the trailer: the pack is corrupted')
    count = struct.unpack_from('<I', body, 8)[0]
    directory_end = 16 + ENTRY.size * count
    if not count or directory_end > len(body):
        return found + ['bad channel directory']
    channels = {}
    for i in range(count):
        name, offset, size = ENTRY.unpack_from(body, 16 + ENTRY.size * i)
        name = name.rstrip(b'\0').decode('ascii', 'replace')
        if offset < directory_end or offset + size > len(body) or size < HEADER.size:
            found.append(f'{name}: outside the pack')
            continue
        start, stride, records, terms = HEADER.unpack_from(body, offset)
        if not (math.isfinite(start) and stride > 0 and records and terms) \
                or records * terms * 4 > size - HEADER.size:
            found.append(f'{name}: bad coefficient header')
            continue
        channels[name] = start, start + records * stride, hashlib.sha256(
            payload[offset:offset + size]).hexdigest()
    sidecar = manifest_path(path)
    if sidecar.is_file():
        record = json.loads(sidecar.read_text(encoding='utf-8'))
        if record.get('bytes') != len(payload) or record.get('sha256') != hashlib.sha256(payload).hexdigest():
            found.append('manifest size or SHA-256 does not match the pack')
        for name, entry in record.get('coefficient_channels', {}).items():
            if name not in channels:
                found.append(f'manifest channel {name} not in the pack')
            elif (entry['start_jd'], entry['end_jd_exclusive']) != channels[name][:2] or \
                    entry.get('sha256', channels[name][2]) != channels[name][2]:
                found.append(f'manifest channel {name} does not match the pack')
    return found


def main(paths):
    failed = False
    for path in map(Path, paths):
        found = problems(path)
        errors = [p for p in found if not p.endswith('(warning)')]
        failed |= bool(errors)
        print(f"{path}: {'; '.join(found) if found else 'ok'}")
    return 1 if failed else 0


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1:]))
