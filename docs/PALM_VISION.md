# Offline crease candidates (experimental)

Input is a tightly cropped, centered 8-bit grayscale image of a palm
against a contrasting, approximately uniform background. Use separate
contiguous input and output buffers with one byte per pixel. Dimensions
must each be 32–4096. No image codecs, network, storage or heap allocation.

```c
vv_pv_result bounds;
enum vv_pv_status status = vv_pv_detect(gray, bytes, width, height,
                                        mask, mask_bytes, &bounds);
```

On OK the bounding box has inclusive coordinates and mask values are 255
for dark valleys and 0 elsewhere. Check the overlay manually. RETAKE clears
the mask and result. Offer a new crop or enter observations manually.
On INVALID ignore the buffer. The algorithm compares the centre with
corners, then samples opposite neighbours two pixels away. Shadows,
textures, blur, scale changes and uneven lighting can cause errors.
It cannot verify a hand, name a line, determine side or assign any reading.
A human must select topic, side and visibility for vv_pm_observation.

Run ctest --test-dir build -R palm_vision -V. The test creates original
128×128 synthetic rectangles with a labeled line and a separate curved
fixture. It mirrors each and varies intensity (100, 150, 200). On one
local GCC -O2 run each of 12 masks had zero differing pixels and took
0.029–0.072 ms CPU per call (50 repeats). Input and output together use
32 KiB plus constant stack space. No real photos were used. These figures
measure only deterministic fixtures, not recognition accuracy on people.
Still needed: consented, privately held labeled left/right palm photos,
independent subjects for validation, lighting and device benchmarks.
Never commit private images or derived personal data.
