# Additional engine calculations

## Sphutas

`vv_sphutas` evaluates six sidereal longitudes for a UT instant and site.
Tri is the sum of the ascendant, Moon and Gulika. Chatur adds the Sun to
Tri, and Pancha adds Rahu to Chatur. Prana, Deha and Mrityu use five times
the ascendant plus Gulika, eight times the Moon plus Gulika, and seven
times Gulika plus the Sun, respectively. Results are wrapped into
0–360 degrees.

`VV_SPHUTA_KERALA` uses Mandi from the Kerala ghatika rule. The three
Gulika alternatives use the start, midpoint or end of Saturn's part of
the day or night. A separate flag selects the mean or true Rahu. The
arithmetic follows Prasna Marga chapter 6 and B. V. Raman's commentary.

## Graha arudhas

`vv_graha_arudhas` returns one sign per graha for any supported varga. It
projects the graha's position through its own sign, applying the tenth-sign
exception when the preliminary result is in the first or seventh from
the starting sign. For planets owning two signs, it uses the engine's
Jaimini sign-strength rules and takes the stronger sign. Rahu and Ketu
use Aquarius and Scorpio respectively. The method and D1 reference
follow P. V. R. Narasimha Rao, *Vedic Astrology: An Integrated Approach*,
sections 9.5 and 9.8.

## Kota Chakra

`vv_kota_chakra` returns a birth star and pada, Kota Swami from the Moon's
birth sign, Kota Paala from the pada table, and nine graha rows for a
transit date. The 28 positions rotate from the birth star through the
Bahya, Prakara, Madhya and Stambha sectors. The paths reverse for
retrograde grahas. The separate Abhijit sector has no ordinary pada and
takes Venus as Kota Paala. The placement rules and this Abhijit convention
are described in the [Kota Cakra notes](https://www.indiadivine.org/content/topic/1492433-kota-cakra/).
The 27-star Paala table follows the conventional assignments in PyJHora.

## Natural lunar apsides

`vv_interpolated_lunar_apsis` returns natural perigee (0) or apogee (1)
as a longitude, latitude and distance. It locates actual distance extrema
with `vv_next_lunar_apsis`, unwraps longitude and uses a shape-preserving
cubic interpolation across the two extrema on each side. At the
ephemeris boundary, a state requires those bracketing extrema. It returns
`VV_NO_EVENT` when they are unavailable.

The regression includes 60 exact-extremum checks and four fixed
reference points computed independently with SciPy's
`PchipInterpolator`. A local comparison across 256 dates agreed with
the same SciPy interpolation to within 2e-13 degrees. This is the engine's
own interpolation of its lunar ephemeris. Swiss Ephemeris uses its own
natural-apsis calculation.
