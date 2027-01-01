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
