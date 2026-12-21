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
