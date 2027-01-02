# Vishwamitra Vedh

[![CI](https://github.com/CHANDAN4040/vishwamitra-vedh-engine/actions/workflows/ci.yml/badge.svg)](https://github.com/CHANDAN4040/vishwamitra-vedh-engine/actions/workflows/ci.yml)
[![Licence: AGPL v3 or commercial](https://img.shields.io/badge/licence-AGPL--3.0%20%7C%20commercial-blue)](#licence)

![Vishwamitra Vedh Astronomy Engine](assets/vishwamitra_vedh.png)

Vishwamitra Vedh is an astronomy and Jyotish engine in C99: apparent positions of the Sun, Moon and planets from JPL DE440 (1550–2649), 48 ayanamsas, 22 house systems, rise/set and twilight, eclipses and transits, stations, heliacal events, fixed stars, calendars and more. It powers the BhagyaDarpan app and is built to be used by any app.

- **Small library, separate data.** The library is about 0.6 MB; the coefficients ship as one data pack, `vishwamitra-vedh-de440.vvd` (High Precision by default, or 23.5 MB for Lite), loaded once at start-up, like Swiss Ephemeris's `.se1` files.
- **Every language.** Python, JavaScript/WebAssembly, Java/Kotlin (JNI, Android) and Dart/Flutter packages expose the whole C API; they are generated from the header, so nothing is left out.
- **Jyotish built in.** Panchang, Hindu calendar, festivals (26 presets and any tithi by its karmakala, Ekadashi Smarta and Vaishnava), Tamil, Malayalam, Odia and Bengali solar calendars, the Indian national, Hijri and Nanakshahi calendars, muhurta, 21 vargas (and any division by the parivritti, Somanatha, Jagannatha, Kashinatha and Nadi schemes), combustion and graha drishti with configurable rules, Vimshottari, Yogini, Ashtottari, Tribhagi, Chara and Sudarshan dashas, Vimshopaka bala, gochar, prashna, Shadbala and Bhava bala, Ashtakavarga, Avakahada and ghataka chakras, 77 yogas, muhurta search, KP (sub lords, significators, ruling planets, 249 horary), kundli milan, Manglik and Kaal Sarp dosha, Sade Sati, Jaimini arudhas, Narayana, Kalachakra, Sthira and Shoola dashas, argala, Varshaphala with sahams, Tajika yogas and the Mudda and Patyayini dashas, the Sarvatobhadra and Kalanala chakras and the Surya Siddhanta, with the rules and sources of each listed below.
- **Checked.** `ctest` compares against Swiss Ephemeris and Astronomy Engine reference values, published dates and the rules of the texts (below).

API reference: [docs/API.md](docs/API.md). Changes: [CHANGELOG.md](CHANGELOG.md).

## Use it

| Language | Install or build | Package |
| --- | --- | --- |
| C/C++ | `cmake -S . -B build && cmake --build build && cmake --install build` | `include/vishwamitra_vedh.h`, `libvishwamitra_vedh` |
| Python | `pip install vishwamitra-vedh` ([PyPI](https://pypi.org/project/vishwamitra-vedh/)), or `pip install .` from source (wheel includes library and data) | [bindings/python](bindings/python) |
| JavaScript (browser, Node.js) | `npm install vishwamitra-vedh` ([npm](https://www.npmjs.com/package/vishwamitra-vedh)), or `cd bindings/js && npm run build` from source (needs `pip install ziglang`) | [bindings/js](bindings/js) |
| Java, Kotlin, Android | `cmake -S bindings/java -B build-jni` or the Gradle module | [bindings/java](bindings/java) |
| Dart, Flutter | `dart pub add vishwamitra_vedh --path bindings/dart` (native assets build hook) | [bindings/dart](bindings/dart) |

```c
#include "vishwamitra_vedh.h"

vv_load_data("vishwamitra-vedh-de440.vvd");          /* once, at start-up */
double jd;
vv_julday(2000, 1, 1, 12.0, VV_GREGORIAN_CALENDAR, &jd);  /* UT */
vv_position_result mars;
vv_position(jd, VV_MARS, &mars);                      /* tropical, apparent */
double cusps[12];
vv_houses(jd, 28.61, 77.21, VV_PLACIDUS, VV_LAHIRI, cusps);
```

High Precision uses the [bundled channels](data/precise) offline. No separate download, expiring artifact or local BSP is required. For a smaller Lite pack configure CMake with `-DVV_USE_PRECISE=OFF`. See [offline builds](docs/INNER_XYZ.md#offline-default-and-lite-builds).

The data pack is built into `build/` by CMake (`tools/make_data_pack.py`). Without an explicit load the library uses `VISHWAMITRA_VEDH_DATA`, or a pack compiled in with `-DVV_EMBED_DATA=ON` for a single-file build. Code written for the pre-1.0 `bd_` names keeps working: include `bhagyadarpan.h`, and the library exports the `bd_` symbols while `VV_BD_COMPAT` is on (the default).

## Licence

Vishwamitra Vedh is dual-licensed: under the GNU Affero General Public License v3 or later ([LICENSE](LICENSE)), or under a commercial licence for closed-source products ([COMMERCIAL.md](COMMERCIAL.md)). Bundled data and third-party tables keep their own terms ([THIRD-PARTY.md](THIRD-PARTY.md)); the HYG star catalogue is CC BY-SA 4.0 under either licence.

## Releases

Publishing a GitHub release tagged `vX.Y.Z` (the version in `pyproject.toml` and
`bindings/js/package.json`) runs `.github/workflows/release.yml`: wheels for Linux
(x86-64, ARM), Windows and macOS (Intel, Apple) plus an sdist go to PyPI by trusted
publishing, and the WebAssembly package goes to npm with provenance, both by trusted
publishing (no stored tokens). A manual run of the workflow builds and tests without publishing.

## Build and test

From this directory, use a C99 compiler, CMake 3.16 or later and Python 3.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Neither installation nor calculation fetches astronomical data. The checks run without a server or a third-party ephemeris library.

### Binding parity and runtime measurements

The Python, Node/WASM, Java/JNI and Dart smoke tests compare the same
ephemeris, panchang, local eclipse and batch results in
`tests/binding_parity.tsv`. The two variable-count batches keep their
fixed-size return buffers in these bindings and zero-pad unused entries.

Run the native runtime benchmark with the full or modern data pack:

```sh
python tools/benchmark_runtime.py build/libvishwamitra_vedh.so build/vishwamitra-vedh-de440.vvd
```

The JSON reports the pack size, first file-load time, median and p95 file
load and batch times, and Linux process resident memory before loading,
after loading, after using the data and after unloading. Run each build
or pack in a separate process on the same machine for comparison.

## Calculation profile

- User dates are 1550-01-01 to 2649-12-31 (proleptic Gregorian civil dates). The data pack spans the whole JPL DE440 range, JD 2287184.8 to 2688975.5 UT-equivalent, so the first and last civil days resolve in every time zone. The 100-year Saturn transit report stops at the end of 2649 for births after 2549.
- The engine interpolates heliocentric and barycentric coefficients fitted to JPL DE440 and the Moon's geocentric coefficients, and applies light time, the Sun's light deflection and aberration itself; agreement with DE440 is better than 0.1″. Against JPL Horizons (`tests/check_horizons.py`, 1600-2600), astrometric places of the Sun and planets agree within 45 mas and apparent places within 46 mas; the Moon within 9 mas in 1850-2150 (Horizons uses DE441, whose Moon drifts from DE440 further out). It computes Lahiri and Krishnamurti offsets, the mean ascending lunar node, the horizon ascendant, and Placidus cusps. Ketu is opposite the ascending node. KP can be undefined at polar latitudes.
- Sunrise and sunset use geometric disc center at sea level. Moonrise uses the apparent upper limb with standard refraction and parallax. No crossing is represented separately from invalid input.
- Time conversion defaults to the [offline USNO ΔT snapshot](docs/OFFLINE_DELTA_T.md). The original Espenak–Meeus polynomials and Stephenson–Morrison–Hohenkerk splines remain selectable. Before about 1650 and after about 2100 ΔT is uncertain by minutes, which moves the Ascendant and Moon more than the ephemeris error does. Future Earth rotation, atmospheric variation and chart boundary cases can shift results. The engine is for the app's cultural calculations and has not been qualified for precision navigation.
- Scoring tables, dasha formatting, time zones and localized reports stay in the caller modules.

## Accuracy against Swiss Ephemeris and Astronomy Engine

The full comparative report, with how to reproduce it, is in [docs/BENCHMARK.md](docs/BENCHMARK.md).

`tests/check_reference.py` runs in `ctest` with stored cases from
pyswisseph (Moshier) and Astronomy Engine, generated by
`tools/generate_reference.py`. Each case fixes Delta T to the reference
engine's value, so the figures below measure ephemeris, frames and geometry.
Worst case over 162 cases, 1800–2199. Over the extended range (1550–1800 and
2200–2649), sampled against Swiss Ephemeris (Moshier) with the same ΔT, Sun to
Saturn stay within 2.1″ and the Moon within 4.4″; most of that is Moshier's
own error outside the modern era.

| Quantity | Worst difference |
| --- | --- |
| Sun to Saturn, sidereal (6 ayanamsas) | 0.73″ |
| Moon | 2.4″ |
| Ascendant and 12 house systems | 5.8″ (high latitude after 2100), under 2″ today |
| Ayanamsas | 0.04″ (fixed), 0.05″ (star-anchored) |
| Rise, meridian transit, nautical twilight | 0.16 s |
| Visual magnitude: Mercury to Neptune (Mallama and Hilton 2018, vs Swiss Ephemeris) | 0.002 mag |
| Visual magnitude: the Moon (vs Astronomy Engine) | 0.0003 mag |
| Mean lunar apogee (Lilith) | 0.5″ |
| Osculating apogee (true Lilith), against the Swiss .se1 files | 2.8″ (Moshier's own value is up to about 3′ off, so it is not used here) |
| Lunar occultation, closest approach | 3.3 s |
| Heliacal rising, Venus/Mars/Jupiter/Saturn, Indian sites | within 3 days |
| Heliacal rising and setting, Venus to Saturn, 52° and 60° N | within 1 day (30 cases) |

With the legacy setting, the Espenak–Meeus model and Swiss
Ephemeris agree within seconds until about 2025 and drift apart later
(about 110 s, or 1′ of lunar longitude, by 2100). No model knows future
Earth rotation; call `vv_set_delta_t` with an observed IERS value when one
is available. Rise and set with refraction use the USNO standard of 34′;
Swiss Ephemeris uses a temperature-dependent value, about 2.6 s apart at
10 °C. The Galactic Centre ayanamsa anchors the IAU galactic origin
(l = 0, b = 0) at 0° Sagittarius and sits 44″ from Swiss Ephemeris's
variant.

## Observer and Jyotish additions

| Calculation | Native entry point |
| --- | --- |
| 27 ayanamsas: Lahiri (classic, 1940, VP285, ICRC), Krishnamurti (and VP291), Raman, Fagan–Bradley, Yukteshwar, J.N. Bhasin, Usha–Shashi, Djwhal Khul, Suryasiddhanta and Aryabhata families, SS Revati/Citra, De Luce, Sassanian, Hipparchos, Galactic Centre, and star-anchored True Citra, True Revati, True Pushya, True Mula | `vv_get_ayanamsa`, `vv_chart_ex` |
| 12 house systems: Whole Sign, Equal, Placidus, Porphyry, Regiomontanus, Campanus, Sripati (Bhava Chalit), Koch, Topocentric, Alcabitius, Morinus, Meridian | `vv_houses` |
| IAU 2006 precession and IAU 2000B nutation; true sidereal time and obliquity for the Ascendant and cusps | `vv_nutation` |
| IAU 2006/2000A Earth orientation, CIO based: full 2000A nutation, CIP X/Y and CIO locator s, Earth rotation angle, GAST, polar motion with s′, GCRS to ITRS matrix (from TT/UT1 and the pole, or from UTC with a loaded IERS table) | `vv_nutation_iau2006a`, `vv_cip`, `vv_earth_rotation_angle`, `vv_gast_iau2006a`, `vv_celestial_to_terrestrial`, `vv_celestial_to_terrestrial_utc` | Same as ERFA to 1e-14 (matrix) and 1e-9 µas (nutation) |
| Delta T read-out and override | `vv_delta_t`, `vv_set_delta_t` |
| Vakri and margi stations, Mercury to Pluto | `vv_next_station` |
| Rise, set, upper and lower transit of any body or star; civil, nautical, astronomical twilight | `vv_rise_transit`, `vv_star_rise_transit`, `vv_twilight` |
| Apparent RA/Dec, topocentric azimuth/altitude, topocentric position | `vv_equatorial`, `vv_horizontal`, `vv_topocentric_position` |
| Phase angle, illumination, elongation, apparent diameter, visual magnitude | `vv_phenomena` |
| Mean lunar apogee (Lilith) and osculating apogee (true Lilith) | `vv_lunar_apogee`, `vv_osculating_apogee` |
| Lunar occultations of planets and stars visible somewhere on Earth | `vv_next_occultation`, `vv_next_star_occultation` |
| Heliacal rising and setting of Mercury to Saturn (Schaefer's visibility model, searched from the planet's conjunction with the Sun, the inferior one for Mercury and Venus: the first morning seen after it, the last evening seen before it; median within 1 day of Swiss Ephemeris, and within 2 days at 52° and 60° N for Venus to Saturn. Where light summer nights hide a planet for months after the conjunction, the engine gives the first sighting, while Swiss Ephemeris skips to the next cycle. Mercury apparitions within about 0.05 mag of the threshold, under 2% of them, can come out either way) | `vv_next_heliacal` |
| Sidereal chart with any ayanamsa and mean or true node | `vv_chart_ex` |

Fixed stars follow SOFA's chain: rigorous space motion (proper motion,
parallax and radial velocity, with the Doppler and light-time terms) from
J2000 or any catalogue epoch (`vv_star_position_epoch`, e.g. Gaia DR3's
J2016.0), annual parallax, solar light deflection, relativistic aberration
from the Earth's barycentric velocity, frame bias and IAU 2006 precession:
within 0.2 mas of SOFA over 1600-2600 (`tests/check_gaia.py`).
`tools/generate_nutation_series.py` rebuilds the nutation tables from ERFA.

Lal Kitab includes natal houses, annual houses for 120 years, the month
associated with an annual placement, chart rotation and the 35-year
graha cycle. The [Lal Kitab reference](docs/LAL_KITAB.md) gives the
numbering conventions, source edition and examples.

## Panchang

Neither Swiss Ephemeris nor Astronomy Engine has these. `tests/check_panchang.py`
checks them in `ctest` against start and end times found independently
from pyswisseph 2.10 (Moshier, sidereal) by bisection
(`tools/generate_panchang_reference.py`), with Delta T fixed to the
reference value.

| Calculation | Native entry point | Agreement |
| --- | --- | --- |
| Tithi (with paksha), nakshatra and pada, yoga, karana, sidereal Sun and Moon, at any moment, with any ayanamsa | `vv_panchang` | same limb in all 60 cases |
| Start and end of the tithi, nakshatra, pada, yoga, karana, Moon rashi or Sun rashi containing a moment | `vv_panchang_span` | within 5 s of Swiss Ephemeris (Sun rashi 2 s), 1800-2199 |
| Next occurrence of a given limb, such as Ekadashi, Pushya nakshatra, Vishti karana or a sankranti | `vv_next_panchang` | same |
| Hindu day at a site: sunrise to sunrise, sunset, vara, udaya tithi, kshaya and vriddhi tithis, nakshatra, yoga and karana at sunrise, dinamana and ratrimana | `vv_hindu_day` | sunrise within 20 s of Swiss Ephemeris (refraction models differ); vara, tithi and nakshatra in all 60 cases |
| Lunar month: amanta and purnimanta names, adhik and kshaya months, start and end, Vikram and Shaka samvat, samvatsara, ritu, Kali yuga year | `vv_lunar_month` | all 1,250 months of 1950-2050 (names, adhik, kshaya; new moons within 5 s); adhik months 2004-2026 and the kshaya month of 1982-83 as published |
| Rahu kaal, Yamaganda, Gulika kaal, Abhijit, Brahma, Vijaya and Nishita muhurtas | `vv_muhurta` | Drik Panchang, New Delhi, within 1 minute |
| Day and night choghadiyas (Udveg, Char, Labh, Amrit, Kaal, Shubh, Rog) | `vv_choghadiya` | same |
| Tamil Gowri Panchangam and Nalla Neram | `vv_gowri_panchangam` | [Drik Panchang's Pambu Panchangam convention](https://www.drikpanchang.com/tamil/tamil-gowri-panchangam.html), including Saturday night |
| The 24 horas and their lords | `vv_hora` | Chaldean order from the vara lord |
| Vargas D1, D2, D3, D4, D7, D9, D10, D12, D16, D20, D24, D27, D30, D40, D45, D60 and D81 (BPHS), sign and varga longitude | `vv_varga` | BPHS rules restated sign by sign, 6,656 longitudes including every part edge |
| Varga chart: ascendant, Sun to Saturn, Rahu and Ketu | `vv_varga_chart` | same |
| Upagrahas: Gulika (start, middle and end of Saturn's part), Kerala Mandi, Dhuma, Vyatipata, Parivesha, Indrachapa, Upaketu, Kala, Mrityu, Ardhaprahara, Yamaghantaka | `vv_upagrahas` | by definition |
| Special lagnas and sphutas: bhava, hora, ghati and vighati lagnas, pranapada, sree, indu and varnada lagnas, Bhrigu bindu, yogi and avayogi points with the yogi, duplicate yogi and avayogi planets | `vv_special_lagnas` | Jagannatha Hora's values within 2′ (from the Sun at birth with `VV_SUN_AT_BIRTH`; classical, from the Sun at sunrise, by default) |
| Avasthas (BPHS 45): Baladi, Jagradadi, Deeptadi, Lajjitadi | `vv_avasthas` | worked by hand for Raman's chart; rules over 200 charts (no published program values compared) |
| Ashtakavarga: bhinnashtakavarga of the Sun to Saturn and sarvashtakavarga by sign (BPHS) | `vv_ashtakavarga` | BPHS benefic places restated house by house, 200 charts; totals 48 to 56, 337 in all |
| Shadbala: sthana (uchcha, saptavargaja, ojhayugma, kendradi, drekkana), dig, kala (natonnata, paksha, tribhaga, abda, masa, vara, hora, ayana, yuddha), chesta, naisargika and drik bala, totals and required minimums, after B. V. Raman | `vv_shadbala` | B. V. Raman's and V. P. Jain's worked examples, component by component, within 1 virupa (known differences listed in tests/check_shadbala.py); rules checked over 150 charts |
| [Ayurdaya](docs/AYURDAYA.md) with Pindayu, Nisargayu and Amsayu, Haranas and method selection | `vv_ayurdaya` | Contributions, totals and method selection checked against independently stated rules over 150 charts |
| Vimshottari, Yogini and Ashtottari dashas: running maha, antar, pratyantar, sookshma and prana dashas, and every period of a level, with a chosen dasha year | `vv_dasha`, `vv_dasha_list` | textbook arithmetic for 300 births |
| Surya Siddhanta mode: true longitudes of the Sun, Moon, planets, Rahu and Ketu by the Siddhanta's own rules (mahayuga revolutions, ahargana from the Kali yuga, manda and shighra equations), its ayanamsa | `vv_surya_siddhanta` | the rules restated with exact fractions, 300 dates; sidereal year 365.258756 days and Mesha 30 d 22 h 26 min 48 s as the text |
| Avakahada chakra: varna, vashya, yoni, gana, nadi, paya (by nakshatra and by house), tatva, rashi and nakshatra lords, name-syllable pada, lagna and Sun signs | `vv_avakahada` | a real chart as a commercial app shows it (private test), and the Moon's nakshatra, pada and sign checked in 120 charts |
| Ghataka chakra of a Moon sign: month, tithi group, vara, nakshatra, yoga, karana, prahara, ghata Chandra for men and women (Muhurta Chintamani, Date panchang) | `vv_ghataka` | the real chart; tables differ in some yogas |
| Panchadha maitri: naisargika, tatkalika and five-fold friendship tables | `vv_maitri` | all 147 cells of the real chart; definitions in 120 charts |
| Prastharashtakavarga: which contributor gives each bindu | `vv_prastara_ashtakavarga` | the real chart's Sun and Moon tables; column sums equal `vv_ashtakavarga` in 120 charts |
| Jaimini chara karakas (7 or 8), karakamsha | `vv_chara_karakas` | the real chart; order by degree in 120 charts |
| Ishtakala in ghatikas, palas and vipalas; local mean time and the local time correction | `vv_ishtakala` | the real chart within 12 vipalas (sunrises differ by 2 s) |
| Bhava bala after B. V. Raman: bhavadhipati, dig, drishti, occupation, rising-sign bonus | `vv_bhava_bala` | V. P. Jain's worked example: 8 of 12 bhavas within 1 virupa (the rest explained in tests/check_shadbala.py); rules checked over 120 charts |
| Aspects on the bhava madhyas with strengths (conjunction, opposition, sextile, semi-square, sesquiquadrate) | `vv_bhava_aspects` | the 10 aspects the reference app shows on houses 1 to 10, strengths within 0.03 |
| Ashtakoota milan: varna, vashya, tara, yoni, graha maitri, gana, bhakoot and nadi points out of 36, nadi and bhakoot dosha | `vv_ashtakoota` | published examples; traditions differ in the vashya and yoni tables |
| Manglik dosha: Mars from the lagna, Moon and Venus, with and without the 2nd house, own-sign cancellation | `vv_manglik` | the real chart; houses checked in 200 charts |
| Kaal Sarp dosha (full or by sign only, Kaal Sarp or Kaal Amrit, the 12 kinds by Rahu's house) | `vv_kaal_sarp` | rules checked in 400 charts |
| Sade Sati (three phases) and the kantaka and ashtama dhaiyas, retrograde returns included | `vv_sade_sati` | Saturn's published sidereal ingresses of 2020-2028 to the day; kinds checked over 160 years |
| Jaimini rashi drishti, arudha padas A1-A12 (with upapada) and Chara dasha (K. N. Rao) | `vv_rashi_drishti`, `vv_arudha`, `vv_chara_dasha` | rules restated independently and checked in 150 charts |
| Narayana dasha with antardashas (P. V. R. Narasimha Rao, after Sanjay Rath) | `vv_narayana_dasha`, `vv_narayana_antardasha` | both worked examples of PVR's book (ch. 18) and Jagannatha Hora's dashas for a third chart |
| Kalachakra dasha with antardashas (BPHS 46, as PVR works it) | `vv_kalachakra_dasha`, `vv_kalachakra_antardasha` | PVR's book examples 95 and 97 and exercise 34 (ch. 24), exactly |
| Varshaphala: sidereal solar return, Muntha, the five office-bearers (tri-rashi pati, dina-ratri pati ...), Ikkabala, Induvara, Ithasala and Isharaf (Tajika Neelakanthi) | `vv_varshphal` | the Sun back on its birth longitude to 1e-7 degree; rules checked in 60 returns |
| Tajika sahams (the 36 sensitive points), Harsha bala, Pancha-vargiya bala, the sixteen Tajika yogas (Ikkavala ... Durupha), Mudda (varsha Vimshottari) and Patyayini dashas | `vv_sahams`, `vv_harsha_bala`, `vv_pancha_vargiya_bala`, `vv_tajik_yogas`, `vv_mudda_dasha`, `vv_mudda_antardasha`, `vv_patyayini_dasha`, `vv_patyayini_antardasha` | all 36 sahams within 2' of Jagannatha Hora; Harsha bala of PVR's example 119 and a second chart exactly; Patyayini of PVR's example 122 within half a day; yogas against the varshphal table over 150 charts |
| [Additional sign dashas and antardashas](docs/RASHI_DASHAS.md) | `vv_rashi_dasha`, `vv_rashi_dasha_ex`, `vv_rashi_antardasha` | Order, duration and subdivision checks across 150 charts |
| [Prasna Marga sphutas, graha arudhas and Kota Chakra](docs/EXTRA_CALCULATIONS.md) | `vv_sphutas`, `vv_graha_arudhas`, `vv_kota_chakra` | Arithmetic, P. V. R. Narasimha Rao's worked arudhas and all 28 Kota star sectors |
| Sthira dasha (from Brahma) and Shoola dasha with antardashas (PVR ch. 22-23) | `vv_sthira_dasha`, `vv_shoola_dasha`, `vv_shoola_antardasha` | Shoola seeds as PyJHora in 150 of 150 charts; Sthira for the Chennai chart (Brahma counts signs friendly by BPHS's natural relations, where PyJHora's sign table differs in about 1 chart in 10) |
| Argala and virodhargala on every sign (BPHS 31); Ishta and Kashta phala | `vv_argala`, `vv_ishta_kashta` | rules restated over 120 charts |
| Sarvatobhadra chakra vedha (28 nakshatras and 12 signs), Surya Kalanala and Shoola (trishula) chakras | `vv_sarvatobhadra`, `vv_kalanala`, `vv_shoola_chakra` | the classical front-vedha pairs over 300 charts; readings restated over 120 |
| Shayanadi avasthas with Drishti, Cheshta and Vicheshta sub-states (BPHS 45) | `vv_shayanadi` | the formula restated over 120 charts |
| 77 yogas: Pancha Mahapurusha, lunar and solar yogas, Gajakesari, Raja, Yogakaraka, Dhana, Vipareeta Raja, Neecha Bhanga, Parivartana, Lakshmi, Saraswati, kartari, the 32 Nabhasa yogas and more, each rule in [docs/YOGAS.md](docs/YOGAS.md) | `vv_yogas`, `vv_yoga_name` | every rule restated independently and compared over 3000 charts |
| Muhurta search: windows for Vivah, Griha Pravesh, vehicle, business, Namkaran and Mundan (presets after Muhurta Chintamani) or any rule of nakshatras, tithis, varas, lagnas and doshas (Bhadra, Rahu kaal, Panchak, Kharmas, Guru/Shukra asta, Chaturmas, adhik masa, lagna shuddhi) | `vv_muhurta_preset`, `vv_muhurta_search` | with Drik Panchang's panchang-shuddhi rule, 28 window edges of its 2026 Vivah list within 2.5 minutes; every window checked against the rule just inside and outside |
| KP: sign, star, sub and sub-sub lords; cusps and planets with their lords; the four levels of significators; ruling planets; the 249 horary numbers and horary cusps | `vv_kp_lords`, `vv_kp_chart`, `vv_kp_significators`, `vv_kp_ruling_planets`, `vv_kp_horary_start`, `vv_kp_horary` | published sub boundaries and 15 horary starts; definitions restated over 5000 longitudes and 60 charts |
| Vimshopaka bala in the Shad-, Sapta-, Dasha- and Shodashavarga schemes, and the Dashavarga amsha (Parijata ... Sridhama) | `vv_vimshopaka` | BPHS weights and points restated over 80 charts |
| Gochar: each sign and nakshatra change of a planet over a birth chart with houses from lagna and Moon and Ashtakavarga bindus | `vv_gochar` | Saturn's published entry into Meena (2025-03-29) within 10 minutes; every entry checked |
| Tribhagi dasha (`VV_TRIBHAGI`) and Sudarshan Chakra | `vv_dasha`, `vv_sudarshan` | against Vimshottari and the yearly count over 100 births |
| Prashna: lagna lord, karyesh and their Tajika Ithasala or Isharaf, with the Moon | `vv_prashna` | rules restated over 200 charts |
| Namakshar (naming syllable) of each of the 108 padas, Roman and Devanagari; Nadi amsha (D150) number and half | `vv_namakshar`, `vv_namakshar_devanagari`, `vv_nadi_amsha` | the published syllable table; the Chandra Kala Nadi count |
| A whole chart as JSON: lagna, grahas with nakshatra, pada, house and KP lords, panchang, Vimshottari dashas, yogas | `vv_chart_json` | every field compared with the engine's functions over 40 charts |

Ekadashi tithis of 2025 and 2026 fall within two minutes of Drik Panchang.
Indian panchangs differ by a few minutes in their sankranti times because
their Lahiri values differ by tens of arcseconds: Drik Panchang's Makara
sankranti of 2025 is 09:03 IST, Swiss Ephemeris's Lahiri gives 08:56, and
`VV_LAHIRI_VP285` 09:05. Pass the ayanamsa that your users expect.

## Earth satellites

Neither Swiss Ephemeris nor Astronomy Engine tracks satellites.
`tests/check_satellite.py` checks SGP4 and SDP4 against Vallado's
verification output and, for every case of his verification file
`SGP4-VER.TLE`, against the reference implementation (python-sgp4 2.24;
`tools/generate_satellite_reference.py`).

| Calculation | Native entry point | Agreement |
| --- | --- | --- |
| SGP4 and SDP4 from NORAD two-line elements: TEME position and velocity, low orbits and deep space (resonant 12- and 24-hour orbits, Molniya, GPS, geostationary) | `vv_satellite`, `vv_satellite_since_epoch` | 821 reference states of Vallado's verification set within 0.04 mm |
| Azimuth, elevation, range, range rate, sub-satellite point, sunlit flag from a site | `vv_satellite_look` | |
| Next pass: rise, highest point, set, visibility to the eye, duration | `vv_next_satellite_pass` | rise and set at the horizon to 0.001° |
| Any element set as text: TLE (Alpha-5 numbers) or CCSDS OMM in KVN, XML, JSON or CSV; epoch, numbers, period, perigee and apogee | `vv_sat_elements` | OMM and TLE give the same orbit within 1 cm |
| State in TEME, ITRS (UT1 and polar motion from an IERS table) or GCRS (IAU 2006/2000A) | `vv_sat_state` | Vallado's Appendix C within 9 mm; ERFA within 0.4 µm |
| Observation from a site: azimuth, elevation (refraction optional), range and rate, topocentric RA/Dec, sub-satellite point, sunlit fraction of the Sun (conical shadow), Sun altitude, phase angle; light time optional | `vv_sat_observe` | ERFA within 0.00002"; Skyfield within 0.004" |
| Next pass with refraction, light time, culmination azimuth and range, start and end of naked-eye visibility | `vv_sat_next_pass` | rise and set at the horizon to 0.0001°; grazing passes found |

## Stars, mutual occultations, meteor showers and Earth orientation

`tests/check_sky_extras.py` checks these in `ctest`.

| Calculation | Native entry point | Agreement |
| --- | --- | --- |
| Fixed stars with parallax and radial velocity: straight-line space motion from J2000 and annual parallax from the Earth's barycentric position, with distance | `vv_star_position_full` | Proxima, Barnard's Star, Sirius and 61 Cygni A over 1600-2600 within 7 mas of an independent computation |
| Mutual occultations and transits of the planets, with contacts, which planet is in front, and whether the discs meet as seen from the Earth's centre or only from part of it | `vv_next_planet_occultation` | all 12 published events of 1737-2133 found on their dates; 22 Nov 2065 Venus-Jupiter at 12:43 UT |
| The 37 meteor showers of the IMO working list (2026): activity, peak, radiant, velocity, ZHR; next peak; radiant altitude and expected hourly rate at a site | `vv_meteor_shower_info`, `vv_next_meteor_shower_peak`, `vv_meteor_radiant` | IMO 2026 peak times within half an hour (Perseids within their 02-04 h window) |
| IERS Earth orientation (finals2000A): polar motion, UT1-UTC, length of day, celestial pole offsets dX/dY; four-point Lagrange interpolation; Delta T from observed Earth rotation on the dates covered | `vv_load_eop`, `vv_eop`, `vv_eop_full`, `vv_eop_range` | Bulletin A values; no jump across leap seconds; no tidal UT1/pole terms |

## Threads, batch calls, uncertainty and a fallback without data

| Feature | Native entry point | Check |
| --- | --- | --- |
| Thread safety: the default pack loads once even when threads race to make the first call; Delta T, its model and the user ayanamsa can be set per thread | `vv_set_thread_delta_t`, `vv_set_thread_delta_t_model`, `vv_set_thread_user_ayanamsa` | `tests/check_threads.py`: eight real threads, 400 charts equal to serial results, settings isolated |
| Batch calls: all twelve grahas with speeds, a series of up to 400 longitudes, a month of Hindu days | `vv_positions`, `vv_longitude_series`, `vv_hindu_days` | `tests/check_batch.py`: equal to the single calls |
| Uncertainty of a position from the fit and from Delta T (an IERS table makes it tiny; minutes in antiquity and the far future) | `vv_uncertainty` | grows away from the present |
| Full error budget: measured data-pack and reduction errors, the published standard error of Delta T (Morrison and Stephenson 2004 to 1950; Huber's prediction error from 2005), its effect on the body and on houses, with flags for observed, fixed or predicted Delta T and uncharacterised cases | `vv_uncertainty_ex` | every term measured or published; NaN otherwise |
| Pack-free fallback: VSOP87E, Moshier lunar series and compact DE440 adjustments | `vv_set_fallback` | 1550–2649: 2,400 stratified positions per body differed from the DE440 pack by about 1″ or less. See [fallback validation](docs/FALLBACK_ACCURACY.md) |
| Precision modes per call: IAU 2006/2000A nutation, strict (no fallback), and the models each result rests on | `VV_FLG_IAU2000A`, `VV_FLG_STRICT`, `vv_calc_ex`, `vv_fallback_used` | `tests/check_modes.py`: nutation within 1e-4 uas of ERFA; apparent places against Horizons/SOFA 3.6-8 mas for the Sun and outer planets |

A native call uses one consistent view of the active data and settings.
Pack and Earth-orientation table changes wait for active calculations.
Memory-backed packs must stay immutable until replaced or unloaded.

## Swiss Ephemeris and Astronomy Engine parity

These additions bring the remaining everyday features of Swiss Ephemeris
and Astronomy Engine into the engine. `tests/check_extras.py` checks them
in `ctest` against stored values from pyswisseph 2.10 and Astronomy Engine
(`tools/generate_extras_reference.py`), with Delta T fixed to the
reference value.

| Calculation | Native entry point | Agreement |
| --- | --- | --- |
| Julian, Gregorian and historical calendar (Julian before 15 Oct 1582), day of week | `vv_julday`, `vv_revjul`, `vv_day_of_week` | exact |
| 22 house systems: adds Vehlow, Equal MC, Equal 0° Aries, Carter, Krusinski-Pisa-Goelzer, Horizontal, APC, Pullen SD, Pullen SR, Sunshine | `vv_houses` | under 9″ (Horizontal under 15″) |
| 36 Gauquelin sectors | `vv_gauquelin_sectors` | under 9″ |
| Vertex, equatorial ascendant, Koch and Munkasey co-ascendants, polar ascendant, ARMC | `vv_angles` | under 9″ (Vertex under 15″) |
| 48 ayanamsas: adds the Babylonian set, Aldebaran 15° Tau, J2000/J1900/B1950, Mardyks, Fiorenza, Valens Moon, galactic-equator (IAU 1958, true, Mula), Gil Brand, Cochrane, Wilhelm, True Sheoran | `vv_get_ayanamsa` | under 1″; galactic-centre modes keep the IAU galactic origin, about 45″ from Swiss Ephemeris |
| Heliocentric (with or without light time) and barycentric positions, Earth included (`VV_EARTH`) | `vv_heliocentric_position`, `vv_barycentric_position` | DE440 fits to 0.02″ |
| Osculating orbital elements (Swiss order, J2000 ecliptic; Earth means the Earth-Moon barycentre) | `vv_orbital_elements` | matches DE440 osculation |
| Planetary nodes and apsides, mean (Simon et al. 1994) or osculating, geocentric or heliocentric | `vv_planet_nodes_apsides` | mean under 5″ |
| Lagrange points L1-L5 of the Sun with a planet, and of the Earth and Moon | `vv_lagrange_point` | Astronomy Engine method |
| Delta T model choice: offline USNO (default), Espenak-Meeus or Stephenson-Morrison-Hohenkerk 2016 | `vv_set_delta_t_model` | SMH2016 table within 0.1 s of Swiss Ephemeris |
| Mean and apparent sidereal time, equation of time | `vv_sidereal_time`, `vv_equation_of_time` | 0.2 s, 0.4 s |
| J2000 equatorial positions, galactic coordinates, IAU constellations | `vv_equatorial_j2000`, `vv_galactic`, `vv_constellation` | exact |
| Lunar libration and apparent diameter | `vv_libration` | Meeus/Astronomy Engine |
| Rotation axes and prime meridians of the Sun, Moon and planets | `vv_rotation_axis` | IAU WGCCRE 2015 |
| Galilean moons outside 2020-2039 by the L1.2 theory | `vv_jovian_moon_position` | Astronomy Engine to 1 m; JUP365 to a few hundred km |
| Greatest elongation, perihelion and aphelion, Moon crossing the ecliptic, peak magnitude, hour angle, any altitude | `vv_next_max_elongation`, `vv_next_planet_apsis`, `vv_next_moon_node`, `vv_next_peak_magnitude`, `vv_next_hour_angle`, `vv_next_altitude` | seconds to minutes of Astronomy Engine |
| 5,070 named catalogue stars (HYG v4.1) by name, HR or HIP | `vv_named_star_position`, `vv_find_star`, `vv_star_catalogue_entry` | |
| Heliacal rising and setting of stars | `vv_next_star_heliacal` | median 2 days from Swiss Ephemeris (simplified visibility model) |
| First and last lunar crescent (Yallop q) | `vv_next_moon_crescent` | same day as Swiss Ephemeris in 36 of 40 cases, otherwise one day |
| Standard atmosphere, gravity at a site | `vv_atmosphere`, `vv_observer_gravity` | exact |

### General calculation, minor bodies and wider ranges

| Calculation | Native entry point | Agreement |
| --- | --- | --- |
| One call for any body and frame, like `swe_calc`: geocentric, heliocentric or barycentric; of date or J2000; ecliptic or equatorial; angles or x, y, z; apparent, without aberration or geometric; with or without nutation; tropical or sidereal (also Swiss's ecliptic-of-t0 and solar-system-plane projections); speeds for every body | `vv_calc` | Sun, Moon, planets and fictitious bodies within 0-3.5″ of Swiss Ephemeris (Moshier) 1900-2100; speeds within 2″/day; ECL_T0 0.3″, SSY 44″ (Swiss projects the ecliptic longitude) |
| Swiss's 15 fictitious bodies (Uranian Cupido to Poseidon, Isis, Nibiru, Harrington, Leverrier and Adams Neptunes, Lowell and Pickering Plutos) | `vv_calc` bodies `VV_CUPIDO`..`VV_PLUTO_PICKERING` | Kepler elements fitted to Swiss's built-ins, 0.0″ |
| User-defined ayanamsa (value at an epoch) | `vv_set_user_ayanamsa`, mode `VV_USER_AYANAMSA` | 0.3″ |
| House position of any point, Gauquelin sector of a point | `vv_house_position`, `vv_gauquelin_sector` | within 1e-4 house (Koch and Sunshine near the poles, and Swiss's southern Horizontal, differ by design) |
| Eclipse magnitude, obscuration, diameter ratio, umbral and penumbral magnitude, Saros series | `vv_eclipse_attributes` | 0.001-0.002 of Swiss Ephemeris |
| UTC with leap seconds (TT and UT1), conversion between UTC, TAI, TT, TDB and UT1 on two-part Julian days, TDB - TT at a site, local mean and apparent time, refraction both ways with pressure and temperature, horizontal to equatorial and back, `swe_cotrans` rotation | `vv_utc_to_jd`, `vv_jd_to_utc`, `vv_leap_seconds`, `vv_time_convert`, `vv_tdb_minus_tt_at`, `vv_lmt_to_lat`, `vv_lat_to_lmt`, `vv_refraction`, `vv_horizontal_to_equatorial`, `vv_equatorial_to_horizontal`, `vv_cotrans` | UTC exact; TAI/TT/TDB within 1e-10 s of ERFA; LMT/LAT 0.4 s; refraction 0.001°; reverse azimuth/altitude 0.003″ |
| All 895,910 numbered asteroids (or any subset) from JPL's element file, integrated (DOP853) under the Sun, planets, Pluto and Moon | `vv_load_asteroids`, `vv_calc` body `VV_AST_OFFSET + n`, `vv_asteroid_info`, `vv_asteroid_name`, `vv_find_asteroid` | JPL Horizons: Ceres, Vesta, Chiron, Ganymed 0.02-2″ over 1800-2100, Vesta 13″ by 2300; close Earth approachers (Apophis) diverge after encounters |
| User orbits (like `seorbel.txt`), perturbed or Kepler, any conic | `vv_set_user_orbit`, `vv_set_user_comet`, `vv_clear_user_orbit`, bodies `VV_USER_ORBIT + slot` | |
| Comets and unnumbered asteroids (JPL `ELEMENTS.COMET`, `ELEMENTS.UNNUM`); perturbations by the five largest asteroids and relativity | `vv_find_minor`, `vv_minor_info`, `vv_minor_name`, `vv_add_asteroids` | Horizons: Encke 0.2″, 1P/Halley 2.7″, Ceres 0.9″ in 1800, Vesta 6″ by 2300 |
| Saros member number | `vv_eclipse_attributes` out[6] | ten NASA cases exact |
| Besselian elements of a solar eclipse: x, y, d, l1, l2, mu (ephemeris meridian, as NASA), tan f1, tan f2, with NASA's lunar radii k1, k2 | `vv_besselian_elements` | NASA bulletins 2017, 2024, 2026: x within 1e-4 Earth radii, mu 5e-5° |
| Gauquelin sector from rising and setting (Swiss methods 2-5) | `vv_gauquelin_sector_rise` | 0.00005 sector, 0.003 with refraction |
| Naked-eye limiting magnitude and heliacal events with Schaefer's model | `vv_limiting_magnitude`, `vv_heliacal_event`, `vv_star_heliacal_event` | 0.03 mag median in twilight; heliacal dates median 0 days from Swiss, 95% within a day |
| Moons of Mars, Saturn, Uranus and Neptune (18), optional pack | `vv_planet_moon_position`, `vv_calc` bodies `VV_PLANET_MOON_BODY + i` | JPL satellite ephemerides to 3 km (Phoebe 21 km, Nereid 1,000 km) |
| Dates outside 1550-2650 from JPL DE441 (-13200 to 17191) in extension packs loaded beside the core pack | `vv_add_data`, `vv_data_range` | long-term precession (Vondrak et al. 2011) and obliquity blend in outside 1300-2700 |

The moons pack is built with `python3 tools/generate_planet_moons.py OUT.vvd
--mars mar097.bsp --saturn sat441l.bsp --uranus ura111.bsp --neptune
Triton.nep097.30kyr.bsp --neptune nep101.bsp` (JPL satellite kernels from
<https://ssd.jpl.nasa.gov/ftp/eph/satellites/bsp/>; 1975-2075 by default,
about 38 MB) and loaded with `vv_add_data`.

Asteroid element packs are built with
`python3 tools/make_asteroid_pack.py ELEMENTS.NUMBR asteroids.vva` (all
numbered asteroids, about 79 MB, or `--max-number 10000` for about 0.9 MB)
from <https://ssd.jpl.nasa.gov/dat/ELEMENTS.NUMBR>. Extension packs are
built from the [JPL NAIF DE441 kernels](https://naif.jpl.nasa.gov/pub/naif/generic_kernels/spk/planets/) with
`python3 tools/make_extended_pack.py de441_part-1.bsp --start-year -3000 --end-year 1550 OUT.vvd`
(about 18 MB per thousand years, 7.7 MB gzipped), or every pack outside
1550-2650 with `--all DIRECTORY` (32 packs, 536 MB, -13199 to 17190); load
them with `vv_add_data` after the core pack. For the full set, pass
`--kernel-part de441_part-2.bsp` with `--all DIRECTORY`. The manual
GitHub workflow `DE441 extension packs` verifies the 1550 and 2650
boundaries by default. Enable its publish input to build, verify and
release the full compressed set. With all packs loaded the Sun, planets and Moon match DE441 to
0.06″ (Moon 0.3″) over the whole span, and searches such as equinoxes work
at any date in it. Ship only the packs an app needs. The Galilean moon fits and the
thirteen fitted small bodies stay limited to their own ranges; the
integrated asteroids need the loaded ephemeris to cover the date.

Data for these features: heliocentric planets and the Sun's barycentric
offset (`tools/generate_heliocentric.py`, about 4.4 MB compressed), mean
nodes and apsides (`tools/generate_mean_apsides.py`), the SMH2016 Delta T
table (`tools/generate_delta_t.py`), constellation boundaries and the L1.2
moon theory from Astronomy Engine (`tools/generate_astronomy_tables.py`),
and the star catalogue (`tools/generate_star_catalog.py`).

## Build smaller data packs

The default build contains the full DE440 pack. To prepare a smaller pack
from the same fitted records:

```sh
python tools/make_data_pack.py data vishwamitra-vedh-modern.vvd \
  --start-year 1950 --end-year 2101 --manifest
```

The end year is exclusive. The command keeps whole coefficient records
with a two-day margin for the requested interval. Load the resulting
binary with `vv_load_data` or `vv_load_data_memory`. Optional objects
retain only the data available for them within the chosen interval.
`vv_data_range` reports the loaded Moon records, including their padding.

Pass `--manifest` to the same command or to `make_extended_pack.py`,
`generate_planet_moons.py` and `make_asteroid_pack.py` to generate a
`.vvd.json` or `.vva.json` sidecar. It gives the format version, binary
SHA-256, input provenance and available ranges for every coefficient
channel. For the integrated asteroid catalogue, the sidecar reports
element epochs. Propagation coverage depends on the planetary packs
loaded and the quality of each orbit. Keep the manifest beside the
uncompressed binary that it describes.

Every pack these tools write ends with the SHA-256 of its contents (48
bytes; earlier engines ignore it). The engine rejects a truncated pack at
load; `vv_data_verify(i)` recomputes the digest of loaded pack `i` (about
80 ms for the full pack), and `vv_set_data_check(VV_DATA_CHECK_PRESENT)`
or `VV_DATA_CHECK_REQUIRED` makes every later load do so first.
`vv_data_pack_count` and `vv_data_pack_info` list the loaded packs, their
spans and whether each is memory-mapped (POSIX `mmap`, Windows file
mapping) or in memory. Before shipping a pack, run
`python tools/check_data_pack.py PACK.vvd`, which checks the structure,
the trailer and the sidecar, including each channel's SHA-256 (manifest
version 2). `--no-trailer` writes a pack without the trailer.

For DE441 coverage beyond DE440, load the full DE440 pack first and then
attach the needed DE441 files using `vv_add_data`. The DE441 extension
set fills dates outside the full DE440 interval. The modern pack is
intended for applications using the shorter interval.

## Regenerate the coefficients

The [interpolated lunar apsides](docs/EXTRA_CALCULATIONS.md#natural-lunar-apsides)
use neighboring lunar distance extrema from the engine ephemeris.

For direct JPL kernel queries, [the SPK reader](docs/SPK.md) reads a
`.bsp` file and returns a geometric Cartesian state without converting
the kernel to a `.vvd` data pack.

The checked-in files are the only data needed for regular builds. To change the data version, obtain the official JPL DE440 SPK, then run the generator in a separate Python environment.

```sh
python3 -m pip install -r tools/requirements.txt
python3 tools/generate_ephemeris.py /path/to/de440.bsp
python3 tools/generate_heliocentric.py /path/to/de440.bsp
ctest --test-dir build --output-on-failure
```

Rebuild before running the checks. The generator prints the input file hash and checks error at seven points per fitted interval. Review angular and horizon comparisons before changing the app's engine version.

### Benchmark against the original JPL vectors

Install the benchmark dependencies in Python 3.12, then pass the original
`de440.bsp`, the built shared library and its data pack.

```sh
python -m pip install -r tools/requirements-benchmark.txt
python tools/check_de440_precision.py de440.bsp build/libvishwamitra_vedh.so \
  build/vishwamitra-vedh-de440.vvd --compare-engines --json benchmark.json
```

The command checks geometric geocentric ICRF states for 10 bodies at
720 fixed-seed modern epochs (1900–2100) and 361 additional epochs across
the bundled span, including J2000. It reports the p95, maximum and, in
JSON, the Julian day of the maximum for each body's angular, range and
Cartesian velocity errors. The JSON includes sample epochs and hashes
of the kernel, library and pack. On Windows or macOS, pass the path to
the DLL or dylib from your build.

`--compare-engines` also runs Astronomy Engine and Swiss Ephemeris on
the modern sample. Astronomy Engine's mean J2000 axes are converted to
ICRF. Swiss uses the embedded DE441 from the pinned package and refuses
fallback to another model. The engine is called with TT (Delta T set to 0) and
DE440 is read at the matching TDB (ERFA `dtdb`), as the engine itself
does when it reads its coefficients. Astronomy Engine and Swiss
Ephemeris get the same numeric Julian days. These residuals describe
geometric states relative to DE440. Apparent positions, observer event
timing and ancient-date accuracy require separate reference cases.

For before-and-after checks, add `--baseline-library /path/to/old-library`.
Both builds use the same pack by default. If the old build uses a different
pack, pass `--baseline-pack /path/to/old-pack` as well. Without
`--compare-engines`, the original tools requirements are sufficient.

To evaluate a direct ICRF Cartesian fit, run
`python tools/check_icrf_fit.py de440.bsp benchmark.json`. It samples
the same epochs and estimates Cartesian coefficient size. It is a
standalone experiment for geometric states and does not generate
engine-loadable data.

- JPL input SHA-256 `a4ce9bf9b3282becc9f4b2ac3cebe03a2ae7599981aabd7265fd8482fff7c4b5`
- [DE440 export information](https://ssd.jpl.nasa.gov/planets/eph_export.html)
- [Park et al. 2021, The JPL Planetary and Lunar Ephemerides DE440 and DE441](https://doi.org/10.3847/1538-3881/abd414)
- [USNO Circular 179, IAU reference systems and precession](https://aa.usno.navy.mil/downloads/Circular_179.pdf)
- [Espenak and Meeus, ΔT polynomials](https://eclipse.gsfc.nasa.gov/SEcat5/deltatpoly.html)

### Benchmark asteroid and comet orbits

The offline minor-body benchmark uses frozen geometric ICRF vectors
from JPL Horizons for Ceres, Vesta, Encke, Halley and Apophis around the
2029 encounter. Build the numbered asteroid and comet element packs from
the JPL sources before running it:

```sh
python tools/make_asteroid_pack.py asteroids.vva ELEMENTS.NUMBR --numbers 1,2,4,10,704,99942
python tools/make_asteroid_pack.py comets.vva ELEMENTS.COMET
python tools/check_minor_horizons.py build/libvishwamitra_vedh.so \
  build/vishwamitra-vedh-de440.vvd asteroids.vva comets.vva --json minor-benchmark.json
```

The report records input checksums and orbital element epochs. By default
each sample starts from the loaded elements. Use `--reuse-cache` to measure
sequential requests instead. Vedh evaluates the same numeric dynamical
day as Horizons. Its planetary pack and force model can differ from the
reference. In particular, errors can grow through close planetary encounters
and over long comet arcs. The benchmark reports those differences for its
sample dates and orbital element inputs.

For a close encounter, `vv_set_user_barycentric_state` can start the
perturbed calculation from a recent geometric ICRF state supplied by a
reference ephemeris. Use Horizons center `500@0`, frame ICRF, geometric
vectors and AU/day. The setter takes the numerical dynamical epoch as a
TT Julian day. Run the benchmark with `--compare-seeds` to measure the
Apophis example against the same dated references as the catalogue run.
A seed improves the starting state. Errors in the underlying planetary
ephemeris and force model can still grow through the encounter.

Comets' outgassing and asteroids' Yarkovsky drift enter through
`vv_set_nongrav` (Marsden's A1, A2, A3 with the water-ice g(r)) or
`vv_set_nongrav_law` (any g(r), as JPL gives ALN, R0, NM, NN, NK).
`vv_next_close_approach` finds the next closest approach to the Sun, the
Moon, a planet or the Earth, with its distance and relative speed.
`vv_set_orbit_covariance` takes a covariance of cometary elements (JPL
small-body database order: e, q, tp, node, peri, i) and
`vv_orbit_covariance_at` propagates it linearly to any date.
`tests/check_nbody.py` compares with JPL Horizons: 2P/Encke within 11 km
over 2.2 years either side of its epoch (216 km without its forces),
Apophis within 56 km over 8 years, and the Apophis flyby of 2029 April 13
within 2.3 s and 6 km of Horizons' 38,011 km. The rest comes from what is
not modelled: the Earth's oblateness during flybys, the big asteroids
without an asteroid pack, and the comets' delay term DT.

`vv_moid` gives the minimum orbit intersection distance of a minor body
with a planet or the Earth at a date, and `vv_moid_elements` that of any
two conics, with the true anomalies of the closest points and the other
local minima. `vv_close_approach_uncertainty` maps a body's covariance to
its next close approach: the sigma of the time and the distance, the
position and uncertainty ellipse on the modified target plane, and the
3-sigma least and greatest distance. `tests/check_neo.py` checks the MOID
against an independent brute-force search (1e-15 AU) and the mapping
against finite differences of perturbed re-integrations (Apophis 2029:
3.464 s against 3.465 s), and both against JPL: Earth MOIDs of 20 bodies
within 1.4e-5 AU of the small-body database, and the 3-sigma distance
ranges of 7 approaches within 0.2-1.4 % of the Close Approach Data.

## Extended astronomy API

Times use Julian days. See each function's time-scale convention in the
[API reference](docs/API.md). Position and event times in this table use UT.

| Calculation | Native entry point | Coverage and conventions |
| --- | --- | --- |
| Apparent positions from Sun and Moon through Pluto | `vv_position` | 1550–2649, geocentric longitude, latitude and AU distance in the mean ecliptic of date |
| Mean and osculating ascending lunar nodes | `vv_lunar_nodes` | 1550–2649, tropical. Add 180° modulo 360 for the corresponding descending node |
| Moon phases and planetary angular events | `vv_next_alignment` | 1550–2649, oriented longitude difference. Use Moon then Sun, with angles 0°, 90°, 180° and 270° for the four principal phases |
| Equinoxes, solstices and lunar apsides | `vv_next_season`, `vv_next_lunar_apsis` | 1550–2649, Earth-centred. The apsis result includes distance |
| When a body reaches a longitude (any body, tropical or sidereal, geocentric or heliocentric): sankrantis, a planet on a natal degree, each pass of a retrograde loop | `vv_next_crossing` | Sun within 1 s, Moon within 0.1 s, heliocentric Mars and Jupiter within 14 s of Swiss Ephemeris's `solcross`, `mooncross` and `helio_cross` |
| Solar and lunar eclipses, Mercury and Venus solar transits | `vv_next_event` | 1550–2649. Search uses peak inside the requested interval. Returns outer contacts, peak, subtype and optional horizon visibility. Solar eclipses support site-specific contacts |
| Ayanamsha and house cusps | `vv_get_ayanamsa`, `vv_houses` | 48 sidereal ayanamsas, tropical positions and 22 house systems. Some quadrant schemes return an undefined result at polar latitudes |
| Fixed stars | `vv_named_star_position`, `vv_star_position` | Seven built-in entries and 5,070 HYG v4.1 catalogue entries. Supports caller-supplied coordinates, proper motion and distance, with optional Gaia DR3 packs |
| Io, Europa, Ganymede, Callisto | `vv_jovian_moon_position` | Jupiter-centred geometric J2000/ICRF vectors in km. Uses JUP365 fits for 2020–2039 and the L1.2 theory elsewhere in the planetary ephemeris span |
| Asteroids and comets | `vv_asteroid_position`, `vv_load_asteroids`, `vv_calc` | Built-in fits for selected small bodies and numerical propagation for objects in a loaded JPL element pack. Integration coverage depends on the planetary ephemeris and orbit epoch |

Eclipse and transit times use geometric limb models. The tests compare
selected peaks with published reference cases. The maps and contacts use an approximate sea-level horizon. See the
Astronomy explorer section for exact API conventions. Star catalogue entries can include proper motion, parallax and radial velocity.
Pluto and the giant planets use DE440 system barycentres. The reported
interpolation errors compare with the source model and exclude physical and
time-scale uncertainties.

### Additional data preparation

The regular build uses the same local coefficient format for all objects.
For regeneration, use the official JUP365 kernel for the Galilean moons
and download Sun-centred Type 21 SPK files from Horizons for each small
body. The checked-in small-body tables use Horizons SPK requests with
`START_TIME=2020-01-01`, `STOP_TIME=2040-01-01` and small-body commands
`1;`, `2;`, `3;`, `4;` and `2060;`.

```sh
python3 -m pip install spiceypy==8.4.0
python3 tools/generate_objects.py --jup365 /path/to/jup365.bsp
python3 tools/generate_objects.py --de440 /path/to/de440.bsp \
    --asteroid ceres /path/to/ceres.bsp --asteroid pallas /path/to/pallas.bsp \
    --asteroid juno /path/to/juno.bsp --asteroid vesta /path/to/vesta.bsp \
    --asteroid chiron /path/to/chiron.bsp
```

- JUP365 SHA-256 `dbf016c01ba4d022154838000cf3f06962cf958ddc503a366f7fe8f81495c5cb`.
- Sampled fit residuals were below 1 km per Galilean component, 0.000003° for the five small bodies' angles and 0.0000003 AU for their distances.
- [NAIF satellite kernels](https://naif.jpl.nasa.gov/pub/naif/generic_kernels/spk/satellites/)
- [JPL Horizons API](https://ssd-api.jpl.nasa.gov/doc/horizons.html)
- [NASA eclipse and transit references](https://eclipse.gsfc.nasa.gov/eclipse.html)

## Astronomy explorer and eclipse maps

The Flutter home screen opens **Astronomy**. It uses the same native library
to show event times in UTC, observer visibility, planet and small-body
positions, Jupiter-centred moon vectors, house cusps and true/mean nodes.
Its fixed-star picker works without a network connection.

- `vv_event_contacts` returns available penumbral, outer, and inner contact
  pairs. Solar eclipse contacts are site-specific, lunar contacts are
  geocentric, and Mercury/Venus transit contacts can be geocentric or
  site-specific. Missing phases are represented as NaN.
- `vv_next_event_at_site` and `vv_event_contacts_at_site` calculate local
  circumstances at a WGS84 ellipsoidal height in metres. Pass an angular
  horizon in degrees to the search to account for an obstruction or a
  depressed horizon. The horizon affects visibility. Contact times use
  geometric spherical limbs.
- The `vv_next_local_occultation_at_horizon` and
  `vv_next_local_star_occultation_at_horizon` functions apply an angular
  horizon to the visibility flags for first contact, maximum and last
  contact, using the geometric altitude of the target centre.
- `vv_solar_track_at` intersects the lunar shadow axis with WGS84 and finds
  approximate cross-track umbral or antumbral edges. A hybrid event has both
  total and annular sections. Partial solar eclipses have no centerline.
- `vv_solar_coverage` and `vv_lunar_visibility` provide visibility grids for
  the offline maps. The app samples them at the global peak. Solar shading
  shows the fraction of the Sun's disc covered above the local horizon.
  Lunar shading shows the Moon above the standard horizon. Contact times
  use mean limb geometry and a standard sea-level horizon with no local
  terrain, atmospheric conditions or limb-topography correction.
- The small-body catalogue has 13 entries. In addition to the original
  five, it includes Astraea, Iris, Flora, Hygiea, Psyche, Eros, Haumea and
  Eris. Regenerate these with the existing Horizons workflow using
  commands `5;`, `7;`, `8;`, `10;`, `16;`, `433;`, `136108;`
  and `136199;`.
- The app includes 5,070 HYG v4.1 stars with visual magnitude 6 or brighter,
  excluding the Sun. The selector supports names and HYG, HR or HIP
  identifiers where present. It passes the selected record's coordinates
  and proper motion to `vv_star_position`; the distance field remains
  unspecified for stars. The packaged star data uses CC BY-SA 4.0.

To regenerate the two app display assets from local copies, run
`python3 tools/generate_display_data.py /path/to/hygdata_v41.csv /path/to/ne_110m_land.geojson /path/to/BhagyaDarpan/mobile/assets`.
The catalogues of displayed stars and land outlines are assets, separate
from the native engine and the planetary coefficient tables. See the
astronomy data notices in BhagyaDarpan (`mobile/assets/astronomy_data_notices.md`) and [THIRD-PARTY.md](THIRD-PARTY.md) here.
