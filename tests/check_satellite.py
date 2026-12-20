"""Check SGP4/SDP4 against Vallado's verification output (satellite 00005,
tcppver.out of Vallado, Crawford, Hujsak and Kelso 2006), against stored
states for every case of SGP4-VER.TLE from the reference implementation
(tools/generate_satellite_reference.py), and the pass and look functions
against their definitions; the text API (vv_sat_*): TLE and OMM in KVN,
XML, JSON and CSV, Alpha-5 numbers, ITRS and GCRS states and topocentric
observations against tests/satellite_frames_cases.json
(tools/generate_satellite_frames_reference.py: python-sgp4 and pyerfa),
and passes against their definitions. No network or third-party modules."""
import ctypes as ct
import json
import math
import os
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
    check_text_api(lib)


def finals_line(mjd, x, y, dut1, lod=None, dx=None, dy=None):
    """A finals2000A row (as tests/check_earth.py)."""
    line = [' '] * 185
    fields = [(7, '%8.2f' % mjd), (18, '%9.6f' % x), (37, '%9.6f' % y), (58, '%10.7f' % dut1)]
    if lod is not None:
        fields.append((79, '%7.4f' % lod))
    if dx is not None:
        fields += [(97, '%9.3f' % dx), (116, '%9.3f' % dy)]
    for start, text in fields:
        line[start:start + len(text)] = text
    return ''.join(line).rstrip()


def omm_fields(l1, l2):
    """The OMM keywords of a TLE, as Celestrak writes them."""
    year = int(l1[18:20])
    year += 2000 if year < 57 else 1900
    day = float(l1[20:32])
    seconds = round((day - int(day)) * 86400, 6)
    import datetime
    epoch = (datetime.datetime(year, 1, 1) + datetime.timedelta(days=int(day) - 1, seconds=seconds))
    mant, exp = l1[53:59].strip(), int(l1[59:61])
    bstar = float(('-' if mant.startswith('-') else '') + '0.' + mant.lstrip('+-')) * 10 ** exp
    return {'OBJECT_NAME': 'TEST SAT', 'OBJECT_ID': '1998-067A',
            'EPOCH': epoch.strftime('%Y-%m-%dT%H:%M:%S.%f'),
            'MEAN_MOTION': l2[52:63].strip(), 'ECCENTRICITY': '0.' + l2[26:33],
            'INCLINATION': l2[8:16].strip(), 'RA_OF_ASC_NODE': l2[17:25].strip(),
            'ARG_OF_PERICENTER': l2[34:42].strip(), 'MEAN_ANOMALY': l2[43:51].strip(),
            'EPHEMERIS_TYPE': '0', 'CLASSIFICATION_TYPE': 'U', 'NORAD_CAT_ID': str(int(l1[2:7])),
            'ELEMENT_SET_NO': '999', 'REV_AT_EPOCH': l2[63:68].strip(), 'BSTAR': repr(bstar),
            'MEAN_MOTION_DOT': l1[33:43].strip(), 'MEAN_MOTION_DDOT': '0'}


