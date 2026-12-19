"""Check that generated DE441 packs join the bundled DE440 coverage."""
import ctypes as ct
import math
import os
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER


AU_KM = 149597870.7
STATE_FLAGS = 4096 | 32 | 16 | 2048


def load_range(lib, path):
    assert lib.vv_load_data(os.fsencode(path)) == 0, path
    first, last = D(), D()
    assert lib.vv_data_range(ct.byref(first), ct.byref(last)) == 0
    return first.value, last.value


def states(lib, epochs):
    result = []
    state = (D * 6)()
    for jd in epochs:
        for body in range(10):
            assert lib.vv_calc(jd, body, STATE_FLAGS, 0, state) == 0, (jd, body)
            assert all(map(math.isfinite, state))
            result.append(state[:])
    return result


def verify_joins(lib, core, extensions):
    # Compare the two models at identical numeric dynamical Julian days.
    # Use geometric ICRF Cartesian states and leave room at each endpoint
    # for the Moon's finite-difference velocity and light-time correction.
    ranges = sorted((load_range(lib, path), path) for path in (core, *extensions))
    assert ranges[0][1] != core and ranges[-1][1] != core, (
        'DE440 requires overlapping DE441 packs at both ends')
    assert lib.vv_set_delta_t(0) == 0
    maximum = [0, 0, 0]
    try:
        for ((left_start, left_end), left), ((right_start, right_end), right) in zip(ranges, ranges[1:]):
            lower, upper = max(left_start, right_start), min(left_end, right_end)
            assert upper - lower > .3, (left, right, lower, upper)
            epochs = [lower + .15, (lower + upper) / 2, upper - .15]
            load_range(lib, left)
            baseline = states(lib, epochs)
            load_range(lib, right)
            extension = states(lib, epochs)
            worst_angle = worst_range = worst_rate = 0
            for i, (a, b) in enumerate(zip(baseline, extension)):
                x, y, z = a[:3]
                u, v, w = b[:3]
                cross = math.hypot(y * w - z * v, z * u - x * w, x * v - y * u)
                angle = math.degrees(math.atan2(cross, x * u + y * v + z * w)) * 3600
                distance = abs(math.hypot(x, y, z) - math.hypot(u, v, w)) * AU_KM
                rate = math.dist(a[3:], b[3:]) * AU_KM * 1000 / 86400
                # DE440 and DE441 are distinct fitted models. The Moon
                # permits the larger observed model difference at 1550.
                assert angle < (.6 if i % 10 == 1 else .2), (left, right, i, angle)
                assert distance < 100, (left, right, i, distance)
                assert rate < 5, (left, right, i, rate)
                worst_angle = max(worst_angle, angle)
                worst_range = max(worst_range, distance)
                worst_rate = max(worst_rate, rate)
            maximum = [max(a, b) for a, b in zip(maximum, (worst_angle, worst_range, worst_rate))]
            if core in (left, right):
                print(f'{right} after {left}: overlap residuals {worst_angle:.4f} arcsec, '
                      f'{worst_range:.2f} km, {worst_rate:.3f} m/s')
        print(f'{len(ranges) - 1} joins verified. Largest overlap residuals: '
              f'{maximum[0]:.4f} arcsec, {maximum[1]:.2f} km, {maximum[2]:.3f} m/s.')
    finally:
        assert lib.vv_set_delta_t(math.nan) == 0


def main(library, core, *extensions):
    lib = ct.CDLL(library)
    lib.vv_load_data.argtypes = [ct.c_char_p]
    lib.vv_add_data.argtypes = [ct.c_char_p]
    lib.vv_julday.argtypes = [I, I, I, D, I, P(D)]
    lib.vv_data_range.argtypes = [P(D), P(D)]
    lib.vv_position.argtypes = [D, I, P(D)]
    lib.vv_calc.argtypes = [D, I, I, I, P(D)]
    lib.vv_set_delta_t.argtypes = [D]

    verify_joins(lib, core, extensions)

    assert lib.vv_load_data(os.fsencode(core)) == 0, core
    for pack in extensions:
        assert lib.vv_add_data(os.fsencode(pack)) == 0, pack

    first, last = D(), D()
    assert lib.vv_data_range(ct.byref(first), ct.byref(last)) == 0
    years = (-13199, 17189) if len(extensions) > 2 else (1549, 2650)
    for year, month, day in ((years[0], 7, 1), (1549, 12, 31), (1550, 1, 2),
                             (2649, 12, 30), (2650, 1, 2), (years[1], 7, 1)):
        jd = D()
        assert lib.vv_julday(year, month, day, 12, 1, ct.byref(jd)) == 0
        assert first.value < jd.value < last.value, (year, first.value, last.value)
        for body in range(10):
            position = (D * 3)()
            assert lib.vv_position(jd, body, position) == 0, (year, month, day, body)
            assert all(map(math.isfinite, position)) and position[2] > 0, (year, body)
    print(f'DE440 and {len(extensions)} DE441 packs loaded, with contiguous Moon coverage.')


if __name__ == '__main__':
    main(*sys.argv[1:])
