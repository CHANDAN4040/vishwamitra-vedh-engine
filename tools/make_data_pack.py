"""Pack the checked-in coefficient channels (data/*.gz) into one data file
that the engine loads at run time (vv_load_data), or into a C source file
that embeds it (--c-source, for VV_EMBED_DATA builds).

Usage: make_data_pack.py DATA_DIRECTORY OUTPUT [--c-source]
"""
import argparse
import gzip
import struct
from pathlib import Path


def build(directory):
    channels = [(p.stem, gzip.decompress(p.read_bytes())) for p in sorted(directory.glob('*.gz'))]
    offset = 16 + 64 * len(channels)
    entries, blobs = [], []
    for name, blob in channels:
        if len(name.encode()) > 47:
            raise SystemExit(f'channel name too long: {name}')
        offset += (-offset) % 8
        entries.append(struct.pack('<48sQQ', name.encode(), offset, len(blob)))
        blobs.append((offset, blob))
        offset += len(blob)
    pack = bytearray(b'VVDATA01' + struct.pack('<II', len(channels), 0) + b''.join(entries))
    for start, blob in blobs:
        pack += b'\0' * (start - len(pack))
        pack += blob
    return bytes(pack)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--c-source', action='store_true')
    args = parser.parse_args()
    pack = build(args.directory)
    if not args.c_source:
        args.output.write_bytes(pack)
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
