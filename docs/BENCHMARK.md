# Comparative benchmark (phase 18)

An internal, reproducible report: no package release. The numbers come
from runs of `.github/workflows/benchmark.yml` on GitHub-hosted Linux x86-64
runners with Python 3.12: accuracy from run 50611865501 (commit a84e3f9,
AMD EPYC 9V74), speed from run 50617217551 (20 December 2026). Reproduce
them by running that workflow, or locally:

```sh
python -m pip install -r tools/requirements-benchmark.txt
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build
python tools/check_de440_precision.py de440.bsp build/libvishwamitra_vedh.so \
  build/vishwamitra-vedh-de440.vvd --compare-engines --json accuracy.json
VISHWAMITRA_VEDH_DATA=build/vishwamitra-vedh-de440.vvd python tests/check_horizons.py build/libvishwamitra_vedh.so
python tools/compare_speed.py build/libvishwamitra_vedh.so build/vishwamitra-vedh-de440.vvd
python tools/benchmark_runtime.py build/libvishwamitra_vedh.so build/vishwamitra-vedh-de440.vvd
```

Engines: Vishwamitra Vedh 1.1.0 (this tree, DE440 pack of 23.5 MB),
Swiss Ephemeris through pyswisseph3 3.02.00 (its compressed files from
DE441, embedded in the wheel), Astronomy Engine 2.1.19 (VSOP87 and other
analytic series, pure Python). The DE440 kernel is checked against its
SHA-256 (`a4ce9bf9...c4b5`).

## Accuracy against JPL DE440

Geometric geocentric ICRF states, 720 fixed-seed epochs in 1900-2100 for all
three engines; p95 / maximum.

| Body | Angle (mas): Vedh | Swiss | Astronomy Engine | Range (km): Vedh | Swiss | Astronomy Engine |
|---|---|---|---|---|---|---|
| Sun | 7.2 / 13.9 | 0.16 / 0.24 | 1462 / 2050 | 21 / 36 | 0.11 / 0.21 | 1416 / 2095 |
| Moon | 6.0 / 8.8 | 4.9 / 6.6 | 2091 / 3785 | 0.020 / 0.031 | 0.0007 / 0.0013 | 13 / 15 |
| Mercury | 24.6 / 48.4 | 0.18 / 0.27 | 5903 / 12003 | 23 / 37 | 0.13 / 0.20 | 3332 / 5466 |
| Venus | 38.0 / 75.4 | 0.22 / 0.81 | 7762 / 20125 | 22 / 45 | 0.11 / 0.19 | 2492 / 4027 |
| Mars | 22.9 / 57.1 | 0.14 / 0.31 | 5840 / 13286 | 21 / 38 | 0.09 / 0.15 | 3808 / 5402 |
| Jupiter | 5.9 / 9.8 | 0.30 / 0.69 | 8092 / 12979 | 21 / 33 | 1.2 / 2.8 | 30310 / 44084 |
| Saturn | 4.4 / 7.1 | 0.36 / 0.74 | 19449 / 21757 | 19 / 49 | 2.2 / 3.9 | 68215 / 95137 |
| Uranus | 3.8 / 5.5 | 0.35 / 0.51 | 14850 / 19358 | 22 / 36 | 5.5 / 8.0 | 79635 / 130730 |
| Neptune | 3.7 / 6.1 | 0.37 / 0.56 | 18355 / 20499 | 21 / 40 | 12.8 / 19.1 | 182584 / 207961 |
| Pluto | 3.8 / 6.0 | 0.41 / 0.77 | 6658 / 7849 | 21 / 44 | 15.6 / 21.5 | 208755 / 216559 |

Over the whole pack span (361 epochs, 1550-2650) the engine's figures are the
same (angles at most 77 mas, ranges 45 km). Reading: Swiss Ephemeris stays
closest to DE440 in direction (its files are larger and finer); the engine
stays within 0.08" everywhere, set by its 32-bit coefficients (1e-6 degree
and 1e-7 AU steps, about 20 km in range); for the Moon the two are
within 2 mas of each other. Astronomy Engine, which carries no ephemeris file, is
1-20" off. All three are far below what a chart or a panchang can resolve
(1" of the Moon is 2 s of time).

## Apparent places against Horizons and SOFA

`tests/check_horizons.py`: ten bodies, 42 TT dates 1600-2600, against JPL
Horizons' astrometric places with the apparent reductions done in ERFA;
worst case in mas (the Moon's in 1850-2150, as Horizons uses DE441's Moon).

| Body | Astrometric | Apparent (2000B, default) | Apparent (`VV_FLG_IAU2000A`) |
|---|---|---|---|
| Sun | 8.0 | 20.8 | 8.0 |
| Moon | 8.8 | 9.3 | 8.4 |
| Mercury | 23.0 | 25.8 | 22.8 |
| Venus | 44.5 | 45.6 | 45.0 |
| Mars | 23.5 | 29.2 | 24.4 |
| Jupiter | 7.7 | 19.6 | 7.4 |
| Saturn | 4.3 | 21.4 | 4.6 |
| Uranus | 4.6 | 20.6 | 4.6 |
| Neptune | 5.1 | 17.5 | 5.3 |
| Pluto | 3.3 | 17.5 | 3.6 |

With the full nutation series every apparent place is at its astrometric
level, so the engine's reductions (light time, deflection, aberration,
precession, nutation) add nothing measurable.

## Speed

The same work in each engine, called from Python (`tools/compare_speed.py`,
200 fixed-seed epochs 1900-2100; microseconds per call, median of repeats;
the Python call overhead is in every figure). Second run of the workflow
(50617217551, after the house and rise-search work of PR #30, on an Intel
Xeon Platinum 8370C runner; the first run's machine was an AMD EPYC 9V74).

| Work | Vedh | Swiss Ephemeris | Astronomy Engine |
|---|---|---|---|
| Apparent position with speeds, one body | **6.4** | 7.3 | 113 (no speeds) |
| Placidus cusps | **10.0** | 10.7 | - |
| Next sunrise at Delhi | **40.8** | 68.0 | 880 |

Before PR #30, on the first run's machine: houses 27.8 against Swiss 9.6,
sunrise 185 against 60. Placidus cusps no longer pass through the KP
function (which also computed eight planets) and are found by fixed-point
iteration (within 4e-12 degree of the former bisection); rise searches skip
spans the body provably cannot cross and refine by the Illinois method
(3941 random events: same statuses, times within 0.32 ms).

Native, without Python (`tools/benchmark_runtime.py`, second run): 31 Hindu
days (sunrise, sunset, moonrise, tithi and the other limbs at each) in
7.6 ms, against 34.5 ms in the first run. Loading the pack takes 0.05 ms
(memory-mapped; integrity check on request, about 80 ms); the library is
about 0.6 MB.

## Coverage beyond the three engines

Checked elsewhere in the test suite and not repeated here: IERS/SOFA time
scales and Earth orientation (exact), satellites against Vallado's SGP4
vectors (1 mm) and ERFA frames, NEO MOIDs and close approaches against JPL's
SBDB and CAD, Gaia stars, eclipses and festivals against published tables,
and binding and platform parity (`docs/ADVANCED_SCIENTIFIC_CORE.md`).
