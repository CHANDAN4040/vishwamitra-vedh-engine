"""Smoke tests of the Python bindings (pip install . then pytest)."""
import math
from pathlib import Path

import pytest

import vishwamitra_vedh as vv

OMM = ('{"EPOCH":"2008-09-20T12:25:40.104192","MEAN_MOTION":15.72125391,"ECCENTRICITY":0.0006703,"INCLINATION":51.6416,"RA_OF_ASC_NODE":247.4627,"ARG_OF_PERICENTER":130.536,"MEAN_ANOMALY":325.0288,"BSTAR":-1.1606e-05}')


def test_calendar_round_trip():
    jd = vv.julday(2000, 1, 1, 12.0, vv.GREGORIAN_CALENDAR)
    assert jd == 2451545.0
    assert vv.revjul(jd, vv.GREGORIAN_CALENDAR) == (2000, 1, 1, 12.0)


def test_positions_and_chart():
    jd = 2451545.0
    sun = vv.position(jd, vv.SUN)
    assert abs(sun.longitude - 280.37) < 0.05 and 0.98 < sun.distance_au < 0.99
    chart = vv.chart_ex(jd, 28.6, 77.2, vv.LAHIRI, 1)
    assert len(chart) == 17 and all(math.isfinite(v) for v in chart)
    assert len(vv.houses(jd, 28.6, 77.2, vv.KOCH, vv.LAHIRI)) == 12


def test_events_and_errors():
    jd = 2451545.0
    eclipse = vv.next_event(vv.LUNAR_ECLIPSE, vv.MOON, jd, jd + 400)
    assert eclipse is not None and jd < eclipse.peak < jd + 400
    assert vv.next_station(vv.MERCURY, jd, jd + 1) is None          # no station that day
    event, kind = vv.next_station(vv.MERCURY, jd, jd + 200)
    assert kind in (vv.STATION_RETROGRADE, vv.STATION_DIRECT)
    with pytest.raises(vv.VedhError):
        vv.position(1e6, vv.MARS)


def test_stars():
    assert vv.find_star('Sirius') == vv.find_star('HIP 32349')
    assert vv.named_star_position(2451545.0, 'Spica').longitude == pytest.approx(203.84, abs=0.05)


def test_results_print_their_values():
    jd = vv.julday(2000, 1, 1, 12.0, vv.GREGORIAN_CALENDAR)
    p = vv.position(jd, vv.MARS)
    assert repr(p).startswith('Position(longitude=') and 'distance_au=' in repr(p)
    assert p == vv.position(jd, vv.MARS)


def test_annual_chart_and_chakras():
    birth = vv.julday(1996, 12, 7, 5 + 4 / 60, vv.GREGORIAN_CALENDAR)
    year = vv.varshphal(birth, 13.0878, 80.2785, 13.0878, 80.2785, vv.LAHIRI, 25)
    annual = year[0]
    assert all(0 <= s < 360 for s in vv.sahams(annual, 13.0878, 80.2785, vv.LAHIRI))
    assert all(v in (0, 5, 10, 15, 20) for v in vv.harsha_bala(annual, 13.0878, 80.2785, vv.LAHIRI))
    mudda = vv.mudda_dasha(birth, annual, vv.LAHIRI, 0.0)
    assert mudda[1] <= annual < mudda[2] and mudda[26] - mudda[1] == pytest.approx(365.25)
    sthira = vv.sthira_dasha(birth, 13.0878, 80.2785, vv.LAHIRI, 0.0)
    assert sthira[1] == 9                     # Dhanu, from Brahma's sign
    sbc = vv.sarvatobhadra(birth, vv.LAHIRI)
    assert len(sbc) == 49 and all(1 <= n <= 28 for n in sbc[40:])

def test_binding_parity_and_failed_reload(tmp_path):
    jd = 2451545.0
    day = vv.julday(2024, 4, 8, 0, vv.GREGORIAN_CALENDAR)
    span = vv.panchang_span(2460744.58, vv.LIMB_TITHI, vv.LAHIRI)
    after = vv.panchang_span(span[2], vv.LIMB_TITHI, vv.LAHIRI)
    series = vv.longitude_series(vv.MOON, vv.LAHIRI, jd, .25, 4)
    days = vv.hindu_days(jd, 28.6139, 77.209, vv.LAHIRI, 2)
    assert span[2] == after[1]
    assert len(series) == 400 and not any(series[4:])
    assert len(days) == 372 and not any(days[24:])
    results = {
        'mars_state': vv.calc(jd, vv.MARS, vv.FLG_TRUEPOS | vv.FLG_ICRF | vv.FLG_XYZ | vv.FLG_SPEED, vv.TROPICAL),
        'tithi_boundary': [span[0], span[2], after[0], after[1]],
        'local_eclipse': vv.next_event_at_site(vv.SOLAR_ECLIPSE, vv.MOON, day, day + 1,
                                               32.78306, -96.80667, 131, 0),
        'positions_batch': vv.positions(jd, vv.LAHIRI, 1),
        'longitude_series': series[:4],
        'hindu_days': days[:24],
        # An OMM (JSON) through the text satellite API.
        'satellite_omm': vv.sat_observe(OMM, 2454730.1, 28.6139, 77.209, 216, 1010, 10, 1)[0],
    }
    # The bundled pack is High Precision (134 MB) by default, or Lite (23.5 MB).
    precise = vv.data_pack_info(0)[0] > 5e7
    fixture = (Path(__file__).resolve().parents[3] / 'tests' /
               ('binding_parity_precise.tsv' if precise else 'binding_parity.tsv'))
    for row in fixture.read_text(encoding='ascii').splitlines():
        if row.startswith('#'):
            continue
        key, tolerance, *values = row.split('\t')
        assert results[key] == pytest.approx([float(x) for x in values], rel=0, abs=float(tolerance)), key

    invalid = tmp_path / 'invalid.vvd'
    invalid.write_bytes(b'VVDATA01' + bytes(8))
    first = vv.data_range()
    with pytest.raises(vv.VedhError):
        vv.load_data(invalid)
    assert vv.data_range() == first
    # Precision modes: the full nutation series on request, and what a result rests on.
    place, models = vv.calc_ex(jd, vv.MARS, vv.FLG_NUTATION | vv.FLG_IAU2000A, vv.TROPICAL)
    assert models == vv.MODEL_DELTA_T and abs(place[0] - vv.calc(jd, vv.MARS, vv.FLG_NUTATION, vv.TROPICAL)[0]) < 1e-5
    assert vv.calc_ex(jd, vv.MARS, vv.FLG_NUTATION, vv.TROPICAL)[1] == vv.MODEL_DELTA_T | vv.MODEL_NUTATION_2000B
    assert vv.fallback_used() == 0
    # The bundled pack carries its SHA-256 trailer.
    assert vv.data_pack_count() == 1 and vv.data_pack_info(0)[4] == 1
    assert vv.data_verify(0) == vv.OK
    assert vv.positions(jd, vv.LAHIRI, 1) == results['positions_batch']
