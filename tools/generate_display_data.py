"""Prepare compressed Flutter assets from HYG v4.1 and Natural Earth land."""

import argparse
import csv
import gzip
import hashlib
import json
from pathlib import Path


def save(source, target, data):
    with source.open('rb') as stream:
        print(f'{source.name} SHA-256 {hashlib.file_digest(stream, "sha256").hexdigest()}')
    body = json.dumps(data, ensure_ascii=False, separators=(',', ':')).encode('utf-8')
    target.write_bytes(gzip.compress(body, compresslevel=9, mtime=0))


def star_data(source):
    result = []
    with source.open(encoding='utf-8', newline='') as stream:
        for row in csv.DictReader(stream):
            if row['id'] == '0' or not row['mag'] or float(row['mag']) > 6:
                continue
            result.append([int(row['id']), row['proper'] or ' '.join(row['bf'].split()),
                           round(float(row['ra']) * 15, 6), round(float(row['dec']), 6),
                           float(row['pmra'] or 0), float(row['pmdec'] or 0),
                           float(row['mag']), int(row['hr'] or 0), int(row['hip'] or 0)])
    return sorted(result, key=lambda star: (star[6], star[0]))


def land_data(source):
    polygons = []
    for feature in json.loads(source.read_text())['features']:
        geometry = feature['geometry']
        rings = [geometry['coordinates']] if geometry['type'] == 'Polygon' else geometry['coordinates']
        polygons.extend([[[round(x, 3), round(y, 3)] for x, y in ring] for ring in polygon]
                        for polygon in rings)
    return polygons


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('hyg', type=Path)
    parser.add_argument('land', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    stars = star_data(args.hyg)
    save(args.hyg, args.output / 'astronomy_stars.json.gz', stars)
    save(args.land, args.output / 'astronomy_land.json.gz', land_data(args.land))
    print(f'{len(stars)} stars')


if __name__ == '__main__':
    main()
