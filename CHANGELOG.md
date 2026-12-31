# Changelog

## 1.2.0 (2027-01-01)

- Data packs: CMake builds and the Python wheel now carry the High Precision
  DE440 pack (134 MB, a 54 MB wheel); `VV_USE_PRECISE=OFF` keeps the 23.5 MB
  Lite pack. The npm package stays on Lite.
- The binding parity values are checked with both packs.

- Add 101 selected Mercury house premises and the printed weighted Mercury reference calculation (pp. 541–588); preserve caller assessments and document scope.

- Add 107 selected Saturn house premises from printed Lal Kitab pp. 599–644, including annual placements and caller assessments.

- Add 60 selected Rahu house premises from printed Lal Kitab pp. 651–693, including annual placements and caller assessments.

- Add 67 selected Ketu house premises from printed Lal Kitab pp. 701–748, including annual placements and caller assessments.

- Extend Mars with six residual placement premises and five explicit
  caller-assessed uttam/house-manda conditions; preserve existing API numbers.

- Add an initial 72 Mars house structural premises, caller-assessed masks,
  and regression coverage; full source review remains in progress. Correct
  fifth-house occupancy to the ninth house as printed on p. 508. Add ninth-house
  Moon/Venus drishti, sixth-house awake/kayam and tenth-house no-ordinary-aspect checks.
  Index the full 12-row alternative fifth-house Mars drishti table (p. 506).

- Add 83 selected source-linked Venus Phaladesh premises covering all
  twelve houses, with explicit contextual masks and annual placement checks.

- Complete all 26 Lal Kitab Rajayoga placement rows from the original
  Urdu edition and correct displaced entries in the Hindi transcription.

- Resolve Lal Kitab lower Rajayoga row 6 from the original Urdu table,
  including the six remaining grahas in A-marked houses.

- Evaluate the selected third-house Jupiter rules, including contextual
  assessments, conditional placements and the annual return to house 3.

- Evaluate the selected Lal Kitab second-house Jupiter conditions,
  with explicit manda and uttam inputs.

- Evaluate the selected first-house Jupiter placement and age criteria,
  including the printed Varshphal table example for Saturn.

- Add the explicit Moon/Venus and Mercury/Ketu placement conditions and
  distinguish the two directions of Mars–Saturn aspect in Lal Kitab.

- Evaluate the chart-dependent conditions in the Lal Kitab Saturn
  eye passage, alongside the existing explicit target houses.

- Evaluate nine explicit house-specific Lal Kitab multi-graha criteria
  from the larger conjunction readings.

- Index the 60 dedicated larger graha-group headings and look up
  individual, pair and group reading pages for a chart's twelve houses.

- Evaluate the named lunar, Mercury and Saturn conditions in the
  Lal Kitab Sun–Jupiter conjunction reading.

- Detect the printed Lal Kitab Mars nek/bad pairs, named companions,
  and the condition for Mars in house 10.

- Index all two-graha Lal Kitab readings and evaluate the Sun–Jupiter
  conjunction's twelve house-specific year endpoints.

- Match the Lal Kitab grahaphal, rashiphal and neech table against a
  chart, retaining overlapping entries and the separate wealth note.

- Add the Lal Kitab reference houses for income, expenditure and savings
  and the selected kayam and isolated pairs from the wealth chapter.

- Add the 1952 Lal Kitab marriage flags for the Venus-in-4 year list,
  its Varshphal obstruction, and the lone Saturn-in-6 caution.

- Detect Lal Kitab upay contexts from chart placements and the supplied
  manda assessment, and report helper grahas for every active case.

- Add the traditional helper-graha selection rules for manda Rahu or
  Ketu, the papi pair, and the Moon–Venus case, with rashiphal filtering.

- Add Saturn’s explicit eye targets and Mercury’s Tote Ki 35 graha
  references from the 1952 Lal Kitab text.

- Add the children-related annual reference house from the Lal Kitab
  Varshphal chapter, including the fallback to annual Ketu.

- Add the Lal Kitab palm-sign chart conversion and the twelve traditional
  property-direction references, including wall and courtyard distinctions.

