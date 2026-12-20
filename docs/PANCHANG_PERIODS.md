# Daily panchang windows and birth-relative bala

`vv_panchang_periods` reports start/end UT Julian days for a selected rule
on the Hindu day containing the query time. The day runs from local sunrise
to the next sunrise. A window crossing either boundary is clipped there.
Unused pairs are NaN. Sites without a daily solar frame return `VV_NO_EVENT`.
The ayanamsa is an argument, as in `vv_panchang`.

- **Durmuhurta** divides daylight and night into 15 parts each. The weekday
  table follows the common reading of *Muhurta Chintamani* 6.54. Tuesday's
  second period is at night. Saturday's adjacent periods form one window.
- **Varjyam** and **Amrit Kaal** use four ghatis of the actual Moon-nakshatra
  duration, scaled to 60 ghatis. The Tyajya values use Ardra 21, Hasta 21
  and both Mula windows at 20 and 56. The Amrita table follows the
  *Prashna Marga* commentary with the almanac variant Anuradha at 34.
- **Sarvartha Siddhi** follows the weekday and nakshatra pairs of
  *Muhurta Chintamani* 1.28–29. **Amrit Siddhi** uses the pairs in
  verses 20–21, excluding the specified tithi in either paksha.
  Undertaking-specific restrictions belong to the caller's muhurta rule.
- **Ravi Yoga** counts from the Sun's nakshatra to the Moon's, inclusively.
  Its exact windows change when either nakshatra changes.
- **Dwi/Tripushkar** require a Sunday, Tuesday or Saturday, a Bhadra tithi
  in either paksha, and a matching Moon nakshatra. The API returns only
  the common part of those intervals.

`vv_panchang_bala` returns the inclusive ninefold tara class and Moon-sign
distance, with a favourable flag for each. Janma tara is treated as mixed.
The ordinary Chandrabala rule uses distances 1, 3, 6, 7, 10 and 11.
`vv_muhurta_search_bala` can require either or both favourable flags in
addition to the ordinary muhurta search conditions. Like the existing search,
it samples every five minutes and refines detected edges to about one second.

References include the [weekday yoga rules](https://nidarshanavedh.com/calculators/sarvartha-siddhi-amrit-siddhi-yoga-dates/),
the [published ghati tables](https://vedicdrishti.in/amrit-kaal/mysuru)
and [printed Ravi Yoga timings](https://www.drikpanchang.com/yoga/ravi-yoga-date-time.html?date=03%2F12%2F2026).
