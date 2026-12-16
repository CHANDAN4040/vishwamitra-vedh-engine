"""Check SGP4/SDP4 against Vallado's verification output (satellite 00005,
tcppver.out of Vallado, Crawford, Hujsak and Kelso 2006), against stored
states for every case of SGP4-VER.TLE from the reference implementation
(tools/generate_satellite_reference.py), and the pass and look functions
against their definitions. No network or third-party modules."""
import ctypes as ct
import json
import math
import sys
from pathlib import Path

D, P, S = ct.c_double, ct.POINTER, ct.c_char_p
L1 = b"1 00005U 58002B   00179.78495062  .00000023  00000-0  28098-4 0  4753"
L2 = b"2 00005  34.2682 348.7242 1859667 331.7664  19.3264 10.82419157413667"
# Vallado's published states (km, km/s) for satellite 00005.
VALLADO = {
    0: (7022.46529266, -1400.08296755, 0.03995155, 1.893841015, 6.405893759, 4.534807250),
    360: (-7154.03120202, -3783.17682504, -3536.19412294, 4.741887409, -4.151817765,
          -2.093935425),
}
# The example TLE of the ISS (Wikipedia, "Two-line element set").
ISS1 = b"1 25544U 98067A   08264.51782528 -.00002182  00000-0 -11606-4 0  2927"
ISS2 = b"2 25544  51.6416 247.4627 0006703 130.5360 325.0288 15.72125391563537"


def main(path):
    lib = ct.CDLL(path)
    lib.vv_satellite.argtypes = [S, S, D, P(D)]
    lib.vv_satellite_since_epoch.argtypes = [S, S, D, P(D)]
    lib.vv_satellite_look.argtypes = [S, S, D, D, D, D, P(D)]
    lib.vv_next_satellite_pass.argtypes = [S, S, D, D, D, D, D, D, P(D)]
    out = (D * 6)()
    for minutes, want in VALLADO.items():
        assert lib.vv_satellite_since_epoch(L1, L2, minutes, out) == 0
        for got, w in zip(out[:3], want[:3]):
            assert abs(got - w) < 1e-6, (minutes, got, w)      # 1 mm
        for got, w in zip(out[3:], want[3:]):
            assert abs(got - w) < 1e-8, (minutes, got, w)
    # The same through UT: the epoch is day 179.78495062 of 2000.
    epoch = 2451544.5 + 179.78495062 - 1
    lib.vv_satellite(L1, L2, epoch, out)
    assert abs(out[0] - VALLADO[0][0]) < 1e-3
    # Bad checksums are refused.
    assert lib.vv_satellite(L1[:-1] + b"0", L2, epoch, out) != 0
    # Every verification case, near-Earth and deep space (resonant 12- and
    # 24-hour orbits, Molniya, GPS, geostationary), to 1 mm.
    cases = json.loads(Path(__file__).with_name('satellite_cases.json').read_text())
    compared, worst = 0, 0.0
    for case in cases:
        a, b = case['line1'].encode(), case['line2'].encode()
        for t, error, r, v in case['states']:
            status = lib.vv_satellite_since_epoch(a, b, t, out)
            if error:
                continue
            assert status == 0, (case['line1'][2:7], t, status)
            worst = max(worst, math.dist(r, out[:3]))
            assert math.dist(v, out[3:]) < 1e-9
            compared += 1
    assert compared > 800 and worst < 1e-6, (compared, worst)

    # ISS: speed near 7.7 km/s and height near 350 km at its epoch.
    iss_epoch = 2454466.5 + 264.51782528 - 1
    assert lib.vv_satellite(ISS1, ISS2, iss_epoch, out) == 0
    speed = math.sqrt(sum(v * v for v in out[3:]))
    assert 7.5 < speed < 7.9, speed
    look = (D * 9)()
    delhi = (28.61, 77.21, 216.0)
    assert lib.vv_satellite_look(ISS1, ISS2, iss_epoch, *delhi, look) == 0
    assert 300 < look[6] < 400 and abs(look[4]) <= 51.7 and look[7] in (0, 1)
    # The next pass over Delhi: elevation is at the horizon at rise and
    # set, highest at the peak, and the pass is a few minutes long.
    pass_ = (D * 8)()
    assert lib.vv_next_satellite_pass(ISS1, ISS2, *delhi, iss_epoch, iss_epoch + 2, 0,
                                      pass_) == 0
    rise, peak, set_ = pass_[0], pass_[2], pass_[4]
    assert iss_epoch <= rise < peak < set_ and 1 < pass_[7] < 12
    for t in (rise, set_):
        lib.vv_satellite_look(ISS1, ISS2, t, *delhi, look)
        assert abs(look[1]) < 1e-3, look[1]
    lib.vv_satellite_look(ISS1, ISS2, peak, *delhi, look)
    assert abs(look[1] - pass_[3]) < 1e-6 and pass_[3] > 0
    for dt in (-30, 30):
        lib.vv_satellite_look(ISS1, ISS2, peak + dt / 86400, *delhi, look)
        assert look[1] <= pass_[3] + 1e-6
    # A 10° horizon gives a shorter pass, or none.
    higher = (D * 8)()
    status = lib.vv_next_satellite_pass(ISS1, ISS2, *delhi, iss_epoch, iss_epoch + 2, 10, higher)
    assert status in (0, -2)
    print(f'SGP4/SDP4: {compared} reference states, worst {worst * 1e6:.3f} mm; '
          'ISS look and pass consistent')


if __name__ == '__main__':
    main(sys.argv[1])