- Index all 108 individual Lal Kitab Phaladesh readings by graha and
  house using the printed page numbers of the 1952 Pancholi transcription.

- Add Lal Kitab sunrise-weekday and birth-time graha references and
  the traditional upay table and recurrence metadata.

- Identify the 17 unambiguous rajayoga placement rows in the 1952 Lal
  Kitab tables, preserving the tables' row numbers in the returned masks.

- Add the two Lal Kitab remainder-based rules for annual graha effect houses,
  including the ordinary rule's fallback for vacant natal houses.

- Add Lal Kitab's special Mercury and Saturn drishti targets, and filter the
  placement rin indications by the afflicted grahas assessed as manda.

- Add monthly, daily, hourly, minute, second, night and daylight subcharts
  from the Lal Kitab Varshphal examples.

- Add the Lal Kitab rules of the 1952 edition: graha relations, house
  attributes and pakka ghar, drishti, sleeping grahas and houses, rin,
  teva types, kayam and masnui grahas, deceptive (dhokha) grahas and the
  minor-chart house table.

- Add Lal Kitab Varshphal (1952 table, years 1–120), the 35-year graha
  cycle with intermediary periods, Varshphal month numbers and chart
  rotation. Eleven transcription cells that break the table's structure
  are corrected.

- Fix the heliacal rising search reading an unset bound when no later
  conjunction is found, and report an error instead of unset coordinates
  from crescent visibility. The build is now free of -Wall -Wextra warnings.

- Add Prasna Marga sphutas, graha arudhas, Kota Chakra and interpolated
  natural lunar apogee and perigee.

- Read native DAF/SPK kernels in IEEE formats with segments of types 2, 3 and 21.

- Add eleven sign-dasha schedules, shared antardashas, and selectable
  traditions for Sudasa, Chakra, Varnada and Navamsa.
- Add Gandanta, Vargottama and Pushkara checks, and Shodhya Pinda reductions.

- Add eight BPHS conditional graha dashas with a separate applicability
  check and the existing five levels of subdivision.

- Improve pack-free astronomy with VSOP87E, the Moshier lunar series and
  compact DE440 adjustments over 1550–2649.

- Add daily Durmuhurta, Varjyam, Amrit Kaal and five named yoga windows,
  plus birth-relative Tarabala and Chandrabala filters in muhurta search.

- Add an optional JPL Cartesian Earth pack for minor-body dynamics, closest
  approach and Earth MOID. Use analytic planetary rates for approach timing.
  Benchmark the pack, asteroid perturbations and Earth J2 against JPL cases.

- Compute geometric Baily’s bead intervals from time-dependent lunar profiles.
- Support the cometary Marsden time shift DT and propagate orbital uncertainty
  with Gaussian Monte Carlo samples, including close-approach quantiles.

- Time-dependent lunar silhouettes for local solar contacts.
- Optional IERS subdaily tides and Earth J2, Gaia DR3 catalogue packs and
  stellar covariance, satellite reference residuals, and regional festivals.

- Local solar contacts can use an optional lunar silhouette and terrain
  skyline. Includes an offline profile generator and a NASA LOLA-based case.

- Native pack, asteroid and EOP updates are synchronised with calculations;
  each call uses a consistent data view. Run the full native test suite on
  an Intel macOS CI runner as well as Apple Silicon.

- Preserve time conversion precision in either order of a two-part Julian
  date. Report IAU 2000B only when the calculation applies nutation, and
  carry Bulletin A UT1 errors and prediction status into uncertainty results.

- Faster without changing results: Placidus houses 3x (25 to 8.5 us) and
  rise, set and transit searches 5x (162 to 31 us), so 31 Hindu days take
  6.4 ms instead of 34; both now as fast as or faster than Swiss Ephemeris.
- Audit: a coverage baseline (91.4 % of lines) and tests for the 24 public
  functions and the `bd_` aliases that no test called.
- Comparative benchmark (`docs/BENCHMARK.md`, `.github/workflows/benchmark.yml`,
  `tools/compare_speed.py`): accuracy against DE440 beside Swiss Ephemeris and
  Astronomy Engine, apparent places against Horizons/SOFA, and speed of the
  same work in all three engines, reproducible from one workflow.
