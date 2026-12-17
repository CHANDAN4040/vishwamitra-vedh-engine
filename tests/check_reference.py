"""Compare the native library with stored independent reference cases.

Delta T is fixed to the reference value in each case, so the tolerances
measure ephemeris, frames and geometry only."""
import ctypes
import json
import sys
from pathlib import Path

D, P = ctypes.c_double, ctypes.POINTER

TOLERANCE = {  # arcseconds, or seconds of time
    'body': 3.0, 'moon': 6.0, 'ascendant': 8.0, 'cusp': 8.0, 'ayanamsa': 2.0,
    'rise': 1.0, 'transit': 1.0, 'twilight': 1.0, 'elongation': 60.0,
    'magnitude': 0.06, 'lilith': 2.0, 'true_lilith': 15.0,
    'occultation': 30.0, 'heliacal': 4.5, 'heliacal_high': 2.5, 'crossing': 30.0,
}


def angle(a, b):
    return abs((a - b + 180) % 360 - 180) * 3600


def main(path):
    lib = ctypes.CDLL(path)
    lib.vv_set_delta_t.argtypes = [D]
    lib.vv_chart_ex.argtypes = [D, D, D, ctypes.c_int, ctypes.c_int, P(D)]
    lib.vv_houses.argtypes = [D, D, D, ctypes.c_int, ctypes.c_int, P(D)]
    lib.vv_get_ayanamsa.argtypes = [D, ctypes.c_int, P(D)]
    lib.vv_rise_transit.argtypes = [D, D, D, ctypes.c_int, ctypes.c_int, D, ctypes.c_int, P(D)]
    lib.vv_twilight.argtypes = [D, D, D, ctypes.c_int, ctypes.c_int, P(D)]
    lib.vv_phenomena.argtypes = [D, ctypes.c_int, P(D)]
    lib.vv_lunar_apogee.argtypes = [D, P(D)]

    class Position(ctypes.Structure):
        _fields_ = [('longitude', D), ('latitude', D), ('distance_au', D)]

    lib.vv_osculating_apogee.argtypes = [D, P(Position)]
    lib.vv_next_occultation.argtypes = [ctypes.c_int, D, D, P(D)]
    lib.vv_next_heliacal.argtypes = [ctypes.c_int, D, D, D, D, ctypes.c_int, P(D)]
    data = json.loads((Path(__file__).with_name('reference_cases.json')).read_text())
    worst = {}

    def check(name, error, key):
        worst[name] = max(worst.get(name, 0), error)
        assert error <= TOLERANCE[key], (name, error)

    try:
        for case in data['cases']:
            assert lib.vv_set_delta_t(case['delta_t']) == 0
            jd = case['jd']
            if case['kind'] == 'chart':
                out = (D * 17)()
                assert lib.vv_chart_ex(jd, case['lat'], case['lon'], case['mode'], 0, out) == 0
                check('ascendant', angle(out[0], case['ascendant']), 'ascendant')
                for i, expected in enumerate(case['bodies']):
                    check('moon' if i == 1 else 'bodies', angle(out[1 + 2 * i], expected),
                          'moon' if i == 1 else 'body')
                cusps = (D * 12)()
                assert lib.vv_houses(jd, case['lat'], case['lon'], case['system'], case['mode'], cusps) == 0
                for i in range(12):
                    check(f"cusps system {case['system']}", angle(cusps[i], case['cusps'][i]), 'cusp')
                value = D()
                assert lib.vv_get_ayanamsa(jd, case['mode'], ctypes.byref(value)) == 0
                check(f"ayanamsa {case['mode']}", angle(value.value, case['ayanamsa']), 'ayanamsa')
            elif case['kind'] == 'sky':
                out = D()
                assert lib.vv_rise_transit(jd, case['lat'], case['lon'], case['body'], 0, 0.0, 3, ctypes.byref(out)) == 0
                check('rise', abs(out.value - case['rise']) * 86400, 'rise')
                assert lib.vv_rise_transit(jd, case['lat'], case['lon'], case['body'], 2, 0.0, 0, ctypes.byref(out)) == 0
                check('transit', abs(out.value - case['transit']) * 86400, 'transit')
                assert lib.vv_twilight(jd, case['lat'], case['lon'], 2, 0, ctypes.byref(out)) == 0
                check('nautical twilight', abs(out.value - case['nautical_dawn']) * 86400, 'twilight')
            elif case['kind'] == 'occultation':
                out = (D * 2)()
                assert lib.vv_next_occultation(case['body'], jd, jd + 1500, out) == 0
                check('occultation (s)', abs(out[0] - case['peak']) * 86400, 'occultation')
            elif case['kind'] == 'heliacal':
                out = D()
                assert lib.vv_next_heliacal(case['body'], case['lat'], case['lon'], jd, jd + 120, 0,
                                            ctypes.byref(out)) == 0
                check('heliacal rising (days)', abs(out.value - case['rising']), 'heliacal')
            elif case['kind'] == 'heliacal_high':
                out = D()
                assert lib.vv_next_heliacal(case['body'], case['lat'], case['lon'], case['jd'],
                                            case['jd'] + 900, case['setting'], ctypes.byref(out)) == 0
                check('heliacal, 52-60 N (days)', abs(out.value - case['event']), 'heliacal_high')
            elif case['kind'] == 'crossing':
                lib.vv_next_crossing.argtypes = [ctypes.c_int, D, ctypes.c_int, ctypes.c_int, D, D,
                                                 P(D)]
                out = (D * 2)()
                assert lib.vv_next_crossing(case['body'], case['longitude'], case['flags'],
                                            case['mode'], case['jd'], case['jd'] + 5000, out) == 0
                check('crossing (s)', abs(out[0] - case['event']) * 86400, 'crossing')
            elif case['kind'] == 'true_lilith':
                where = Position()
                assert lib.vv_osculating_apogee(jd, ctypes.byref(where)) == 0
                check('true lilith', angle(where.longitude, case['longitude']), 'true_lilith')
            else:
                out = (D * 5)()
                assert lib.vv_phenomena(jd, case['body'], out) == 0
                check('magnitude', abs(out[4] - case['magnitude']), 'magnitude')
                check('elongation', abs(out[2] - case['elongation']) * 3600, 'elongation')
                apogee = D()
                assert lib.vv_lunar_apogee(jd, ctypes.byref(apogee)) == 0
                check('lilith', angle(apogee.value, case['lilith']), 'lilith')
    finally:
        lib.vv_set_delta_t(float('nan'))
    for name in sorted(worst):
        print(f'{name:28s} worst {worst[name]:.4f}')
    print(f"{len(data['cases'])} reference cases passed.")


if __name__ == '__main__':
    main(sys.argv[1])
