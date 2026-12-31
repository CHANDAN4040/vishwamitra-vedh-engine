"""Pack the checked-in coefficient channels (data/*.gz) into one data file
that the engine loads at run time (vv_load_data), or into a C source file
that embeds it (--c-source, for VV_EMBED_DATA builds).

Use --start-year and --end-year to keep complete coefficient records around
a smaller interval, and --manifest to describe the resulting pack.

Packs end with an integrity trailer (flag bit 0 of the header's reserved
word; "VVSUM001", u64 bytes covered, SHA-256 of those bytes), which the
engine checks with vv_data_verify. Earlier engines ignore it.
"""
import argparse
import gzip
import hashlib
import json
import math
import struct
from pathlib import Path


HEADER = struct.Struct('<ddII')
ENTRY = struct.Struct('<48sQQ')
TRAILER = struct.Struct('<8sQ32s')
MANIFEST_VERSION = 2
DE440_SHA256 = 'a4ce9bf9b3282becc9f4b2ac3cebe03a2ae7599981aabd7265fd8482fff7c4b5'


def year_jd(year):
    """January 1 at 0h in the proleptic Gregorian calendar (astronomical year)."""
    previous_year = year + 4799
    leap_days = previous_year // 4 - previous_year // 100 + previous_year // 400
    return 365 * previous_year + leap_days + 307 - 32045.5


def crop(blob, start_jd, end_jd):
    first, stride, count, terms = HEADER.unpack_from(blob)
    if first >= end_jd or first + stride * count <= start_jd:
        return None
    start = max(0, math.floor((start_jd - first) / stride))
    end = min(count, math.ceil((end_jd - first) / stride))
    record_size = terms * 4
    return (HEADER.pack(first + start * stride, stride, end - start, terms)
            + blob[HEADER.size + start * record_size:HEADER.size + end * record_size])


def seal(pack):
    """Flag the pack and append the SHA-256 of its contents."""
    pack = bytearray(pack)
    flags = struct.unpack_from('<I', pack, 12)[0]
    if flags & 1:
        raise ValueError('pack is already sealed')
    struct.pack_into('<I', pack, 12, flags | 1)
    pack += b'\0' * ((-len(pack)) % 8)
    return bytes(pack) + TRAILER.pack(b'VVSUM001', len(pack), hashlib.sha256(pack).digest())


def unseal(payload):
    """The pack without its trailer and the stored digest (None if unsealed).
    Raises ValueError for a flagged pack whose trailer is missing."""
    if not struct.unpack_from('<I', payload, 12)[0] & 1:
        return payload, None
    if len(payload) < 16 + TRAILER.size:
        raise ValueError('sealed pack without its trailer (truncated)')
    magic, covered, digest = TRAILER.unpack_from(payload, len(payload) - TRAILER.size)
    if magic != b'VVSUM001' or covered != len(payload) - TRAILER.size:
        raise ValueError('sealed pack without its trailer (truncated)')
    return payload[:covered], digest


def build(directory, window=None, sealed=True, lite=False):
    channels = []
    paths = list(directory.glob('*.gz'))
    precise = directory / 'precise'
    if not lite and precise.is_dir():
        names = {f'prec_{body}_{axis}{suffix}.gz'
                 for body in 'earth mercury venus mars jupiter saturn uranus neptune pluto moon'.split()
                 for axis in 'xyz' for suffix in ('', '_fine')}
        if {p.name for p in precise.glob('*.gz')} != names:
            raise ValueError('incomplete bundled DE440 precision channels')
        paths.extend(precise / name for name in names)
    if lite:
        paths = [p for p in paths if not p.name.startswith('prec_')]
    if len({p.name for p in paths}) != len(paths):
        raise ValueError('duplicate coefficient channels')
    for path in sorted(paths, key=lambda p: p.name):
        blob = gzip.decompress(path.read_bytes())
        if window is not None:
            blob = crop(blob, *window)
        if blob is not None:
            channels.append((path.stem, blob))
    if not channels:
        raise ValueError('no coefficient channels cover the requested interval')
    offset = 16 + 64 * len(channels)
    entries, blobs = [], []
    for name, blob in channels:
        if len(name.encode()) > 47:
            raise SystemExit(f'channel name too long: {name}')
        offset += (-offset) % 8
        entries.append(ENTRY.pack(name.encode(), offset, len(blob)))
        blobs.append((offset, blob))
        offset += len(blob)
    pack = bytearray(b'VVDATA01' + struct.pack('<II', len(channels), 0) + b''.join(entries))
    for start, blob in blobs:
        pack += b'\0' * (start - len(pack))
        pack += blob
    return seal(pack) if sealed else bytes(pack)