- Platforms: CI now builds and tests the engine on Linux, macOS and Windows
  on x86-64 and ARM64, runs the C checks on big-endian s390x and 32-bit
  ARMv7 under qemu, and runs the Python, Java and Dart bindings on Linux,
  macOS and Windows; a native C parity check holds every platform to the
  bindings' reference values.
- Security: libFuzzer targets for every public function and every parser
  (`fuzz/`), CI jobs running the whole suite under ASan/UBSan, a TSan
  concurrency test, and a fuzz job. Fixed what fuzzing found: Hijri overflow
  and wrong leap years before 1 AH; NaN charts from a user ayanamsa at an
  absurd epoch; TLE fields read as huge or NaN and an unbounded deep-space
  integration; OMM epoch overflow; NaN annual moments in the mudda dasha;
  weekdays of day numbers beyond 1e8. All now return VV_INVALID.
- Precision modes, per call: `VV_FLG_IAU2000A` gives true-of-date places
  with IAU 2006/2000A nutation (outer planets against Horizons/SOFA: 17-21
  mas to 4-5 mas at 1600/2600); `VV_FLG_STRICT` refuses the fallback
  theories even when switched on; `vv_calc_ex` reports what a result rests
  on (Delta T model or caller's value, 2000B nutation, fallback, long-term
  precession); `vv_fallback_used` tells callers of the other APIs when the
  fallback served them. Default results are unchanged.
- Data packs carry their SHA-256 in a 48-byte trailer (earlier engines
  ignore it): truncated packs are rejected at load, `vv_data_verify`
  checks a loaded pack, `vv_set_data_check` can require verification at
  load, and `vv_data_pack_count` / `vv_data_pack_info` describe the loaded
  packs. Windows now memory-maps packs as POSIX does. Manifest version 2
  adds each channel's records, terms and SHA-256; `tools/check_data_pack.py`
  checks a pack and its sidecar.
- Faster: apparent positions about 2x (3.1 to 1.5 us), charts 2.3x,
  Hindu days 2.8x, with results unchanged to 1e-8 degree: precession
  interpolated between whole days, nutation terms by angle addition, one
  TDB lookup per position. A loss of precision in the ecliptic pole of the
  precession matrix (up to 0.4 mas within a year of J2000) is fixed.

- Festivals: `vv_tithi_observance` (a tithi of a lunar month by its
  karmakala: sunrise, purvahna, madhyahna, aparahna, pradosha, nishita,
  arunodaya or moonrise), `vv_festival` (26 presets, North Indian and
  Smarta, with the Bhadra rule for Holika Dahan and Raksha Bandhan) and
  `vv_next_ekadashi` (Smarta and Vaishnava). All 44 Drik Panchang dates
  checked for 2025-2026 agree.
- Regional solar calendars: `vv_solar_date` (Tamil, Malayalam, Odia,
  Bengali month-start rules).
- Civil calendars: Indian national (Saka), tabular Hijri, Nanakshahi;
  regional Julian-Gregorian switches (`vv_gregorian_switch`,
  `vv_julday_switch`, `vv_revjul_switch`).

- Vargas 5 (panchamsha), 6 (shashthamsha), 8 (ashtamsha) and 11
  (rudramsha) after P. V. R. Narasimha Rao's rules; `vv_varga_ex` and
  `vv_varga_chart_ex` with parivritti schemes for any division 1-300.
  `vv_varga` keeps BPHS results for every division it had. Named
  schemes: Somanatha, Jagannatha drekkana, Kashinatha hora, nadi navamsha.
- `vv_combustion` and `vv_combustion_orbs` (asta with the Surya Siddhanta
  orbs or any), `vv_graha_drishti` (BPHS ch. 26 sign aspects, with partial
  and node aspects as options). Sources in docs/JYOTISH_SOURCES.md.

