# Pack-free fallback accuracy

Enable the fallback with `vv_set_fallback(1)` when the normal ephemeris
is unavailable. The high-accuracy part covers 1550 through 2649 for
apparent geocentric positions of the Sun, Moon and planets through Pluto.
The regular ephemeris retains priority wherever it covers the date.
Heliocentric and barycentric vector requests require ephemeris data.

The model uses truncated VSOP87E barycentric series for the Sun and
Mercury through Neptune, including the Earth observer and its velocity.
It solves light time and applies annual aberration and solar deflection.
A Moshier DE404 lunar series with light time and a smooth DE440 adjustment
serves the Moon. Small DE440 residual fits adjust Mars, Saturn, Uranus
and Neptune. Pluto uses a separate compact DE440 fit. The older wide-range
fallback remains available outside the calibrated interval.

## Validation

These are differences from the engine's DE440 reference pack, evaluated
at 2,400 stratified dates per body across 1550–2649. Longitude is weighted
by the cosine of latitude. The statistics describe those comparison
samples and their distance from the reference ephemeris.

| Body | Previous maximum difference | New maximum difference |
| --- | ---: | ---: |
| Sun | 80.83″ | 0.32″ |
| Moon | 477.33″ | 0.50″ |
| Mercury | 96.37″ | 0.43″ |
| Venus | 117.75″ | 0.61″ |
| Mars | 688.31″ | 0.74″ |
| Jupiter | 141.64″ | 1.00″ |
| Saturn | 332.12″ | 0.05″ |
| Uranus | 1,508.26″ | 0.02″ |
| Neptune | 915.93″ | 0.02″ |
| Pluto | 2,813.41″ | 0.02″ |

On a second sample of 160 dates, the maximum discrepancies in tithi and
nakshatra boundaries were 1.11 seconds and 0.68 seconds, respectively.
The extra compiled Linux x86-64 library data and code used about 0.71 MiB.

The cross-platform fallback test compares both coordinates over the full
span, checks tithi and nakshatra boundaries and exercises chart and
panchang calls without the data file.

## Coefficient sources

- [VSOP87E catalogue](https://cdsarc.cds.unistra.fr/viz-bin/cat/VI/81).
  Use `tools/generate_vsop87_fallback.py` with the published `VSOP87E.*`
  files to regenerate the truncated tables.
- Run `tools/generate_analytic_adjustments.py` with a built native library,
  its core DE440 pack and the same VSOP87E files. It fits the corrections
  in a common frame and handles an already-adjusted Moon.
- [Third-party credits and licence](../THIRD-PARTY.md) for the Moshier
  coefficients and the planetary data sources.
