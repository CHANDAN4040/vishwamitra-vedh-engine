# Jyotish rules and their sources

Where traditions differ, the engine's default follows Brihat Parashara Hora
Shastra (BPHS); the alternatives are options, never silent substitutes.
Each rule below names the text it follows and the test that writes the rule
out independently. Sources of the other Jyotish functions (yogas, dashas,
shadbala, KP, Tajika, chakras) are listed in the README and in
[YOGAS.md](YOGAS.md).

## Vargas (`vv_varga`, `vv_varga_ex`, `vv_varga_chart_ex`)

| Division | Default rule | Source | Test |
|---|---|---|---|
| D1, D2, D3, D4, D7, D9, D10, D12, D16, D20, D24, D27, D30, D40, D45, D60 | BPHS ch. 6 (D2: Sun's hora Leo, Moon's Cancer) | BPHS ch. 6 | `tests/check_varga.py` |
| D81 | navamsha of the navamsha | BPHS 6 | `tests/check_varga.py` |
| D5 | odd signs Ar Aq Sg Ge Li, even Ta Vi Pi Cp Sc | P. V. R. Narasimha Rao, *Vedic Astrology: An Integrated Approach*, 6.2.5 | `tests/check_varga.py` |
| D6 | from Aries (odd) or Libra (even) | Rao 6.2.6 | `tests/check_varga.py` |
| D8 | from Aries, Sagittarius or Leo (movable, fixed, dual) | Rao 6.2.8 (one online table starts fixed from Leo and dual from Sagittarius; not followed) | `tests/check_varga.py` |
| D11 | from the sign as many back from Aries as the sign is ahead of it | Rao 6.2.11 (rudramsha) | `tests/check_varga.py` |
| D150 | Chandra Kala Nadi count (`vv_nadi_amsha`) | Chandra Kala Nadi | `tests/check_names_json.py` |

Schemes of `vv_varga_ex` (names as in Jagannatha Hora):

| Scheme | Divisions | Rule |
|---|---|---|
| `VV_VARGA_PARASHARA` | as `vv_varga` | the default |
| `VV_VARGA_PARIVRITTI` | 1-300 | part p of sign s in sign N s + p (mod 12): parivritti dwaya hora, parivritti traya drekkana |
| `VV_VARGA_PARIVRITTI_EVEN_REVERSED` | 1-300 | the same, even signs' parts reversed: Uma-Shambhu hora, Uniform Krishna Mishra navamsha |
| `VV_VARGA_SOMANATHA` | 1-300 | odd signs on from Aries, even signs back from Pisces |
| `VV_VARGA_JAGANNATHA` | 3 | from the movable sign of the element, then its 5th and 9th |
| `VV_VARGA_KASHINATHA` | 2 | the sign lord's two signs in Kashinatha's order, reversed in even signs |
| `VV_VARGA_NADI` | 9 | fire and air forward from Aries and Libra, earth and water backward from Capricorn and Cancer (Rangacharya's Krishna Mishra, Sanjay Rath's nadi navamsha) |

The optional `VV_VARGA_RAMAN_HORA` (D2) follows the
[2005 Raman Hora worked discussion](https://www.indiadivine.org/content/topic/1230118-multiple-replies-re-new-method-for-understanding-finances-raman-hora-brilliant/).
The first 15 degrees use the natal ruler and the remainder uses the
eleventh ruler. Odd signs use the day then night domicile, even signs
reverse that order. The Sun and Moon have one domicile each. The tests
include the discussion's Pisces, Virgo and Scorpio examples. This identifies
the specific modern scheme without attributing its authorship to B.V. Raman.

Kalachakra D9 follows the [Saravali amsa table](https://saravali.github.io/astrology/kala_motion.html)
for the Moon, using the nakshatra groups in `src/kalachakra.c`.
Applying the mapping to each chart point and retaining the fractional
part are engine conventions.

The two optional D10 variants specify counting directions explicitly.
For even natal signs the first part starts at the inclusive ninth counted
forward or backward, then successive signs run backward. For Taurus this
gives Capricorn or Virgo respectively. Both keep degrees within each
part increasing. These are configurable calculations without a claim
of classical authority. The default BPHS calculation stays unchanged.

## Combustion (`vv_combustion`, `vv_combustion_orbs`)

Default orbs attributed to the Surya Siddhanta: Moon 12°, Mars 17°, Mercury
14° (12° retrograde), Jupiter 11°, Venus 10° (8° retrograde), Saturn 15°.
Some tables give Mars 8° when retrograde; `vv_combustion_orbs` takes any orbs.
Test: `tests/check_rules.py`.

## Graha drishti (`vv_graha_drishti`)

BPHS ch. 26: full 7th aspect for all; Mars 4th and 8th, Jupiter 5th and 9th,
Saturn 3rd and 10th. Options: the partial aspects of BPHS 26.3-4 (quarter,
half, three quarters) and node aspects (5th, 7th, 9th), which BPHS does not
give but many follow. Test: `tests/check_rules.py`.

## Dasha year

`vv_dasha`, `vv_chara_dasha`, `vv_narayana_dasha` and `vv_sthira_dasha` take
the length of the dasha year in days (0 for 365.25; 360 for the savana year,
365.2564 sidereal, and so on).
