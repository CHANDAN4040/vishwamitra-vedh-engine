# Manual Samudrik references (#136)

This C99 header supports two traditional palm references from Lal Kitab,
1952, Pancholi Hindi transcription, printed p. 155. See the
[existing source notes](LAL_KITAB.md#palm-sign-chart-and-property-directions).
These are traditional classifications without scientific validation.

| Existing function | Reuse |
|---|---|
| vv_lal_kitab_palm_sign_chart | Rotates the supplied fixed house and sign into 12 signs. Called internally by effect_classes. |
| vv_lal_kitab_palm_effect_classes | Supplies the rising sign and lord mask (rashiphal, p. 155) and optional subject-specific graha mask (grahaphal, p. 155). |

Include vv_samudrik.h and link vishwamitra_vedh. Example inside a function:

```c
vv_sm_mark marks[] = {
    {VV_SM_SIGN, VV_SM_LEFT, 12, 1, 3},
    {VV_SM_GRAHA, VV_SM_LEFT, 5, 1, VV_MOON}
};
vv_sm_reference ref;
enum vv_sm_status status = vv_sm_lookup(marks, 2, 5, &ref);
/* VV_SM_OK: Cancer (4), Moon lord (2), Moon for house 5 (2). */
```

Each row specifies kind, side, fixed house (1–12), known (1 or 0),
and sign (1–12) or engine body ID. Use known=0 for unknown observations.
Omit the optional graha row for sign-only lookup. Mask bits 0–8 follow
Sun, Moon, Mercury, Venus, Mars, Jupiter, Saturn, Rahu, Ketu.

Missing fields or sign anchor return MISSING. Invalid ranges return INVALID.
Use separate calls for different hands (MIXED_HANDS) or distinct anchors
of the same kind (CONFLICT). A graha outside the requested subject house
returns NO_REFERENCE for the combined query. Only OK carries a reference.

Pending: independent Samudrik text editions and page verification, lines,
mounts, other body features and image recognition. No hand preference,
physical mark identification or predictions are inferred.

Offline test from a configured BUILD_TESTING build:
```
cmake --build build --target vv_samudrik_check
ctest --test-dir build -R samudrik --output-on-failure
```

## Explaining a lookup (#144)

Pass the same arguments and an optional trace:

```c
vv_sm_trace trace;
status = vv_sm_explain(marks, 2, 5, &ref, &trace);
```

On success, sign_row and graha_row identify the first contributing rows
(1-based). LK1952.155.rashiphal explains the rising sign and lord from
the sign anchor. LK1952.155.grahaphal identifies the matching subject
house and graha. Both cite the work, edition and page in ref. Chapter
and verse have not been independently established. Absent rules are NULL.

On failure, use the returned status with error_row. related_row points
to the earlier row for a conflict or mixed hands. Zero means there is
no specific row, e.g. a missing sign anchor or invalid subject.
This detects conflicting observations only. Comparing different texts
requires additional independently sourced rules.
