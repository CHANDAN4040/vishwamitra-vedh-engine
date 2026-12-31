#ifndef VV_PALM_VISION_H
#define VV_PALM_VISION_H
#include <stddef.h>
#include <stdint.h>

/* Candidate creases only. Caller supplies a centred, cropped grayscale
 * palm against a contrasting background. Separate contiguous buffers. */
enum vv_pv_status { VV_PV_OK, VV_PV_RETAKE, VV_PV_INVALID };
typedef struct {
    size_t left, top, right, bottom, candidates;
} vv_pv_result;

static inline enum vv_pv_status vv_pv_detect(const uint8_t *pixels, size_t bytes,
        size_t w, size_t h, uint8_t *mask, size_t capacity, vv_pv_result *result) {
    const vv_pv_result empty = {0,0,0,0,0};
    if (!result) return VV_PV_INVALID;
    *result = empty;
    if (!pixels || !mask || pixels == mask || w < 32 || h < 32 ||
        w > 4096 || h > 4096 || bytes < w*h || capacity < w*h)
        return VV_PV_INVALID;
    int bg = (pixels[0]+pixels[w-1]+pixels[w*(h-1)]+pixels[w*h-1])/4;
    unsigned long sum = 0;
    size_t n = 0;
    for (size_t i=0;i<w*h;++i) mask[i]=0;
    for (size_t y=h/3;y<2*h/3;++y)
        for (size_t x=w/3;x<2*w/3;++x) {
            sum += pixels[y*w+x];
            ++n;
        }
    int centre = (int)(sum/n), delta = centre-bg;
    if (delta > -24 && delta < 24) return VV_PV_RETAKE;
    vv_pv_result r = {w,h,0,0,0};
    size_t area=0;
    for (size_t y=2;y<h-2;++y) for (size_t x=2;x<w-2;++x) {
        size_t i=y*w+x;
        int p=pixels[i], near_bg = p-bg;
        int horizontal = (pixels[i-2]+pixels[i+2])/2;
        int vertical = (pixels[i-w*2]+pixels[i+w*2])/2;
        int local = (horizontal+vertical)/2-bg;
        if (delta>0 ? local<delta/2 : local>delta/2) continue;
        ++area;
        if (x<r.left) r.left=x;
        if (x>r.right) r.right=x;
        if (y<r.top) r.top=y;
        if (y>r.bottom) r.bottom=y;
        if (delta>0 ? near_bg<delta/5 : near_bg>delta/5) continue;
        int across = pixels[i-2]>p+14 && pixels[i+2]>p+14;
        int down = pixels[i-2*w]>p+14 && pixels[i+2*w]>p+14;
        if (across || down) {
            mask[i]=255;
            ++r.candidates;
        }
    }
    if (area<w*h/6 || area>w*h*9/10 || r.candidates<(w+h)/12 ||
        r.candidates>area/5) {
        for (size_t i=0;i<w*h;++i) mask[i]=0;
        return VV_PV_RETAKE;
    }
    *result=r;
    return VV_PV_OK;
}
#endif
