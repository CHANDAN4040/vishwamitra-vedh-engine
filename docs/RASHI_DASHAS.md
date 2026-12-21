# Additional sign dashas

`vv_rashi_dasha` implements major-period schedules from BPHS chapter 46
and other Jaimini sources, using the existing Chara duration and Jaimini
sign-strength rules for chart-dependent calculations. The
[chapter text](https://vedicpupil.in/library/books/brihat-parashara-hora-shastra/chapter-46?page=3)
describes the seeds and groups. This API returns the first twelve major
periods, with signs numbered 1–12 and UT Julian day boundaries. Use a year
length of 0 for 365.25 days or pass the number of days explicitly.

| System | Starting sign or reference | Order and duration |
| --- | --- | --- |
| Yogardha | Stronger of the ascendant and its opposite | Consecutive signs. Each duration is the mean of its Chara duration and its fixed 7/8/9-year duration. |
| Lagna Kendradi | Stronger of the ascendant and its opposite | Angles, then succedent signs, then cadent signs from the reference. Within a group, stronger signs come first. Chara durations. |
| Atmakaraka Kendradi | Sign of the Atmakaraka in the seven-karaka scheme | Same grouping and durations as Lagna Kendradi. |
| Manduka | Stronger of the ascendant and its opposite | Visit all four signs of the reference's modality by steps of three signs. Repeat from the next and then the third sign in the chosen direction. Movable, fixed and dual signs get 7, 8 and 9 years, respectively. |
| Trikona | Strongest of the ascendant, fifth and ninth | Consecutive signs with Chara durations. |
| Sudasa | Sign containing Sree Lagna | PVR Rao ch. 20. Angular, succedent, then cadent signs counted in order. Narayana years with first period reduced to Sree Lagna's remaining fraction. |
| Drig | Ninth from the ascendant | PVR Rao ch. 21. The ninth, tenth and eleventh each lead a group with the three signs they aspect. Group direction uses the leader's footedness. Signs may recur in overlapping groups. Narayana years. |
| Chakra | Ascendant at night, its lord's sign by day, second house at twilight | BPHS 46.50–51. Forward signs, ten years each. Twilight is five ghatis on either side of sunrise and sunset. |
| Varnada | Stronger of the ascendant and Hora Lagna | Ascendant parity controls direction as in BPHS ch. 4. Years follow the Varnada count from B. V. Raman's Varnada Lagna used by the engine, with the Varnada sign at zero years. |
| Navamsa | Navamsa ascendant | Nine years per sign. Zodiacal order from an odd sign and reverse from an even sign. |
| Paryaya | Strongest eligible sign for the ascendant modality | Quadrants for a movable ascendant, opposition for fixed, trines for dual. The strongest in the initial group sets the reference, footedness sets direction and Saturn in the reference reverses it. Narayana years; one cycle. |

Unless the table specifies a different rule, the reference sign's ordinary
parity sets the direction, forward for odd signs and backward for even signs.
Sign strength uses the same criteria as `vv_narayana_dasha`. Ties favor the
ascendant over the opposite sign, or the earliest house among the three
Trikona candidates. Manduka starts with the modality of its reference sign.
Ties within a Kendradi group retain the order counted from its reference.

`vv_rashi_dasha_ex` accepts an explicit tradition. Non-default values apply
only to their named system.

- `VV_RASHI_SUDASA_PLANET_DIRECTION` applies Saturn's forward exception and
  Ketu's reversal to the major-period sequence.
- `VV_RASHI_CHAKRA_SEASONAL` takes the adjacent night's length divided by six
  on either side of each solar event.
- `VV_RASHI_NAVAMSA_ADARSHA` uses the paired lord's sign when the D9 ascendant
  is even, taking Aquarius as Cancer's pair and Leo as Capricorn's pair.
- `VV_RASHI_VARNADA_SEED_DIRECTION` uses the selected ascendant/Hora Lagna
  seed's parity, as in the PyJHora reference implementation.

`vv_rashi_antardasha` subdivides a major period into twelfths. Chakra starts
from the parent lord's sign and goes forward. Varnada starts from the parent
and follows its parity. The other schedules use the engine's Narayana
subdivision convention. For the first Sudasa period, subdivisions are timed
from the full period and clipped to the portion remaining at birth; elapsed
rows contain NaNs. Major periods with zero duration have no subdivisions.

References include P. V. R. Narasimha Rao, *Vedic Astrology: An Integrated
Approach*, chapters 18, 20 and 21; BPHS chapters 4 and 46;
[S. Alock on Navamsa traditions](https://shubhamalock.wordpress.com/2016/09/20/navamsa-dasa-part-1/);
and [the Paryaya discussion](https://www.indiadivine.org/content/topic/1209053-varnada-and-paryaaya-dasa/).
