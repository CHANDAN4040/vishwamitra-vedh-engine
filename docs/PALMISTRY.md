# Manual palm and body reference index

Include vv_palmistry.h. C99, no runtime downloads. This is a historical
topic index, not a diagnosis, personality assessment or forecast. A hit
means that the text discusses the selected topic. It does not verify a
mark, its location, or any claim in that text.

```c
vv_pm_catalog catalog = vv_pm_default();
vv_pm_observation left = {VV_PM_HEAD,VV_SM_LEFT,VV_PM_PRESENT,"palm"};
vv_pm_observation right = {VV_PM_HEAD,VV_SM_RIGHT,VV_PM_ABSENT,"palm"};
int different;
if (vv_pm_compare(&left,&right,&different) == VV_SM_OK) {
    /* different == 1. Never infer dominance. */
}
size_t cursor = 0;
const vv_pm_entry *entry;
while (vv_pm_next(&catalog,&left,&cursor,&entry) == VV_SM_OK) {
    /* entry->label[VV_PM_HI], entry->work, entry->chapter, entry->page */
}
```

Use identical nonempty location keys across hands. UNSET means not supplied,
HIDDEN means not visible, ABSENT means explicitly inspected and absent.
Only PRESENT retrieves sources. Keep the observation with its result.
Location is caller metadata used for comparison, not a spatial classifier.
For unpaired body topics use VV_SM_UNSPECIFIED. Reset cursor per query.

Schema 1 accepts borrowed, immutable arrays with a positive revision.
Keep storage alive throughout iteration. Supply source, edition, chapter,
page or verse, and English, Hindi and Sanskrit display labels. Page zero
means a verse locator is used instead of print pagination. Labels are
editorial translations. Extend the array in the caller without rebuilding
the engine. Use vv_pm_disagree only with curated, mutually exclusive answer
codes for the same question. Preserve both entries. The HISTORY topic contrasts a traditional claim with a published critique. A new catalog is data, never executable code.

## Source limits

- [Cheiro, Palmistry for All, 1916](https://www.gutenberg.org/files/20480/20480-h/20480-h.htm).
  Part and chapter plus printed section start page. Five lines, seven mounts,
  four signs, relative finger length, joints and three nail shapes.
- [Brihat Samhita 68](https://www.wisdomlib.org/hinduism/book/brihat-samhita/d/doc229330.html).
  Iyer translation, numbered passages for fingers, paired fish, conch,
  disc, triangle and five face topics. The chapter is historically specific
  to men. No physical trait is used to infer an identity or personal outcome.
- [Brihat Samhita 52.10](https://www.wisdomlib.org/hinduism/book/brihat-samhita/d/doc229296.html)
  mentions dark spots. Do not silently classify moles or birthmarks as such.
- [Indian Palmistry, 1895, p. 32](https://en.wikisource.org/wiki/Page:Indian_Palmistry.djvu/36)
  discusses the trident and illustrates a forecasting claim.
- [Edinburgh scan, p. 9](https://en.wikisource.org/wiki/Page:Interpretation_of_dreams_and_moles.pdf/9)
  lists moles on the forehead, temple and throat. This is a Western historical
  source. The location field does not select a prediction.
- [Lankester, 1915](https://www.gutenberg.org/files/61195/61195-h/61195-h.htm)
  discusses birthmark beliefs critically in chapter XL and challenges the
  evidence for palm divination in chapter XXXVII. HISTORY indexes this
  disagreement as literature only. These texts are separate traditions,
  not substitutes for missing Sanskrit sources.
- No automatic measurements, photos or unrestricted
  rule file loading. The existing Lal Kitab API uses separate house anchors.

Run ctest --test-dir build -R palmistry --output-on-failure after building.

## Comparing a chart

Call vv_pm_compare_chart with successful vv_chart_ex and vv_lal_kitab_chart
outputs using identical time, location, ayanamsa and node mode, plus a
successful vv_sm_lookup reference. The caller must verify that metadata.
same_sign compares the two ascendants. grahas_in_palm_sign has bits 0–8
in Lal Kitab order for natal planets in the palm-derived rising sign.
This is a geometric comparison only. Agreement does not validate a reading.
