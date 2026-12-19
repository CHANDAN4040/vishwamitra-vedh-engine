"""Reference cases for the standalone engine. No network or third-party modules."""
import ctypes as ct
import math
import sys
from datetime import datetime, timezone

D = ct.c_double
I = ct.c_int
P = ct.POINTER


class Observer(ct.Structure):
    _fields_ = [('latitude', D), ('longitude', D)]


class Event(ct.Structure):
    _fields_ = [('start', D), ('peak', D), ('end', D), ('kind', I), ('visible', I)]


class Position(ct.Structure):
    _fields_ = [('longitude', D), ('latitude', D), ('distance', D)]


def jd(date):
    return datetime.fromisoformat(date).replace(tzinfo=timezone.utc).timestamp() / 86400 + 2440587.5


def check_time(actual, expected, seconds):
    error = abs(actual - jd(expected)) * 86400
    assert error < seconds, (expected, error)


def check_longitude(actual, expected, tolerance):
    assert abs((actual - expected + 180) % 360 - 180) < tolerance, (actual, expected)


def check_observer_events(lib):
    lib.vv_next_event_at_site.argtypes = [I, I] + [D] * 6 + [P(D)]
    lib.vv_event_contacts_at_site.argtypes = [I, I] + [D] * 4 + [P(D)]
    lib.vv_next_local_occultation_at_horizon.argtypes = [I] + [D] * 6 + [P(D)]
    lib.vv_next_local_star_occultation_at_horizon.argtypes = [D] * 10 + [P(D)]

    def eclipse(date, lat, lon, height, horizon=0):
        start = jd(date)
        event, contacts = (D * 5)(), (D * 6)()
        assert lib.vv_next_event_at_site(0, 0, start, start + 1, lat, lon, height,
                                         horizon, event) == 0
        assert lib.vv_event_contacts_at_site(0, 0, event[1], lat, lon, height, contacts) == 0
        assert abs(event[0] - contacts[2]) * 86400 < 0.01
        assert abs(event[2] - contacts[3]) * 86400 < 0.01
        assert all(math.isnan(contacts[i]) for i in (0, 1))
        return event, contacts

    # Local C2, peak and C3 from TheSkyLive (Dallas and Hanga Roa)
    # and the Astronomical Association of Queensland (Exmouth).
    fixtures = (
        ('2024-04-08', 32.78306, -96.80667, 131, 2, '18:40:42', '18:42:38', '18:44:34'),
        ('2024-10-02', -27.15474, -109.43241, 0, 3, '19:04:07', '19:07:14', '19:10:24'),
        ('2023-04-20', -21.93333, 114.13333, 0, 2, '03:29:48', '03:30:14', '03:30:41'),
    )
    for date, lat, lon, height, kind, c2, peak, c3 in fixtures:
        event, contacts = eclipse(date, lat, lon, height)
        assert event[3:] == [kind, 1]
        assert contacts[2] < contacts[4] < event[1] < contacts[5] < contacts[3]
        for actual, reference in ((contacts[4], c2), (event[1], peak), (contacts[5], c3)):
            check_time(actual, date + 'T' + reference, 15)

    event, contacts = eclipse('2024-04-08', 32.78306, -96.80667, 0)
    high_event, high_contacts = eclipse('2024-04-08', 32.78306, -96.80667, 3000)
    assert 0.5 < (high_event[1] - event[1]) * 86400 < 3
    assert 1 < (high_contacts[4] - contacts[4]) * 86400 < 4
    hidden, hidden_contacts = eclipse('2024-04-08', 32.78306, -96.80667, 0, 89)
    assert hidden[:4] == event[:4] and hidden[4] == 0
    assert hidden_contacts[2:] == contacts[2:]

    # A modeled graze near the edge of the path gives less than 25 seconds
    # of totality. A nearby site just outside the path has only C1 and C4.
    grazing, short = eclipse('2024-04-08', 33.41, -96.80667, 0)
    partial, outer = eclipse('2024-04-08', 33.415, -96.80667, 0)
    assert grazing[3] == 2 and 0 < (short[5] - short[4]) * 86400 < 25
    assert partial[3] == 1 and math.isnan(outer[4]) and math.isnan(outer[5])

    # The local Mercury transit search and contact solver both include
    # parallax. Lunar shadow contacts stay geocentric at any site height.
    site = Observer(32.78, -96.8)
    start = jd('2019-11-11')
    geo = Event()
    assert lib.vv_next_event(2, 2, start, start + 1, None, ct.byref(geo)) == 0
    assert lib.vv_next_event_at_site(2, 2, start, start + 1, site.latitude, site.longitude,
                                     0, 0, event) == 0
    assert abs(event[1] - geo.peak) * 86400 > 10
    assert lib.vv_event_contacts_at_site(2, 2, event[1], site.latitude, site.longitude,
                                         0, contacts) == 0
    assert abs(event[0] - contacts[2]) * 86400 < 0.02
    assert abs(event[2] - contacts[3]) * 86400 < 0.02

    peak = jd('2022-11-08T10:59:09')
    assert lib.vv_event_contacts(1, 0, peak, None, contacts) == 0
    assert lib.vv_event_contacts_at_site(1, 0, peak, site.latitude, site.longitude,
                                         3000, outer) == 0
    assert list(contacts) == list(outer)

    start, end = jd('2022-12-07'), jd('2022-12-09')
    clear, obscured = (D * 10)(), (D * 10)()
    assert lib.vv_next_local_occultation(4, 51.5074, -.1278, 20, start, end, clear) == 0
    horizon = (min(clear[6:9]) + max(clear[6:9])) / 2
    assert lib.vv_next_local_occultation_at_horizon(4, 51.5074, -.1278, 20, horizon,
                                                   start, end, obscured) == 0
    assert clear[:9] == obscured[:9]
    assert obscured[9] == sum((alt >= horizon) << bit for bit, alt in enumerate(clear[6:9]))
    assert 0 < obscured[9] < clear[9] == 7

    args = (68.980163, 16.509302, 62.78, -188.73, 40.71, -74, 10)
    start, end = jd('2017-03-05'), jd('2017-03-06')
    assert lib.vv_next_local_star_occultation(*args, start, end, clear) == 0
    assert lib.vv_next_local_star_occultation_at_horizon(*args, 90, start, end, obscured) == 0
    assert clear[2] == obscured[2] and obscured[9] == 0

    assert lib.vv_next_event_at_site(0, 0, start, end, 0, 0, math.nan, 0, event) == -1
    assert lib.vv_next_event_at_site(0, 0, start, end, 0, 0, 0, 91, event) == -1
    assert lib.vv_next_local_occultation_at_horizon(4, 0, 0, 0, math.nan, start, end,
                                                   obscured) == -1