- NEOs: `vv_moid_elements` and `vv_moid` (minimum orbit intersection
  distance, every local minimum polished by Newton's method; the number of
  minima and the second least) and `vv_close_approach_uncertainty` (an
  orbit covariance mapped to the time of closest approach and the modified
  target plane: sigma of time and distance, xi/zeta with their sigmas and
  correlation, the 3-sigma least and greatest distance). Planet orbits
  for the MOID use the Sun's GM alone, as JPL does. Against JPL's SBDB and
  CAD: Earth MOIDs within 1.4e-5 AU, CAD 3-sigma ranges within 0.2-1.4 %.
- `vv_set_orbit_covariance` takes A1, A2, A3 (rows 6-8) as JPL estimates
  them, and `vv_orbit_covariance_at` maps them with the elements.

- Satellites from any element set as text (`vv_sat_state`,
  `vv_sat_elements`, `vv_sat_observe`, `vv_sat_next_pass`): TLEs with an
  optional title line and Alpha-5 catalogue numbers, and CCSDS OMM 2.0 in
  KVN, XML, JSON or CSV as Celestrak and Space-Track publish them (SGP4
  mean elements only; other theories, frames and time systems are
  refused). States in TEME, ITRS (GMST 1982 at UT1, polar motion with s',
  the length of day) or GCRS (IAU 2006/2000A). Observations apply UT1 and
  the pole from a loaded IERS table, optional refraction and light time,
  topocentric RA/Dec, a conical umbra and penumbra (sunlit fraction), the
  Sun's altitude from the ephemeris and the phase angle; flags say when UT1
  or the pole are modelled. Passes add culmination azimuth and range and
  the start and end of naked-eye visibility, and find grazing passes
  between search steps. Against ERFA (tests/satellite_frames_cases.json):
  0.4 micrometre in position, 0.00002" in angles; Vallado's Appendix C
  TEME-to-ITRF example within 9 mm (ERFA itself differs from it by as
  much). `vv_satellite`, `vv_satellite_look` and `vv_next_satellite_pass`
  are unchanged.

- Stars follow SOFA's ICRS-to-apparent chain: the missing IAU 2006 frame
  bias (about 23 mas) is now applied in `vv_precess_icrs`, aberration is
  relativistic from the Earth's barycentric velocity (was the classical
  formula with eccentricity terms), and the Sun's deflection uses the
  Earth's actual heliocentric distance. Space motion is SOFA's rigorous
  one (Doppler and light-time terms, as starpm). Apparent places now agree
  with SOFA within 0.2 mas over 1600-2600 (were 25-40 mas off). Star-
  anchored ayanamsas move by the same few mas.
- New `vv_star_position_epoch` for catalogues at other epochs (Gaia DR3
  J2016.0, DR2 J2015.5, Hipparcos J1991.25), within 0.19 mas of SOFA.
- The star catalogue now carries HYG v4.1 parallaxes and radial velocities
  (`vv_star_catalogue_motion`); `vv_named_star_position` applies them.
- tests/star_cases.json is regenerated with SOFA (pyerfa and DE440) in
  place of the earlier straight-line model with Moshier's Sun.

- New `vv_besselian_elements`: Besselian elements of a solar eclipse at any
  TT instant (x, y, d, l1, l2, mu on the ephemeris meridian, tan f1, tan
  f2) with NASA's lunar radii k1 = 0.272488 and k2 = 0.272281. Against
  NASA's published elements for 2017 August 21, 2024 April 8 and 2026
  August 12 (t0 +- 2 h): x within 9.5e-5 Earth radii, y 2.6e-5, d 1.7e-5
  degrees, l1 1.7e-5, l2 5e-6, mu 4.4e-5 degrees.

- Minor bodies: non-gravitational forces (`vv_set_nongrav` with the
  comets' water-ice g(r), `vv_set_nongrav_law` with any Marsden g(r), as
  for Yarkovsky drift), close approaches (`vv_next_close_approach`: time,
  distance and relative speed to the Sun, Moon, a planet or the Earth) and
  orbit covariance (`vv_set_orbit_covariance`, `vv_orbit_covariance_at`:
  cometary-element covariance in JPL order propagated linearly through the
  integrated orbit). Against JPL Horizons: 2P/Encke within 11 km over 2.2
  years (216 km without its forces), Apophis within 56 km over 8 years, the
  2029 Apophis flyby within 2.3 s and 6 km.

