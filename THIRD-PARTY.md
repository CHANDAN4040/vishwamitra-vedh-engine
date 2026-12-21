# Third-party data and methods

| Files | Origin and license |
|---|---|
| `data/*.gz` (planets, Moon, nodes, heliocentric and barycentric channels) | Original compact Chebyshev fits to numerical positions from the NASA/JPL DE440 ephemeris (public). Provenance, source hash and regeneration are in the [README](README.md). |
| `src/analytic_moon.c` | Stephen L. Moshier's DE404 lunar tables and mean elements as adapted by Michael Sternberg for [XEphem](https://github.com/XEphem/XEphem/blob/f88018d53439edf75b8d92710b8282513ac21a6f/libastro/moon.c). XEphem distributes this source under the MIT license below. The engine evaluates the tables with per-call state. |
| `src/vsop87/*.inc` | Published VSOP87 Version E numerical coefficients of P. Bretagnon and G. Francou, *A&A* 202, 309–315 (1988), from [CDS VI/81](https://cdsarc.cds.unistra.fr/viz-bin/cat/VI/81). The `*_adjustment.inc` files are original numerical fits against the engine's DE440 reference. |
| `data/io_*`, `europa_*`, `ganymede_*`, `callisto_*`, small-body files | Fits to JPL JUP365 and JPL Horizons SPK files. |
| `src/astronomy_tables.h` | IAU constellation boundaries (Roman 1987, CDS VI/42) and the L1.2 Galilean moon theory (Lainey, Duriez and Vienne, IMCCE), as tabulated by [Astronomy Engine](https://github.com/cosinekitty/astronomy), MIT License, Copyright (c) 2019-2023 Don Cross. Libration, rotation axes, Lagrange points, standard atmosphere and gravity in `src/astro.c` follow the same library. |
| `src/star_catalog.h` | Derived from the HYG Star Database v4.1 (David Nash / Astronexus), [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/), including its distances (as parallaxes) and radial velocities. Space motion and apparent places in `src/stars.c` follow ERFA `starpv`, `starpm`, `ld` and `ab` (BSD 3-clause). `tests/gaia_cases.json` and `tests/star_cases.json` hold values computed with pyerfa and DE440. |
| `src/mean_apsides.h` | Mean planetary elements of date of Simon et al. (1994, A&A 282, 663) as tabulated in Meeus, *Astronomical Algorithms*, Table 31.A; numbers read from the PyMeeus source. |
| `src/delta_t_table.h` | Delta T splines of Stephenson, Morrison, Hohenkerk and Zawilski (Table S15, 2020 release, HM Nautical Almanac Office; Stephenson et al. 2016, Proc. R. Soc. A 472), read from Skyfield's bundled copy (MIT licence), with Skyfield's construction joining them to the long-term parabola. |
| `src/nutation_series.h` | IAU 2000B nutation series (McCarthy and Luzum 2003) taken from [ERFA](https://github.com/liberfa/erfa) `nut00b.c`, Copyright (C) 2013-2021 NumFOCUS Foundation, BSD 3-clause licence. ERFA is derived, with permission, from the IAU SOFA library; this engine uses a library derived from SOFA, not SOFA itself. |
| `src/iau2000a_series.h`, `src/earth.c` | IAU 2000A nutation (Mathews, Herring and Buffett 2002) and the IAU 2006/2000A CIO locator series from [ERFA](https://github.com/liberfa/erfa) `nut00a.c` and `s06.c`; the fundamental arguments, IAU 2006 Fukushima-Williams precession angles, Earth rotation angle, equation of the origins, celestial-to-intermediate and polar-motion matrices follow ERFA `nut06a`, `pfw06`, `fw2m`, `era00`, `eors`, `c2ixys`, `pom00` and `sp00`. Copyright (C) 2013-2023 NumFOCUS Foundation, BSD 3-clause licence (derived, with permission, from SOFA). `tests/earth_cases.json` holds values computed with pyerfa. |
| `tests/horizons_cases.json` | Astrometric positions from the JPL Horizons API (DE441; public), with apparent places computed from them with pyerfa and DE440. Light deflection in `src/orbits.c` follows the IERS Conventions as in ERFA `ld.c` (BSD 3-clause). |
| `src/longterm.c` | Long-term precession of Vondrák, Capitaine and Wallace (2011, A&A 534, A22; corrigendum 2012, A&A 541, C1), ported from [ERFA](https://github.com/liberfa/erfa) `ltpecl.c` and `ltpequ.c`, Copyright (C) 2013-2023 NumFOCUS Foundation, BSD 3-clause licence (derived, with permission, from SOFA). |
| `src/calc.c` | IAU 2006 frame-bias matrix evaluated at J2000, checked against [ERFA](https://github.com/liberfa/erfa) `pmat06`. |
| `src/dop853.h` | DOP853 Runge-Kutta coefficients (Hairer, Nørsett and Wanner, *Solving Ordinary Differential Equations I*), copied from SciPy's `dop853_coefficients.py`, Copyright (c) 2001-2002 Enthought, Inc. and 2003-2024 SciPy Developers, BSD 3-clause licence. |
| `src/fictitious.h` | Kepler elements fitted to the positions Swiss Ephemeris gives for its built-in fictitious bodies (whose elements come from published Hamburg School and historical sources). |
| `src/timecoord.c` leap seconds | IERS Bulletin C table of TAI - UTC (through Bulletin C 72); 1960-1971 drift rates from the USNO `tai-utc.dat` table as used in ERFA `dat.c`. |
| `src/tdb_series.h`, TDB - TT in `src/timecoord.c` | Fairhead and Bretagnon (1990) TDB - TT series, JPL-mass adjustment and observer terms (Moyer 1981, Murray 1983) from [ERFA](https://github.com/liberfa/erfa) `dtdb.c`, Copyright (C) 2013-2023 NumFOCUS Foundation, BSD 3-clause licence (derived, with permission, from SOFA). `tests/time_cases.json` holds values computed with pyerfa. |
| Asteroid element packs (not bundled) | JPL Solar System Dynamics `ELEMENTS.NUMBR` (public). |
| Extension packs (not bundled) | Fits to JPL DE441 (public). |
| Moons pack (not bundled) | Fits to JPL satellite ephemerides MAR097, SAT441, URA111, NEP097 and NEP101 (public). |
| `src/saros_table.h` | First eclipse of each Saros series, found with Swiss Ephemeris (Moshier) eclipse searches; series numbering as in NASA's catalogues (Espenak and Meeus). |
| `src/sky.c` visibility | Schaefer (1993, Vistas in Astronomy 36, 311) limiting-magnitude model; five constants calibrated to Swiss Ephemeris output. |
| `src/satellite.c` | SGP4/SDP4 of Hoots and Roehrich (Spacetrack Report #3, 1980) as revised by Vallado, Crawford, Hujsak and Kelso (2006); ported from [python-sgp4](https://github.com/brandon-rhodes/python-sgp4) `propagation.py`, Copyright (c) 2012-2024 Brandon Rhodes, MIT licence, itself a port of David Vallado's public reference code. `tests/satellite_cases.json` holds states computed with python-sgp4 for Vallado's verification file `SGP4-VER.TLE`. |
| `src/suryasiddhanta.c` | Revolutions, epicycles and rules of the Surya Siddhanta as given in Burgess's translation (1860, public domain). |
| `src/varga.c`, `src/shadbala.c`, `src/dasha.c`, `src/panchang.c` | Rules of Brihat Parashara Hora Shastra and B. V. Raman's *Graha and Bhava Balas*, restated; no code copied. |
| `src/meteor_showers.h` | International Meteor Organization, Meteor Shower Calendar 2026, Table 5 (working list of visual meteor showers); activity dates converted to solar longitudes. |
| `vv_load_eop` input (not bundled) | IERS Rapid Service/Prediction Centre finals2000A files (public). |
| `src/fallback.c` | Orbital elements and perturbation terms from Paul Schlyter, "How to compute planetary positions" (public domain), and the approximate Keplerian elements of Pluto from E. M. Standish, JPL (public). |
| `src/jaimini.c`, `src/yogas.c`, `src/tajik.c`, Ashtottari in `src/dasha.c`, yuddha bala in `src/shadbala.c` | Rules of BPHS, the Jaimini Sutras as taught by K. N. Rao, Tajika Neelakanthi and the Surya Siddhanta (the winner of a planetary war), restated; no code copied. |
| `src/yoga.c` | Yoga rules of BPHS (Nabhasa yogas, ch. 35) and Phaladeepika, restated in docs/YOGAS.md; no code copied. |
| `src/muhurta_search.c` | Muhurta Chintamani's lists of nakshatras, tithis and varas for each undertaking as commonly applied, restated; no code copied. |
| `src/kp.c` | K. S. Krishnamurti's sub division, significator levels, ruling planets and 249 horary numbers, restated; no code copied. |
| `src/vimshopaka.c`, `src/gochar.c`, Tribhagi and Sudarshan Chakra in `src/dasha.c`, `vv_prashna` in `src/tajik.c` | BPHS (Vimshopaka, ch. 7; Sudarshan Chakra) and Tajika Neelakanthi (Prashna), restated; no code copied. |
| `src/naming.c` | The traditional swara (name syllable) table of the 108 nakshatra padas as printed in panchangas, and the Chandra Kala Nadi count of the 150 nadi amshas; no code copied. |

## XEphem license

MIT License

Copyright (c) 1990-2020 Elwood Charles Downey

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
