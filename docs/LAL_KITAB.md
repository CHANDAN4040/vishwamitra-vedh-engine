# Lal Kitab natal chart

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
