# Additional sign dashas

`vv_rashi_dasha` implements five major-period schedules from BPHS chapter 46,
verses 174–184, using the existing Chara duration and Jaimini sign-strength
rules for chart-dependent calculations. The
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

The reference sign's ordinary parity sets the direction, forward for odd signs
and backward for even signs. Sign strength uses the same criteria as
`vv_narayana_dasha`. Ties favor the ascendant over the opposite sign, or the earliest house
among the three Trikona candidates. The Manduka ordering treats the three
groups as modalities and starts with the modality of the reference sign. Ties within a Kendradi group retain the order counted from its reference.
Kendradi's input is a sign reference and the output periods are sign periods.
