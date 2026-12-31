# Lal Kitab

## Natal chart

The natal chart uses the numbered-house convention described by Pt. Laxmi
Kant Vashisth and Pt. Beni Madhav Goswami in [Lal Kitab, Volume 1, Example C-II](https://www.everand.com/book/616801664/Lal-Kitab).
The sign rising at birth becomes house 1. The following whole signs
become houses 2 through 12 in zodiac order. The API returns house
numbers. For Aquarius rising, Aquarius is house 1, Pisces is house 2 and
Aries is house 3.

Use `vv_lal_kitab_chart` with the UT Julian day, geographic latitude, east
longitude, ayanamsa and node choice. It uses the same positions and
ascendant as `vv_chart_ex`. Pass 0 for the mean node or 1 for the true
node. The south node (Ketu) occupies the house opposite the north node
(Rahu).

The result gives the house of each graha in this order: Sun, Moon,
Mercury, Venus, Mars, Jupiter, Saturn, Rahu, Ketu. Every value is an
integer from 1 through 12. Values can repeat when grahas share a house.
If signs are already available from another natal chart, call
`vv_lal_kitab_house` with the ascendant sign and the graha sign. Input signs
are numbered from 1 (Aries) through 12 (Pisces).

```python
import vishwamitra_vedh as vv

jd_ut = vv.julday(2000, 1, 1, 12, vv.GREGORIAN_CALENDAR)
houses = vv.lal_kitab_chart(jd_ut, 28.6139, 77.2090, vv.LAHIRI, 0)
```

The native regression checks the published Aquarius example, all 144
sign pairs and 144 natal charts using both node options.

## Palm sign chart and property directions

The procedure on p. 155 assigns the identified zodiac sign to the
palm or finger's fixed house and fills the remaining houses in zodiac
order. `vv_lal_kitab_palm_sign_chart` accepts that observation as a house
and sign number. Its first result is the sign of house 1. The book's
example places Gemini (3) in house 12, producing Cancer (4) in house 1.
The caller identifies the mark and its house before calling the API.
`vv_lal_kitab_palm_effect_classes` returns the resulting ascendant
sign and its lord as rashiphal, as described on p. 155. The same page
uses a Moon observed in house 5 as a grahaphal reference specifically
for matters of house 5. Pass an optional graha mark and the subject
house to evaluate that second rule.

`vv_lal_kitab_house_direction` returns the kind and compass bearing from
the direction row on p. 1004.

| House | Property reference | Bearing |
| --- | --- | --- |
| 1 | East | 90° |
| 2 | Northwest | 315° |
| 3 | South | 180° |
| 4 | Northeast | 45° |
| 5 | East wall | 90° |
| 6 | North | 0° |
| 7 | Southwest | 225° |
| 8 | South wall | 180° |
| 9 | Courtyard | None (-1) |
| 10 | West | 270° |
| 11 | West wall | 270° |
| 12 | Southeast | 135° |

## Birth weekday and time grahas

On pp. 41–42 the day starts at local sunrise. Supply the weekday of
that sunrise, numbered as in `vv_day_of_week` (Monday 0 to Sunday 6).
The text describes the birth time qualitatively, so the caller selects
the applicable description.

| Birth period in the text | Time graha |
| --- | --- |
| First part after sunrise | Jupiter |
| After the first part of the day, before midday | Sun |
| Moonlit night | Moon |
| New-moon night | Venus |
| Midday | Mars |
| Afternoon before evening | Mercury |
| Dark night or a day under very dark clouds | Saturn |
| Established evening before night | Rahu |
| Dawn before sunrise | Ketu |

`vv_lal_kitab_birth_rulers` returns the weekday graha, the supplied
time graha and the weekday graha's reference house from p. 42.
The Monday evening example gives Moon, Rahu and house 4. The Tuesday
early-day example on pp. 154–155 gives Mars, Jupiter and house 3.

## 35-year graha cycle

`vv_lal_kitab_cycle` implements the sequence and intermediary grahas in
Rupchand Joshi's [Lal Kitab (1952), printed pages 38–40](https://www.lalqitab.com/downloads/Updated-2025/LalQitab_1952.pdf).
The order is Jupiter, Sun, Moon, Venus, Mars, Mercury, Saturn, Rahu and
Ketu. A full cycle is 420 months. Each graha's period has three equal
parts, with the intermediary graha from the table for that part.

Pass the first graha and the number of whole months since the start of
its period. The start is month zero. This keeps the start of an
individual's cycle explicit, as in the book's example beginning with
Saturn in the seventh year. The return values give the main and
intermediary grahas, elapsed and total main months, and elapsed and total
intermediary months.

```python
main, intermediary, elapsed, length, part_elapsed, part_length = (
    vv.lal_kitab_cycle(vv.JUPITER, 24)
)
assert (main, intermediary, elapsed, length) == (
    vv.JUPITER, vv.JUPITER, 24, 72
)
```

Printed pp. 214–215 also build the cycle around a known event.
`vv_lal_kitab_cycle_from_event` takes the event's graha, age in
completed months, and whether it marks the start or end of that
graha's period. It evaluates the cycle before and after the event.
The text uses a first marriage to mark the start of Venus and uses
the end of a Venus period when the event instead establishes its
ending date. The caller identifies the event and converts its date
to age in months. In the printed example the start of running year
17 anchors Venus at month 192. It lasts through running year 19,
and the following Mars period starts at month 228.

```python
main, *_ = vv.lal_kitab_cycle_from_event(vv.VENUS, 192, 0, 228)
assert main == vv.MARS
```

## Varshphal

`vv_lal_kitab_varshphal_house` maps a natal house to its annual house
using the table in [Lal Kitab (1952), printed pages 222–225](https://www.lalqitab.com/downloads/Updated-2025/LalQitab_1952.pdf),
in Haresh Pancholi's Hindi transcription. `vv_lal_kitab_varshphal`
returns all nine graha houses directly from birth data. Pass the running
year of life, from 1 at birth to 120. For example, use 25 after the 24th
birthday.

The table has a fixed structure: each row sends the twelve natal houses
to twelve different annual houses, and within every block of twelve
years each natal house visits every annual house once. The first column
repeats every twelve years. Eleven cells of the transcription break this
structure, and each has exactly one value that restores it. The engine
uses those values:

| Year | Natal house | Printed | Engine |
|------|-------------|---------|--------|
| 51 | 6 | 8 | 3 |
| 52 | 6 | 11 | 7 |
| 82 | 3 | 7 | 2 |
| 83 | 3 | 10 | 12 |
| 84 | 3 | 12 | 8 |
| 85 | 3 | 6 | 10 |
| 86 | 3 | 3 | 8 |
| 87 | 3 | 7 | 1 |
| 88 | 3 | 1 | 4 |
| 117 | 5 | 2 | 6 |
| 120 | 1 | 4 | 6 |

In years 82–88 the transcription repeats the natal-house-4 value in the
natal-house-3 column. The corrected years 82–84 agree with independent
copies of the table. The worked sentence immediately before the table
and its row for year 16 give different values for natal house 10. The
API uses the table (annual house 7), which fits the structure.

Printed pages 218–221 describe two month-numbering conventions. An annual
placement in a house occupied at birth uses the corresponding
Vaisakh-based month number. If the house was empty at birth, it uses the
annual Sun's house as a month number counted from the birthday.
`vv_lal_kitab_varshphal_month` returns that index. The caller supplies the
occupancy flag. Calendar dates depend on the calendar used by the caller.

To derive the monthly chart, rotate all annual placements by assigning
the Sun's annual house to the desired month number. The general house
rotation function also accepts anchors and target houses supplied for
other derived charts.

```python
annual = vv.lal_kitab_varshphal(jd_ut, 28.6139, 77.2090, vv.LAHIRI, 0, 25)
sun_house = int(annual[0])
monthly = [vv.lal_kitab_rotate_house(int(h), sun_house, 5) for h in annual]
```

### Effect houses for a year

The 1952 text also gives remainder-based rules for a graha's effect:

- `vv_lal_kitab_individual_effect_house` (p. 219) divides the running year
  by the natal house. The remainder is the effect house; a zero keeps
  the natal house. The example puts a natal house-11 Sun in effect house
  8 in year 52, with the other grahas retaining their natal houses.
- `vv_lal_kitab_ordinary_effect_house` (pp. 216–217) describes the ordinary
  effect on things associated with a graha. It uses special divisors 12,
  11 and 10 for houses 1, 2 and 3. The natal house is kept if the
  remainder is zero or points to a vacant house. The Moon example on p.
  217 uses divisor 3 for a house-3 Moon, conflicting with the explicit
  list of divisors on p. 216. This function uses the explicit list.

For a children-related reading, `vv_lal_kitab_children_effect_house`
applies the worked rule on p. 217 to house 5. If house 5 is occupied, the
reference stays in the natal chart. Year 25 uses house 5; year 26 uses
house 1 if occupied, otherwise house 5. When natal house 5 is vacant,
the reference is Ketu's house in the year's Varshphal. The returned
flag distinguishes the natal and annual references.

### Varshphal subcharts

`vv_lal_kitab_subchart` rotates the nine houses together using the worked
charts on printed pp. 219–222. Pass the houses in the usual chart order.
Ordinals are numbered from one and refer to a period in the supplied
chart; the caller determines dates and times in the chosen calendar.

| Kind (`VV_LK_SUBCHART_*`) | Input chart | Anchor | Ordinal |
| --- | --- | --- | --- |
| `MONTH` | Annual | Sun | Month 1–12, numbered from house 1 |
| `DAY` | Monthly | Mars | Day 1–31, counted from Mars's house |
| `HOUR` | Daily | Jupiter | Hour 1–24, counted from Jupiter's house |
| `MINUTE` | Hourly | Saturn | Minute 1–60, numbered from house 1 |
| `SECOND` | Minute | Mercury | Second 1–60, counted from Mercury's house |
| `NIGHT` | Annual | Rahu | House 2 |
| `DAYLIGHT` | Annual | Ketu | House 2 |
| `WEEK` | Selected source chart | Venus | Destination house 1–12 |
| `DEGREE` | Second | Moon | Destination house 1–12 |

Counting from a graha's house starts at one and wraps through the
twelve houses. The worked example puts Saturn in house 1 for minute 25
and Mercury in house 6 for second 28. For the daylight chart, the text
of p. 222 puts Ketu in house 2; the diagram draws it in house 4, although
its other eight placements match the rotation to house 2. The engine
uses the text.

Printed p. 219 lists the anchors for week and degree charts. The degree
example on p. 221 rotates the second chart so the Moon moves from house
11 to house 3. The page labels this example 35 degrees. The week and
degree modes require a destination house because these passages give
no general rule for mapping a week or degree to that house.

```python
monthly = vv.lal_kitab_subchart(vv.LK_SUBCHART_MONTH, 5, *map(int, annual))
daily = vv.lal_kitab_subchart(vv.LK_SUBCHART_DAY, 17, *map(int, monthly))
hourly = vv.lal_kitab_subchart(vv.LK_SUBCHART_HOUR, 23, *map(int, daily))
```

## Rules of the 1952 edition

These functions follow the 1952 edition as transcribed by Haresh
Pancholi. Page numbers are the printed numbers of that transcription (the
PDF page is seven higher). Graha sets are bitmasks in the
`vv_lal_kitab_chart` order (bit 0 Sun … bit 8 Ketu); house sets have
house 1 in bit 0. Every function that reads a chart takes the nine
houses, so it works for a natal chart and for a Varshphal chart alike.

| Function | What it returns | Source |
|---|---|---|
| `vv_lal_kitab_relation` | friend (1), equal (0) or enemy (−1) | p. 31 |
| `vv_lal_kitab_house_info` | lord, exalted, debilitated, pakka ghar and awakening graha of a house | pp. 29, 51, 97–98 |
| `vv_lal_kitab_drishti` | the houses a house aspects and the strength | p. 102 |
| `vv_lal_kitab_analysis` | sleeping grahas and houses, rin, teva flags, kayam grahas, masnui grahas | see below |
| `vv_lal_kitab_dhokha` | deceptive grahas of a year of life | pp. 148–149 |
| `vv_lal_kitab_minor_house` | governing house of years 1–12 in a minor chart | p. 49 |

### Drishti

The arrow chart on p. 102 has seven arrows: 1→7 and 4→10 at 100%,
3→9, 3→11 and 5→9 at 50%, 6→12 and 8→2 at 25%. The book has no 2→6
arrow, which some later writers add. `vv_lal_kitab_graha_drishti`
also reports the explicit special targets: Mercury in 12 looks at 6
(pp. 104 and 106–107), and Saturn in 6 looks back at 2 (pp. 616–617).
The fourth value carries the special target, or zero when absent.
The house percentages apply only to the ordinary targets.

### Sleeping grahas and houses

A house sleeps when it is empty and no graha aspects it (p. 97). A graha
in its pakka ghar is always awake. A graha in 1, 3, 4, 5, 6 or 8 sleeps
when every house it aspects is empty (p. 97). A graha of the later side
sleeps when the house that wakes it is empty: 7 needs 1 (p. 73), 11 needs
3 (the Venus example on p. 98), 12 needs 6, 2 needs 10 (p. 60), 10 needs 2
(p. 79), and 9 needs any of 2, 3 or 5 (p. 77 and p. 98).

### Rin

`VV_LK_RIN_*` follow the table on pp. 125–127: a rin is indicated when
one of the listed enemy grahas sits in one of the listed houses. The book
also asks that the afflicted graha itself be manda (pp. 122–124).
After assessing which grahas are manda, pass their graha bitmask and
the placement rin mask to `vv_lal_kitab_rin_confirmed`. For example,
Pitri rin passes this filter when the placement indicates it and the
manda mask marks Jupiter. The caller supplies the full manda assessment
because the planet chapters also give context-dependent exceptions.

### Teva

`VV_LK_TEVA_*` follow pp. 43–49 and 226–227. Blind: two of the enemy
pairs listed on p. 226 together in house 10. Half blind (nuhrata): Sun in
4 and Saturn in 7. Minor (nabalig): houses 1, 4, 7 and 10 are empty, hold
only Saturn, Rahu or Ketu, or hold Mercury alone. Dharmi: Rahu or Ketu in
4 or with the Moon, and Saturn in 11 or with Jupiter; p. 43 joins the two
with "and", and both halves are also reported on their own.

### Kayam

A kayam graha (p. 47) is untouched by any enemy: no enemy shares its
house, owns it, has it as pakka ghar or aspects it, and the graha is not
debilitated there.

### Masnui

`VV_LK_MASNUI_*` are the thirteen pairs of the table on p. 27. A pair
counts when both grahas share a house.

### Planet-specific reading references

`vv_lal_kitab_saturn_eye_houses` returns the explicit target houses
in the Saturn passage on printed p. 597. The mask has house 1 in bit
0. Saturn in house 1 names house 7; in house 2 it names 8 and 12;
in house 3 it names 5, 9 and 11; in house 4 it names 2, 8, 10 and 11;
and in house 10 it names 2, 3, 4 and 5. A zero mask means this
passage gives a description or condition instead of a set of targets.
The regular house aspects and the Saturn-in-6 exception remain
available through the drishti APIs.

`vv_lal_kitab_saturn_eye_conditions` adds the remaining chart-dependent
conditions in the p. 597 eye passage. It returns the existing explicit
target-house mask plus the following condition flags.

| Saturn's house | Condition |
| --- | --- |
| 5 | House 10 is empty, or Jupiter or Ketu is there. The two cases give separate flags. |
| 6 | House 2 is empty. |
| 7 | Saturn is kayam or awake. |
| 8 | House 3 is empty or holds a papi graha. |
| 9 | A friend of Saturn occupies house 2. |
| 11 | House 3 holds a pap graha, or house 1 holds a friend of Saturn. |
| 12 | House 2 holds a friend of Saturn, or Venus and Mars are both kayam. |

The implementation follows the p. 42 distinction between the two terms: pap means Rahu and Ketu, while papi also includes Saturn.
Kayam, waking and friendship use the existing engine rules.

`vv_lal_kitab_mercury_reference` returns the reference graha mask from
the Tote Ki 35 table on pp. 1060–1061. House 7 gives both Mercury and
Venus. House 9 yields an empty mask because the text explicitly
omits it. Houses 3 and 8 both reference Mars. The second output is
1 for nek Mars in house 3, -1 for bad Mars in house 8, or 0 otherwise.

### Phaladesh reading index

`vv_lal_kitab_phaladesh_page` locates all 108 individual graha-and-house
readings in the [1952 Pancholi transcription](https://www.lalqitab.com/downloads/Updated-2025/LalQitab_1952.pdf).
The table gives printed start pages. Add seven to the page for the
one-based PDF viewer position. Mercury in house 6 and Saturn in house 1
begin at the first house-specific reading on pp. 562 and 599.
The Ketu house-9 material is repeated on p. 735, so the index uses its
first occurrence on p. 732.

| Graha | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Sun | 317 | 320 | 323 | 326 | 330 | 333 | 338 | 344 | 347 | 350 | 353 | 356 |
| Moon | 372 | 378 | 383 | 388 | 392 | 395 | 399 | 403 | 407 | 410 | 414 | 418 |
| Mercury | 544 | 547 | 551 | 556 | 559 | 562 | 564 | 567 | 572 | 576 | 578 | 581 |
| Venus | 433 | 438 | 442 | 446 | 449 | 453 | 461 | 467 | 470 | 473 | 476 | 479 |
| Mars | 489 | 492 | 495 | 498 | 506 | 509 | 513 | 516 | 520 | 522 | 525 | 527 |
| Jupiter | 246 | 255 | 262 | 266 | 271 | 275 | 278 | 283 | 286 | 290 | 295 | 299 |
| Saturn | 599 | 602 | 606 | 609 | 612 | 616 | 620 | 625 | 628 | 632 | 636 | 641 |
| Rahu | 651 | 656 | 660 | 663 | 666 | 670 | 673 | 677 | 680 | 683 | 686 | 690 |
| Ketu | 701 | 704 | 706 | 709 | 712 | 715 | 724 | 727 | 732 | 738 | 741 | 744 |

The page numbers can be presented alongside the house placements.
The index covers the individual readings. The multi-graha narratives
and the detailed conditions described on these pages require separate
rule data.

### Sun in all twelve houses

`vv_lal_kitab_sun_house_flags` matches 77 selected, explicitly named
placement, contextual and running-year premises across the Sun readings.
The bit meanings depend on natal Sun's house; use the corresponding
`VV_LK_SUN_<HOUSE>_*` enum. Multiple bits can coexist. Contextual manda,
uttam and kayam graha masks use the standard chart-order bits; the
manda-house mask uses house 1 in bit 0. No assessment is inferred from an
unset bit.

| Natal Sun house | Printed pages | Selected criteria |
| --- | --- | --- |
| 1 | 318–319 | Mercury or Venus in 7, Mars in 5, Saturn in 8, vacant 7, Moon 2 with Saturn 11 (placement only, excluding the Venus–Mercury aspect assessment on p. 318). |
| 2 | 320–322 | Vacant 8, Moon in 6 or 8, Mercury/Rahu/Ketu in 8 or 9, Mercury in 10, Mars in 8 or 9, Saturn in 10 or 11, lone Sun, Mars in 1 with Moon in 12. |
| 3 | 324–325 | Moon uttam or manda, Mercury with Sun, manda houses 9 and 11, Mercury or a papi graha manda. |
| 4 | 328–329 | Jupiter or Mars in 10, Venus and Moon both with Sun, Mercury with Sun, papi manda, Saturn in 7, and named Rahu/Saturn/Jupiter or Moon/Venus/Saturn patterns. |
| 5 | 332 | Venus in 2 or 7, Saturn in 11, Moon in 4, Jupiter uttam, Jupiter in 9 or 12 with Moon in 4 and Sun kayam. |
| 6 | 333–337 | Rahu or Saturn in 1, Ketu in 1 or 7 (natal or annual), Mars in 4 or 10, lone Sun, vacant 2 in year 22, Mercury in 12, and named Rahu/Saturn or Moon/Rahu combinations. |
| 7 | 338–343 | Vacant 1, lone Sun, Venus or papi in 2, Mercury in 9, occupied natal 8 moving to annual 2, Saturn in 1. |
| 8 | 345–346 | Sun's friend in 1 or with Sun, lone Sun, Venus in 1/5/10, Jupiter manda, Mercury in 2. |
| 9 | 348–349 | Mercury in 3 or 5, Rahu in 1/3/5. |
| 10 | 351–352 | Lone Sun, Moon in 4, Venus in 4 with Saturn manda, papi in 6 or 7 through year 34, Saturn manda, vacant 4. |
| 11 | 354–355 | Lone Sun; Moon in 8, Saturn manda and Mercury in 3. |
| 12 | 357–358 | Venus with Mercury, Saturn in 6, Ketu in 2 after year 24, lone Sun, papi in 1, Moon in 6. |

The house-7 annual transition is calculated from the existing Varshphal
table, which also identifies year 5 in addition to the years enumerated
on p. 343. It reports the structural transition rather than asserting
the narrative applies in every matching year. These flags do not
automate palm markings, life circumstances, interpretive conclusions
or remedies from the printed text.

### Moon in all twelve houses

`vv_lal_kitab_moon_house_flags` evaluates 87 selected structural and
caller-assessed premises from the Moon chapters (printed pp. 372–422).
Use the matching `VV_LK_MOON_<HOUSE>_*` enum for natal Moon. The masks
and validation follow the Sun API. A placement premise can be part of a
larger narrative condition, and is not itself a prediction.

| Natal Moon house | Printed pages | Selected premises |
| --- | --- | --- |
| 1 | 372–377 | Jupiter 4/Saturn 10, Venus or Mercury 7, vacant 7 before year 24, manda 8, annual Moon 1, Mercury in 7 with Venus or Mars there (p. 376). |
| 2 | 378–382 | Mercury 6, Sun 1 with Saturn 10 or 11, contextual Jupiter/Venus uttam, Ketu 12, Jupiter 11, papi and named enemy placements, Mercury 3/Jupiter 9, annual Moon 1. |
| 3 | 383–387 | Mercury uttam or Moon kayam; manda Mercury with annual Moon 1 or Mercury 11; Sun/Saturn/Mercury/Jupiter pattern, Mars 4, Mercury or Ketu 11, manda occupant of 8 in year 8. |
| 4 | 388–391 | Lone Moon, exactly two natal companions, Jupiter 6 or 10, Saturn 9/11, Sun/Jupiter named patterns, Rahu 10. |
| 5 | 392–395 | Sun 10 or 11, Mercury 7 or 11, vacant 9, Moon manda. |
| 6 | 397–398 | Jupiter 2, Mercury 2 or 12, Sun 12, named Mars/Mercury patterns. |
| 7 | 401–402 | Mercury uttam, vacant 8, Saturn 3, Jupiter 7, Moon manda, Venus and Mercury 1. |
| 8 | 403–406 | Sun/Venus uttam, Mercury and Saturn manda, Jupiter 4, Jupiter/Saturn 2, Mercury uttam, Mercury 2 and Jupiter 9/12, vacant or manda 2, Mercury 4/12, Rahu 12, Jupiter or Sun manda. |
| 9 | 407–409 | Friend 5, papi 3 or with Moon, occupied 4, Mercury 5, Venus 3. |
| 10 | 410–414 | Sun outside 1/7/10 or in 7; Saturn 1/3/4; manda or enemy 3, papi and named placements, Saturn 4 or Venus 1, five-graha placement pattern and empty 2 on p. 414. |
| 11 | 415–417 | Sun and Mercury 4, Mercury 5, annual Moon 2, Saturn 3. |
| 12 | 418–422 | Papi, Mercury or Venus in 2/12; Mars or Mercury 4, Sun and Mercury 3, Jupiter uttam. |

Annual placements use the engine's existing Varshphal table rather than
assuming that every printed age list is exhaustive. Palm signs, remedies,
subjective verdicts such as nek, and narrative life outcomes remain
outside these flags.

### Venus in all twelve houses

`vv_lal_kitab_venus_house_flags` matches 83 selected placement, contextual
and annual premises from the 1952 Pancholi transcription. The enum
`VV_LK_VENUS_<HOUSE>_*` depends on natal Venus's house. As with the Sun
and Moon APIs, the caller supplies contextual manda, uttam and kayam
masks. An unset bit means the assessment was not supplied; the output
identifies chart premises, not an interpreted verdict.

| Natal Venus | Printed pages | Selected premises |
|---|---|---|
| 1 | 433–437 | Saturn assessments, houses 7/10 empty or occupied only by Mercury and papi, named Mars/Mercury/Rahu positions, enemy and Mercury condition. |
| 2 | 441 | Saturn in 2 or 9, a separate Saturn-9 flag, Jupiter in 6/12, papi companion. |
| 3 | 443–445 | Ketu uttam, Saturn 9, named friends or Mars in 2/7 with Mercury uttam, Moon uttam with no supplied manda mark for house 8, Jupiter 9, Mercury 11, named enemies 9/11, combined Mars/Mercury manda. |
| 4 | 448–449 | Lone Venus with houses 2/7 vacant, Saturn/Moon companions and contextual conditions, Jupiter 1, Mercury 6 or Mercury/Moon manda. |
| 5 | 451–452 | Sun 1/Mars 3, Venus or Moon manda, enemy in 1/7. |
| 6 | 456–459 | Enemy or manda houses 2/8, Moon kayam or uttam, Mars companion, Sun/Jupiter 2/6 and occupied 12, vacant 2, Ketu/Jupiter placements, Rahu 2, Mercury 8 and Saturn/Ketu conditions. |
| 7 | 461–466 | Lone Venus, annual Venus 1, Mercury 2/4/6, Saturn 11, two lone-graha conditions, Jupiter/Rahu companions or manda, Moon 1, Sun 4/Moon 1/Saturn 7, Sun/Mercury 8, vacant 1 or 8. |
| 8 | 467–469 | Occupied or vacant 2, annual Venus 12, named kayam grahas, enemy companion, Venus manda. |
| 9 | 470–472 | Moon/Jupiter manda, enemy in 4, occupied 4 moving to annual 1 with an enemy or manda occupant, Moon 7 or manda, vacant 1, Jupiter companion or manda. |
| 10 | 474–475 | Saturn 1/10, vacant 4, Saturn uttam or 9/11 without an enemy companion, occupied 1/5, lone Moon 2/4/7, Venus annual 1/7, Saturn annual return. |
| 11 | 477–478 | Mercury or Moon kayam, Rahu 12, Mercury 3/11, vacant 3. |
| 12 | 480–481 | Jupiter–Saturn conjunction, Mercury 2/6 and kayam, vacant or caller-marked manda houses 2/7, Mercury manda, Rahu 2/6/7/12. |

The annual flags use the existing Varshphal table rather than assuming
the printed age enumerations are exhaustive. House-12 vacancy and manda
flags deliberately report separate observable premises rather than fixing
an ambiguous combined interpretation. Non-placement, palm and life
circumstance conditions remain outside the API; these are historical
astrological rule references and not scientifically validated predictions.

### Jupiter in the first house

`vv_lal_kitab_jupiter_first_flags` evaluates nine named conditions from
printed pp. 248–253. It returns zero if natal Jupiter is outside house 1.

| Printed page | Conditions covered |
| --- | --- |
| 248–251 | House 7 occupied with no p. 31 enemy of Jupiter in house 1, house 7 empty, Mars in 7, and Sun in 9. |
| 252 | Rahu in years 8–12, Venus in 13–15 and Mercury in 16–19, when the named graha is with Jupiter or in house 2, 5, 9 or 12. Mercury's stated outer limit of years 20–21 has a separate flag. |
| 253 | Natal Saturn in 9 is separate from the annual test. Saturn assessed as manda reaches annual house 7 in years 18–27. The printed sample row for all twelve natal houses matches the engine's Varshphal table. |

Multiple conditions may be returned together. The function takes
Saturn's contextual manda assessment from the caller.

### Jupiter in the second house

`vv_lal_kitab_jupiter_second_flags` matches nine checks on pp. 255–260
when natal Jupiter is in house 2. The caller supplies the relevant
manda, uttam and contextual kayam graha masks. The general kayam rule
excludes Jupiter in Venus's house 2 because Venus is an enemy.
The p. 258 condition explicitly permits kayam Jupiter in that house,
so its assessment is supplied separately.

| Printed page | Covered criteria |
| --- | --- |
| 255, 257 | House 8 empty, year 27, and the interval from year 16 through 32. |
| 258 | Jupiter alone in 2, kayam and uttam, with no manda occupant or named enemy (Mercury, Venus or Rahu) in 9. |
| 259 | Houses 8, 9, 10 and 12 all occupied; separately, house 8 empty while Sun, Moon, Saturn, Rahu or Mercury occupies 6. |
| 260 | Moon and Mars together in 8, Saturn in annual house 2, and a graha marked manda in natal house 2 or 8. |

The flags describe the chart and age premises of the selected entries.

### Jupiter in the third house

`vv_lal_kitab_jupiter_third_flags` evaluates 14 chart criteria on
printed pp. 263–265 for natal Jupiter in house 3. The context mask
supplies the reader's assessments of kayam Jupiter, nek or bad Mars,
uttam house 2, manda Mercury and nek Saturn.

| Printed page | Covered criteria |
| --- | --- |
| 263 | Kayam Jupiter. The annual-return criterion is checked from year 26 when Jupiter returns to house 3 and either Mars is nek with an uttam house 2 or a friend of Jupiter occupies house 2. |
| 264 | Kayam Jupiter with house 11 occupied, house 9 occupied, or a friend in 5. Also Mars in 2 or Saturn in 9, the separate Saturn-in-9 reading, Saturn in 2, nek Saturn, and Mercury in 7. |
| 265 | Sleeping Jupiter, Moon in 12, bad Mars, and Saturn in 4 with manda Mercury. The sleep criterion uses the engine's existing Lal Kitab sleep calculation. |

Friendship uses the p. 31 table. Each criterion retains its own flag
where more than one condition applies.

### Jupiter in the fourth house

`vv_lal_kitab_jupiter_fourth_flags` evaluates 16 chart criteria on
printed pp. 266–270. The caller supplies the manda and uttam masks
and the contextual kayam Moon and papi Saturn assessments.

| Page | Conditions |
|---|---|
| 266–268 | Houses 2, 5, 9, 11 and 12 clear of the named enemies; Moon in 1 with Saturn in 10; Sun or Mars uttam; Moon in 2; Jupiter sleeping when house 10 is vacant. |
| 269 | Moon receives the stated support outside house 2; Moon kayam; Ketu uttam; Mercury uttam or Sun in 10; Saturn in 2, 9 or 10; Rahu uttam. |
| 269–270 | Natal Mercury in 10 moves to annual house 4; Saturn manda; a named enemy in house 10; Rahu manda; Ketu manda. |

Named enemies here are Mercury, Venus, Rahu and Saturn when assessed as
papi. The ten ages printed on p. 270 match the annual placement table.
The age-34 remark in the description gives an emphasis, since the same
page lists earlier matches at 11 and 23. The return flag follows the
placement and returns every matching year.

### Jupiter in the fifth and sixth houses

`vv_lal_kitab_jupiter_fifth_sixth_flags` matches 19 criteria from printed
pp. 271–277. The caller supplies the manda and uttam masks, Saturn's
contextual papi classification and the assessment of the second-house
drishti described on p. 276.

| Natal Jupiter | Criteria |
|---|---|
| 5 (pp. 271–274) | Friends in 2, 9, 11 or 12; a friend specifically in 9; the five reference houses clear of the named enemies; Saturn in natal or annual house 9; Saturn or Mercury assessed as uttam; Ketu in 11, assessed as manda, or outside 5 and 9; Rahu in 9 or assessed as manda. |
| 6 (pp. 275–277) | The five introductory reference houses clear of the named enemies; houses 2, 5, 9 and 12 clear in the later passage; the latter condition with a friend in those houses, lone Jupiter and clear second-house drishti; Mercury and Ketu assessed as uttam or manda. |

The five reference houses are 2, 5, 9, 11 and 12. The enemies named in
these passages are Mercury, Venus, Rahu and Saturn when assessed as
papi. The individual flags preserve independently matching conditions.

### Jupiter in the seventh and eighth houses

`vv_lal_kitab_jupiter_seventh_eighth_flags` matches 23 criteria from
printed pp. 278–286. The caller supplies contextual planetary and house
assessments, including a favorable Mars link to house 2. For the seventh-house conditions the explicit empty house 2
criterion is kept separately from the general graha sleep calculation.

| Natal Jupiter | Criteria |
|---|---|
| 7 (pp. 278–282) | Saturn in 7 or 9; Ketu, Mercury or Rahu uttam; Sun in 1; a friend in 1, 2, 5, 9 or 12; empty house 2 and the stronger case with 1 also empty; a named enemy in 2, 5, 7, 9 or 12; Venus manda; Saturn or Mercury in 2, 6 or 12; Saturn or Mercury manda in 9 or 11; Jupiter manda. |
| 8 (pp. 283–286) | Houses 2 and 4 uttam; Moon uttam with houses 2, 5, 9 and 12 uttam; Venus in 2, 6 or 8; Mercury outside 9; Mars nek or with a favorable link to house 2; Saturn or Mars in 4 or 7; Jupiter manda or surrounded by enemies; Mars manda or bad; a named enemy in 2, 5, 9 or 12; Mercury manda. The continuation on p. 286 adds vacant 12, Rahu manda, Ketu manda and Saturn in 2. |

These passages name Mercury, Venus, Rahu and Saturn assessed as papi
as enemies. Each flag retains its own criterion.

### Jupiter in the ninth through twelfth houses

`vv_lal_kitab_jupiter_ninth_twelfth_flags` matches 43 criteria on
printed pp. 286–303. The result uses the mask for Jupiter's actual
natal house. The caller supplies contextual manda, uttam and kayam
graha masks. An exalted Ketu in the twelfth-house reading uses the
engine's existing Lal Kitab dignity table.

| Natal Jupiter | Criteria |
|---|---|
| 9 | The named reference houses clear of Mercury, Venus and the papi group; vacancies in 3 and 5 or in 1; Sun uttam or kayam; Mercury in 4 or 5; a male graha in 3 or 5; Saturn in 5; both Moon and Venus in 3 or 5. |
| 10 | Saturn in 11, 10 or 2, or assessed as manda; empty 2 or empty 2, 4, 5 and 6; Sun in 4 or in 1, 4 or 5; Venus or Mars in 4; Sun in 3 or 5 with Saturn in 9; Sun or Moon in 2; Mercury in 4, 9 or 10; Saturn uttam with kayam Sun or Moon in 2 or 6; Saturn in 11 with kayam Sun or Moon in 2, 4, 5 or 6. |
| 11 | House 3 empty or a friend in 3; a friend in 5; Sun in 1, 4 or 5; Rahu in 9; Mercury uttam; Moon in 1 or Jupiter manda; Mercury in 6 with Moon in 2; Mars or Mercury in 3. |
| 12 | Separate year lists from pp. 299 and 301; Rahu in 6, uttam or neech; Ketu uttam or exalted; Mercury or Jupiter manda; houses 2, 8, 9 and 10 empty; a papi graha in 2, 5, 9 or 12, with Ketu exempt in 9 and 12. |

The p. 301 year list adds 9 and 89 to the p. 299 list. The flags preserve
the two lists as printed and identify the listed years for interpretation
with the rest of each passage.

### Looking up house headings and node helpers

For the 14 pairs among Mercury, Venus, Mars, Saturn, Rahu and Ketu
other than Rahu–Ketu, pass the two chart bits and both house numbers
to `vv_lal_kitab_pair_placement`. The three outputs are the chapter
page, common house and first selected house heading in the 1952
Pancholi transcription (printed pp. 858–908, PDF pp. 865–915).
For example Venus and Mars together in 8 return [858, 8, 860].
A separated pair returns [858, 0, 0] for these planets. The 85
indexed placements include grouped headings. Saturn and Rahu together
in house 7 return [903, 7, 906] (PDF page 913). The repeated house 9
heading on p. 906 retains its earlier reference to p. 905.
Zero in the last field
means no selected heading. Repeated headings can have different
conditions. No favourable or adverse reading follows from this match.
Other pairs return VV_INVALID. Use `vv_lal_kitab_pair_page` for all pairs.

The node chapter discusses individual house contexts. It does not
require putting opposite nodes together. For an adverse node effect
assessed by the caller, `vv_lal_kitab_node_helper` maps houses 1, 4,
7 and 10 to Sun, Jupiter, Saturn and Mars respectively (printed
pp. 914–915). It returns a single chart bit, or zero for other houses
or when the caller supplies 0. This is a traditional reference.

### Pair conditions from the full chart

`vv_lal_kitab_pair_context_flags` takes nine house numbers in natal chart
order. Each bit reports one condition from the 1952 transcription.
Multiple bits can match. Zero means none of these 18 conditions is
present. The page lookup remains independent of this mask.

| Bit value | Condition | Printed page |
| --- | --- | --- |
| 1 | Mercury and Mars in 2 with no occupant in 8 | 880 |
| 2 | Mercury and Mars in 3 with Venus in 9 | 881 |
| 4 | Mars and Saturn in 10 with Moon in 4 | 889 |
| 8 | Mercury and Rahu together in 2, 3, 5 or 6 | 899 |
| 16 | Mercury and Rahu together in 7, 10 or 11 | 900 |
| 32 | Mercury and Rahu together in 1, 4, 8 or 9 | 900 |
| 64 | Mercury and Rahu together in 12 | 900 |
| 128 | Venus and Mars in 10 with house 2 occupied | 861 |
| 256 | Venus and Mercury in 9 with Moon, Ketu or Jupiter in 1, 3, 6, 7, 9 or 11 | 865 |
| 512 | Venus and Saturn in 4 with Sun in 10 (example) | 871 |
| 1024 | Venus and Rahu in 3 (placement only, no age calculation) | 876 |
| 2048 | Venus and Ketu in 1 with Mars in 4 | 878 |
| 4096 | Mars and Rahu in 10 with Ketu in 4 and Sun in 6 (example) | 894 |
| 8192 | Mars with Ketu and Venus with Saturn (each pair shares a house) | 895 |
| 16384 | Mercury and Saturn in 4 joined by Moon | 898 |
| 32768 | Mercury and Ketu together in 3 or 11 | 903 |
| 65536 | Saturn and Rahu in 7 with Venus in 4, 8 or 9 | 906 |
| 131072 | Saturn and Ketu in 8 (placement only) | 908 |

The four Mercury–Rahu groups partition the twelve houses. Additional
occupants in a shared house are allowed. The mask carries no prediction.

### Two-graha readings

`vv_lal_kitab_pair_page` accepts two graha bits and locates their
reading in the printed pp. 750–909 section. Its 36 entries cover all
distinct pairs of the nine grahas. For Jupiter–Moon the first page
with the pair's discussion in this transcription is p. 755, where
the text begins mid-sentence. Add seven for the PDF page position.

`vv_lal_kitab_sun_pair_flags` adds 44 selected structural premises
from the 1952 transcription's Sun conjunction chapters. Pass a single
chart-order companion bit, year of life (1–120), nine natal houses,
caller-assessed manda/uttam/kayam masks and explicit Mars-bad assessment
(0 or 1, not inferred from manda). It returns the shared house and
companion-specific mask; separated pairs return [0,0].

| Companion | Printed pages | Selected premises |
| --- | --- | ---: |
| Venus | 804–808 | 4 |
| Mars | 808–810 | 5 |
| Mercury | 811–819 | 14 |
| Saturn | 820–827 | 11 |
| Rahu | 827–830 | 8 |
| Ketu | 831–832 | 2 |

Each flag is linked to its printed page in the public header. The
year-22/25 flag for Venus marks the source's referenced ages, not a
marriage event. For Mercury the ordinary aspects and the applicable
special Mercury/Saturn reverse aspect are included. The Saturn annual
condition identifies the explicit Sun-neech placement in the Varshphal
example, not all possible manda states. The Mars-bad flag is supplied by
the caller and the Moon-early reference uses houses 1–6. Flags identify
structural premises or components individually, not predicted events,
health, lifespan, or complete Phaladesh; they do not reconcile mutually
contradictory assessments. This API covers the six additional Sun
pairs, supplementing the existing Sun–Jupiter and Sun–Moon readings.

`vv_lal_kitab_sun_jupiter_year` evaluates the house-by-house table on
printed p. 751. The conjunction in houses 1–12 has a listed endpoint
of years 38–49, respectively. The function returns zero if the two
grahas occupy different houses. This reproduces the first table on
that page. The second table discusses a different comparison.

`vv_lal_kitab_sun_jupiter_reading` adds four conditions from printed
pp. 750–754. It returns the shared house, the year endpoint and a
bitmask for Mercury in the shared house, the pair aspecting the Moon,
the pair in house 5 with the Moon in 4, and the Saturn condition.
The Saturn condition covers Saturn aspecting the pair or Saturn
in 10 while the pair is in 4. The aspect checks use the engine's
Lal Kitab targets, including Saturn's special reverse aspect from
6 to 2. Opposing or simultaneous conditions can be reported together.

`vv_lal_kitab_sun_moon_reading` returns the shared house and the
40-year endpoint described on p. 801. It distinguishes the first six
houses, and reports the p. 802 conditions for an empty house 10 when
the pair is in 4, and for the absence of papi in house 6 or an empty
house 2 when the pair is in 6. The remaining flags describe Saturn in 10 for a pair
in 4, an occupant from Venus and the papi group in either house 4 or 5,
and Rahu or Ketu in 2 for a pair in 6 (pp. 803–804). The last condition
uses the narrower pap group.

### Jupiter conjunction premises (seven additional pairs)

`vv_lal_kitab_jupiter_pair_flags` evaluates 35 selected, explicitly
identifiable premises from the 1952 Pancholi transcription. Use a single
companion bit in chart order, the natal house array, year of life (1–120),
and caller-assessed manda, uttam and kayam graha masks and manda house
mask. It returns the shared house and a companion-specific mask. A
separated pair returns two zeros. Each flag's printed page is listed in
the public header. Annual conditions use the existing Varshphal table.

| Companion | Printed pages consulted | Selected premises |
| --- | --- | ---: |
| Moon | 755–762 | 9 |
| Venus | 763–768 | 2 |
| Mars | 769–774 | 3 |
| Mercury | 775–780 | 5 |
| Saturn | 780–789 | 8 |
| Rahu | 790–797 | 4 |
| Ketu | 797–800 | 4 |

These are traditional textual premises, not scientific predictions or
complete Phaladesh readings. The masks do not assign good/bad status
automatically and do not resolve conflicting source conditions. The
Moon friend flags identify any named friend in the indicated half;
the Saturn both-uttam flag reports that premise alone, not the additional
Sun condition. The Ketu house 7/8/12 flag identifies the grouped passage;
the shared house retains the distinction. The pair index still covers
all 36 pairs. Of these, 21 have selected dedicated chapter premises
via the Jupiter, Sun and Moon families. The context mask above adds
selected tests for 14 other pairs. Venus–Rahu and Saturn–Ketu currently
have placement tests only. Rahu–Ketu has a separate node helper, not
a same-house reading. These are partial readings. Examples identify a
configuration only. In particular p. 906 also describes a caller-assessed
Venus condition which cannot be inferred from its house alone.

### Moon conjunction premises (six additional pairs)

`vv_lal_kitab_moon_pair_flags` adds 50 selected structural premises from
the 1952 transcription. Pass a single chart-order companion bit, year
1–120, the nine natal houses, caller-assessed manda/uttam graha masks,
manda house mask and separate Mars-bad assessment (0 or 1). Return
the shared house and a companion-specific mask, or [0,0] if separated.

| Companion | Printed pages | Selected premises |
| --- | --- | ---: |
| Venus | 833–837 | 6 |
| Mars | 837–842 | 14 |
| Mercury | 842–846 | 9 |
| Saturn | 846–853 | 8 |
| Rahu | 853–855 | 5 |
| Ketu | 856–857 | 8 |

The public header identifies each rule's printed page. Moon–Venus
fourth-house Sun references on pp. 834–835 are independent flags, not
a harmonized interpretation. Moon–Mars directional flags mean an
aspect in either direction, not necessarily both; the same-house
Mercury/Saturn condition evaluates the narrower shared 4 or 10 reading.
Fourth-house enemies use the union of the two engine relation masks.
Moon–Mercury's vacant-aspect reference explicitly uses houses 4 and 7
as named on p. 843 and excludes extra occupants as well as incoming
and outgoing aspects (including specific Mercury/Saturn reverse
aspects). Saturn's first-house enemy and Rahu's Sun-11 flags are
placement components, not prescriptions or full conditions. Ketu's
year-28 flag marks the source's age reference with Mars support.
Conflicting caller assessments are reported separately. No health,
lifespan or other event predictions are generated; these are selected
traditional textual premises rather than complete Phaladesh.

### Readings for three or more grahas

`vv_lal_kitab_group_page` locates 59 three-graha combinations,
17 four-graha combinations and one named five-graha combination on
printed pp. 917–949. The Venus–Mars–Mercury entry accepts either Rahu
or Ketu as the fourth graha. The result is the printed starting page
for the exact combination. The Jupiter–
Moon–Saturn entry follows the p. 922 heading's spelling variant
for Saturn. A zero result means there is no dedicated indexed
heading for the requested group.

#### Checking a named group in a chart

`vv_lal_kitab_group_match` checks all 77 indexed groups on printed
pp. 917–949. Specify a mask of three, four or five chart bits, running
year 1–120, the nine natal or derived houses, then manda grahas, manda
houses, nasht grahas and kayam grahas. These last four masks are supplied
assessments. Use bit 0 for house 1. A graha cannot be marked both nasht
and kayam. Zero leaves that assessment unmarked.

The four outputs are the indexed page, common house, additional grahas
in that house as a bit mask, and flags. An unindexed selection returns
four zeros. A separated group retains only its page. Flag 1 means exact
occupancy. Flag 2 means the group is present with other occupants.
Filter on flag 1 for an exact reading. Additional conditions below apply
to the named members even in a larger group. They never change the
exact-house index. Invalid inputs leave all outputs untouched.

| Flag | Additional condition | Printed page |
| --- | --- | --- |
| 4 | Jupiter, Mars and Mercury in 8, Rahu in 11 and Ketu in 5 | 924 |
| 8 | Jupiter, Mars and Ketu through year 45 inclusive | 925 |
| 16 | Moon, Mars and Ketu through year 48 inclusive | 937 |
| 32 | Moon, Mars and Ketu with house 7 or Venus assessed manda | 937 |
| 64 | Mercury, Saturn and Rahu in 7, following the reference to Venus, Mercury and Rahu without moving Venus | 942, 940 |
| 128 | Sun, Mars, Mercury and Saturn all assessed nasht | 947 |
| 256 | Sun, Mars, Mercury and Saturn all assessed kayam | 947 |
| 512 | Mars, Mercury, Saturn and Rahu with Mercury assessed manda | 948 |
| 1024 | Jupiter, Moon and Venus in 7 with Sun assessed manda | 921 |
| 2048 | Jupiter, Moon and Venus in 2 with Mars assessed nasht | 921 |
| 4096 | Jupiter, Mercury and Saturn together outside 12 with Mercury assessed manda | 925–926 |
| 8192 | Moon, Saturn and Rahu in running years 33 through 36 | 938 |
| 16384 | Moon, Saturn and Rahu in the separately named year 39 | 938 |
| 32768 | Jupiter, Moon, Mercury and Rahu through year 42 | 945–946 |

The p. 938 flags leave years 37 and 38 unmarked. For p. 945 the
named members may share their house with another occupant. Require
the exact flag as well to restrict this to the four-member reading.
These are textual conditions, with qualitative inputs supplied by
the caller. No adverse outcome is predicted.

For example, mask 52 selects Mercury, Mars and Jupiter. At year 30
with houses (1, 2, 8, 3, 8, 8, 4, 11, 5) and all four assessments zero,
the result is [924, 8, 0, 5]. Moving Venus to 8 gives [924, 8, 8, 6].
Moving Mars to 9 instead leaves [924, 0, 0, 0].

#### Relationship to the older placement APIs

The two triple masks cover 36 distinct indexed triples. Multiple flags
can describe the same triple. Of the 17 four-body entries, nine have a
large-group test or a timed group-context result. This includes both
node variants on p. 948 and the distributed arrangement on p. 946.
The named five-body entry has both house ranges. Use the named match above
for these 31 entries outside those older tests. A match establishes
co-location. Where the text supplies no further measurable condition
the result ends there. The codes use the same abbreviations as the flags.

| Printed page | Groups handled by the named match |
| --- | --- |
| 917 | JU–SU–MO, JU–SU–VE |
| 921 | JU–MO–MA |
| 923 | JU–MO–KE, JU–VE–MA |
| 924 | JU–MA–ME |
| 925 | JU–MA–KE |
| 927 | JU–SA–KE, JU–RA–KE |
| 931 | SU–VE–SA |
| 932 | SU–MA–ME |
| 933 | SU–ME–RA |
| 934 | SU–ME–KE |
| 935 | MO–VE–SA |
| 937 | MO–MA–RA, MO–MA–KE |
| 938 | MO–ME–RA, VE–MA–SA |
| 939 | VE–ME–SA |
| 940 | VE–SA–KE, VE–RA–KE |
| 941 | MA–SA–KE |
| 942 | ME–SA–RA |
| 944 | JU–SU–MO–MA |
| 945 | JU–SU–VE–MA |
| 946 | SU–MO–VE–ME, SU–MO–ME–KE |
| 947 | SU–MA–ME–SA, MO–VE–MA–ME |
| 948 | MO–VE–ME–SA, MA–ME–SA–RA |

A passage may refer back to another group (p. 942), describe a family
event (p. 948), or require a separate assessment of Venus or house 7
(p. 937). Such text does not establish another exact house test. The
named match reports the explicit reference separately. It does not
infer personal events, health effects or family outcomes.

`vv_lal_kitab_chart_reading_pages` returns all twelve page references
from a chart's placements. Single occupants use the house-specific
reading, pairs use their pair entry, and larger groups use their
exact group entry. Empty and unindexed houses return zero.

`vv_lal_kitab_group_context` uses running years 1–120. For Jupiter,
Moon, Mercury and Rahu alone together, the first two fields give
their house and the period on printed pp. 945–946 (1 through year 42,
2 from year 43). The next two fields identify a house with exactly
five grahas and test the opening condition of p. 949, excluding Mercury
and including exactly one node. A missing group yields two zeros.
The two groups can coexist. The function reports placements and timing
only, without evaluating the text's narrative outcomes.

`vv_lal_kitab_large_group_flags` matches the explicit placements
on pp. 945–949. It reports the fourth-graha groups in their named
houses, including the empty house 11 condition for Jupiter, Sun, Venus
and Mercury in 3. On p. 946, the Sun, Moon, Mars and Saturn occupy
houses 2, 6, 8 and 12 in any order. For the named five-graha group on
p. 949 the API reports whether its shared house is in 1–6 or 7–12.

`vv_lal_kitab_extra_triple_flags` returns a separate placement mask.
All three named grahas must occupy the same listed house. Other occupants
are permitted. A match identifies only the placement component, including
exceptions. On p. 928 the house 3 condition applies to any of Jupiter,
Saturn or Rahu alongside a Sun–Moon–Mercury conjunction anywhere.
On p. 930 the house 3 condition requires Saturn in 12. The function neither infers personal circumstances nor
generates predictions. The prefix below is `VV_LK_EXTRA_`.

| Flag | Houses | Printed page |
| --- | --- | --- |
| `JU_SU_RA_5` | 5 | 920 |
| `JU_SU_KE_5` | 5 | 920 |
| `JU_MO_VE_7` | 7 | 921 |
| `JU_MO_ME_2_3_4` | 2,3,4 | 921–922 |
| `JU_MO_SA_2_9_11` | 2,9,11 | 922 |
| `JU_MO_RA_12` | 12 | 922 |
| `JU_SA_RA_2_12` | 2,12 | 926–927 |
| `SU_MO_VE_9` | 9 | 928 |
| `SU_MO_ME_WITH_JU_SA_RA_ANY_3` | any | 928 |
| `SU_MO_ME_1_7_10_2` | 1,7,10,2 | 928 |
| `SU_MO_RA_5` | 5 | 928 |
| `SU_VE_ME_8` | 8 | 930 |
| `SU_VE_ME_3_SA_12` | 3 | 930 |
| `SU_VE_ME_9_10` | 9,10 | 930 |
| `SU_VE_RA_1` | 1 | 931 |
| `SU_VE_KE_1` | 1 | 931 |
| `MO_MA_ME_1_4_5` | 1,4,5 | 936 |
| `MO_MA_SA_11` | 11 | 936 |
| `MO_MA_SA_3_4_8` | 3,4,8 | 936 |
| `MO_ME_SA_4` | 4 | 937 |
| `MO_SA_RA_12` | 12 | 938 |
| `VE_MA_ME_3` | 3 | 938 |
| `VE_ME_RA_7` | 7 | 940 |
| `VE_ME_KE_7` | 7 | 940 |
| `MA_ME_SA_6` | 6 | 941 |
| `MA_ME_SA_2_12` | 2,12 | 941 |
| `ME_RA_KE_1` | 1 | 942 |

`vv_lal_kitab_triple_flags` detects these placement criteria using
the exact houses named on printed pp. 918–933. The flag names below
omit the common `VV_LK_TRIPLE_` prefix.

| Flag | Grahas sharing a house | House | Printed page |
| --- | --- | --- | --- |
| `JU_VE_ME_7` | Jupiter–Venus–Mercury | 7 | 923 |
| `JU_VE_SA_9` | Jupiter–Venus–Saturn | 9 | 924 |
| `JU_MA_SA_2` | Jupiter–Mars–Saturn | 2 | 924–925 |
| `JU_ME_SA_12` | Jupiter–Mercury–Saturn | 12 | 925–926 |
| `JU_ME_RA_12` | Jupiter–Mercury–Rahu | 12 | 926 |
| `JU_ME_KE_2` | Jupiter–Mercury–Ketu | 2 | 926 |
| `SU_MA_SA_11` | Sun–Mars–Saturn | 11 | 932 |
| `SU_ME_SA_2_5_9_12` | Sun–Mercury–Saturn | 2, 5, 9, 12 | 932 |
| `SU_ME_SA_8_JU_2` | Sun–Mercury–Saturn plus Jupiter separately in 2 | 8 | 933 |
| `JU_SU_MA_8` | Jupiter–Sun–Mars | 8 | 918 |
| `JU_SU_ME_5` | Jupiter–Sun–Mercury | 5 | 918 |
| `JU_SU_ME_8_SA_2` | Jupiter–Sun–Mercury plus Saturn separately in 2 | 8 | 918 |
| `JU_SU_SA_6` | Jupiter–Sun–Saturn | 6 | 919 |
| `JU_ME_SA_7` | Jupiter–Mercury–Saturn | 7 | 926 |
| `MO_VE_ME_4` | Moon–Venus–Mercury | 4 | 934 |
| `MO_VE_ME_5` | Moon–Venus–Mercury | 5 | 934 |
| `SA_RA_KE_8` | Saturn–Rahu–Ketu | 8 | 943 |
| `JU_SU_ME_2_VE_3` | Jupiter–Sun–Mercury with Venus in 3 | 2 | 919 |
| `ME_RA_KE_1_SA_8` | Mercury–Rahu–Ketu with Saturn in 8 | 1 | 942 |
| `SU_MO_KE_5` | Sun–Moon–Ketu | 5 | 929 |

The p. 926 flag records only the placement, leaving the assessment of
Mercury to the caller. The two flags with both nodes apply only when a
supplied chart actually places them together. The engine does not move
either node. The p. 943 flag denotes the stated common seat only.

The two house 8 conditions on pp. 918
and 933 exchange the roles of Saturn and Jupiter. Check the full
integer mask through bit 19.

Each condition can be checked directly on a natal or derived chart.
Named placements can match in a house with additional grahas. The
flags let callers distinguish these specific cases from the general
reading referenced by the chapter index.

### Mercury in all twelve houses

The 1952 printed pp. 544–588 supply 101 **selected structural premises**
through `vv_lal_kitab_mercury_house_flags`. Flags are specific to Mercury's
natal house, with running year (1–120), nine natal house placements and
caller-supplied manda, uttam, kayam graha and manda/uttam house masks.
They identify placements or explicitly assessed conditions only; no
subjective assessment, narrative outcome, or remedy is inferred.
The source contains additional ambiguous conditions that are not encoded.

| Mercury house | Printed pages | Selected premises |
|---|---|---:|
| 1 | 544–547 | 7 |
| 2 | 548–551 | 12 |
| 3 | 551–555 | 9 |
| 4 | 556–559 | 7 |
| 5 | 560–561 | 7 |
| 6 | 562–564 | 8 |
| 7 | 564–566 | 8 |
| 8 | 567–571 | 11 |
| 9 | 572–575 | 8 |
| 10 | 576–578 | 6 |
| 11 | 578–580 | 3 |
| 12 | 581–588 | 15 |

`vv_lal_kitab_mercury_nature` implements the weighted calculation on printed
pp. 541–542. Multiply house numbers by chart-order numerators
(9, 8, 4, 7, 5, 6, 3, 2, 1), sum and take the remainder modulo 9.
Return the numerator, remainder, and bit mask of the reference graha.
A zero remainder references occupants of house 5 (all retained because
the text gives no tie-break); if empty, use Sun. The printed example
(3, 6, 3, 5, 5, 4, 12, 2, 8) gives 219, remainder 3, Saturn (bit 6).
This is a traditional reference calculation, not a scientific prediction.

### Saturn in all twelve houses

`vv_lal_kitab_saturn_house_flags` identifies 107 selected structural
placement or caller-assessed premises from printed pp. 599–644.
The earlier eye-conditions API remains unchanged. Use the 1–120 running
year, nine natal houses, caller-supplied manda/uttam/kayam graha masks and
manda-house mask. Annual placements use the existing Varshphal table;
only house-based or explicit assessments are flagged. Palm marks,
physical observations, subjective outcomes, remedies, and other narrative
conditions are not inferred. Several flags denote only a component of
a longer source condition and should not be interpreted as a full reading.

| House | Printed pages | Premises |
|---|---|---:|
| 1 | 599–602 | 8 |
| 2 | 602–606 | 21 |
| 3 | 606–608 | 5 |
| 4 | 609–611 | 3 |
| 5 | 612–615 | 14 |
| 6 | 616–620 | 7 |
| 7 | 620–624 | 16 |
| 8 | 625–627 | 4 |
| 9 | 628–632 | 9 |
| 10 | 633–636 | 6 |
| 11 | 637–640 | 8 |
| 12 | 641–644 | 6 |

### Rahu in all twelve houses

`vv_lal_kitab_rahu_house_flags` identifies 60 selected structural
placement or caller-assessed premises from printed pp. 651–693.
Use the 1–120 running
year, nine natal houses, caller-supplied manda/uttam graha masks and
manda-house mask. Annual placements use the existing Varshphal table;
only house-based or explicit assessments are flagged. Palm marks,
physical observations, subjective outcomes, remedies, and other narrative
conditions are not inferred. Several flags denote only a component of
a longer source condition and should not be interpreted as a full reading.

| House | Printed pages | Premises |
|---|---|---:|
| 1 | 651–655 | 6 |
| 2 | 656–660 | 4 |
| 3 | 660–662 | 5 |
| 4 | 663–666 | 7 |
| 5 | 666–669 | 3 |
| 6 | 670–672 | 3 |
| 7 | 673–676 | 5 |
| 8 | 677–679 | 7 |
| 9 | 680–682 | 4 |
| 10 | 683–685 | 6 |
| 11 | 686–689 | 5 |
| 12 | 690–693 | 5 |

### Ketu in all twelve houses

`vv_lal_kitab_ketu_house_flags` identifies 67 selected structural
placement or caller-assessed premises from printed pp. 701–748.
Use the 1–120 running
year, nine natal houses, caller-supplied manda/uttam/kayam graha masks. Annual placements use the existing Varshphal table;
only house-based or explicit assessments are flagged. Palm marks,
physical observations, subjective outcomes, remedies, and other narrative
conditions are not inferred. Several flags denote only a component of
a longer source condition and should not be interpreted as a full reading.

| House | Printed pages | Premises |
|---|---|---:|
| 1 | 701–703 | 6 |
| 2 | 704–706 | 4 |
| 3 | 706–709 | 3 |
| 4 | 709–711 | 3 |
| 5 | 712–714 | 6 |
| 6 | 715–724 | 10 |
| 7 | 724–726 | 3 |
| 8 | 727–731 | 10 |
| 9 | 732–738 | 3 |
| 10 | 738–740 | 5 |
| 11 | 741–743 | 5 |
| 12 | 744–748 | 9 |

### Mars placement flags

`vv_lal_kitab_mars_flags` reports the Mars chapter's explicit placement
conditions from printed pp. 483–486:

| Flag | Placement |
| --- | --- |
| `VV_LK_MARS_NEK_PAIR` | Sun and Mercury share a house |
| `VV_LK_MARS_BAD_PAIR` | Sun and Saturn share a house |
| `VV_LK_MARS_NAMED_COMPANIONS` | Mars shares a house with Saturn–Rahu, Saturn–Ketu, Mercury–Ketu or Sun–Venus |
| `VV_LK_MARS_TENTH` | Mars occupies house 10 alone or with Saturn alone |

The function reports simultaneous matches, including a Sun–Mercury–Saturn
conjunction that satisfies both base pair flags. The companion flag
implements shared-house matches for the named examples. The text also
discusses other forms of assistance and influence, which can change
the contextual reading of Mars.

`vv_lal_kitab_mars_context_flags` adds five explicit conditions. The
first two follow the p. 499 Moon or Venus exception: either occupies
house 3, 4 or 8 alone or shares it with Mars only. The third follows
p. 502: Mars, Mercury and Ketu occupy the three distinct houses
3, 4 and 8, with Mars alone in its house. The fourth and fifth flags
distinguish Mars looking at Saturn from Saturn looking at Mars
(p. 485), using the Lal Kitab aspect table and Saturn's reverse
aspect where applicable.

These flags can coexist with one another and with the earlier Mars
flags. Other contextual assistance described on pp. 499–502 is still
read separately.

### Initial Mars house premises

`vv_lal_kitab_mars_house_flags` reports 78 selected structural and
caller-assessed premises across the twelve Mars house readings in the
1952 Pancholi transcription. These are individually matched premises,
not a complete condition set or predictions. The house passages from printed pp. 489–529 have been reviewed against
the 1952 Pancholi transcription. Remaining contextual qualifications and
under-specified passages must be assessed separately before closing the
full Mars work item.

| Mars house | Flag suffix (prefix `VV_LK_MARS_`) | Printed page |
| --- | --- | --- |
| 1 | `FIRST_MERCURY_3_SECOND_EMPTY` | 491 |
| 1 | `FIRST_MERCURY_3_7_9_11_EMPTY` | 491 |
| 1 | `FIRST_SUN_MOON_2_12` | 492 |
| 1 | `FIRST_MERCURY_7_SUN_MOON_JUPITER_COMPANION` | 492 |
| 2 | `SECOND_MARS_KAYAM` | 493 |
| 2 | `SECOND_MERCURY_COMPANION` | 494 |
| 2 | `SECOND_KETU_COMPANION` | 494 |
| 2 | `SECOND_SUN_JUPITER_SATURN_OR_MERCURY_8_9_10_12` | 493–494 |
| 3 | `THIRD_JUPITER_NINTH` | 496 |
| 3 | `THIRD_SATURN_NINTH` | 496 |
| 3 | `THIRD_MERCURY_3_JUPITER_11` | 495 |
| 3 | `THIRD_JUPITER_ELEVENTH` | 497 |
| 3 | `THIRD_MERCURY_OR_SATURN_3_9_11` | 497 |
| 3 | `THIRD_SATURN_ELEVENTH` | 497 |
| 3 | `THIRD_JUPITER_9_SUN_7_MOON_11` | 496 |
| 3 | `THIRD_MERCURY_7_SATURN_3` | 497 |
| 3 | `THIRD_SUN_MOON_OR_JUPITER_7_9_11` | 497 |
| 4 | `FOURTH_SUN_SIXTH` | 499 |
| 4 | `FOURTH_SUN_ALONE_7_10_12` | 500 |
| 4 | `FOURTH_SUN_KETU_5_9` | 500 |
| 4 | `FOURTH_SUN_RAHU_6_12` | 500 |
| 4 | `FOURTH_SUN_VENUS_SEVENTH` | 500 |
| 4 | `FOURTH_SUN_SATURN_TENTH` | 500 |
| 4 | `FOURTH_SUN_MERCURY_TWELFTH` | 500 |
| 4 | `FOURTH_NO_SUN_MOON_JUPITER_3_4_8` | 502 |
| 4 | `FOURTH_SUN_MOON_OR_JUPITER_3_4_8_9` | 499–500 |
| 5 | `FIFTH_TENTH_EMPTY` | 506 |
| 5 | `FIFTH_NINTH_OCCUPIED_TENTH_EMPTY_MARS_NOT_MANDA` | 508 |
| 5 | `FIFTH_MERCURY_KETU_9_10` | 508 |
| 6 | `SIXTH_MERCURY_TWELFTH` | 512 |
| 6 | `SIXTH_JUPITER_SUN_OR_MERCURY_MANDA` | 511 |
| 6 | `SIXTH_KETU_MANDA` | 511 |
| 6 | `SIXTH_MERCURY_EIGHTH` | 512 |
| 6 | `SIXTH_MERCURY_FOURTH` | 512 |
| 6 | `SIXTH_KETU_8_SATURN_5` | 511 |
| 6 | `SIXTH_AWAKE_AND_KAYAM` | 509–510 |
| 6 | `SIXTH_SATURN_MERCURY_KETU_SEVENTH` | 510 |
| 7 | `SEVENTH_MERCURY_MANDA` | 513 |
| 7 | `SEVENTH_MERCURY_1_7_8` | 515 |
| 7 | `SEVENTH_JUPITER_OR_VENUS_FIRST` | 514 |
| 7 | `SEVENTH_MERCURY_6_SATURN_7` | 516 |
| 8 | `EIGHTH_SECOND_EMPTY` | 517 |
| 8 | `EIGHTH_MERCURY_KETU_SECOND` | 518 |
| 8 | `EIGHTH_MOON_OR_JUPITER_SECOND` | 517 |
| 8 | `EIGHTH_MOON_1_3_4_8` | 517 |
| 8 | `EIGHTH_MERCURY_MANDA` | 517 |
| 8 | `EIGHTH_LONE_MARS_SECOND_OCCUPIED` | 518 |
| 8 | `EIGHTH_MERCURY_SIXTH` | 519 |
| 8 | `EIGHTH_NO_SUN_MOON_JUPITER_1_3_4_8` | 519 |
| 8 | `EIGHTH_MERCURY_OUTSIDE_6_8` | 519 |
| 9 | `NINTH_MOON_OR_VENUS_COMPANION` | 520 |
| 9 | `NINTH_LONE_MARS` | 521 |
| 9 | `NINTH_MERCURY_MANDA` | 522 |
| 9 | `NINTH_MOON_OR_VENUS_ASPECT` | 520–521 |
| 10 | `TENTH_MOON_FOURTH` | 523 |
| 10 | `TENTH_SATURN_THIRD` | 524 |
| 10 | `TENTH_FIFTH_EMPTY` | 524 |
| 10 | `TENTH_SATURN_COMPANION` | 524 |
| 10 | `TENTH_VENUS_MOON_OR_PAPI_SECOND` | 524 |
| 10 | `TENTH_SUN_4_OR_MOON_6` | 524 |
| 10 | `TENTH_SATURN_FOURTH` | 524 |
| 10 | `TENTH_FIFTH_OCCUPIED` | 524 |
| 10 | `TENTH_SUN_SIXTH` | 524 |
| 10 | `TENTH_LONE_MARS` | 524 |
| 10 | `TENTH_LONE_NO_ORDINARY_ASPECT` | 524 |
| 10 | `TENTH_SUN_MOON_JUPITER_3_6` | 524 |
| 11 | `ELEVENTH_JUPITER_TWELFTH` | 526 |
| 11 | `ELEVENTH_JUPITER_1_TO_10` | 526 |
| 11 | `ELEVENTH_JUPITER_ELEVENTH` | 526 |
| 11 | `ELEVENTH_THIRD_EMPTY` | 527 |
| 12 | `TWELFTH_JUPITER_SECOND` | 529 |
| 12 | `TWELFTH_KETU_THIRD` | 529 |
| 12 | `TWELFTH_JUPITER_COMPANION` | 529 |
| 12 | `TWELFTH_MERCURY_3_8_9_12` | 529 |
| 12 | `TWELFTH_SUN_3_11` | 529 |
| 12 | `TWELFTH_MERCURY_4_8` | 528 |
| 12 | `TWELFTH_JUPITER_VENUS_KETU_1_3_8_11` | 529 |
| 12 | `TWELFTH_KETU_FIRST` | 528 |

In particular, the first-house Mercury companion flag does not assess whether
Mercury is papi, the fourth-house Sun flags do not assess the full support
condition, and the sixth-house Mercury eighth flag does not assess Sun/Moon
support. The fifth-house flag checks ninth-house occupancy (p. 508), not first-house
occupancy, but does not assess whether Mars is awake or the alternative
condition concerning the elder brother. The second-house companion flags
exclude the wider influence context on p. 494. The sixth-house Ketu/Saturn
flag is only the placement portion of the printed example. The lone Mars
flag in the tenth is separate from the no-ordinary-aspect flag, which requires
the fourth house to be empty under the p. 102 arrow table. The sixth-house
awake/kayam flag uses the existing sleeping-graha convention and the
caller-assessed kayam mask.
The seventh-house Mercury/Saturn flag represents the ordered 6/7
placement only. Ninth-house Moon/Venus aspect support is reported separately from the
companion flag using the p. 102 ordinary arrows, and the tenth-house second-house papi flag uses the
Saturn, Rahu and Ketu category. Twelfth-house Sun 3/11 does not assess
additional house-enmity conditions. These contextual qualifications must
be evaluated separately.

Each output is a house-specific bitmask. Manda and kayam are caller inputs;
invalid arguments leave the output unchanged.

The placement-only flags do not assert support merely because a named graha
is in a referenced house. In particular, the second-house 8/9/10/12 rule,
the third-house 7/9/11 rule and fourth-house 3/4/8/9 rule expose the
placement component; the sixth-house seventh triple and tenth-house 3/6
triple are literal joint-placement subsets. The latter does not infer Mars
bad from those placements.

### Additional caller-assessed Mars conditions

`vv_lal_kitab_mars_assessed_house_flags` accepts graha uttam bits 0–8
and house manda bits 0–11 (houses 1–12). It returns independent
predicates under the following traditional criteria, not predictions:

| Mars house | Flag suffix (prefix `VV_LK_MARS_ASSESSED_`) | Printed page |
| --- | --- | --- |
| 6 | `SIXTH_VENUS_UTTAM` | 510 |
| 6 | `SIXTH_JUPITER_SUN_OR_MERCURY_UTTAM` | 511 |
| 6 | `SIXTH_JUPITER_SUN_MERCURY_UTTAM` | 511 |
| 11 | `ELEVENTH_MERCURY_SATURN_UTTAM` | 526 |
| 11 | `ELEVENTH_THIRD_MANDA` | 527 |

These are separate from the original API to preserve its signature and
flag numbers. All three assessment inputs must be valid even when no
flag applies. No uttam or manda assessment is inferred automatically.

The remaining source-dependent contexts are not silently inferred:

- pp. 489–494: individual papi/nek/bad classifications, household conditions
  and the distinction between companionship and wider planetary influence.
- pp. 495–502: contextual Mars bad/manda and the full support exceptions,
  including an incomplete Sun/companion phrase in the Hindi transcription.
- pp. 503–505: general Mars bad/Manglik passages across houses include
  age, relational, palm and household contexts; they are not stand-alone
  house-specific predicates.
- pp. 506–512: alternate drishti applicability, elder-brother status,
  other contextual Sun/Moon help; the explicit uttam premises are available above.
- pp. 513–524: qualitative interpretations, the text's sleeping-Mars
  exception for house 8 (in tension with the general pakka-house rule),
  and non-ordinary or otherwise unspecified support.
- pp. 525–529: remaining household context and the
  distinction between a house's condition and a graha's condition.
  Multi-occupant house enmity is not specified precisely in the passage.

These are reference-based structural calculations; the narrative passages
and personal outcomes are not calculated.

### Mars in the fifth: exceptional drishti reference

`vv_lal_kitab_mars5_drishti_reference` indexes the alternative table on
printed p. 506, discussed further on p. 507. It returns a mode and a target
house, with target zero for unchanged or explicitly benefic entries.
The source-house mappings are:

| Source house | Mode | Target |
| --- | --- | --- |
| 1 | redirect | 12 |
| 2 | unchanged | — |
| 3 | benefic | — |
| 4 | redirect | 3 |
| 5 | redirect | 4 |
| 6 | redirect | 7 |
| 7 | redirect | 10 |
| 8 | redirect | 9 |
| 9 | benefic | — |
| 10 | redirect | 11 |
| 11 | unchanged | — |
| 12 | unchanged | — |

The lookup does not change the normal drishti API or decide whether the
alternative applies. The passage refers to adverse influence and retains
the ordinary graha relationships and Moon/Venus exception. The caller
must assess that context; a row marked benefic is a traditional rule
classification, not a prediction.

### Sun–Saturn conjunction and graha states

Printed p. 43 describes an exception when the Sun and Saturn share a
house and either is assessed as manda. The passage applies neech to
the Sun until age 22 and to Saturn until age 36, and describes Mars as
bad and Rahu as manda regardless of their placements.
`vv_lal_kitab_sun_saturn_state` reports these effects independently.
Years 22 and 36 are the final running years before the corresponding
birthdays. The API takes the contextual manda assessment as input.

### Wealth-reading references

`vv_lal_kitab_wealth_references` returns five graha masks for the
reference houses described on printed p. 1111. It accepts natal or
derived placements in the usual chart order.

| Output index | House | Traditional reading |
| --- | --- | --- |
| 0 | 11 | Income |
| 1 | 12 | Expenditure |
| 2 | 9 | Savings linked to elders |
| 3 | 2 | Savings from personal earnings |
| 4 | 5 | Savings linked to children |

The sixth output identifies the separately placed kayam pairs named on
p. 1113, in bit order Jupiter–Sun, Sun–Mercury, Jupiter–Saturn and
Mercury–Saturn. The seventh marks the named conjunctions of p. 1114
when the two grahas are alone in their house, in bit order
Mercury–Jupiter, Venus–Jupiter and Saturn–Sun.

For the four savings pairs on p. 1113, `vv_lal_kitab_wealth_savings_pairs`
returns distinct masks for each of the passage’s four alternatives.
A pair can share a house assessed as nek, be assessed as companions,
occupy separate houses with both grahas kayam, or occupy separate houses
with a friend of each graha sharing its house. The API uses the
directional friendship table and the existing kayam calculation.
Nek houses and companion relationships are supplied as contextual
assessments.

The p. 1116 worked calculation is available as `vv_lal_kitab_wealth_average`.
Two disjoint caller masks classify all nine grahas. Five favourable and
four adverse return [5, 4, 1, 9.5, 19/24]. The last two fields are the
arithmetic mean of 9 + favourable count and 9 − adverse count, and that
mean divided by twelve. These numbers reproduce traditional arithmetic
and do not estimate income or asset values.

The p. 1113 savings geometry and the pp. 1115–1117 hand measurements
require observations outside the chart. The p. 1116 arithmetic does
not classify unpaid ancestral obligations, helper eligibility or the
quality of an occupant. The p. 1116 references to houses 9 and 2 use
the existing masks at indices 2 and 3. No property value is inferred.

### Marriage passage

`vv_lal_kitab_marriage_flags` evaluates the following printed criteria
on p. 1079 from the supplied natal placements and running year. It
computes the annual placements from the same 1952 Varshphal table.

| Flag | Printed criterion |
| --- | --- |
| `VV_LK_MARRIAGE_VENUS4_AGE` | Natal Venus in 4 and year 22, 24, 29, 32, 39, 47, 51 or 60 |
| `VV_LK_MARRIAGE_VENUS4_OBSTRUCTION` | In that Venus-4 case, annual Sun, Moon or Rahu in house 2 or 7 |
| `VV_LK_MARRIAGE_SATURN6_CAUTION` | In year 18 or 19, annual Saturn alone in 6 and annual Venus in 2 or 12 |

The flags identify matches to these specific traditional criteria and
can be shown alongside the natal and annual house placements.

`vv_lal_kitab_marriage_annual_flags` adds the placement criteria below
from pp. 1079–1080 and 1084. The returns of Venus and Mercury are separate
observations, so they can be considered alongside the other flags.

| Criteria | Annual placement |
| --- | --- |
| Venus return, Mercury return | The named graha returns to its natal house. |
| First/seventh | Venus and Mercury each occupy house 1 or 7, natal Venus is in 7–12, and the annual Sun, Moon and Rahu stay out of 3 and 11. |
| Mercury caution, node caution | Mercury occupies 9, 10 or 12; the second flag also requires Rahu or Ketu in 1 or 7. |
| Sun and Saturn (p. 1084) | Annual Sun in 6 and annual Saturn in 12. |
| Moon first caution, Rahu seventh caution | Moon in 1 in year 24 or 27, or Rahu in 7 in year 21, respectively. |

`vv_lal_kitab_marriage_table_flags` evaluates the first two tables on
p. 1080 for a chart's annual placements. Each table is evaluated
separately for the annual Venus and Mercury houses.

| Annual Venus or Mercury | Additional Saturn alternatives | Annual Mercury exclusion |
| --- | --- | --- |
| 1 | 5 or 9 | 7 |
| 2 | 6 or 10 | 8 |
| 10 | 2 or 6 | 4 |
| 11 | 3 or 7 | 5 |
| 12 | 4 or 8 | 6 |

Saturn in 1, 2, 7, 10 or 12 meets the common Saturn row. The second
table uses Mars for 3, 6, 8 and 9, the Moon for 4, and Jupiter for 5.
The named graha must occupy 2, 10, 11 or 12, or its own pakka house.
The Moon entry in column 4 also returns the caution printed there.

`vv_lal_kitab_marriage_placements` reports natal conditions separately
from annual charts. Page 1082 distinguishes Venus alone in 2, 4 or 7
and Mercury alone in 1, 5, 9 or 12. All nine occupants count when
checking isolation or the empty seventh house with Sun in 1 (p. 1086).
Printed p. 1081 supplies Rahu in 1 or 7 and Rahu
sharing Venus's house at year 21, plus Sun with Venus in years 22–25
with separate endpoint flags combined in one bit. Only co-location is
tested for the conjunctions. Page 1084 supplies Sun with Mercury and
Rahu, Mercury in 8, and presence of Sun, Mars or Saturn in the fourth
or eighth house counted inclusively from Venus. No relationship
outcome, companion assessment or personal circumstance is inferred.

### Rajayoga placement patterns

`vv_lal_kitab_rajayoga` reports matching rows from both tables in the
[original Urdu edition, p. 976](https://astrostudents.ueuo.com/1952/1952/images/foto986.html)
(Hindi transcription p. 983). It returns two masks, one per table, with
row 1 at bit zero. All 16 upper and 10 lower rows are evaluated. A row
matches when every listed graha occupies its required house. Lower row 6
also restricts the six remaining grahas to houses 2, 3, 6, 10 or 11.

The Urdu page preserves the alignment of entries which were displaced
between rows in the Hindi table. Consequently the previously ambiguous
upper rows 7, 9, 10, 12 and 13 and lower rows 5, 8 and 10 are now
resolved, and several previously supported rows have corrected placements.
For example, upper row 7 has Mars in 1, Sun in 4, Jupiter in 7 and Saturn
in 10. Lower row 5 includes Jupiter in 11. The original Urdu page is the
reference for both match masks.

`vv_lal_kitab_rajayoga_status` continues to return the two match masks
and two masks for unresolved rows. The unresolved masks are both zero
for the current complete table. These masks report traditional placement
criteria for natal or derived charts.

### Dhokha

Twelve slots in the order Sun, Moon, Ketu, Mars, Mercury, Saturn, Rahu,
grahas of house 8, grahas of house 9, Jupiter, Venus, grahas of house 12
are laid out from the Sun's natal house onwards; the slot over a year's
column is that year's deceptive graha (pp. 148–149). An empty house 8
gives Mars and Saturn, an empty 9 or 12 gives Jupiter. A Sun in 6 starts
at column 9, a Sun in 9 at column 6, and a Sun in 7 at column 5 when
house 1 is empty. The engine reproduces both tables printed in the book.
`vv_lal_kitab_dhokha_detail` also reports the p. 149 test for natal
house-10 grahas returning to house 10 in the Varshphal. Its three masks
give the table match, the annual return, and the intersection that
the passage treats as confirmation. The calculation leaves the
interpretation of the matched graha to the house-10 reading.

### Grahaphal, rashiphal and neech placements

`vv_lal_kitab_effect_classes` matches the nine placements against the
printed p. 51 table. The four outputs are masks for grahaphal,
rashiphal, wealth-specific rashiphal and neech. Saturn in 3 or 11
and Rahu in 12 appear in both primary rows, so both flags are retained.
Blank cells give no match. The wealth note spanning houses 6 and 7 is
reported separately: the listed male grahas in house 6 use the
Sun–Jupiter–Mars grouping on p. 156 and the named Sun in house 7
is also placed in that mask. The last mask is the table's neech
dignity. The broader descriptions on printed pp. 38 and 154–155
can depend on the birth-time or companion graha, so the chart-upay
API still accepts the caller's full assessment.

### Traditional helper grahas

`vv_lal_kitab_upay_helper_mask` applies four cases on printed pp. 151–153.
The caller identifies the applicable context and supplies the grahas
already assessed as rashiphal. If the preferred graha is excluded in
the papi-pair or Moon–Venus case, the alternate graha is considered.
The output is a single graha bit, or zero if no listed helper qualifies.
This is a lookup within the supplied context. It cannot determine from
house numbers alone whether a particular object, family circumstance
or palm observation in the passage applies.

| Context | Selection before the rashiphal filter |
| --- | --- |
| `VV_LK_UPAY_MANDA_RAHU` | Ketu |
| `VV_LK_UPAY_MANDA_KETU` | Rahu |
| `VV_LK_UPAY_PAPI_PAIR` | Mars, or Mercury if Mars is in house 1, 3 or 8 |
| `VV_LK_UPAY_MOON_VENUS` | Mercury, or Mars if Mercury is in house 3, 6, 7 or 9 |

The papi pair means any two of Saturn, Rahu and Ketu together. The
Moon–Venus context follows the wording on p. 153. The function takes
the context explicitly so it can be used for the intended reading
without inferring the named case from placements alone.

`vv_lal_kitab_chart_upay` detects the papi pair directly from house
placements and handles the Moon–Venus case when they share a house.
The low two context bits report Rahu and Ketu when the supplied manda
mask marks them. The first return value identifies applicable cases,
and the next four values are helper masks in context order. An active
case can have an empty result when the supplied rashiphal mask
excludes its helpers. The caller provides the manda and rashiphal
assessments and can use the explicit helper API for a Moon–Venus
interpretation that is based on something other than a conjunction.

### Ninth-house helper references

Printed p. 153 discusses the friends of a graha assessed as manda in
house 9 and the associated house-color reference. The same passage
requires checking that a helper graha is eligible for upay.
`vv_lal_kitab_ninth_house_upay` returns the affected chart-order mask
followed by a helper mask for each graha, filtered by the caller's
rashiphal assessment. For example, with manda Venus and Mercury in
house 9, Venus's candidates are Saturn, Mercury and Ketu, while
Mercury's are Sun, Venus and Rahu. The API keeps the two sets separate
and can return an empty set after filtering.

### Birth weekday helper

`vv_lal_kitab_birth_upay` applies the house-specific rule on pp. 154–155.
The caller supplies the affected house and whether the birth-time
graha's effect there was assessed as manda. When that house equals
the weekday ruler's reference house, the function returns the weekday
graha as the helper. A Monday evening birth uses Rahu as the time
graha and returns the Moon in the worked fourth-house example. The
second example uses Tuesday morning, with Jupiter as the time graha
and Mars as the third-house helper.

### Remedies

`vv_lal_kitab_upay_reference` returns the printed p. 156 table row and
the recurrence described on pp. 154–156. The historical rule describes
40–43 daily occurrences for an individual and 40–43 weekly occurrences
for a family, within daylight hours. Page 156 describes starting the
sequence again after a missed occurrence. The API returns that recurrence
as structured data. It does not determine eligibility or choose a
remedy from a chart.

| Row | Graha | Traditional entry on p. 156 |
| --- | --- | --- |
| 1 | Jupiter | Worship of Hari |
| 2 | Sun | Recitation of the Harivamsha |
| 3 | Moon | Worship of one's chosen deity |
| 4 | Venus | Care for other people |
| 5 | Mars | Recitation of the Gayatri |
| 6 | Mercury | Recitation dedicated to Durga |
| 7 | Saturn | Veneration of the ruler |
| 8 | Rahu | Kanyadaan ceremony |
| 9 | Ketu | Donation of a Kapila cow |

The rin, teva and masnui constants remain available as stable codes for
additional source-linked interpretations.