def omm_texts(f):
    numeric = {'MEAN_MOTION', 'ECCENTRICITY', 'INCLINATION', 'RA_OF_ASC_NODE',
               'ARG_OF_PERICENTER', 'MEAN_ANOMALY', 'EPHEMERIS_TYPE', 'NORAD_CAT_ID',
               'ELEMENT_SET_NO', 'REV_AT_EPOCH', 'BSTAR', 'MEAN_MOTION_DOT', 'MEAN_MOTION_DDOT'}
    js = '[{' + ','.join(f'"{k}":{v}' if k in numeric else f'"{k}":"{v}"'
                          for k, v in f.items()) + '}]'
    units = {'MEAN_MOTION': ' [rev/day]', 'INCLINATION': ' [deg]', 'RA_OF_ASC_NODE': ' [deg]'}
    kvn = ('CCSDS_OMM_VERS = 2.0\nCREATION_DATE = 2024-01-01T00:00:00\nORIGINATOR = TEST\n\n'
           'OBJECT_NAME = TEST SAT\nCENTER_NAME = EARTH\nREF_FRAME = TEME\n'
           'TIME_SYSTEM = UTC\nMEAN_ELEMENT_THEORY = SGP4\n\nCOMMENT mean elements\n' +
           ''.join(f'{k:<20} = {v}{units.get(k, "")}\n' for k, v in f.items()
                   if k != 'OBJECT_NAME'))
    xml = ('<?xml version="1.0" encoding="UTF-8"?>\n<ndm><omm><body><segment><metadata>'
           '<OBJECT_NAME>TEST SAT</OBJECT_NAME><CENTER_NAME>EARTH</CENTER_NAME>'
           '<REF_FRAME>TEME</REF_FRAME><TIME_SYSTEM>UTC</TIME_SYSTEM>'
           '<MEAN_ELEMENT_THEORY>SGP4</MEAN_ELEMENT_THEORY></metadata><data>' +
           ''.join(f'<{k}>{v}</{k}>' for k, v in f.items() if k != 'OBJECT_NAME') +
           '</data></segment></body></omm></ndm>')
    csv = ','.join(f) + '\r\n' + ','.join(f.values()) + '\r\n'
    return {'json': js, 'kvn': kvn, 'xml': xml, 'csv': csv}


