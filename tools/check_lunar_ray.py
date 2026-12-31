"""Compare apparent geocentric Moon vectors to direct two-part DE440 + ERFA."""
import argparse
from pathlib import Path

import erfa
import numpy as np
from jplephem.spk import SPK

from check_de440_precision import D, load_library, tdb
from generate_ephemeris import AU_KM, C_KM_DAY


def reference(kernel, tt):
    dates = tdb(tt)
    emb, vemb = kernel[0, 3].compute_and_differentiate(dates)
    rel, vrel = kernel[3, 399].compute_and_differentiate(dates)
    earth = emb + rel
    delay = np.zeros_like(dates)
    for _ in range(4):
        ray = (kernel[0, 3].compute(dates, -delay) +
               kernel[3, 301].compute(dates, -delay) - earth)
        length = np.linalg.norm(ray, axis=0)
        delay = length / C_KM_DAY
    beta = (vemb + vrel) / C_KM_DAY
    radius = np.linalg.norm(earth - kernel[0, 10].compute(dates), axis=0) / AU_KM
    return erfa.ab((ray / length).T, beta.T, radius, np.sqrt(1 - (beta ** 2).sum(axis=0)))


def errors(library, pack, tt, expected):
    engine = load_library(library, pack)
    out = (D * 6)()
    rows = []
    for jd in tt:
        if engine.vv_calc(jd, 1, 4096 | 16, 0, out):  # ICRF | XYZ
            raise RuntimeError(f'Moon unavailable at {jd}')
        rows.append(out[:3])
    vectors = np.asarray(rows)
    angle = np.arctan2(np.linalg.norm(np.cross(vectors, expected), axis=1),
                       np.sum(vectors * expected, axis=1))
    if not np.isfinite(angle).all() or np.any(np.linalg.norm(vectors, axis=1) == 0):
        raise RuntimeError('Invalid lunar state')
    result = np.percentile(np.degrees(angle) * 3600000, [50, 95, 100])
    print(f'{pack}: lunar apparent median/p95/max mas {result}')
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel', 'library', 'stock', 'precise'):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    tt = np.random.default_rng(301).uniform(2287550, 2688610, 2048)
    with SPK.open(str(args.kernel)) as kernel:
        expected = reference(kernel, tt)
    stock = errors(args.library, args.stock, tt, expected)
    precise = errors(args.library, args.precise, tt, expected)
    if not np.all(precise < stock):
        raise RuntimeError('Lunar precision regression')


if __name__ == '__main__':
    main()
