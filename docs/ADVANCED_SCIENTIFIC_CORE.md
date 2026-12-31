# Advanced Scientific Core
No release or main merge until explicitly approved. Preserve C99 ABI, offline operation, existing bindings and data licensing.

## Work queue
| Phase | Scope | Acceptance gate |
|---|---|---|
| 01 | Architecture and baseline audit | Inventory API, source, CI and tests; record baseline (done: 91.4 % line coverage, every public function tested) |
| 02 | Time scales | TT/TDB/UT1/UTC reference vectors, leap boundaries, explicit historical approximations |
| 03 | IAU/IERS | Full nutation and polar motion, SOFA parity |
| 04 | Independent verification | JPL, SOFA and independent reference cases with pinned provenance |
| 05 | Uncertainty | Report model/data limitations; never invent confidence bounds |
| 06 | N-body | Close encounters, comet forces, covariance; Horizons validation |
| 07 | Eclipse | Lunar limb and terrain models; contact reference cases |
| 08 | Stars | Gaia optional pack, parallax and radial velocity; catalogue licensing |
| 09 | Satellites | Extend existing SGP4/SDP4 with OMM and observer corrections; Vallado vectors |
| 10 | NEO | MOID and uncertainty propagation; independent reference cases |
| 11 | Jyotish | Configurable traditional rules and additional vargas; textual provenance |
| 12 | Calendars | Regional festival rules and historical calendar conventions |
| 13 | Performance | Profile before SIMD, threading or GPU; benchmark identical accuracy |
| 14 | Data packs | Extend existing manifests, integrity and memory mapping |
| 15 | Modes | Explicit per-call precision policies; no silent fallback |
| 16 | Security | Sanitizers, fuzzing, malformed input and concurrency tests |
| 17 | Platforms | Native and all binding parity CI |
| 18 | Final benchmark | Publish internal reproducible report; no package release |

## Phase 01: architecture and baseline audit
Started before phase 02 (EOP, time coordinates, satellites); completed after
phase 18 (`develop/audit`) with a measured baseline.

Inventory (20 December 2026): 45 C sources and their headers (26,400 lines),
267 public functions in `include/vishwamitra_vedh.h` (252 also under their
pre-1.0 `bd_` names), four bindings generated from one description
(`bindings/api.json`: Python, JavaScript/WASM, Java/Kotlin with Android,
Dart), 47 CTest tests, and CI on seven platforms
with sanitizer, fuzz and qemu jobs (phases 16-17).

Coverage baseline (gcov, Debug build, the whole CTest suite through the
shared library): 91.4 % of 10,213 executable lines. Lowest: `objects.c`
62 %, `astro.c` 80 %, `eop.c` 83 %, `calc.c` 83 %, `sky.c` 87 %, `minor.c`
88 %, `orbits.c` 88 %; 24 files above 95 %, six at 100 %.

Gaps found and closed (`tests/check_coverage_gaps.py`): 24 public functions
were never called by any test. Each is now checked against a published value
or another part of the engine: Mars perihelion (3 August 2020, 1.3814 AU)
and aphelion (13 July 2021, 1.6660 AU), Mars stations (30 October 2022,
12 January 2023), Sirius in Canis Major with its catalogue ids, its transits
a sidereal day apart and its heliacal rising at Cairo, a lunar occultation of
Spica in 2024, civil dawn against the rise search, Somigliana gravity, the
per-thread Delta T model, EOP and asteroid packs from files, the geocentric
J2000 and barycentric frames against `vv_calc`, and the 252 `bd_` aliases
(`compat.c` had no coverage at all).

Earlier findings (still true): the SGP4/SDP4 and EOP code was extended,
not duplicated; the 1972 UTC transition is handled by `vv_time_convert`
(`vv_utc_to_jd` keeps UT1 before 1972 for compatibility); EOP storage is
process-wide, with explicit loading synchronised at native call boundaries.

Each phase requires regression tests, documented units/frames/time scales, provenance, compatibility review and measured results before completion.

