"""Smoke tests of the Python bindings (pip install . then pytest)."""
import math

import pytest

import vishwamitra_vedh as vv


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
