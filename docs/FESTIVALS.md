# Festivals and calendars

## Festival rule (`vv_tithi_observance`, `vv_festival`)

A festival is a tithi of an amanta lunar month observed on the civil day
whose karmakala (the part of the day its rite belongs to) the tithi covers,
after Nirnaya Sindhu and Dharma Sindhu as panchangas apply them. When the
tithi covers the karmakala of two days the preset's rule picks the first,
the second or the one covered more; when it covers none, the day whose
sunrise it holds, else the day it begins. Defaults are North Indian and
Smarta.

### Adhik and kshaya months

The default festival convention treats a lunation containing two solar
ingresses as carrying both amanta names for observance. This leaves the
astronomical labels from vv_lunar_month unchanged. It is a calendar
convention and may differ from local ritual practice.

| Flags for vv_tithi_observance | Selection |
|---|---|
| 0 | First ordinary occurrence in the requested civil year, including a combined month |
| VV_OBSERVE_ADHIK | Only the intercalary namesake |
| VV_OBSERVE_KSHAYA | Only the dropped name of a combined month |

The two explicit selectors cannot be combined. Missing matches return
VV_NO_EVENT. In 2123 and 2584 a January Pausha Shukla Panchami precedes
another in a combined December lunation. Use VV_OBSERVE_KSHAYA to select
the second one. Presets use the default rule and the original karmakala.

In New Delhi with Lahiri, the combined Pausha–Magha in 1983 gives Vasant
Panchami on January 19 and Maha Shivaratri on February 11. The following
adhik Phalguna remains distinct from ordinary Phalguna.

For a longer internal consistency check, run
`python tools/check_month_observances.py LIBRARY PACK`. This checks Shukla
Panchami and Krishna Chaturdashi in the exceptional lunations against
their computed new moon boundaries. It does not verify every festival
against an independent calendar.

### Janmashtami profiles

Choose a preset with vv_festival. Each uses Krishna Ashtami of ordinary
amanta Shravana. The original preset (13) retains the first Nishita
observance. The two sunrise profiles select the first sunrise after onset
if Ashtami lies entirely between sunrises. If it covers two sunrises:

* VV_FEST_JANMASHTAMI_VAISHNAVA (33) selects the second.
* VV_FEST_JANMASHTAMI_ISKCON (34) prefers Rohini at sunrise, then Rohini
  at the midpoint of the night. If still tied, choose the second day if
  Monday or Wednesday, otherwise the first.

For these two fasting dates, slots 6 and 7 both hold the selected sunrise.
Slots 4 and 5 retain the actual Ashtami interval, even on a Navami fast.
These are implementation conventions, not universal temple calendars.
The ISKCON-style dates were checked against Drik Panchang for New Delhi
for 2025, 2026, 2027, 2029 and 2030. The double and skipped sunrise tests
are internal regression examples. Local temple rules may differ.

### Preset festivals

| Festival | Amanta month, tithi | Karmakala | Two days covered |
|---|---|---|---|
| Vasant Panchami | Magha (11), Shukla 5 | purvahna | first |
| Maha Shivaratri | Magha (11), Krishna 14 (29) | nishita | first |
| Holika Dahan | Phalguna (12), Purnima (15) | pradosha; Bhadra rule | first |
| Holi | the day after Holika Dahan | | |
| Chaitra Navratri | Chaitra (1), Shukla 1 | sunrise | first |
| Rama Navami | Chaitra (1), Shukla 9 | madhyahna | first |
| Hanuman Jayanti | Chaitra (1), Purnima | sunrise | first |
| Akshaya Tritiya | Vaishakha (2), Shukla 3 | purvahna | first |
| Buddha Purnima | Vaishakha (2), Purnima | sunrise | first |
| Guru Purnima | Ashadha (4), Purnima | sunrise | first |
| Nag Panchami | Shravana (5), Shukla 5 | sunrise | first |
| Raksha Bandhan | Shravana (5), Purnima | aparahna; Bhadra rule | first |
| Janmashtami (Smarta) | Shravana (5), Krishna 8 (23) | nishita | first |
| Ganesh Chaturthi | Bhadrapada (6), Shukla 4 | madhyahna | first |
| Anant Chaturdashi | Bhadrapada (6), Shukla 14 | sunrise | first |
| Sharad Navratri | Ashvina (7), Shukla 1 | sunrise | first |
| Durga Ashtami | Ashvina (7), Shukla 8 | sunrise | first |
| Dussehra | Ashvina (7), Shukla 10 | aparahna | first |
| Sharad Purnima | Ashvina (7), Purnima | pradosha | first |
| Karwa Chauth | Ashvina (7), Krishna 4 (19) | moonrise | first |
| Dhanteras | Ashvina (7), Krishna 13 (28) | pradosha | first |
| Diwali (Lakshmi Puja) | Ashvina (7), Amavasya (30) | pradosha | the one covered more |
| Govardhan Puja | Kartika (8), Shukla 1 | sunrise | first |
| Bhai Dooj | Kartika (8), Shukla 2 | aparahna | the one covered more |
| Chhath | Kartika (8), Shukla 6 | sunrise | first |
| Kartika Purnima | Kartika (8), Purnima | sunrise | first |

