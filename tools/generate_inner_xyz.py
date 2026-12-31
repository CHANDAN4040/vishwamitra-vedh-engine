"""Generate optional DE440 Cartesian channels in a separate directory."""
import argparse
import hashlib
from pathlib import Path

from jplephem.spk import SPK

import generate_ephemeris as ge
from generate_heliocentric import barycentric, of_date
from make_data_pack import DE440_SHA256


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('kernel', type=Path)
    parser.add_argument('directory', type=Path)
    parser.add_argument('--precise', action='store_true', help='split coefficients for nine heliocentric orbits and the geocentric Moon')
    args = parser.parse_args()
    with args.kernel.open('rb') as stream:
        if hashlib.file_digest(stream, 'sha256').hexdigest() != DE440_SHA256:
            parser.error('expected the original DE440 kernel')
    args.directory.mkdir(parents=True, exist_ok=True)
    # The four inner orbits fit in signed int32 at 1 nanounit per AU.
    # Shorter Earth segments resolve the lunar perturbation.
    bodies = [('earth', 399, 8), ('mercury', 1, 8), ('venus', 2, 32), ('mars', 4, 32)]
    if args.precise:
        bodies.extend([('jupiter', 5, 32), ('saturn', 6, 32), ('uranus', 7, 32),
                       ('neptune', 8, 32), ('pluto', 9, 32), ('moon', 301, 4)])
    with SPK.open(str(args.kernel)) as kernel:
        for name, target, days in bodies:
            for axis, label in enumerate('xyz'):
                def component(dates, t=target, a=axis):
                    if t == 301:
                        delta = kernel[3, 301].compute(dates) - kernel[3, 399].compute(dates)
                    else:
                        delta = barycentric(kernel, t, dates) - kernel[0, 10].compute(dates)
                    return of_date(delta, dates)[a] / ge.AU_KM

                if args.precise:
                    ge.fit(kernel, f'prec_{name}_{label}', target, days, 16, axis,
                           values=component, scale=1e7, fine_scale=1e14, angular=False,
                           budget=5e-10, output_dir=args.directory)
                    continue
                ge.fit(kernel, f'inner_{name}_{label}', target, days, 12, axis,
                       values=component, scale=1e9, angular=False, budget=1e-8,
                       output_dir=args.directory)


if __name__ == '__main__':
    main()