- New `vv_uncertainty_ex`: the error budget of a geocentric position, each
  term measured or published and NaN otherwise: data pack against DE440
  and apparent place against JPL Horizons (measured maxima), the standard
  error of Delta T, and its effect on the body and on Earth's rotation
  (houses, ascendant, rise and set), with flags for observed, fixed and
  predicted Delta T and for cases without a measured limit.
- `vv_uncertainty` keeps its signature but now uses the same sources: the
  fit term is the measured maximum per body (was a flat 0.1"); the Delta T
  term follows Morrison and Stephenson (2004) to 1950 (about 20 s in
  1300-1600; the old 0.8 t^2 rule, valid for 1000 BCE-1200 CE, gave 2.5 s
  for 1650) and Huber's prediction error from 2005 (4.9 s in 2026, 48 s in
  2100; it was 1.5 s and about 110 s). The Espenak-Meeus model itself gives
  75.1 s for 2026 and the SMH 2016 one 71.4 s.

- Apparent positions of the planets, Pluto and minor bodies now include
  the Sun's gravitational light deflection (IERS Conventions, as SOFA
  `ld`), as Swiss Ephemeris applies by default. It moves a body by up to
  1.75" at the solar limb and a few mas at quadrature; near conjunction
  the error against an independent reference falls from up to 0.49" to
  under 0.05". Astrometric places (`VV_FLG_NOABERR`) and the Moon are
  unchanged. `vv_positions` takes about 0.012 ms longer.
