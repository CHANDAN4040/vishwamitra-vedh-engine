# Scientific extensions

## Time-dependent lunar silhouettes

`vv_solar_contacts_profile_series` interpolates between silhouettes sampled at
ordered UT1 epochs for one site. This extends the fixed-profile contact
solver. The supplied epoch interval must include the eclipse peak and the
contacts. An incomplete interval returns `VV_INVALID`. The solver searches
the phases adjacent to the specified peak and returns the four principal
contacts. Individual Baily's-bead times require a separate search.

Generate profiles with `tools/eclipse_profiles.py lunar` as in
[ECLIPSE_PROFILES.md](ECLIPSE_PROFILES.md), repeating `--utc` and adding
one `--dut1` value in seconds for each UTC epoch. The JSON contains
`ut1_jd`, `samples`, and `limb_m`. Flatten `limb_m` in row order before
passing it to the native call. Source UT1−UTC values for each epoch from IERS.
The Dallas demonstration used LOLA/DE440 silhouettes at 17:10, 18:42:38
and 20:15 UTC on 8 April 2024.

## Earth orientation and close encounters

`vv_eop_tidal_correction` evaluates IERS Conventions (2010) Tables 5.1a/b,
8.2a/b and 8.3a/b from TT and UT1. It returns polar motion in arcseconds,
UT1 in seconds and LOD in milliseconds. The LOD term is derived from the
negative time derivative of the UT1 correction. `vv_set_eop_tides(1)` adds
them to interpolated EOP rows; 0 is the default. Apply the option to
tide-free daily tables like IERS finals2000A. Long-period terms already
included in the published values stay out of the correction.

The tables can be regenerated from the numerical transcriptions of
[Orekit][orekit] (tab8.2ab.txt, tab8.3ab.txt and tab5.1a.txt under the 2010
conventions directory) and [DSOlab][libration] (libration.cpp), using
`python tools/generate_eop_tides.py DIRECTORY`. See [IERS chapter 5][iers5]
and [IERS chapter 8][iers8] for definitions and coefficient provenance.

`vv_set_earth_j2(1)` enables the exterior quadrupole term in the numerical
minor-body integrator, with constants from [JPL D-32296][jpl]. It uses Earth's
pole of date and invalidates cached integrations when the setting changes.
The Apophis 2029 reference case shifts closest approach by roughly 0.04 s
and 0.10 km with the option enabled. Other model residuals remain in that
comparison. The default point-mass integration is preserved.

## Optional Gaia DR3 catalogue and formal uncertainty

Export a CSV from the [ESA Gaia Archive][gaia] using ADQL:

```sql
SELECT source_id, ra, dec, pmra, pmdec, parallax, radial_velocity, phot_g_mean_mag
FROM gaiadr3.gaia_source
WHERE phot_g_mean_mag <= 6
ORDER BY source_id
```

`python tools/make_gaia_pack.py gaia.csv gaia.vvg` creates the compact,
sorted `VVGAIA01` pack and a companion metadata file. The offline native API
`vv_gaia_catalogue_row` looks up decimal source IDs without a floating-point
round trip. `vv_gaia_star_position` propagates a record from J2016.0 using the
existing apparent-position machinery. The archive query returned 6,764 rows in
the verification run. Pack availability and validity of proper motions vary
by source.

The Gaia source table publishes five astrometric standard errors and ten
correlations. Reconstruct the covariance as
`C[i,j] = correlation[i,j] * sigma[i] * sigma[j]`, in the order RA*cos(Dec),
Dec, parallax, pmRA*cos(Dec), pmDec. Pass the 15 upper-triangle values in
row order to the native `vv_star_covariance_epoch`. It propagates the formal
5D covariance into the 2D apparent tangent plane, with radial velocity held
fixed. Catalogue systematics and radial-velocity uncertainty need a separate
error budget. For example, propagating the archive covariance of source
5850333868501248 to UT JD 2461041.5 gave principal standard deviations
of 0.685 and 0.584 mas. Credit ESA/Gaia/DPAC and follow the
[Gaia DR3 citation and acknowledgement instructions][gaia-credit].

## Satellite reference residuals

`tools/measure_reference_errors.py` reports RMS, p95 and the largest
sampled error. A satellite input may be GPS-time SP3 in an IGS or ITRF
terrestrial frame, or JSON with a named source and a `samples` array of
`utc_jd` and `position_km` entries. A stellar JSON sample specifies
`source_id`, `ut_jd`, `longitude_deg` and `latitude_deg` in apparent
mean ecliptic-of-date coordinates.

```sh
python tools/measure_reference_errors.py LIBRARY REFERENCE.sp3.gz \
  --ephemeris DE440.vvd --eop finals2000A.data \
  satellite GPS.tle --frame ITRS --sp3-prn G16
```

For example, comparing CelesTrak TLEs retrieved on 20 December 2026 to the
[ESA navigation office rapid orbit product][esa-sp3] for 19 December 2026
gives the following distinct sample residuals over 289 epochs each. These
values are tied to each element set and reference period. Use observations
from the relevant orbit and epoch for a new estimate.

| Satellite | TLE epoch day of 2026 | RMS (km) | p95 (km) | Sample maximum (km) |
| --- | ---: | ---: | ---: | ---: |
| GPS G16 | 353.59834010 | 3.258 | 3.584 | 3.602 |
| GPS G22 | 354.00722595 | 0.903 | 1.207 | 1.242 |

[orekit]: https://github.com/CS-SI/Orekit/tree/develop/src/main/resources/assets/org/orekit/IERS-conventions/2010
[libration]: https://github.com/DSOlab/iers2010/blob/master/src/lib/eop/libration.cpp
[iers5]: https://iers-conventions.obspm.fr/chapter5.php
[iers8]: https://iers-conventions.obspm.fr/chapter8.php
[jpl]: https://planetarydata.jpl.nasa.gov/img/data/m3/CH1M3_0002/EXTRAS/LunConstantsModels_2005_jpl_d32296.pdf
[gaia]: https://gea.esac.esa.int/archive/
[gaia-credit]: https://gea.esac.esa.int/archive/documentation/GDR3/Miscellaneous/sec_credit_and_citation_instructions/
[esa-sp3]: https://navigation-office.esa.int/products/gnss-products/2449/ESA0OPSRAP_20263530000_01D_05M_ORB.SP3.gz
