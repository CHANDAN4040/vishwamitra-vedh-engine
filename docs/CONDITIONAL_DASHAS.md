# Conditional graha dashas

The eight conditional systems in BPHS chapter 46 are selectable in the
same `vv_dasha` and `vv_dasha_list` APIs as Vimshottari. All five levels
use the shared period subdivision. The first period's balance is based
on the Moon's elapsed portion of its birth nakshatra. In Shashtihayani
the balance uses the elapsed portion of the lord's group of nakshatras.
The optional `VV_SHASHTIHAYANI_ABHIJIT` follows PyJHora 5.0.8.5's 28-slot
grouping and uses the elapsed part of the birth star divided by the number
of slots in the group.

| System | Cycle (years) | BPHS applicability |
| --- | ---: | --- |
| Shodasottari | 116 | Sun hora in the bright paksha or Moon hora in the dark paksha |
| Dwadasottari | 112 | Ascendant navamsa ruled by Venus |
| Panchottari | 105 | Cancer ascendant in the Sun's navamsa |
| Shatabdika | 100 | Vargottama ascendant |
| Chaturaseeti-sama | 84 | Tenth-house lord in the tenth sign from the ascendant |
| Dwisaptati-sama | 72 | Ascendant lord in the seventh sign or seventh lord in the ascendant |
| Shashtihayani | 60 | Sun in the ascendant sign |
| Shattrimsa-sama | 36 | Sun hora by day or Moon hora by night |

The applicability check uses sidereal whole signs for sign relationships,
Parashara's D2/D9 divisions and the site's solar day. The optional
Panchottari D12 reading requires Cancer rising in Cancer D12. The optional
Ashtottari paksha rule applies during the day in the dark half of the
lunar month or at night in the bright half. Call `vv_dasha` directly
when a calculation is wanted regardless of applicability.

The Sanskrit verse sequence and translation are available in
[BPHS 46.24–43](https://nithinpalal.com/granthalaya/horashastra/46).
The Cancer D12 reading is printed in the
[alternate Panchottari translation](https://www.iswaryajyotisha.com/pages/library.php?book=Brihat+parspara+hora+sastra#page=82).
