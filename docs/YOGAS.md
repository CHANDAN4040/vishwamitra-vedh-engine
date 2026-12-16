# Yogas detected by `vv_yogas`

`vv_yogas(jd, lat, lon, mode, out[77])` returns one value per `enum vv_yoga`:
1 when the yoga is present, else 0; for Raja (Parashari), Dhana, Neecha Bhanga
and the three Parivartanas, the number of combinations found.
`vv_yoga_name` gives each name.

Conventions used throughout:

- Houses are whole signs counted from the lagna (or from the Moon or Sun where
  said). Kendras are houses 1, 4, 7, 10; trikonas 1, 5, 9; dusthanas 6, 8, 12.
- Aspects are Parashari graha drishti by sign: every planet aspects the 7th
  sign from it, Mars also the 4th and 8th, Jupiter the 5th and 9th, Saturn the
  3rd and 10th. The nodes cast no aspect here.
- Natural benefics: Jupiter, Venus, Mercury and the waxing Moon (less than 180°
  ahead of the Sun). Malefics: Sun, Mars, Saturn, Rahu, Ketu, waning Moon.
- Two planets are *related* when they share a sign, aspect each other, or are
  in each other's signs (exchange).
- A planet is *strong* when it is in its own or exaltation sign or in a kendra
  or trikona.

| # | Yoga | Rule |
| --- | --- | --- |
| 0-4 | Ruchaka, Bhadra, Hamsa, Malavya, Shasha | Mars, Mercury, Jupiter, Venus, Saturn in own or exaltation sign in a kendra from the lagna (Pancha Mahapurusha) |
| 5 | Sunapha | a planet (Mars to Saturn) in the 2nd from the Moon, none in the 12th |
| 6 | Anapha | a planet in the 12th from the Moon, none in the 2nd |
| 7 | Durudhara | planets in both the 2nd and 12th from the Moon |
| 8 | Kemadruma | no planet (Mars to Saturn) in the 2nd or 12th from the Moon |
| 9 | Kemadruma bhanga | Kemadruma, and a planet in a kendra from the lagna or the Moon (or the Moon in a kendra) |
| 10 | Gajakesari | Jupiter in a kendra from the Moon |
| 11 | Adhi | Mercury, Jupiter and Venus all in the 6th, 7th or 8th from the Moon |
| 12 | Chandra-Mangala | Moon and Mars in one sign |
| 13 | Shakata | the Moon in the 6th, 8th or 12th from Jupiter |
| 14 | Amala | only natural benefics (Mercury, Jupiter, Venus) in the 10th from the lagna or from the Moon |
| 15 | Vesi | a planet (Mars to Saturn) in the 2nd from the Sun, none in the 12th |
| 16 | Vasi | a planet in the 12th from the Sun, none in the 2nd |
| 17 | Ubhayachari | planets in both the 2nd and 12th from the Sun |
| 18 | Budha-Aditya | Sun and Mercury in one sign |
| 19 | Guru-Chandala | Jupiter with Rahu or Ketu |
| 20 | Grahana | Sun or Moon with Rahu or Ketu |
| 21 | Shrapit | Saturn with Rahu |
| 22 | Angaraka | Mars with Rahu or Ketu |
| 23 | Kaal Sarp | Sun to Saturn all on one side of the Rahu-Ketu axis (see `vv_kaal_sarp` for the kinds) |
| 24 | Raja (Parashari) | number of pairs of a kendra lord and a trikona lord that are related |
| 25 | Yogakaraka | one planet ruling both a kendra and a trikona other than the lagna |
| 26 | Dhana | number of related pairs among the lords of 1, 2, 5, 9 and 11 |
| 27-29 | Harsha, Sarala, Vimala | lord of the 6th, 8th, 12th in a dusthana (Vipareeta Raja yogas) |
| 30 | Neecha Bhanga | number of debilitated planets whose sign lord, exaltation-sign lord, or the planet exalted in that sign stands in a kendra from the lagna or the Moon |
| 31-33 | Maha, Khala, Dainya Parivartana | exchanges of signs: Dainya when one of the signs is the 6th, 8th or 12th; Khala when one is the 3rd; Maha otherwise |
| 34 | Lakshmi | 9th lord in own or exaltation sign in a kendra or trikona, and the lagna lord strong |
| 35 | Shubha Kartari | only natural benefics in the 2nd and in the 12th (both occupied) |
| 36 | Papa Kartari | only malefics in the 2nd and in the 12th (both occupied) |
| 37 | Chatussagara | every kendra occupied (Sun to Saturn) |
| 38 | Mahabhagya (male) | birth by day, lagna, Sun and Moon in odd signs |
| 39 | Mahabhagya (female) | birth by night, lagna, Sun and Moon in even signs |
| 40 | Saraswati | Jupiter, Venus and Mercury in kendras, trikonas or the 2nd, Jupiter in own, exaltation or a natural friend's sign |
| 41 | Parvata | a natural benefic in a kendra, and the 6th and 8th empty or holding only benefics |
| 42 | Kahala | lords of the 4th and 9th in kendras from each other, lagna lord strong |
| 43 | Chamara | lagna lord exalted in a kendra and aspected by Jupiter |
| 44 | Shankha | lords of the 5th and 6th in kendras from each other, lagna lord strong |

Nabhasa yogas (BPHS ch. 35), counting the seven planets Sun to Saturn:

| # | Yoga | Rule |
| --- | --- | --- |
| 45-47 | Rajju, Musala, Nala | all in movable, fixed, dual signs |
| 48 | Mala | benefics in three kendras, no malefic in a kendra |
| 49 | Sarpa | malefics in three kendras, no benefic in a kendra |
| 50 | Gada | all in, and filling, two adjacent kendras (1-4, 4-7, 7-10, 10-1) |
| 51 | Shakata | all in, and filling, the 1st and 7th |
| 52 | Vihaga | the 4th and 10th |
| 53 | Shringataka | the 1st, 5th and 9th |
| 54 | Hala | the 2nd, 6th, 10th, or 3rd, 7th, 11th, or 4th, 8th, 12th |
| 55 | Vajra | benefics in the 1st and 7th, malefics in the 4th and 10th |
| 56 | Yava | malefics in the 1st and 7th, benefics in the 4th and 10th |
| 57 | Kamala | all four kendras, filled |
| 58 | Vapi | all in panapharas (2, 5, 8, 11) or all in apoklimas (3, 6, 9, 12) |
| 59-62 | Yupa, Ishu, Shakti, Danda | all within the four houses from the 1st, 4th, 7th, 10th |
| 63-66 | Nauka, Koota, Chhatra, Chapa | all within the seven houses from the 1st, 4th, 7th, 10th |
| 67 | Ardhachandra | all within seven consecutive houses starting from a house that is not a kendra |
| 68 | Chakra | all in, and filling, houses 1, 3, 5, 7, 9, 11 |
| 69 | Samudra | all in, and filling, houses 2, 4, 6, 8, 10, 12 |
| 70-76 | Vallaki, Daama, Paasha, Kedara, Shoola, Yuga, Gola | the planets occupy 7, 6, 5, 4, 3, 2, 1 signs (Sankhya yogas) |

Texts differ on details (for example whether Sunapha also counts the Sun, or
whether the Nabhasa yogas need every listed house occupied); the rules above
are the ones implemented, so a program that differs can be compared rule by
rule. `tests/check_yoga.py` restates every rule independently and compares
them over 3000 random charts.
