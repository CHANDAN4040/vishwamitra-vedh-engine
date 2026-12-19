# Advanced Scientific Core
No release or main merge until explicitly approved. Preserve C99 ABI, offline operation, existing bindings and data licensing.

## Work queue
| Phase | Scope | Acceptance gate |
|---|---|---|
| 01 | Architecture and baseline audit | Inventory API, source, CI and tests; record baseline |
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

## Initial audit (partial)
Reviewed CMakeLists.txt, src/eop.c, src/timecoord.c and portions of src/satellite.c.
- Existing SGP4/SDP4 and IERS EOP loader must be extended, not duplicated.
- Existing CTest suite includes satellite, threads, batch, compact packs and Swiss parity.
- EOP parser accepts nonfinite values via strtod; validate mandatory fields and add malformed input tests.
- EOP loader uses global mutable storage; audit lifecycle and concurrent access before changes.
- Time conversion approximates pre-1972 UTC as UT1; distinguish historical conventions and test the 1972 transition.
- Satellite observer transform currently documents omission of polar motion.
- Full audit and baseline execution remain pending. No numerical accuracy or CI pass claim is made.

Each phase requires regression tests, documented units/frames/time scales, provenance, compatibility review and measured results before completion.
