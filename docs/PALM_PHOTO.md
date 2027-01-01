# Experimental RGB palm review

For an uncropped photograph use vv_palm_photo.h and vv_photo_scan.
The older grayscale mask and synthetic APIs remain unchanged. Input is
contiguous row-major RGB8 with no padding, each dimension 96 to 8192.
Apply EXIF display orientation during decoding. The scanner estimates
quarter turns. Supply thumb_left for the upright image after this rotation
(1 if the thumb appears on the left). This does not infer anatomical side.

    vv_photo_result result;
    /* Allocate a separate vv_photo_work per concurrent call. */
    enum vv_pv_status status = vv_photo_scan(rgb, bytes, width, height,
                                              thumb_left, workspace, &result);
    if (status == VV_PV_OK) {
        /* Show candidates and require explicit human review. */
        vv_pm_confirm(&result.lines, topic, side, confirmed, &observation);
    }

Only use the observation after VV_SM_OK. On RETAKE request even light,
a contrasting background, a single fully visible open hand or manual entry.
INVALID signals an input contract error. No file or network operations.
The caller owns the workspace (352 KiB for 32-bit int), which holds image
data and should be cleared or discarded after use.

The foreground heuristic uses relative RGB channels on a 192-pixel long-edge
grid. It selects a broad region by a city-block distance transform and scores
four finger directions. It samples a 128-square thumb-left crop in memory.
Local two-sided valleys are matched along short parabolic arcs. A gap can be
bridged only with evidence in every quarter. Separate directional searches
allow crossing traces, but intersecting or parallel lines can still be confused.
The three main crease suggestions require 60 percent support. Vertical
candidates require 78 percent. The suggested bitmask alone selects candidates.
Support measures sample coverage along a fitted path, not calibrated confidence.
Never treat a missing suggestion as anatomical absence.

For overlays, topic order is LIFE, HEAD, HEART, FATE, SUN. Start positions
are 39,27,51,37,37 and spans 50,49,52,43,43. For k from 0 to span-1,
z=2*k-span and b=mid+(slope*z*span+curve*z*z)/(span*span) using integer
division. Plot (start+k,b) for HEAD and HEART, (b,start+k) otherwise.
For crop coordinates x,y take u=(x-64) with sign reversed if thumb_left
is zero and v=64-y. For turn 0,1,2,3 the finger direction (dx,dy) is
respectively up, right, down, left. Add (dx*v-dy*u,dy*v+dx*u) scaled by
radius/56 to the grid centre (result.x+0.5,result.y+0.5). Multiply by
max(width,height)/192 to recover source coordinates and clip to the image.

Limitations include warm backgrounds, color casts, skin tone and exposure
variation, large tilts, occlusions and high-frequency texture. This is a
geometric heuristic without hand verification. No accuracy claim is made.
Use ctest --test-dir build -R palm_photo --output-on-failure after building.
The public fixtures use generated shapes in four rotations, with blank,
noisy, continuous and interrupted line variants.

## Vertical line review

For FATE and SUN, a candidate must pass a two-width contrast test averaged
over three adjacent rows. A path requires at least 78 percent support
distributed across all four quarters. Compare the fitted track against the
life arc along the shared rows. A substantial overlap with a curved life
arc is rejected. A straight track may replace a shallow life fit only with
at least as much coverage. If two separated tracks in one search band
score within 20 percent of the stronger score, the ambiguous bit blocks
confirmation. Ask for manual review even if another line was accepted.
Inspect the suggested and ambiguous masks before using any fit parameters.

The additional synthetic matrix covers eight configurations in four rotations
and two mirror states. These include isolated tracks, low contrast, gaps,
crossings, tilt, competing tracks and fragments. The rendered lines are
geometric fixtures. Results do not establish accuracy on real photographs.

## Quarter-turn consistency

