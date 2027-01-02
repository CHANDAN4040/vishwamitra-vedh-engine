# Planet, Moon and event verification

The January 2027 audit uses the offline precision pack and fixed test
fixtures. The regular tests require no network connection.

## Positions

The existing Horizons suite compares 42 TT epochs for each of ten targets.
The additional tests/sky_2027.json records the first of every month in
2027 at 00:00 TT. The 120 new rows were obtained from JPL Horizons API 1.2
with the observer, target IDs, quantities and flags from the query in
tools/generate_horizons_reference.py. Each row is TT Julian day, geocentric
astrometric ICRF right ascension and declination (degrees), and range (AU).
Setting Delta T to zero for these calls preserves the supplied TT epoch.
Mars through Pluto refer to system barycentres.

Maximum angular differences in the new samples were 1.509 milliarcseconds
for the Moon and below 0.006 milliarcseconds for each other target. The
maximum range difference across the 120 samples was below 2 metres.
These are sampled differences for the precision pack. The regression
bounds in tests/check_horizons.py also accommodate the compact pack.

## Events

The event fixture uses the 2027 USNO phases and seasons endpoints listed
in the JSON. The default Delta T model is active. All 49 lunar phases and
four equinoxes/solstices were found. USNO publishes UT rounded to minutes.
Absolute differences from those labels in seconds were as follows.

| Event | Mean | Maximum |
|---|---:|---:|
| Lunar phases | 16.08 | 39.27 |
| Equinoxes and solstices | 13.83 | 18.89 |

Six phase offsets exceeded 30 seconds. Rounding alone does not explain
these. As a separate comparison at the same TT, the maximum phase offset
against Swiss Ephemeris 2.10.03 (Moshier) was 3.23 seconds or less.
The USNO comparison has a 60-second tolerance. It cannot establish
subsecond absolute accuracy.

## Season model comparison

For each year from 1550 through 2640 in ten-year steps, search within six
days of March 21, June 21, September 21 and December 21 for the apparent
solar longitudes 0, 90, 180 and 270 degrees. Convert each engine UT result
to TT with vv_delta_t. Independently solve the same longitude in TT with
Swiss Ephemeris swe_calc, Sun, Moshier, apparent tropical coordinates.
Compare 440 absolute time differences.

| Solar nutation model | Mean seconds | Maximum seconds |
|---|---:|---:|
| Previous four terms | 2.038 | 8.360 |
| Full IAU 2006/2000A | 0.659 | 2.779 |

Swiss Ephemeris was used externally for verification only. These figures
measure agreement between models. They exclude uncertainty in historical
and future Earth rotation. The routine now uses the full series also used
by vv_calc. The lunar alignment routine is unchanged.
