# Offline palm alignment at arbitrary angles

Include vv_palm_angle.h and link libm on platforms that require it.
The existing quarter-turn scanner stays available. The new API uses a
caller-owned vv_angle_work (about 784 KiB on systems with 32-bit int).
Allocate it off the stack on constrained targets. Use a separate workspace
for each concurrent scan. It contains image data. Clear it after review.

    vv_angle_result answer;
    enum vv_pv_status rc = vv_palm_scan_angle(rgb, bytes, width, height,
        thumb_left, NULL, workspace, &answer);
    if (rc == VV_PV_OK) {
        vv_palm_angle_overlay(&answer, rgba, rgba_capacity);
    }

Supply decoded RGB8 in display orientation, fingers extended, a single
palm and a contrasting background. thumb_left describes the hand after
alignment. The API does not infer physical side. The output angle is
clockwise from image up to the finger direction. For example, fingers
pointing right have angle 90. Counter-rotate by this angle to view upright.

Automatic alignment scores 360 directions around a broad foreground centre,
preferring separated, narrower finger regions over the wrist. The local
weighted peak supplies a fractional angle. Weak or competing directions
return RETAKE. For manual alignment pass a vv_palm_pose in place of NULL.
Set degrees in [0,360], cx and cy to the palm centre in source pixels and
scale to the approximate palm radius in pixels divided by 44. A manual
angle of 360 is equivalent to zero.

Bilinear sampling maps the palm centre to (191.5,311.5) on a 384-square
working image, leaving room above for the fingers. The existing exposure
and detail checks run on this image. For an isolated upper transverse
suggestion the initial centre provides an additional two-line fit check.
A conflicting quarter turn requires a retake.

Only display VV_PV_OK results. Check the separate overlay return code.
Use vv_palm_angle_trace for individual colored paths in original image
coordinates. The fit field alone refers to the working image. The RGBA
buffer must be separate and hold width times height times four bytes.
On failure discard previous overlays. Confirm proposed labels manually.

## Reproducible checks

Build vv_palm_angle_check with CMake testing enabled. Run
ctest --test-dir build -R palm_angle --output-on-failure for the short
suite. Run the built executable with --full for every integer degree
from 0 through 359. The generated fixture has two transverse strokes.
It checks circular error below four degrees, label presence, projected
path mean perpendicular distance below four pixels, and overlay placement.
It also exercises manual 360, invalid angles and input rejection.

These tests measure a controlled shape. They do not establish accuracy
on real hands. Long wrists, folded fingers, neutral backgrounds, skin tone,
camera perspective and lighting can affect both direction and labels.
There is no learned model or perspective correction in this API.