For a losslessly rotated RGB buffer, keep thumb_left relative to the upright
view. The first pass uses symmetric pixel-boundary weights and the centroid
of equally wide regions for direction scoring. A second pass samples the
original buffer in upright order, so tied centres use the same order in
all four orientations. The crop is constructed without allocating a rotated
image. The result centre remains in the input grid. For overlay coordinates
on non-integral grid sizes, apply the crop mapping in the upright frame
before rotating pixel coordinates back to the input frame.

The regression test covers odd and even rectangular widths and all four
quarter turns. It compares mapped centres, radii, upright crops, candidate
masks, curve parameters and support. JPEG recompression, changes of lighting
and arbitrary-angle resampling are not covered by this equality test.

## Exposure and offline checks

The scan uses the green-channel 90th percentile to select a bounded gain.
Levels below 32 return RETAKE. Levels 32–135 receive up to 1.375x gain,
136–225 stay unchanged and brighter inputs receive 0.75x. The input is
read-only. Gain is applied to the foreground samples and the working crop.
The histogram adds 256 integer counters (1 KiB with 32-bit int).
Finger separation has extra weight in the orientation score. A partially
supported vertical track needs a ten-point coverage advantage to
replace it when their paths substantially overlap.

The rectangular exposure fixtures use two mirror states, six intensity
scales (40–140 percent) and four explicit labels (neither, each separately,
both). The tests check suggestions, retake behavior and explicit confirmation.
They are generated test patterns, not independent clinical or biometric data.

For future offline evaluation, keep permission records and originals outside
the repository. Split by participant before development. Have reviewers
mark visible paths and record occluded or uncertain lines separately. Keep
all variants of one image together. Report false positives, misses, retakes
and path error by line, side and lighting. Compare against held-out labels,
not a baseline scan. Report latency with image size and hardware, separating
decoding, workspace size and process peak memory. Do not publish photos,
coordinates or individual records.

## Broad creases and private device measurements

Life-arc candidates sample the darker centre against both a 3–4 pixel
and a 4–5 pixel neighbourhood. Apply the 60 percent coverage requirement
before ranking so a short high-contrast patch cannot displace a supported
path. The exposure tests include broad curved marks and one-sided shadows.

Build the optional measurement program from the repository root on Linux:

    cc -O2 -std=c99 -Iinclude tests/bench_palm_rgb.c -o bench

For an authorized Android arm64 test device with USB debugging and the
Android NDK, set CC to the NDK aarch64-linux-android24-clang executable.
Use an unused test path and stream a local raw frame without copying the
image to device storage. This is a standalone test, not an app.

    "$CC" -O2 -std=c99 -Iinclude tests/bench_palm_rgb.c -o bench-arm64
    adb push bench-arm64 /data/local/tmp/vv-palm-bench
    adb shell chmod 700 /data/local/tmp/vv-palm-bench
    adb shell -T /data/local/tmp/vv-palm-bench 640 480 1 < frame.rgb
    adb shell rm /data/local/tmp/vv-palm-bench

Input must be exactly width times height times three bytes, RGB8.
The third argument describes thumb position after rotation. Each execution
warms up once then times ten scans. Peak RSS includes the input buffer
and process overhead. Results exclude image decoding and transport.

For independently annotated frames append decimal KNOWN and PRESENT masks.
Bit values are 1 life, 2 head, 4 heart, 8 fate, 16 sun. For example,
24 8 means both vertical tracks are labeled and only fate is present.
Unknown tracks are excluded. A retake is reported separately. On accepted
frames a known positive without a suggestion counts as a miss, including
ambiguous candidates. The masks score label presence only, not spatial fit.
Keep individual output private. Report retakes with any aggregate results.

## Crop stability

When the initial fit includes the upper transverse crease but has incomplete
primary coverage and no vertical or ambiguous suggestions, the scanner may
try up to twelve nearby upright centres. Each centre must remain inside
the broad foreground region. The new fit must preserve the existing labels,
add a primary candidate and keep the upper trace within nine normalized
pixels at the comparison point. Two transverse curves must be separated
by at least five pixels at two of three sampled positions. These are
heuristics and human confirmation is still required.

