"""Build heliocentric planetary coefficients and the Sun's barycentric offset
from JPL DE440. Never run at app startup.

Geometric heliocentric positions (no light time) in the mean ecliptic and
equinox of date: longitude and latitude in degrees, distance in AU. The
engine applies light time itself. The Sun's position relative to the solar
system barycentre is stored as ecliptic-of-date x, y, z in AU.
Same span and format as tools/generate_ephemeris.py.
"""
import argparse
import hashlib

import erfa
import numpy as np
from jplephem.spk import SPK

import generate_ephemeris as ge

# name, DE440 target (399 = Earth), nominal days per segment, terms
BODIES = (
    ('mercury', 1, 16, 12), ('venus', 2, 32, 12), ('earth', 399, 32, 12),
    ('mars', 4, 32, 12), ('jupiter', 5, 64, 12), ('saturn', 6, 64, 12),
    ('uranus', 7, 128, 12), ('neptune', 8, 128, 12), ('pluto', 9, 128, 12),
)


def barycentric(kernel, target, dates):
    if target == 399:
        return kernel[0, 3].compute(dates) + kernel[3, 399].compute(dates)
    return kernel[0, target].compute(dates)


def of_date(vectors, dates):
    return np.einsum('nij,jn->in', erfa.ecm06(2451545.0, dates - 2451545.0), vectors)


def heliocentric(kernel, target, dates, component):
    v = of_date(barycentric(kernel, target, dates) - kernel[0, 10].compute(dates), dates)
    if component == 0:
        return np.degrees(np.arctan2(v[1], v[0]))
    if component == 1:
        return np.degrees(np.arctan2(v[2], np.hypot(v[0], v[1])))
    return np.linalg.norm(v, axis=0) / ge.AU_KM


def sun_offset(kernel, dates, axis):
    return of_date(kernel[0, 10].compute(dates), dates)[axis] / ge.AU_KM


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('kernel')
    args = parser.parse_args()
    with open(args.kernel, 'rb') as stream:
        print('DE440 SHA-256:', hashlib.file_digest(stream, 'sha256').hexdigest(), flush=True)
    kernel = SPK.open(args.kernel)
    try:
        for name, target, interval, terms in BODIES:
            for suffix, component, scale, budget in (
                    ('', 0, 1e6, 0.0001), ('_latitude', 1, 1e6, 0.0001),
                    ('_distance', 2, 1e7, 5e-7)):
                ge.fit(kernel, 'helio_' + name + suffix, target, interval, terms, component,
                       values=lambda d, t=target, c=component: heliocentric(kernel, t, d, c),
                       scale=scale, angular=component == 0, budget=budget)
        for axis, label in enumerate('xyz'):
            ge.fit(kernel, 'sun_barycentre_' + label, 10, 32, 10, axis,
                   values=lambda d, a=axis: sun_offset(kernel, d, a),
                   scale=1e10, angular=False, budget=1e-9)
    finally:
        kernel.close()


if __name__ == '__main__':
    main()