## Phase 02: time scales
Done (`develop/time-scales`, PR #12):
- `vv_time_convert` (UTC, TAI, TT, TDB, UT1; two-part Julian days; SOFA's UTC
  convention, drift rates 1960-1971, leap seconds through Bulletin C 72) and
  `vv_tdb_minus_tt_at` (787-term Fairhead-Bretagnon plus observer terms).
- `tests/check_time.py` against pyerfa 2.0.1.5 (`tools/generate_time_reference.py`):
  every leap boundary 1972-2017 including 23:59:60, the 1960 start and drift
  years, TDB 1550-2650, three sites. Measured: UTC to TAI 5e-15 s, TAI to UTC
  9e-11 s, TT/TDB 0, site TDB - TT 4e-9 s, all-pairs round trips 1e-11 s.
- Flags for model-dependent results (UT1 from Delta T, UTC before 1960, after
  the last announced leap second).

- Ephemeris lookups at TDB (`develop/tdb-ephemeris`): the packs were already
  fitted as functions of DE440's own argument (TDB) but read at TT. `curve()`
  now adds TDB - TT (`vv_tdb_lookup_offset`, 8 terms, < 9 microseconds,
  continuous daily-node interpolation, per-thread cache). Verified: the change
  in Earth, Mars and Jupiter barycentric states equals DE440's TT-to-TDB shift
  within 1.2 m; `tools/check_de440_precision.py` now reads DE440 at TDB.
  Binding parity references regenerated. Cost: positions_12 0.069 -> 0.084 ms,
  longitude_series_400 0.042 -> 0.069 ms, hindu_days_31 88 -> 94 ms.

Phase 02 is complete apart from the items below, which belong to later phases.

Open:
- `vv_utc_to_jd`/`vv_jd_to_utc` still take UTC before 1972 as UT1 (kept for
  compatibility); `vv_time_convert` is the precise path.

## Phase 03: Earth orientation
Done (`develop/earth-orientation`):
- `src/earth.c`: IAU 2006/2000A nutation (1365 terms, generated from ERFA by
  `tools/generate_iau2000a.py`), CIP X/Y, CIO locator s, ERA, GAST (ERA minus
  the equation of the origins), polar motion with s', GCRS-to-ITRS matrix from
  TT/UT1 and the pole, and from UTC with a loaded IERS table.
- `src/eop.c`: dX/dY columns, four-point Lagrange interpolation over
  consecutive rows (linear at the ends and across gaps), `vv_eop_full`.
  When a gap spans a known leap second, the interpolated UT1−UTC
  changes offset on the actual UTC day, even if that row is absent.
- `tests/check_earth.py` against pinned pyerfa 2.0.1.5 (45 dates 1550-2650):
  matrices identical (0 difference), nutation 1.6e-9 uas, X/Y/s 0, ERA and GAST
  1e-4 uas; interpolation exact on cubic data; ends, gaps, NaN dX/dY, flags.

Open (decisions, not defects):
- Charts keep IAU 2000B nutation and equinox-based sidereal time (2000A differs by
  about 1 mas in 1900-2300 and up to about 25 mas at 1550/2650, with 18 times as
  many terms). Switching charts over belongs to phase 15 (precision modes).
- Polar motion is not applied to observer positions in charts, rise/set or
  satellites (at most about 0.5" of latitude/longitude; phase 09 for satellites).
- IERS ocean tides and subdaily libration are available through the optional
  tide model documented in [Scientific extensions](SCIENTIFIC_EXTENSIONS.md).

## Phase 04: scientific reference validation
Done (`develop/reference-validation`):
- JPL Horizons reference (`tools/generate_horizons_reference.py`,
  `tests/horizons_cases.json`, `tests/check_horizons.py`): Sun, Moon, Mercury to
  Pluto (system barycentres, as the engine), 42 TT dates 1600-2600.
  Horizons' own apparent places use IAU 1976/1980 and drift from IAU 2006/2000A
  by up to 2"; the apparent reference is therefore built the SOFA way (ERFA ld,
  ab, pnm06a with DE440 geometry) from Horizons' astrometric places.
- SOFA/ERFA references already in place: time scales (phase 02), Earth
  orientation (phase 03). Earlier: Swiss Ephemeris and Astronomy Engine cases,
  DE440 direct comparison, Horizons minor bodies, Vallado SGP4.

Findings:
- Fixed: the Sun's light deflection was missing from apparent planetary
  positions (errors up to 0.49" near conjunction, and up to 0.15" in
  1900-2100). Now worst 46 mas (Venus), outer planets 17-21 mas.
- Not a defect: geocentric planetary distances differ from DE440 by about 20 km
  (p95). The heliocentric distance coefficients are stored as int32 in steps of
  1e-7 AU (15 km) with a 5e-7 AU fit budget; angles in steps of 1e-6 degree
  (3.6 mas). Finer packs belong to phase 14.
- Not a defect: the Moon against Horizons differs by up to 0.24" at 1600 and
  0.05" at 2600 but under 9 mas in 1850-2150: DE441 (Horizons) and DE440 differ
  in the lunar tidal damping term, about 10 m along track a century from now,
  growing quadratically (Park et al. 2021). The engine matches DE440's Moon
  within 4 mas.
- Residual apparent differences of 17-21 mas at 1600/2600 for the outer planets
  come from IAU 2000B nutation in charts (phase 15).

## Phase 05: uncertainty
Done (`develop/uncertainty`):
- `src/uncertainty.c`, `vv_uncertainty_ex`: per-body measured maxima (data pack vs
  DE440 from `tools/check_de440_precision.py`; apparent place vs Horizons/SOFA from
  `tests/check_horizons.py`), Delta T standard error from Morrison and Stephenson
  (2004) to 1950 and Huber's prediction error from 2005 (both as published in
  Espenak and Meeus, Five Millennium Canon), and the effect on the body and on
  Earth's rotation. Flags: observed (IERS), fixed by the caller, predicted, no
  data, not characterised. Unknown terms are NaN, never guessed.