Krishna paksha festivals named in a purnimanta month m are amanta month
m - 1 (Janmashtami is Bhadrapada Krishna Ashtami purnimanta).

Bhadra rule (Holika Dahan, Raksha Bandhan): Bhadra (Vishti karana, the
first half of Purnima) is avoided; when it fills the part of the first
day's karmakala that Purnima covers, the rite moves to the next day if
Purnima lasts there six ghatikas after sunrise (Raksha Bandhan) or three
quarters of the daytime (Holika Dahan).

Ekadashi (`vv_next_ekadashi`): Smarta on the first day whose sunrise holds
Ekadashi, or the second when Ekadashi holds two sunrises and Dashami still
runs at the first day's arunodaya; Vaishnava (gauna) on the second when it
holds two sunrises, and never on a day whose arunodaya has Dashami.

Checked (`tests/check_festivals.py`): 44 dates of 2025-2026 published by Drik
Panchang for New Delhi, and the 24 Ekadashis of 2026 with the gauna days.
Drik Panchang's year pages served from caches gave 2025 and 2027 dates a day
early for many festivals (another site's location); the 2025 Indian calendar
page and other sources confirmed the engine's days.

## Regional solar calendars (`vv_solar_date`)

Rules for the day a month begins, by the hour of the sankranti (Sewell and
Dikshit, The Indian Calendar, 1896, art. 28; Drik Panchang states the same):

| Scheme | Month begins | Year |
|---|---|---|
| Tamil | same day if the sankranti is before sunset, else next | Shaka, from Chithirai (Mesha) |
| Malayalam | same day if in the first 3/5 of the daytime, else next | Kollam era, from Chingam (Simha) |
| Odia | same day if before midnight, else next | Shaka, from Mesha |
| Bengali | next day if before midnight, else the day after | Bangabda, from Boishakh (Mesha) |

Midnight is the middle of the night. Checked against the 12 Tamil month
starts of 2026 (Chennai), six Malayalam (Thiruvananthapuram), Pohela
Boishakh (Kolkata) and Pana Sankranti (Bhubaneswar).

## Other calendars

- Indian national calendar (`vv_national_*`), Calendar Reform Committee 1957.
- Tabular Hijri (`vv_hijri_*`), 30-year cycle, civil epoch; sighting-based
  observance can differ by a day or two.
- Nanakshahi (`vv_nanakshahi_*`), 2003 version.
- Julian to Gregorian switch by region (`vv_gregorian_switch`,
  `vv_julday_switch`, `vv_revjul_switch`); dates from the regions' decrees.

Checked in `tests/check_calendars.py`.


### Regional presets

| Festival | Rule |
| --- | --- |
| Onam / Thiruvonam | Shravana in Malayalam Chingam, using the site sunrise. |
| Thai Pongal | The first day of Thai by the Tamil solar calendar rule. |
| Thaipusam | Pushya for the full-moon observance of Tamil Thai, using the site sunrise. |
| Durga Shashthi / Akal Bodhon | Ashvin Shukla Shashthi in pradosha. |
| Durga Saptami / Nabapatrika | Ashvin Shukla Saptami at sunrise. |
| Bengal Maha Navami | Ashvin Shukla Navami at sunrise. |

Onam and Thaipusam return the nakshatra span in slots 4–5. Pongal returns
the start and end of the Makara Sun-rashi span in those slots. The date and
observance slots follow the same conventions as the other presets.