def source_hashes(paths):
    sources = []
    for path in map(Path, paths):
        digest = hashlib.sha256()
        with path.open('rb') as stream:
            for block in iter(lambda: stream.read(1024 * 1024), b''):
                digest.update(block)
        sources.append({'file': path.name, 'sha256': digest.hexdigest()})
    return sources


def manifest_path(output):
    return output.with_suffix(output.suffix + '.json')


def write_manifest(output, pack_format, sources, requested_years=None, coverage=None):
    payload = output.read_bytes()
    description = {
        'manifest_version': MANIFEST_VERSION, 'pack_format': pack_format,
        'file': output.name, 'bytes': len(payload),
        'sha256': hashlib.sha256(payload).hexdigest(), 'sources': sources,
        'licence': 'see THIRD-PARTY.md',
    }
    if requested_years is not None:
        description['requested_gregorian_years'] = {
            'start_inclusive': requested_years[0], 'end_exclusive': requested_years[1],
        }
    if pack_format == 'VVDATA01':
        body, digest = unseal(payload)
        description['integrity_trailer'] = (
            {'algorithm': 'sha256', 'bytes_covered': len(body), 'sha256': digest.hex()}
            if digest is not None else None)
        count = struct.unpack_from('<I', payload, 8)[0]
        channels = {}
        for i in range(count):
            name, offset, size = ENTRY.unpack_from(payload, 16 + ENTRY.size * i)
            start, stride, records, terms = HEADER.unpack_from(payload, offset)
            channels[name.rstrip(b'\0').decode()] = {
                'start_jd': start, 'end_jd_exclusive': start + records * stride,
                'record_days': stride, 'records': records, 'terms': terms,
                'sha256': hashlib.sha256(payload[offset:offset + size]).hexdigest(),
            }
        description['coefficient_channels'] = channels
    if coverage is not None:
        description.update(coverage)
    manifest_path(output).write_text(json.dumps(description, indent=2, allow_nan=False) + '\n',
                       encoding='utf-8')


def checked_in_sources(directory):
    if directory.resolve() != Path(__file__).resolve().parents[1] / 'data':
        return source_hashes(sorted(directory.glob('*.gz')))
    return [
        {'model': 'JPL DE440', 'file': 'de440.bsp', 'sha256': DE440_SHA256,
         'url': 'https://naif.jpl.nasa.gov/pub/naif/generic_kernels/spk/planets/de440.bsp'},
        {'model': 'JPL JUP365 and Horizons where fitted object channels are present',
         'provenance': 'THIRD-PARTY.md'},
    ]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--lite', action='store_true', help='omit high precision Cartesian channels')
    parser.add_argument('--c-source', action='store_true')
    parser.add_argument('--start-year', type=int, help='first included Gregorian year')
    parser.add_argument('--end-year', type=int, help='first excluded Gregorian year')
    parser.add_argument('--manifest', action='store_true', help='write a JSON sidecar for a binary pack')
    parser.add_argument('--no-trailer', action='store_true',
                        help='omit the integrity trailer (byte-identical to unsealed packs)')
    args = parser.parse_args()
    years = args.start_year, args.end_year
    window = None
    if years != (None, None):
        if None in years or years[1] <= years[0]:
            parser.error('give --start-year and a later --end-year')
        # Retain margin for light time, time zones and local event searches.
        window = year_jd(years[0]) - 2, year_jd(years[1]) + 2
    if args.c_source and args.manifest:
        parser.error('--manifest requires binary output')
    try:
        pack = build(args.directory, window, sealed=not args.no_trailer, lite=args.lite)
    except ValueError as error:
        parser.error(str(error))
    if not args.c_source:
        args.output.write_bytes(pack)
        if args.manifest:
            write_manifest(args.output, 'VVDATA01', checked_in_sources(args.directory),
                           years if window else None)
        return
    with args.output.open('w', encoding='ascii', newline='\n') as stream:
        stream.write('#include <stddef.h>\n')
        stream.write('const unsigned char vv_embedded_pack[] =\n')
        for i in range(0, len(pack), 32):
            line = ''.join(f'\\{byte:03o}' for byte in pack[i:i + 32])
            stream.write(f'"{line}"\n')
        stream.write(';\n')
        stream.write(f'const size_t vv_embedded_pack_size = {len(pack)};\n')


if __name__ == '__main__':
    main()