def main():
    lib = ct.CDLL(sys.argv[1])
    lib.vv_next_event.argtypes = [I, I, D, D, P(Observer), P(Event)]
    lib.vv_event_contacts.argtypes = [I, I, D, P(Observer), P(D)]
    lib.vv_solar_track_at.argtypes = [D, P(D)]
    lib.vv_solar_coverage.argtypes = [D, I, I, P(D)]
    lib.vv_lunar_visibility.argtypes = [D, I, I, P(D)]
    lib.vv_next_alignment.argtypes = [I, I, D, D, D, P(D)]
    lib.vv_next_season.argtypes = [D, D, D, P(D)]
    lib.vv_next_lunar_apsis.argtypes = [I, D, D, P(D), P(D)]
    lib.vv_next_local_occultation.argtypes = [I, D, D, D, D, D, P(D)]
    lib.vv_next_local_star_occultation.argtypes = [D] * 9 + [P(D)]
    lib.vv_position.argtypes = [D, I, P(Position)]
    lib.vv_asteroid_position.argtypes = [D, I, P(Position)]
    lib.vv_jovian_moon_position.argtypes = [D, I, P(D)]
    lib.vv_named_star_position.argtypes = [D, ct.c_char_p, P(Position)]
    lib.vv_lunar_nodes.argtypes = [D, P(D), P(D)]
    lib.vv_get_ayanamsa.argtypes = [D, I, P(D)]
    lib.vv_houses.argtypes = [D, D, D, I, I, P(D)]

    def check_event(event_type, body, day, peak, kind, observer=None, visible=-1, tolerance=180):
        result = Event()
        start = jd(day)
        site = ct.byref(observer) if observer is not None else None
        assert lib.vv_next_event(event_type, body, start, start + 2, site, ct.byref(result)) == 0
        assert (result.kind, result.visible) == (kind, visible)
        assert result.start < result.peak < result.end
        check_time(result.peak, peak, tolerance)

    check_observer_events(lib)

    # NASA Eclipse Web Site global canon and NASA transit tables.
    check_event(0, 0, '2024-04-08', '2024-04-08T18:17:15', 2)
    check_event(0, 0, '2024-10-02', '2024-10-02T18:45:04', 3)
    check_event(0, 0, '2023-04-20', '2023-04-20T04:17:00', 6)
    check_event(1, 0, '2022-11-08', '2022-11-08T10:59:11', 2)
    check_event(1, 0, '2024-03-25', '2024-03-25T07:12:51', 4)
    # A grazing eclipse where changing lunar distance shifts the linear
    # minimum by 11 seconds. NASA GSFC LE2002Jun24N gives 21:27:08.9 UT.
    check_event(1, 0, '2002-06-24', '2002-06-24T21:27:08.9', 4, tolerance=3)
    check_event(2, 2, '2019-11-11', '2019-11-11T15:20:00', 5, tolerance=60)
    check_event(2, 3, '2012-06-05', '2012-06-06T01:29:00', 5, tolerance=90)
    check_event(0, 0, '2024-04-08', '2024-04-08T18:42:00', 2,
                Observer(32.7767, -96.797), visible=1)
    check_event(0, 0, '2024-04-08', '2024-04-08T18:46:00', 1,
                Observer(28.6, 77.2), visible=0)
    assert lib.vv_next_event(2, 2, jd('2024-04-01'), jd('2024-05-01'),
                             None, ct.byref(Event())) == -2

    occultation = (D * 10)()
    start, end = jd('2022-12-07'), jd('2022-12-09')
    assert lib.vv_next_local_occultation(4, 51.5074, -0.1278, 20, start, end, occultation) == 0
    check_time(occultation[2], '2022-12-08T05:30:30', 15)
    assert all(a < b for a, b in zip(occultation[:4], occultation[1:5]))
    assert occultation[9] == 7
    # A narrow query around maximum still returns all contacts.
    peak = occultation[2]
    assert lib.vv_next_local_occultation(4, 51.5074, -0.1278, 20,
                                         peak - 0.001, peak + 0.001, occultation) == 0
    assert occultation[0] < peak - 0.001 and occultation[4] > peak + 0.001
    assert lib.vv_next_local_occultation(4, 28.61, 77.21, 216, start, end, occultation) == 0
    assert occultation[9] == 0 and max(occultation[6:9]) < 0
    assert lib.vv_next_local_occultation(3, 1.35, 103.82, 15,
                                         jd('2023-03-24'), jd('2023-03-25'), occultation) == -2
    assert lib.vv_next_local_star_occultation(68.980163, 16.509302, 62.78, -188.73,
                                             40.71, -74, 10, jd('2017-03-05'),
                                             jd('2017-03-06'), occultation) == 0
    check_time(occultation[2], '2017-03-05T04:21:06', 15)
    assert math.isnan(occultation[1]) and math.isnan(occultation[3])
    assert occultation[0] < occultation[2] < occultation[4]
    # The search must not require ephemeris samples outside the pack solely
    # to decide that there is no event in a valid window near its edge.
    lib.vv_set_delta_t.argtypes = [D]
    lib.vv_data_range.argtypes = [P(D), P(D)]
    first, last = D(), D()
    assert lib.vv_data_range(ct.byref(first), ct.byref(last)) == 0
    assert lib.vv_set_delta_t(0) == 0
    try:
        assert lib.vv_next_local_occultation(4, 51.5, -.13, 0, last.value - .018,
                                             last.value - .012, occultation) == -2
    finally:
        assert lib.vv_set_delta_t(math.nan) == 0

    # NASA's Dallas and November 2022 totality references.
    contact = (D * 6)()
    local_peak = jd('2024-04-08T18:42:32')
    assert lib.vv_event_contacts(0, 0, local_peak,
                                 ct.byref(Observer(32.7767, -96.797)), contact) == 0
    assert math.isnan(contact[0]) and math.isnan(contact[1])
    check_time(contact[4], '2024-04-08T18:40:34', 75)
    check_time(contact[5], '2024-04-08T18:44:28', 75)
    assert contact[2] < contact[4] < local_peak < contact[5] < contact[3]
    moon_peak = jd('2022-11-08T10:59:09')
    assert lib.vv_event_contacts(1, 0, moon_peak, None, contact) == 0
    assert contact[0] < contact[2] < contact[4] < moon_peak < contact[5] < contact[3] < contact[1]
    check_time(contact[4], '2022-11-08T10:16:39', 90)
    check_time(contact[5], '2022-11-08T11:41:36', 90)
    assert lib.vv_event_contacts(1, 0, jd('2024-03-25T07:12:51'), None, contact) == 0
    assert all(math.isnan(contact[i]) for i in range(2, 6))
    assert lib.vv_event_contacts(2, 2, jd('2019-11-11T15:19:45'), None, contact) == 0
    check_time(contact[4], '2019-11-11T12:37:00', 60)
    check_time(contact[5], '2019-11-11T18:02:00', 60)

    track = (D * 6)()
    near_dallas = jd('2024-04-08T18:42:00')
    assert lib.vv_solar_track_at(near_dallas, track) == 2
    assert 31.7 < track[0] < 33 and -97.5 < track[1] < -96
    assert track[4] < track[0] < track[2]
    assert lib.vv_solar_track_at(jd('2024-10-02T18:45:00'), track) == 3
    assert lib.vv_solar_track_at(jd('2025-03-29T10:47:00'), track) == -2
    assert lib.vv_solar_track_at(jd('2024-04-09'), track) == -2
    grid = (D * (180 * 90))()
    assert lib.vv_solar_coverage(local_peak, 180, 90, grid) == 0
    assert 0 <= min(grid) < max(grid) <= 1
    assert lib.vv_solar_coverage(jd('2025-03-29T10:47:00'), 180, 90, grid) == 0
    assert .8 < max(grid) < 1
    assert lib.vv_solar_coverage(local_peak, 1000, 90, grid) == -1
    assert lib.vv_lunar_visibility(moon_peak, 180, 90, grid) == 0
    assert .48 < sum(grid) / len(grid) < .52

    event = D()
    assert lib.vv_next_season(0, jd('2024-03-19'), jd('2024-03-22'), ct.byref(event)) == 0
    check_time(event.value, '2024-03-20T03:06:00', 90)
    assert lib.vv_next_alignment(1, 0, 180, jd('2024-03-24'), jd('2024-03-27'),
                                 ct.byref(event)) == 0
    check_time(event.value, '2024-03-25T07:00:00', 90)
    for apogee, expected in ((0, '2024-04-07T17:45:00'), (1, '2024-04-20T02:00:00')):
        distance = D()
        assert lib.vv_next_lunar_apsis(apogee, jd('2024-04-01'), jd('2024-04-30'),
                                     ct.byref(event), ct.byref(distance)) == 0
        check_time(event.value, expected, 240)
        km = distance.value * 149597870.7
        assert (400000 < km < 410000) if apogee else (350000 < km < 370000)

    date = jd('2024-04-08')
    mean, true = D(), D()
    assert lib.vv_lunar_nodes(date, ct.byref(mean), ct.byref(true)) == 0
    check_longitude(mean.value, 15.67, 1)
    assert abs(true.value - mean.value) > 0.01
    for mode, angle in enumerate((0, 23.857092, 23.760240, 22.410791, 24.740300)):
        shift = D()
        assert lib.vv_get_ayanamsa(2451545, mode, ct.byref(shift)) == 0
        check_longitude(shift.value, angle, 0.0001)
    tropical_cusp_two = (30.0, 35.64, 42.20, 34.97, 44.26, 47.83)
    for system in range(6):
        houses = (D * 12)()
        assert lib.vv_houses(date, 28.6139, 77.2090, system, 1, houses) == 0
        for k in range(6):
            check_longitude(houses[k + 6], houses[k] + 180, 0.001)
        assert lib.vv_houses(date, 28.6139, 77.2090, system, 0, houses) == 0
        check_longitude(houses[1], tropical_cusp_two[system], 0.015)
        if system < 2:
            for k in range(1, 12):
                check_longitude(houses[k], houses[k - 1] + 30, 0.001)
    assert lib.vv_houses(date, 80, 10, 2, 1, (D * 12)()) == -3

    for body in range(10):
        position = Position()
        assert lib.vv_position(date, body, ct.byref(position)) == 0
        assert 0 <= position.longitude < 360 and abs(position.latitude) < 30 and position.distance > 0
    sirius = Position()
    assert lib.vv_named_star_position(date, b'Sirius', ct.byref(sirius)) == 0
    check_longitude(sirius.longitude, 104.416, 0.015)
    assert abs(sirius.latitude + 39.614) < 0.015
    assert lib.vv_named_star_position(date, b'Unknown', ct.byref(sirius)) == -1

    # JUP365 geometric vectors and Horizons apparent positions at the same UT.
    for moon, expected in enumerate(((306982, 258401, 127943), (-658920, -80634, -54505),
                                     (-1057183, 172654, 66267), (-803601, 1548436, 717855))):
        vector = (D * 3)()
        assert lib.vv_jovian_moon_position(date, moon, vector) == 0
        assert all(abs(a - b) < 3 for a, b in zip(vector, expected))
    for asteroid, (longitude, latitude) in enumerate(
            ((287.6802, -1.2926), (248.2430, 40.3890), (156.9447, .2223),
             (92.2167, 1.2769), (19.3616, 1.1740))):
        position = Position()
        assert lib.vv_asteroid_position(date, asteroid, ct.byref(position)) == 0
        check_longitude(position.longitude, longitude, .001)
        assert abs(position.latitude - latitude) < .001
    # Outside the fitted window the L1.2 theory takes over: Io stays about
    # 422,000 km from Jupiter. Outside the planetary range there is none.
    vector = (D * 3)()
    assert lib.vv_jovian_moon_position(jd('2019-01-01'), 0, vector) == 0
    assert 415000 < math.sqrt(sum(v * v for v in vector)) < 430000
    assert lib.vv_jovian_moon_position(jd('2700-01-01'), 0, vector) == -1
    assert lib.vv_asteroid_position(jd('2040-01-01'), 0, ct.byref(Position())) == -1
    for small_body in range(5, 13):
        position = Position()
        assert lib.vv_asteroid_position(date, small_body, ct.byref(position)) == 0
        assert 0 <= position.longitude < 360 and position.distance > 0
    assert lib.vv_asteroid_position(date, 13, ct.byref(Position())) == -1


if __name__ == '__main__':
    main()
