# Experimental local palm shape classifier

Include vv_palm_symbol.h. After vv_pv_detect succeeds, use vv_symbol_crop
with a caller-selected centre and a separate 289-byte output. Discard output
on failure. Supply thin, similarly scaled strokes on a 17 by 17 grid.
The module does not locate centres, name anatomical lines or interpret marks.

Use only permitted, manually labelled examples. Keep masks, labels, anonymous
group IDs and reports local. Assign all views and augmentations of one hand
the same nonzero group ID. The caller supplies a private training array of
vv_symbol_example records. No real examples or pretrained weights ship here.

vv_symbol_predict compares each patch with its nearest labelled neighbour
under four rotations using Dice overlap. Pass 0 for normal inference.
A missing centre, ink outside 12–100 pixels, score below 0.80 or class gap
below 0.10 triggers review. These synthetic thresholds are uncalibrated.
Review all suggestions manually, especially unknown shapes.

vv_symbol_compare takes a held-out array and one baseline prediction per
sample in the same order. Use REVIEW where the baseline has no symbol label.
It rejects overlapping groups and invalid metadata. Read the two count
matrices only on success. Include column zero (review) when reporting coverage.
Only the four known classes are scored. Evaluate background separately.
The current crease mask alone supplies no symbol names.

Run ctest -R palm_symbol --output-on-failure from the test build.
The fixtures use generated strokes with changed length and noise, plus
rotation, ambiguity, bounds and group checks. No real-world accuracy or
advantage over a baseline is established.

## Experimental candidate search (#155)

Pass a thin binary crease mask to vv_symbol_find. Coordinates are zero-based
in that mask. The eight-pixel border is excluded. A junction can produce
several candidates including reviews. Both find functions return SIZE_MAX
on invalid geometry, otherwise the total count. Read only min(count,cap)
entries. NULL with cap zero counts candidates.

For vv_track_find align fingers up and thumb left, crop to palm width and
choose common inclusive top/bottom rows for training and inference.
Use eight x values at rows top + floor(j*(bottom-top)/7), scaled as
floor(1000*x/(width-1)) for each training example. Include fate, sun and
other tracks. Nearest mean absolute distance must be <=60 with margin
>=20 in thousandths. These are provisional thresholds. Gaps, steep slopes
and ambiguous turns can lose tracks. No trained real examples ship here.

Freeze preprocessing, exemplars and thresholds before a blind run. Keep
all photos and annotations private. Assign one nonzero group per hand
across every variant and reject overlapping groups before evaluation.
Pass the test group as hold. Have independent reviewers mark visible
paths, absent lines and junctions before predictions. Match one-to-one
by class and predeclared spatial tolerance, counting duplicates as extra
detections and missed visible paths as misses even when no track is found.
Report reviews separately, precision, recall and matched location error
by lighting and angle against the same baseline images. Never use the
four development photos to estimate independent accuracy.

## Blind scoring API

Call vv_track_compare once per independently annotated image with the
same training array and held-out hand ID used by vv_track_find. Pass
complete, untruncated predictions and frozen baseline outputs in crop
pixels. Supply one reference per visible target in normalized training
coordinates, with the held-out ID. Use zero references only for confirmed
absence. Exclude unresolved annotations and record their count separately.
Both methods must use identical rows and width. The caller is responsible
for prediction provenance and consistent anonymous IDs.

Set tolerance before testing in thousandths of palm width (mean absolute
horizontal displacement over eight points). The closest qualifying path
per class wins. Sum each class across images. Precision = hit/(hit+extra),
recall = hit/(hit+missed), mean error = error_sum/(8*hit). Report undefined
denominators as unavailable. Reviews are counted separately and do not
cancel misses. A zero return invalidates the report. Synthetic checks do
not establish accuracy on photos.