- `vv_uncertainty` uses the same sources; its signature is unchanged.
- `tests/check_uncertainty.py`: the published sigma at 1600, 1700, 1750, 1800,
  1900, 1950 and Huber's own 612 s at 2500; flags; derived terms.

Open:
- The measured maxima are constants; refresh them when the pack or reductions
  change (the precision and Horizons checks print the new values).
- Supported reference samples and formal stellar covariance are covered in
  [Scientific extensions](SCIENTIFIC_EXTENSIONS.md). A universal bound for
  asteroids, nodes, apogees, stars or satellites remains uncharacterised.
- The 1955-2005 floor of 0.1 s is the Morrison-Stephenson figure for 1950, not a
  per-model misfit.

## Phase 06: N-body
Done (`develop/nbody`), extending the existing DOP853 integrator in `src/minor.c`
(Sun, planets, Pluto, Moon, five big asteroids with a pack, solar GR):
- Non-gravitational forces: Marsden A1/A2/A3 in the radial, transverse and normal
  directions with g(r) = alpha (r/r0)^-m (1 + (r/r0)^n)^-k, water-ice by default,
  any law on request (Yarkovsky: 1/r^2). The optional JPL Marsden DT time shift
  evaluates g at the solar distance at t-DT on the instantaneous osculating
  Kepler orbit. The force directions and gravitational acceleration use t.
  This approximation assumes planetary perturbations over the shift are small.
  See the [JPL Horizons manual](https://ssd.jpl.nasa.gov/horizons/manual.html).
- Close approaches: adaptive sampling of the range rate, bisection to 0.1 s;
  targets Sun, Moon, Mercury-Pluto, Earth.
- Covariance: element covariance (JPL SBDB order) propagated by a central-
  difference Jacobian of the integrated orbit. Seeded Gaussian Monte Carlo
  also propagates the supplied element and non-gravitational covariance
  through each full orbit, returning a sample mean and covariance or
  conditional 5th, 50th and 95th percentiles of the first close approach.
  The close-approach result includes the number of clones with a minimum in
  the window. This fraction depends on the chosen time window and target.
- `tests/check_nbody.py` with `tests/nbody_cases.json` from Horizons
  (`tools/generate_nbody_reference.py`).

Measured: Encke 10.7 km over +-800 days (216 km without forces); Apophis 55.7 km
over 8 years (95 km without Yarkovsky); 2029 flyby -2.3 s, -5.9 km, speed
within 0.0001 km/s.

Open:
- Earth J2 is selectable for close flybys. Big-asteroid perturbers need a data pack.
- Covariance of orbits seeded with a state vector is not supported.
- Non-grav and covariance settings are process-wide, like the user orbits.

## Phase 07: eclipses
Done (`develop/eclipse`):
- Isolated photospheric exposure in individual lunar valleys, using projected
  relief profiled in UT1 and position angle. The model identifies valleys
  from the midpoint profile and estimates the intervals between emergence
  and disappearance. Use shorter windows when projected valley boundaries
  change appreciably. The time step and angular sampling determine which
  features can be resolved. Brightness and local terrain are outside this
  calculation. See [NASA’s Baily’s beads explanation](https://science.nasa.gov/eclipses/future-eclipses/eclipse-2024/what-to-expect/).
- `vv_besselian_elements` (Explanatory Supplement 1992 ch. 8; NASA k1, k2; Sun
  959.63" at 1 AU; mu on the ephemeris meridian as NASA tabulates it).
- `tests/check_besselian.py` against NASA's bulletins for 2017, 2024 and 2026
  (`tests/besselian_cases.json`).

Measured: x 9.5e-5 (about 600 m, 2024 and 2026; 6.6e-6 for 2017), y 2.6e-5,
d 1.7e-5 degrees, l1 1.7e-5, l2 5e-6, mu 4.4e-5 degrees, tan f 1.5e-7. The x
difference has not been traced; NASA's bulletins predate DE440.

Local solar contact profiles are supported by `vv_solar_contacts_profile`.
It takes a site-specific lunar silhouette and a measured or DEM-derived azimuth
skyline. The optional offline tool can project NASA LOLA topography using JPL
SPICE kernels and build a WGS84 terrain skyline. The Dallas 2024 regression
includes a real LOLA-derived profile. See [Local solar eclipse profiles](ECLIPSE_PROFILES.md)
for sources, reproduction, and the limits of a silhouette held fixed during
a contact search.

## Phase 18: Final benchmark
Done (`develop/benchmark`): `docs/BENCHMARK.md`, produced by
`.github/workflows/benchmark.yml` (downloads DE440, checks its SHA-256, runs
the accuracy, Horizons, three-engine speed and native runtime measurements
and prints the report). No package release.

Summary: within 0.08" and 45 km of DE440 for every body over 1550-2650
(Swiss Ephemeris within 0.001", Astronomy Engine 1-20"); apparent places at
the astrometric level with `VV_FLG_IAU2000A`; positions as fast as Swiss
Ephemeris from Python; after PR #30 houses (10.0 against 10.7 us) and
sunrise (41 against 68 us) are faster too.

## Phase 17: Platforms
Done (`develop/platforms`), all green in CI:

| Platform | Engine tests | Native parity | Bindings |
|---|---|---|---|
| Linux x86-64 (gcc) | all 46 | yes | Python, Java, Dart, JS/WASM, Android (emulator, 4 ABIs built) |
| Linux ARM64 | all 46 | yes | Python |
| macOS ARM64 (clang) | all | yes | Python, Java, Dart |
| macOS Intel (clang) | all | yes | Native suite |
| Windows x86-64 (MSVC) | all | yes | Python, Java, Dart |
| Windows ARM64 (MSVC) | all | yes | - |
| s390x, 64-bit big-endian (qemu) | C checks | yes (worst 1.9e-9 of tolerance) | - |
| ARMv7, 32-bit (qemu) | C checks | yes (exact) | - |

- `tests/check_parity_native.c`: the seven binding parity cases through the C
  API, so the native build on every platform is held to the same values as
  the four bindings; `.github/scripts/cross-check.sh` builds it and the C
  checks (TDB, precession, satellite frames, concurrency) for a foreign
  triple and runs them under qemu-user.
- Findings: `pthread_barrier_t` is missing on macOS (the concurrency test
  now uses a condition variable); otherwise no platform differences beyond
  the tolerances (the big-endian portable coefficient reader agrees).

Open:
- iOS is covered through the Dart/Flutter native build and still needs an
  on-device test.

## Phase 16: Security and stability
Done (`develop/security`):
- Fuzzing (`fuzz/`, clang libFuzzer with ASan and UBSan): `fuzz_api`
  generated from `bindings/api.json` calls all 249 non-loader functions
  with hostile doubles, ints and strings and exact-size output buffers;
  `fuzz_data_pack`, `fuzz_eop`, `fuzz_asteroids`, `fuzz_satellite` for the
  parsers. Minimised corpora in `fuzz/corpus` (about 130 KB). About 60
  CPU-minutes here: 45 million pack inputs, 23 million EOP, 50 million
  asteroid packs, 10 million satellite texts, 250,000 API call sequences.
- Findings, all fixed with regressions (`tests/check_robustness.py`,
  `tests/check_calendars.py`): signed overflow and wrong leap years before
  1 AH (C remainder) in `vv_hijri_to_gregorian`; NaN longitudes reaching
  int conversions from a user ayanamsa anchored at 1e300; TLE fields that
  atof reads as 1e300 or NaN; the SDP4 resonance integrator looping for
  times 1e12 minutes away (now refused beyond two centuries); integer
  overflow and NaN seconds in the OMM epoch parser; NaN annual moments in
  `vv_mudda_dasha`; out-of-range weekdays for day numbers beyond 1e8; an
  asteroid body id overflow from a damaged pack record; an endless loop in
  `vv_dasha` for a year of 1e308 days (the 80 s CI timeout; dasha year
  lengths are now 0 or 300-400 days in every dasha function).
  Two harness mistakes were also found and fixed (not engine defects).
- Not defects: searches cost time in proportion to their span (heliacal
  events day by day); a decade-long fuzz span bound keeps CI inputs short.
- Sanitizers: the whole CTest suite (45 tests, Python checks through the
  shared ASan runtime) is clean under ASan and UBSan (no recovery).
- Concurrency: `tests/check_concurrency.c`, 8 threads racing the default
  pack load, then a mixed workload (positions, charts, panchang, Hindu days,
  festivals, eclipses, satellites) bit-identical to serial results, with
  per-thread Delta T and ayanamsa isolated; clean under ThreadSanitizer.
- CI: `sanitizers` (ASan/UBSan suite, TSan) and `fuzz` (each target from
  its corpus, 90-300 s) on pull requests and main.

Native calculations now hold a shared data lock for the duration of each
public call. Pack, asteroid and EOP changes, and process-wide setters,
use the exclusive side. The concurrency test alternates mapped pack and
EOP loads while checking complete batch results against serial baselines.

## Phase 15: Precision modes
Per call, through `vv_calc` flags; every default result is unchanged.

Done (`develop/modes`):
- `VV_FLG_IAU2000A`: with `VV_FLG_NUTATION`, IAU 2006/2000A (1365 terms,
  the phase 03 series, cached per thread) instead of 2000B. Against ERFA
  `nut06a` the nutation in longitude is exact to 1e-4 uas
  (`tests/check_modes.py`). Against Horizons with SOFA reductions
  (`tests/check_horizons.py`) the apparent places drop to the astrometric
  level: Sun 20.8 to 8.0 mas, Jupiter to Pluto 17.5-21.4 to 3.6-7.4 mas.
- `VV_FLG_STRICT`: never the fallback theories for this call, even with
  `vv_set_fallback(1)` (they serve the Moon and nodes inside `vv_calc`,
  and charts, panchang and `vv_position` elsewhere).
- `vv_calc_ex(..., int *models)`: `VV_MODEL_DELTA_T` (no IERS table for the
  date), `VV_MODEL_DELTA_T_SET` (caller's value), `VV_MODEL_NUTATION_2000B`,
  `VV_MODEL_FALLBACK`, `VV_MODEL_LONG_TERM` (Vondrak blend outside
  1300-2700). `vv_fallback_used()` reports (and clears) fallback use on the
  calling thread for every other API.
- The fallback stays off by default, so no result falls back silently: a
  date no pack covers is VV_INVALID unless the caller opts in.

Decisions (not changed, with the numbers):
- Charts, houses and sidereal time keep IAU 2000B and the equinox-based
  sidereal time: within 1 mas of 2000A in 1900-2300 and 25 mas at the pack's
  ends, below a second of time in any house cusp; `vv_calc` offers 2000A.
- Polar motion is not applied to chart observers (at most 0.5" of site
  latitude/longitude, 0.03 s in rise and set); `vv_sat_observe` applies it.
- `vv_satellite`, `vv_satellite_look`, `vv_next_satellite_pass` keep their
  published results; `vv_sat_observe` / `vv_sat_next_pass` are the precise
  path (documented in the header).

## Phase 14: Data packs
Extended the existing VVDATA01 format, loader and manifests; no new format.

Done (`develop/data-packs`):
- Integrity trailer: bit 0 of the header's reserved word plus a final
  48 bytes ("VVSUM001", u64 bytes covered, SHA-256). Earlier engines never
  read the reserved word or past the last channel, so sealed packs stay
  loadable by them (`--no-trailer` reproduces the old bytes).
- `src/sha256.c` (FIPS 180-4), checked against Python's hashlib at every
  tail length class; the full 23.5 MB pack hashes in about 80 ms.
- Load: a flagged pack whose trailer is missing (truncated) is rejected
  without reading it; `vv_set_data_check` NONE (default, pages stay
  unread until used), PRESENT or REQUIRED. A refused load keeps the packs
  already loaded.
- `vv_data_verify(i)` (OK, NO_EVENT without a trailer, INVALID when
  corrupted, including a mapped file changed on disk), `vv_data_pack_count`,
  `vv_data_pack_info` (bytes, channels, span, trailer, storage).
- Windows: `CreateFileMapping`/`MapViewOfFile` instead of reading the
  whole file into memory, matching POSIX `mmap`.
- Manifest version 2: trailer digest and per-channel record length,
  records, terms and SHA-256; `tools/check_data_pack.py` validates a pack
  and its sidecar (structure, trailer, manifest).
- Tests: `tests/check_data_packs.py` (truncation, a flipped bit, policies,
  memory loads, the checker, bindings report the bundled pack as sealed).

Open:
- Signed packs (a publisher key) are out of scope: the SHA-256 detects
  damage, not tampering by someone who can also rewrite the trailer; the
  manifest digest, fetched separately, covers that.

## Phase 13: Performance
Profiled first (callgrind, Linux x86-64, -O2), then changed only what the
profile showed; no SIMD, threads or GPU were needed.

Done (`develop/performance`):
- Precession matrix: 45 % of an apparent planet (nine evaluations per position
  for light time and aberration). Now exact at whole TT days and interpolated
  linearly, per thread (`vv_precession_matrix`; `vv_precession_matrix_exact`
  for tests): within 5.6e-14 of exact, continuous at day boundaries
  (`tests/check_precession.c`).
- Found while profiling: the ecliptic pole column used `asin` of a value within
  eta of 1, losing half its digits near J2000 (matrix noise 3e-9, up to 0.4 mas
  in positions within a year of 2000). Now `atan2`.
- One TDB - TT lookup per three channels (`vv_curve3`); coefficient words read
  with one load on little-endian hosts.
- Nutation (IAU 2000B): 69 % of a sunrise search. Each term's sine and cosine now
  come from angle addition of the five arguments' multiples (5 sincos instead of
  77; 1e-14 arcsec from before), with the last two moments cached per thread.

Measured (same machine, Release, main `3f5824c` against this branch):

| Work | main | now |
|---|---|---|
| apparent planet (`vv_calc`, mean of 10 bodies) | 3.08 us | 1.47 us |
| `vv_chart_ex` | 60.5 us | 26 us |
| `vv_positions` (12 bodies) | 0.096 ms | 0.055 ms |
| `vv_hindu_days`, 31 days | 91.5 ms | 32.4 ms |

Accuracy: every test unchanged (Horizons residuals identical to 0.1 mas);
against main, positions over 1550-2650 differ by under 1e-8 degree except the
removed 0.4 mas noise near J2000.

Open:
- `__tls_get_addr` is about 4 % (thread-local caches in a shared library); the
  initial-exec TLS model would remove it but can fail when the library is
  loaded with dlopen (Python, Java), so it is left as is.
- Batch functions run single-threaded; callers can parallelise, as the engine
  is thread-safe (`tests/check_threads.py`).

## Phase 12: Calendars
Scope agreed with the owner (2026-12-20): festival engine, regional solar
calendars, other calendars, historical conventions; North Indian purnimanta
and Smarta by default.

Done (`develop/calendar`), detail in `docs/FESTIVALS.md`:
- `src/festival.c`: `vv_tithi_observance` (any tithi with a karmakala and rule),
  `vv_festival` (26 presets with the Bhadra rule), `vv_next_ekadashi` (Smarta and
  Vaishnava), `vv_solar_date` (Tamil, Malayalam, Odia, Bengali).
- `src/calendar.c`: Indian national calendar, tabular Hijri, Nanakshahi,
  regional Julian-Gregorian switches.
- Measured: 44 Drik Panchang festival dates (2025-2026, New Delhi) and the 24
  Ekadashis of 2026 with their gauna days all agree; 21 regional solar month
  starts of 2026; civil calendars round-trip 1900-2100 and match published
  equivalences.

Open:
- Regional presets now include Onam, Pongal, Thaipusam and Bengal Durga Puja
  observances. Vaishnava Janmashtami remains available through custom rules.
- Vishu 2026 is published as both 14 and 15 April; the engine gives Medam 1 on
  14 April (sankranti at 09:32 IST, Lahiri), as Drik Panchang's Malayalam page.
- Hijri is tabular, not sighted or Umm al-Qura.

## Phase 11: Jyotish
Scope agreed with the owner (2026-12-20): new vargas, varga variants,
configurable rules, and checks of existing calculations with their sources;
where traditions differ, BPHS stays the default.

Done (`develop/jyotish`):
- Vargas 5, 6, 8, 11 after P. V. R. Narasimha Rao, Vedic Astrology: An
  Integrated Approach, 6.2.5-6.2.11 (sources disagree on D8: one table online
  starts fixed signs from Leo and dual from Sagittarius; Rao's Sagittarius and
  Leo is used, as Jagannatha Hora, which Rao wrote).
- `vv_varga_ex` / `vv_varga_chart_ex`: parivritti (cyclic) and parivritti with
  even signs reversed, for any division 1-300 (D108, D144, D150 ...).
- Tests: `tests/check_varga.py` writes the new rules out from the text, the
  parivritti schemes from their definition; BPHS's D9, D27, D81 equal parivritti.

- Named schemes: Somanatha (alternate parivritti, any division), Jagannatha
  drekkana, Kashinatha hora, nadi navamsha; names and rules as Jagannatha Hora
  lists them (PyJHora 5.0.8.5, AGPL, was read for the rule statements only and
  is not used or shipped).
- Configurable rules: `vv_combustion` / `vv_combustion_orbs` (Surya Siddhanta
  orbs by default, any orbs, retrograde orbs), `vv_graha_drishti` (BPHS 26 full
  aspects by default; partial aspects and node aspects as options). Dasha year
  length was already a parameter.
- Sources: `docs/JYOTISH_SOURCES.md` lists each varga and rule with its text and
  test. Existing shadbala, yogas, dashas and KP already test against published
  worked examples and restated rules (B. V. Raman, V. P. Jain, KP tables).
- Tests: `tests/check_varga.py` (21 divisions, every scheme), `tests/check_rules.py`.

Open:
- Raman's hora, Kalachakra navamsha and the D10 even-sign variants wait for a
  primary statement of the rule.
- PyJHora could serve as an independent cross-check of the schemes, but
  installing it was not permitted in this session; the tests restate each rule
  from its description instead.

## Phase 10: NEO
Done (`develop/neo`, in `src/minor.c`):
- MOID (`vv_moid_elements` for any two conics, `vv_moid` for a minor body or
  user orbit against Mercury-Pluto or the Earth at a TT date): 720 x 720 grid in
  true anomaly, every grid minimum polished by Newton's method with analytic
  first and second derivatives; distinct local minima counted and the second
  least reported; hyperbolas searched to 1000 q. Osculating conics from
  states (eccentricity vector, so circular and equatorial orbits are safe);
  the planet's GM added to the Sun's; Earth itself, not the barycentre.
- Close-approach uncertainty (`vv_close_approach_uncertainty`): the element
  covariance of phase 06 mapped to the time of closest approach and onto the
  modified target plane (Valsecchi axes): sigma of time (full state, with the
  relative acceleration, so the target's pull is in it), of distance, of xi and
  zeta with their correlation, and the least and greatest distance to the
  3-sigma ellipse.
- Measured (`tests/check_neo.py`): MOID of 25 random pairs within 1.1e-15 AU of
  a brute-force grid polished independently; exact cases (nested, crossing,
  identical, inclined circles, hyperbola) to 1e-12 AU; MOID never above the
  actual distance. Apophis 2029 with a test covariance: sigma t 3.464 s against
  3.465 s from finite differences of whole re-integrations and searches;
  distance and in-plane sigmas within 2-3 % (the finite differences carry the
  search's 0.1 s resolution). A first, time-only form missed the d.dv term and
  gave 8.05 s; the finite-difference check caught it. ASan/UBSan clean.
- Against JPL (`tests/neo_cases.json`, `tools/generate_neo_reference.py`, SBDB
  and CAD APIs): JPL's MOIDs use the Earth itself and the Sun's GM alone (with
  the planet's GM added, Jupiter MOIDs were off by 0.009 AU; the Earth-Moon
  barycentre is off by 5e-4 AU). Earth MOIDs of 20 NEAs and comets within
  1.4e-5 AU, Jupiter within 2.6e-5 AU (six-figure rounding); with Horizons' Earth
  state the Earth MOIDs agree within 4e-7 AU, so the rest is the data pack's
  Earth velocity (up to 2.2e-7 AU/day from DE440).
- The covariance now takes A1-A3 (rows 6-8) as JPL estimates them: without
  Apophis's A2 correlations its 2029 distance sigma was 17 km, with them 1.2 km.
  The A steps are 1e-13 AU/day^2: at 1e-15 the integrator's step-size noise
  made Apophis's range 10-80 % too wide, differently on each platform (caught
  by CI). CAD 3-sigma distance ranges of 7 approaches: within 0.2 % for six
  (Apophis among them, though its nominal path is 52 km from JPL's without the
  big asteroids and Earth J2), 1.4 % for 2024 QP2 (a 67,000 km range). 3-sigma
  times within CAD's one-minute rounding.

Open:
- The optional Cartesian Earth pack reduces the largest MOID error in the
  JPL comparison to 4.18e-7 AU. The residuals for close approaches depend
  on the other force terms and the input orbit. See [NEO precision](NEO_PRECISION.md)
  for measured results and reproduction.
- The close-approach Monte Carlo API estimates conditional quantiles from the
  supplied minor body's covariance. Line of variations, target uncertainty,
  Öpik's gravitational focusing, impact probability and Palermo/Torino
  scales remain outside its scope.

## Phase 09: satellites
Done (`develop/satellites`):
- One text argument for any element set (`src/satellite.c`): TLE (title line
  optional, Alpha-5 numbers decoded) or CCSDS OMM 2.0 in KVN, XML, JSON or CSV;
  `MEAN_ELEMENT_THEORY` other than SGP4, `EPHEMERIS_TYPE` other than 0, frames
  other than TEME and time systems other than UTC are refused. Day-of-year and
  calendar epochs, units in brackets, nine-digit catalogue numbers.
- Frames after Vallado et al. 2006 (AIAA 2006-6753 Rev 2): TEME -> PEF by GMST
  1982 at UT1 (two-part, no precision lost to the day number), polar motion with
  s' as `earth.c`, rotation rate with the IERS length of day; GCRS through the
  IAU 2006/2000A matrix with dX/dY. UT1, pole and LOD from `vv_eop_full`,
  flagged (VV_TIME_UT1_MODEL, VV_TIME_POLE_MODEL) when modelled.
- Observer corrections: WGS-84 site in the ITRS (so polar motion reaches the
  look angles), light time (TEME at reception as the inertial frame, iterated),
  refraction through `vv_refraction`, topocentric GCRS RA/Dec, conical
  umbra/penumbra with the DE440 Sun (series without a pack), Sun altitude,
  phase angle.
- Passes: step at most 20 s and a fiftieth of the period; a local maximum
  between samples is searched, so grazing passes are found; times by
  bisection to about 1 ms; visibility edges to 0.1 s.
- Measured: `tests/check_sat_frames.c` (Vallado Appendix C: 8.6 mm, the same
  as ERFA's own distance from the published figures; ERFA 5.6e-11 km);
  `tests/check_satellite.py` against `tests/satellite_frames_cases.json`
  (`tools/generate_satellite_frames_reference.py`: python-sgp4 2.24, pyerfa
  2.0.1.5; ISS and six SGP4-VER orbits, 21 epochs, four sites, with and without
  light time): ITRS/GCRS 0.35 micrometre, 2.2e-13 km/s; angles 1.8e-8";
  range 1.4e-10 km. An independent check against Skyfield 1.55 (not in CI):
  0.004" and 7 cm. ASan/UBSan clean, including 20,000 malformed element sets.
- Bindings: `satellite_omm` parity row (Python, JS/WASM, Java run here; Dart
  in CI).

Open:
- `vv_satellite`, `vv_satellite_look` and `vv_next_satellite_pass` keep their
  results (UTC as UT1, no pole, cylindrical shadow) for compatibility; whether
  to route them through the new path belongs to phase 15 (precision modes).
- No aberration for satellites (diurnal at most 0.3"); no visual magnitude
  (needs a standard magnitude per object, which neither TLE nor OMM carries).
- SGP4 is used as published; its own error (kilometres after days) dominates
  every correction here. Covariance (OMM's optional block) is not read; phase
  10 brings orbital uncertainty.
- Epochs are one double (about 40 microseconds, 0.3 m in low orbit), as in
  the TLE functions.

## Phase 08: stars
Done (`develop/stars`):
- Found against SOFA: stars were 25-40 mas off at all dates. Causes: no frame
  bias in `vv_precess_icrs` (about 23 mas; also affected star-anchored
  ayanamsas), and classical aberration with eccentricity terms. Now SOFA's chain
  (ld with the Earth's distance, ab with the barycentric velocity, bias, IAU
  2006 precession): 0.2 mas.
- Rigorous space motion (starpv/starpm port): 0.16 mas against SOFA for
  Barnard's star at 2600 (straight-line motion was 42 mas off).
- `vv_star_position_epoch` for Gaia DR3 (J2016.0) and other epochs.
- HYG v4.1 parallax and radial velocity in the catalogue
  (`tools/generate_star_catalog.py --from-header --hyg`), applied by name.
- Tests: `tests/check_gaia.py` (new), `tests/star_cases.json` regenerated with
  pyerfa and DE440 (limit 1 mas, was 12 mas).

Open:
- Optional Gaia DR3 packs can be built from an archive CSV and used offline.
  See [Scientific extensions](SCIENTIFIC_EXTENSIONS.md).
- The seven bundled stars used for star-anchored ayanamsas keep proper motion
  only (no parallax or radial velocity), to keep those ayanamsas comparable with
  Swiss Ephemeris; against Swiss, ayanamsa 26 moved from 0.046" to 0.052".
