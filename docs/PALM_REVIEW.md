# Review of manual observations and synthetic line candidates

Include vv_palm_review.h (C99, UTF-8). Traditional readings are editorial
summaries of historical beliefs. They are neither measurements of character
nor health or life predictions.

## Manual workflow

Use vv_pm_next for the catalog source, vv_pm_note(topic,lang) for an
observation guide and vv_pm_read_pair for a deliberately selected relation.
Use VV_PM_EN, VV_PM_HI or VV_PM_SA. The 35 guides apply to topics, not to
each possible source variant. For external catalogs only use the built-in
topic semantics. Sanskrit and Hindi are editorial translations, not quotations.

    vv_pm_observation sun = {VV_PM_SUN,VV_SM_LEFT,VV_PM_PRESENT,"palm"};
    vv_pm_observation head = {VV_PM_HEAD,VV_SM_LEFT,VV_PM_PRESENT,"palm"};
    vv_pm_reading r;
    if (vv_pm_read_pair(&sun,&head,VV_PM_ORIGIN,VV_PM_HI,&r)==VV_SM_OK) {
        /* Display r.note with Cheiro, Palmistry for All (1916), r.chapter and r.page. */
    }

The first argument originates from the second for ORIGIN. A person must
verify the relation. Mere co-occurrence never selects a rule.
[Cheiro, Palmistry for All, 1916](https://www.gutenberg.org/files/20480/20480-h/20480-h.htm)
is the only pair source in this revision. Printed section locators:

| Line | Anchor | Relation | Part I chapter | Page |
|---|---|---|---|---|
| Head | Life | Joined / separate | II | 16 / 19 |
| Fate | Life | Origin | V | 50 |
| Sun | Fate, Head, Heart or Moon mount | Origin | VI | 63 |

Other combinations return NO_REFERENCE. Keep non-OK results out of reports.
For vv_pm_site use exact lowercase forehead, temple or throat keys for
[the Edinburgh mole text, p. 9](https://en.wikisource.org/wiki/Page:Interpretation_of_dreams_and_moles.pdf/9).
Birthmarks also accept arm, leg, back and palm as descriptive locations only.
The site API translates labels without inferring outcomes. A general catalog
hit from vv_pm_next does not establish a site match.

## Synthetic tests only

Use vv_pv_detect on an upright crop with fingers up. Copy the mask if
needed for display. vv_pm_suggest consumes the mask. Pass the thumb's
image position independently of the hand. Allocate w*h uint32_t queue
slots separate from the byte mask. At 128 by 128 the queue uses 64 KiB.

    vv_pm_candidates c;
    vv_pm_observation selected;
    if (vv_pm_suggest(mask,bytes,w,h,&bounds,thumb_at_left,queue,slots,&c)==VV_PV_OK) {
        /* Display suggested bits (1u << topic), then obtain explicit review. */
        vv_pm_confirm(&c,topic,side,confirmed,&selected);
    }

Use selected only after VV_SM_OK. A reviewer can enter a correction as
a separate manual observation. An absent candidate does not mean absence.
The algorithm groups 8-connected pixels and compares normalized spans and
centres to five geometric windows. Duplicate labels are suppressed. Intersections
can merge components, and incidental texture can fit a window. The algorithm
does not verify anatomy, classify arbitrary photographs or infer relations.
No images leave the caller's memory.

Run ctest --test-dir build -R palm_review --output-on-failure after a build.
Fixtures include 18 mirrored, shifted and relit synthetic crops, five isolated
masks, a duplicate and an intersection. These validate code paths only.
Real-image error rates and device performance remain unmeasured.