def check_text_api(lib):
    I = ct.c_int
    lib.vv_sat_state.argtypes = [S, D, I, P(D), P(I)]
    lib.vv_sat_elements.argtypes = [S, P(D)]
    lib.vv_sat_observe.argtypes = [S, D, D, D, D, D, D, I, P(D), P(I)]
    lib.vv_sat_next_pass.argtypes = [S, D, D, D, D, D, I, D, D, D, P(D), P(I)]
    lib.vv_load_eop_memory.argtypes = [ct.c_char_p, ct.c_size_t]
    lib.vv_refraction.argtypes = [D, D, D, I, P(D)]
    out, flags, legacy = (D * 6)(), I(), (D * 6)()
    iss = ISS1 + b'\r\n' + ISS2
    epoch = 2454466.5 + 264.51782528 - 1

    # A TLE as text, with or without a title, gives the two-line results.
    for text in (iss, b'ISS (ZARYA)\n' + ISS1 + b'\n' + ISS2 + b'\n', b'  \n' + iss):
        assert lib.vv_sat_state(text, epoch + 0.3, 0, out, ct.byref(flags)) == 0
        lib.vv_satellite(ISS1, ISS2, epoch + 0.3, legacy)
        assert list(out) == list(legacy) and flags.value == 0
    elements = (D * 12)()
    assert lib.vv_sat_elements(iss, elements) == 0
    assert elements[1] == 25544 and abs(elements[0] - epoch) < 1e-9
    assert abs(elements[7] - 15.72125391) < 1e-12 and abs(elements[8] + 0.11606e-4) < 1e-15
    assert 91 < elements[9] < 92.5 and 300 < elements[10] < elements[11] < 400

    # Alpha-5 catalogue numbers: A0000 is 100000, Z9999 339999 (I, O skipped).
    def tle(number):
        l1 = ISS1[:2] + number + ISS1[7:68]
        l2 = ISS2[:2] + number + ISS2[7:68]
        fix = lambda l: l + str(sum(c - 48 if 48 <= c <= 57 else c == ord('-')
                                    for c in l) % 10).encode()
        return fix(l1) + b'\n' + fix(l2)
    for number, want in ((b'A0000', 100000), (b'E8493', 148493), (b'J0001', 180001),
                         (b'P1234', 231234), (b'Z9999', 339999), (b'00042', 42)):
        assert lib.vv_sat_elements(tle(number), elements) == 0, number
        assert elements[1] == want, (number, elements[1])
        assert lib.vv_sat_state(tle(number), epoch + 0.3, 0, out, None) == 0
        assert list(out) == list(legacy)
    assert lib.vv_sat_elements(tle(b'I0000'), elements) == 0 and math.isnan(elements[1])

    # OMM in four encodings: the same orbit as the TLE (the epoch rounded
    # to a microsecond, under a centimetre).
    for name, l1, l2 in (('iss', ISS1, ISS2), ('00005', L1, L2)):
        fields = omm_fields(l1.decode(), l2.decode())
        ep = 2451544.5 + 179.78495062 - 1 if name == '00005' else epoch
        lib.vv_satellite(l1, l2, ep + 0.4, legacy)
        for fmt, text in omm_texts(fields).items():
            assert lib.vv_sat_state(text.encode(), ep + 0.4, 0, out, None) == 0, (name, fmt)
            assert math.dist(out[:3], legacy[:3]) < 1e-5, (name, fmt, math.dist(out[:3], legacy[:3]))
            assert lib.vv_sat_elements(text.encode(), elements) == 0
            assert elements[1] == int(l1[2:7]) and abs(elements[0] - ep) < 1e-11, fmt
        # Day-of-year epochs, a Z suffix and nine-digit catalogue numbers.
        doy = dict(fields, NORAD_CAT_ID='270000001')
        y, rest = fields['EPOCH'].split('-', 1)
        import datetime
        d = datetime.date(int(y), int(rest[:2]), int(rest[3:5])).timetuple().tm_yday
        doy['EPOCH'] = f'{y}-{d:03d}{rest[5:]}Z'
        text = omm_texts(doy)['kvn'].encode()
        assert lib.vv_sat_state(text, ep + 0.4, 0, out, None) == 0
        assert math.dist(out[:3], legacy[:3]) < 1e-5
        assert lib.vv_sat_elements(text, elements) == 0 and elements[1] == 270000001
    # Refused: other theories, frames, time systems, ephemeris types and
    # incomplete or malformed messages.
    base = omm_fields(ISS1.decode(), ISS2.decode())
    kvn = omm_texts(base)['kvn']
    bad = [kvn.replace('SGP4', 'SGP4-XP'), kvn.replace('REF_FRAME = TEME', 'REF_FRAME = GCRF'),
           kvn.replace('TIME_SYSTEM = UTC', 'TIME_SYSTEM = TAI'),
           kvn.replace('EPHEMERIS_TYPE       = 0', 'EPHEMERIS_TYPE       = 4'),
           kvn.replace('MEAN_MOTION          =', 'MEAN_MOTION_X        ='),
           omm_texts(dict(base, EPOCH='2008-13-20T12:00:00'))['json'],
           omm_texts(dict(base, ECCENTRICITY='1.2'))['xml'],
           omm_texts(dict(base, BSTAR='abc'))['csv'], '', '{}', 'garbage']
    for text in bad:
        assert lib.vv_sat_state(text.encode(), epoch, 0, out, None) != 0, text[:60]
    assert lib.vv_sat_state(None, epoch, 0, out, None) != 0
    assert lib.vv_sat_state(iss, epoch, 3, out, None) != 0

    # Frames and observations against the ERFA reference, with an IERS
    # table for each case.
    cases = json.loads(Path(__file__).with_name('satellite_frames_cases.json').read_text())
    look = (D * 12)()
    worst = {'itrs': 0, 'gcrs': 0, 'v': 0, 'az': 0, 'radec': 0, 'range': 0, 'rate': 0,
             'sub': 0, 'height': 0, 'sun': 0}
    for case in cases:
        text = (case['line1'] + '\n' + case['line2']).encode()
        rows = '\n'.join(finals_line(m, x, y, u, lod, dx, dy)
                         for m, x, y, u, lod, dx, dy in case['eop']).encode()
        assert lib.vv_load_eop_memory(rows, len(rows)) == 0
        try:
            for st in case['states']:
                jd = st['jd']
                assert lib.vv_sat_state(text, jd, 1, out, ct.byref(flags)) == 0
                assert flags.value == 0, flags.value
                worst['itrs'] = max(worst['itrs'], math.dist(out[:3], st['itrs'][:3]))
                worst['v'] = max(worst['v'], math.dist(out[3:], st['itrs'][3:]))
                assert lib.vv_sat_state(text, jd, 2, out, None) == 0
                worst['gcrs'] = max(worst['gcrs'], math.dist(out[:3], st['gcrs'][:3]))
                worst['v'] = max(worst['v'], math.dist(out[3:], st['gcrs'][3:]))
                for site, pair in zip(st['sites'], st['look']):
                    for option, want in enumerate(pair):
                        assert lib.vv_sat_observe(text, jd, *site, 0, 10, option, look,
                                                  ct.byref(flags)) == 0
                        assert flags.value == 0
                        cosel = math.cos(math.radians(want[1]))
                        worst['az'] = max(worst['az'], abs((look[0] - want[0] + 180) % 360 - 180)
                                          * cosel * 3600, abs(look[1] - want[1]) * 3600)
                        worst['range'] = max(worst['range'], abs(look[2] - want[2]))
                        worst['rate'] = max(worst['rate'], abs(look[3] - want[3]))
                        worst['radec'] = max(worst['radec'],
                                             abs((look[4] - want[4] + 180) % 360 - 180) *
                                             math.cos(math.radians(want[5])) * 3600,
                                             abs(look[5] - want[5]) * 3600)
                        worst['sub'] = max(worst['sub'], abs(look[6] - want[6]) * 3600,
                                           abs((look[7] - want[7] + 180) % 360 - 180) * 3600)
                        worst['height'] = max(worst['height'], abs(look[8] - want[8]))
                        worst['sun'] = max(worst['sun'], abs(look[10] - want[10]),
                                           abs(look[11] - want[11]))
                        assert abs(look[9] - want[9]) < 0.02 or 0 < want[9] < 1, (look[9], want[9])
        finally:
            lib.vv_unload_eop()
    # Measured: positions 0.4 micrometre, velocities 0.4 nm/s, angles
    # 0.04 microarcsecond, range rate 1.1e-12 km/s (rounding differs by
    # compiler); limits ten times that or more; the Sun (epv00 here) to a few arcsec
    # with the data pack, about 0.01 degree from the series without it.
    assert worst['itrs'] < 1e-8 and worst['gcrs'] < 1e-8 and worst['v'] < 1e-11, worst
    assert worst['az'] < 1e-5 and worst['radec'] < 1e-5 and worst['sub'] < 1e-4, worst
    assert worst['range'] < 1e-8 and worst['rate'] < 1e-11 and worst['height'] < 1e-8, worst
    assert worst['sun'] < (0.002 if os.environ.get('VISHWAMITRA_VEDH_DATA') else 0.02), worst

    # Without a table: UT1 from Delta T and no pole, flagged; light time
    # moves a low satellite along its track by up to its speed times the
    # light time.
    delhi = (28.61, 77.21, 216.0)
    plain, timed = (D * 12)(), (D * 12)()
    assert lib.vv_sat_observe(iss, epoch + 0.1, *delhi, 0, 10, 0, plain, ct.byref(flags)) == 0
    assert flags.value & 1 and flags.value & 8
    lib.vv_sat_observe(iss, epoch + 0.1, *delhi, 0, 10, 1, timed, None)
    shift = math.radians(math.hypot((timed[0] - plain[0]) * math.cos(math.radians(plain[1])),
                                    timed[1] - plain[1])) * plain[2] * 1000
    assert 10 < shift < 7.8 * plain[2] / 299792.458 * 1000, shift
    # Refraction raises the elevation as vv_refraction does.
    wet = (D * 12)()
    apparent = D()
    for t in (0.1, 0.35, 0.6):
        lib.vv_sat_observe(iss, epoch + t, *delhi, 0, 10, 0, plain, None)
        lib.vv_sat_observe(iss, epoch + t, *delhi, 1013.25, 15, 0, wet, None)
        lib.vv_refraction(plain[1], 1013.25, 15, 0, ct.byref(apparent))
        assert abs(wet[1] - apparent.value) < 1e-12 and wet[0] == plain[0]
    # Invalid sites and options.
    for args in ((91, 0, 0, 0, 10, 0), (0, 0, 0, -1, 10, 0), (0, 0, 0, 0, -300, 0),
                 (0, 0, 0, 0, 10, 2), (0, math.nan, 0, 0, 10, 0)):
        assert lib.vv_sat_observe(iss, epoch, *args, look, None) != 0, args

    # Passes over Delhi: rise and set at the horizon (with refraction),
    # culmination the highest point, visibility inside the pass and true at
    # its ends.
    p, o = (D * 11)(), (D * 12)()
    start, found = epoch, 0
    for horizon, pressure in ((0, 0), (10, 0), (0, 1010)):
        start = epoch
        for _ in range(6):
            status = lib.vv_sat_next_pass(iss, *delhi, pressure, 10, 1, start, epoch + 3, horizon,
                                          p, None)
            if status == -2:
                break
            assert status == 0
            rise, peak, set_ = p[0], p[2], p[5]
            assert start <= rise < peak < set_ and abs(p[9] - (set_ - rise) * 1440) < 1e-9
            for t, az in ((rise, p[1]), (set_, p[6])):
                lib.vv_sat_observe(iss, t, *delhi, pressure, 10, 1, o, None)
                assert abs(o[1] - horizon) < 1e-4 and abs(o[0] - az) < 1e-9, (o[1], horizon)
            lib.vv_sat_observe(iss, peak, *delhi, pressure, 10, 1, o, None)
            assert abs(o[1] - p[3]) < 1e-9 and abs(o[2] - p[10]) < 1e-9
            for dt in (-5, 5, -60, 60):
                lib.vv_sat_observe(iss, peak + dt / 86400, *delhi, pressure, 10, 1, o, None)
                assert o[1] <= p[3] + 1e-9
            if not math.isnan(p[7]):
                assert rise <= p[7] <= p[8] <= set_
                for t in (p[7] + 0.5 / 86400, p[8] - 0.5 / 86400):
                    lib.vv_sat_observe(iss, t, *delhi, pressure, 10, 1, o, None)
                    assert o[9] > 0 and o[10] < -6 and o[1] > horizon
            found += 1
            start = set_ + 1e-4
    assert found >= 8, found
    # A pass just above the horizon between two samples is still found:
    # the highest elevation of a pass, used as the horizon less 0.01°.
    lib.vv_sat_next_pass(iss, *delhi, 0, 10, 0, epoch, epoch + 3, 0, p, None)
    grazing = (D * 11)()
    assert lib.vv_sat_next_pass(iss, *delhi, 0, 10, 0, epoch, epoch + 3, p[3] - 0.01, grazing,
                                None) == 0
    assert abs(grazing[2] - p[2]) < 1e-6 and grazing[9] < 0.5, (grazing[2] - p[2], grazing[9])
    assert lib.vv_sat_next_pass(iss, *delhi, 0, 10, 0, epoch, epoch + 3, 95, p, None) != 0
    print(f"Text API: OMM KVN/XML/JSON/CSV and Alpha-5; ITRS {worst['itrs'] * 1e6:.2g} mm, "
          f"GCRS {worst['gcrs'] * 1e6:.2g} mm, alt/az {worst['az']:.2g}\", "
          f"RA/Dec {worst['radec']:.2g}\" against ERFA; light time {shift:.0f} m; "
          f"{found} passes")


if __name__ == '__main__':
    main(sys.argv[1])