- New end-to-end check against JPL Horizons, `tests/check_horizons.py`
  (`tools/generate_horizons_reference.py`): 10 bodies at 42 TT dates
  1600-2600, astrometric ICRF and apparent places of date (built the SOFA
  way from Horizons' astrometric ones, since Horizons' own apparent places
  use IAU 1976/1980 precession, up to 2" off at 1600 and 2600).

- Earth orientation by the IAU 2006/2000A conventions (CIO based), new and
  separate from the chart pipeline, which still uses IAU 2000B nutation
  and equinox-based sidereal time and does not change:
  `vv_nutation_iau2006a` (1365-term IAU 2000A nutation with the IAU 2006
  adjustments), `vv_cip` (X, Y and the CIO locator s),
  `vv_earth_rotation_angle`, `vv_gast_iau2006a`,
  `vv_celestial_to_terrestrial` (GCRS to ITRS with polar motion, s′ and
  celestial pole offsets) and `vv_celestial_to_terrestrial_utc` (TT, UT1
  and the pole from a loaded IERS table, flagged `VV_TIME_POLE_MODEL`
  where the table has none). Against ERFA: matrices identical, nutation
  within 1e-9 µas, ERA and GAST within 1e-4 µas.
- IERS tables: `vv_eop_full` adds the celestial pole offsets dX and dY;
  values between rows are now four-point Lagrange interpolations (IERS
  Conventions 2010) instead of linear, still linear at the ends of a
  table and across gaps. Delta T from a loaded table changes by under a
  millisecond.

- New `vv_time_convert`: two-part Julian days between UTC, TAI, TT, TDB
  and UT1, as SOFA/ERFA do it: UTC with the 1960-1971 drift rates and
  every leap second (known through June 2027, IERS Bulletin C 72), TDB
  from the full Fairhead-Bretagnon series, UT1 from a loaded IERS table
  or the Delta T model. Flags say when a result rests on the Delta T
  model, on UTC taken as UT1 before 1960, or on an unannounced leap
  second. Against ERFA: UTC/TAI/TT within 1e-14 s, TAI to UTC 1e-10 s,
  TDB exact to the last bit.
- New `vv_tdb_minus_tt_at`: TDB - TT with the 787-term series and the
  observer terms at a site (within 4 ns of ERFA `dtdb` with the model's
  UT1). The internal geocentric TDB - TT replaces the seven-term USNO
  Circular 179 expression (10 microseconds) with the same series.
- Ephemeris lookups now use TDB. The data pack's coefficients are fitted
  against the JPL ephemerides' own time argument, TDB, but were read at
  TT, up to 1.7 ms early or late (about 50 m for the Earth's barycentric
  position, 1.7 m for the Moon's geocentric one). Every coefficient read
  now adds TDB - TT (eight largest series terms, within 10 microseconds,
  interpolated between daily nodes). The pack is unchanged. Against
  DE440 read at TDB, the Moon's p95 angle error falls from 0.0062" to
  0.0060"; other bodies change below 0.0001". Positions shift by up to
  about 1 mas; tests/binding_parity.tsv is regenerated (tithi and eclipse
  times move by up to 2.9e-8 day). `vv_positions` takes about 0.015 ms
  longer per call.
- `vv_utc_to_jd` and `vv_jd_to_utc` keep their behaviour (UTC before 1972
  taken as UT1).

- Tajika annual chart: new `vv_sahams` (36 sahams, within 2' of
  Jagannatha Hora), `vv_harsha_bala` and `vv_pancha_vargiya_bala`,
  `vv_tajik_yogas` (Ikkavala and Induvara, and a pair table of the other
  fourteen yogas as `enum vv_tajik_yoga` bits), `vv_mudda_dasha` and
  `vv_patyayini_dasha` with their antardashas. PVR's examples 119 and 122
  match.
- New `vv_sthira_dasha`, `vv_shoola_dasha` and `vv_shoola_antardasha`
  (Jaimini, PVR ch. 22-23).
- New `vv_argala` (argala and virodhargala on each sign) and
  `vv_ishta_kashta` (Ishta and Kashta phala from the shadbala).
- New `vv_sarvatobhadra` (vedha on the 28 nakshatras and 12 signs),
  `vv_kalanala` (Surya Kalanala chakra) and `vv_shoola_chakra`.
- New `vv_shayanadi`: Shayanadi avasthas with their sub-states.

- New `vv_narayana_dasha` and `vv_narayana_antardasha`: Jaimini Narayana
  dasha (PVR / Sanjay Rath rules: stronger of lagna and 7th, footedness,
  Saturn and Ketu exceptions, the stronger lord of Vrishchika and Kumbha).
  Matches both worked examples of PVR's book and Jagannatha Hora.
- New `vv_kalachakra_dasha` and `vv_kalachakra_antardasha`: Kalachakra
  dasha from the Moon's nakshatra pada. Matches PVR's book examples.
- New `vv_special_lagnas`: bhava, hora, ghati and vighati lagnas,
  pranapada, sree, indu and varnada lagnas, Bhrigu bindu, yogi and
  avayogi points and planets. Matches Jagannatha Hora within 2'.
- New `vv_avasthas`: Baladi, Jagradadi, Deeptadi and Lajjitadi avasthas
  of the seven planets (BPHS 45), the last two as bit sets.
- `VV_MOOLATRIKONA_BY_SIGN`: added to the mode of `vv_shadbala` and
  `vv_bhava_bala`, counts moolatrikona by the whole sign as V. P. Jain
  does; his worked example now matches in saptavargaja, totals and 11 of
  12 bhava balas.
- Saturn, Uranus and Neptune magnitudes as Swiss Ephemeris gives them
  (Saturn's ring tilt the mean of the tilts to Earth and Sun, Uranus
  -7.16, Neptune's phase curve only beyond 2 degrees): Mercury to Neptune
  now within 0.002 mag (Saturn and Uranus were 0.05 off).
- Python: result objects print their values (`Position(longitude=...)`)
  and compare by value.

## 1.1.0 (2026-12-17)

- New `vv_next_crossing`: the moment a body reaches a longitude, with
  any `vv_calc` flags (tropical or sidereal, geocentric or heliocentric),
  and its daily motion there; like Swiss Ephemeris's `solcross`,
  `mooncross` and `helio_cross`, for every body.
- True Lilith (`vv_osculating_apogee`): the orbit is fitted in an inertial
  frame (the mean ecliptic of date turns by about 50" a year, which was
  read as velocity) with a five-point velocity. Against the Swiss .se1
  files the worst case falls from 108" to 2.8"; the reference cases now
  come from those files instead of Moshier, whose own value is up to
  about 3' off.
- Shadbala (`vv_shadbala`) checked against the worked examples of B. V.
  Raman's "Graha and Bhava Balas" and V. P. Jain's book: saptavargaja on
  Raman's 22.5/15/7.5/3.75/1.875 scale, kendradi by sign from the lagna,
  Mercury a malefic when malefics outnumber benefics in its sign, abda and
  masa lords from the ahargana of JD 588465, the Sun's ayana bala doubled
  and no separate chesta for the Sun and Moon (the Moon's paksha bala was
  counted twice), and yuddha bala divided by the difference of the disc
  diameters. Totals change; bhavadhipati bala follows.
- Shadbala chesta of Mercury and Venus: seeghrochchas 13.0 and 2.74 degrees
  ahead of the modern mean longitudes, as Raman's tables put them; both
  books' chesta values now within 0.5 virupa.
- Bhava dig bala in steps of 10 per house from the strongest bhava (was a
  continuous arc); checked against V. P. Jain's worked bhava bala.
- Planet magnitudes (`vv_phenomena`) follow Mallama and Hilton (2018), the
  Astronomical Almanac's model that Swiss Ephemeris uses (was Hilton 2005,
  up to 0.4 mag apart for Venus). Greatest brilliancy of Venus moves by
  about 2 days; Mercury's heliacal events now disagree with Swiss
  Ephemeris on whole apparitions about half as often.
- Heliacal events of planets are searched from the conjunction with the
  Sun, so light summer nights at high latitudes no longer produce false
  risings and settings (Mars and Saturn were up to 11 days, and in some
  years whole cycles, off at 52-60 N; now within 2 days of Swiss Ephemeris).
- README: install from PyPI and npm.

## 1.0.1 (2026-12-17)

- npm releases are published by trusted publishing (OIDC, with provenance);
  no stored npm token.
- Apple Silicon wheels are built on the Intel macOS runner.

## 1.0.0 (2026-12-16)

First release as a standalone engine.

- Range: the whole JPL DE440 span, civil dates 1550-01-01 to 2649-12-31.
- Size: the library is about 0.6 MB; coefficients load at run time from
  `vishwamitra-vedh-de440.vvd` (`vv_load_data`, `vv_load_data_memory`), or
  are compiled in with `VV_EMBED_DATA`. Sun and planets are derived from
  heliocentric and barycentric fits; nutation (IAU 2000B) and the true lunar
  node are computed instead of tabulated.
- API: `vv_` names in `vishwamitra_vedh.h`, `vv_version`. The pre-1.0 `bd_`
  names remain through `bhagyadarpan.h` and `VV_BD_COMPAT`.
- New: calendars (Julian, Gregorian, historical), 22 house systems,
  Gauquelin sectors, extra angles, 48 ayanamsas, heliocentric and
  barycentric positions, orbital elements, planetary nodes and apsides,
  Lagrange points, a second Delta T model, sidereal time, equation of time,
  libration, rotation axes, galactic coordinates, constellations, Galilean
  moons for all dates, event searches, a 5,070-star catalogue, star heliacal
  events and lunar crescent visibility.
- Packages: Python, JavaScript/WebAssembly, Java/Kotlin (JNI) and
  Dart/Flutter, generated from the header.
- General calculation `vv_calc` (all frames and options, speeds for every
  body, Swiss's fictitious bodies, ECL_T0 and SSY sidereal projections,
  user ayanamsa); house position and Gauquelin sector of a point; eclipse
  magnitude, obscuration and Saros series; UTC and leap seconds, LMT/LAT,
  two-way refraction, horizontal to equatorial, `vv_cotrans`.
- Numbered asteroids from element packs with numerical integration, and
  user-defined orbits.
- Several data packs at once (`vv_add_data`), DE441 extension packs
  (`tools/make_extended_pack.py`) and long-term precession for dates far
  from J2000.
- Comets, unnumbered asteroids, perturbations by the largest asteroids and
  relativity; Saros member numbers; Gauquelin sectors from rising and
  setting; Schaefer limiting magnitude and heliacal events; moons of Mars,
  Saturn, Uranus and Neptune (optional pack).
- Panchang: tithi, nakshatra and pada, yoga, karana and the Sun's and
  Moon's rashi at any moment (`vv_panchang`), the start and end of each
  (`vv_panchang_span`) and the next occurrence of any of them, sankrantis
  included (`vv_next_panchang`).
- Hindu calendar: the Hindu day at a site with vara, udaya tithi and
  kshaya and vriddhi tithis (`vv_hindu_day`); amanta and purnimanta months
  with adhik and kshaya months, Vikram and Shaka samvat, samvatsara, ritu
  and Kali yuga year (`vv_lunar_month`).
- Muhurta: Rahu kaal, Yamaganda, Gulika kaal, Abhijit, Brahma, Vijaya and
  Nishita (`vv_muhurta`), choghadiyas (`vv_choghadiya`) and horas
  (`vv_hora`).
- Vargas: 17 divisional charts of Parashara with varga longitudes
  (`vv_varga`, `vv_varga_chart`); upagrahas, Gulika and Mandi included
  (`vv_upagrahas`).
- Dashas: Vimshottari and Yogini to five levels (`vv_dasha`,
  `vv_dasha_list`).
- Ashtakavarga: bhinnashtakavarga and sarvashtakavarga (`vv_ashtakavarga`).
- Shadbala after B. V. Raman, every component (`vv_shadbala`); yuddha bala
  not yet applied.
- Surya Siddhanta mode: planets by the Siddhanta's rules
  (`vv_surya_siddhanta`).
- Birth-chart tables: Avakahada chakra (`vv_avakahada`), ghataka chakra
  (`vv_ghataka`), panchadha maitri (`vv_maitri`), prastharashtakavarga
  (`vv_prastara_ashtakavarga`), Jaimini chara karakas and karakamsha
  (`vv_chara_karakas`), ishtakala and local mean time (`vv_ishtakala`),
  bhava bala (`vv_bhava_bala`) and aspects on the bhava madhyas
  (`vv_bhava_aspects`).
- Marriage matching: ashtakoota (guna) milan (`vv_ashtakoota`) and manglik
  dosha (`vv_manglik`).
- Kaal Sarp dosha (`vv_kaal_sarp`), Sade Sati and dhaiyas (`vv_sade_sati`),
  Ashtottari dasha (`VV_ASHTOTTARI`), Jaimini rashi drishti, arudha padas and
  Chara dasha (`vv_rashi_drishti`, `vv_arudha`, `vv_chara_dasha`), Varshaphala
  (`vv_varshphal`), and yuddha bala in `vv_shadbala`.
- 77 yogas with their rules (`vv_yogas`, `vv_yoga_name`, docs/YOGAS.md).
- Muhurta search with presets and custom rules (`vv_muhurta_preset`,
  `vv_muhurta_search`).
- Krishnamurti Paddhati: sub and sub-sub lords, KP chart, significators,
  ruling planets and 249 horary numbers (`vv_kp_*`).
- Vimshopaka bala (`vv_vimshopaka`), gochar (`vv_gochar`), Tribhagi dasha
  (`VV_TRIBHAGI`), Sudarshan Chakra (`vv_sudarshan`) and Prashna (`vv_prashna`).
- Namakshar syllables (`vv_namakshar`, `vv_namakshar_devanagari`), Nadi amsha
  (`vv_nadi_amsha`) and a whole chart as JSON (`vv_chart_json`).
- Release workflow publishing wheels to PyPI and the WebAssembly package to npm.
- Earth satellites: SGP4 and SDP4 from TLEs, look angles and passes
  (`vv_satellite`, `vv_satellite_look`, `vv_next_satellite_pass`).
- Stars with parallax and radial velocity (`vv_star_position_full`); mutual
  planetary occultations (`vv_next_planet_occultation`); IMO meteor showers
  (`vv_meteor_shower_info`, `vv_next_meteor_shower_peak`,
  `vv_meteor_radiant`); IERS Earth orientation and observed Delta T
  (`vv_load_eop`, `vv_eop`).
- Thread safety (one-time default load, per-thread Delta T and user
  ayanamsa), batch calls (`vv_positions`, `vv_longitude_series`,
  `vv_hindu_days`), `vv_uncertainty`, and a fallback ephemeris without data
  (`vv_set_fallback`).
- Fixed: constellation boundaries at half-unit right ascensions.
