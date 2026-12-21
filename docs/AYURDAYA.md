# Ayurdaya

`vv_ayurdaya` evaluates three traditional Jyotish formulae with one natal
chart. The years express the result of the classical arithmetic.

- **Pindayu and Nisargayu.** Deep exaltation gives the full contribution
  and its antipode gives half. The angular distance from exaltation
  interpolates linearly between the two. Pindayu maxima are in BPHS
  43.6–8. The Nisargayu maxima are in 43.16–17, with the same angular
  adjustment attested in the Narada Purana 55.120–124.
- **Amsayu.** Compute elapsed navamsas from Aries (including the fraction)
  modulo 12. The biggest eligible multiplier applies. Use 3× in a planet's
  own or exaltation sign and 2× in its own D3 or D9 sign or a vargottama
  navamsa. BPHS 43.18–22 describes the base and increases.
- **Haranas.** Use the greater of the enemy-sign deduction (one third,
  exempt if retrograde) and combustion deduction (one half, except Venus
  and Saturn). Independently apply the whole-sign Chakrapata deduction
  in houses 12 through 7 using the fractions 1, 1/2, 1/3, 1/4, 1/5
  and 1/6 for malefics and half for benefics. A sign's strongest planet
  by total Shadbala receives that deduction. An exact tie is resolved
  by the API's planet order. The Moon takes the benefic fraction here
  in both pakshas. Mercury takes the malefic fraction when it shares a
  sign with the Sun, Mars, or Saturn.
- **Rising malefics.** The ascendant longitude divided by 360 gives
  the additional fraction deducted from the planetary contributions
  when the Sun, Mars, or Saturn occupies the ascendant sign. A full
  whole-sign aspect by a benefic halves that fraction. For aspects,
  benefics are Jupiter, Venus, the waxing Moon and Mercury when free
  of these three malefics. The engine uses the same aspects as
  `vv_graha_drishti` without optional node or partial aspects.
- **Lagna.** For Pindayu and Nisargayu, use the fractional Rashi count
  from Aries. When the D9 lord has higher Shadbala than the D1 lord,
  use the fractional navamsa count within the rising sign. For
  Amsayu, use the same base as for the planets without a multiplier.
- **Selection.** Compare total Shadbala of the Sun (Pindayu), the
  Moon (Nisargayu) and the lagna lord (Amsayu), with the lord
  eligible when a benefic fully aspects its sign. Average the totals
  associated with the strongest eligible significators within
  1e-9 virupa and return their combined method bits.

Sources: [Brihat Parashara Hora Shastra, span of life, chapter 43 in this
edition](https://nithinpalal.com/granthalaya/horashastra/43),
[Narada Purana, chapter 55](https://www.wisdomlib.org/hinduism/book/narada-purana-english/d/doc1547566.html)
and [B. V. Raman, How to Judge a Horoscope, vol. II, charts 33–34](https://elibraryofyoga.com/server/api/core/bitstreams/c0aa84c8-2bb0-48f7-a02e-d319cfd7ed32/content#page=107).
Raman uses different Amsayu multipliers, including 2× for own Rashi.