The workspace reuses the foreground buffer to retain the selected crop.
The search adds computation for partial inputs. The result centre and
support values describe the selected fit. A partially supported vertical
track overlapping a shallow life arc now needs a ten percentage point
coverage advantage. Full-support tracks retain the existing exception.

Regression fixtures vary illumination for a shifted palm region with
either one or two transverse strokes. Matching labels across transforms
measures stability only. It cannot establish localization accuracy or
independent performance on new hands.

## Review overlay

After VV_PV_OK use the same width, height and upright thumb flag as the
scan. Preserve the original decoded image and allocate a separate buffer
of 4 * width * height bytes. For example, with a successful result:

    vv_photo_path path;
    if (vv_photo_trace(&result, width, height, thumb_left, VV_PM_HEAD,
                       &path) == VV_SM_OK) {
        /* Draw path.points[0..count-1] using path.rgb (0xRRGGBB).
           A nonzero move starts a segment. Origin is the top left. */
    }
    enum vv_sm_status status = vv_photo_overlay(&result, width, height,
                                                thumb_left, rgba, capacity);

The optional renderer returns tightly packed RGBA8, transparent outside
one-pixel strokes. Colors are life red (#E63946), head blue (#0077D6),
heart amber (#FFB000), fate green (#009879) and sun violet (#913ADC).
Later topics paint over earlier ones at intersections. Use paths directly
to scale strokes for high-resolution displays or avoid the RGBA buffer.
The overlay draws proposed fitted curves, including interpolated parts.
It never confirms observations. Check each curve before vv_pm_confirm.
Only pass the unmodified scan result, and do not reuse it for another image.
Ambiguous candidates are skipped. VV_SM_NO_REFERENCE clears the layer,
while VV_SM_INVALID leaves it untouched. Do not display stale buffers.
No photo storage or transmission is performed.

## Optional photo quality check

Use vv_photo_scan_checked instead of vv_photo_scan to require a usable
quality result before showing paths. The original entry point is unchanged.

    vv_photo_quality quality;
    vv_photo_result result;
    enum vv_pv_status status = vv_photo_scan_checked(rgb, bytes, width,
        height, thumb_left, workspace, &result, &quality);

On VV_PV_INVALID ignore both outputs. On VV_PV_RETAKE the result is cleared
and quality.flags contains one or more reasons. On VV_PV_OK flags are zero.
Test flags using bitwise AND. Prioritize lighting advice over framing if both
apply. Do not present scores as probabilities or camera calibration.

| Reason | Suggested guidance |
|---|---|
| VV_PHOTO_DARK | Use more diffuse light |
| VV_PHOTO_BRIGHT | Avoid glare and direct flash |
| VV_PHOTO_LOW_DETAIL | Fill the frame with the palm or enter marks manually |
| VV_PHOTO_BLUR | Hold steady and refocus on the palm |
| VV_PHOTO_NOISY | Increase ambient light and avoid digital zoom |
| VV_PHOTO_FRAME | Show one whole hand against a contrasting background |
| VV_PHOTO_NO_MATCH | Review the crop or enter observations manually |

p10 and p90 measure raw (R+2G+B)/4 brightness percentiles in the central
palm square, or the central half of each image dimension when palm_region
is zero. A p90 below 48 triggers DARK. A p10 above 222 or at least 20%
of values at 252 or above triggers BRIGHT. The normalized 72 by 72 crop
centre supplies sharp_pixels (absolute four-neighbour Laplacian at least
18). With fewer than 36 gradient edges, focus is indeterminate. Otherwise
fewer than 24 sharp pixels suggests blur. More than 800 pixels with response
at least 65 suggests noise. Thresholds are experimental. Texture, sensor
noise and mild blur can be confused. A passing frame can still contain
incorrect suggestions. Confirm all proposed labels manually.
