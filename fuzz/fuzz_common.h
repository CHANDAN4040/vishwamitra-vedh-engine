/* Shared input decoding for the libFuzzer targets (fuzz/README.md). */
#ifndef VV_FUZZ_COMMON_H
#define VV_FUZZ_COMMON_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "vishwamitra_vedh.h"

struct input {
    const uint8_t *data;
    size_t size;
    unsigned orbit_slots;
    int minor_bodies[8];
    unsigned minor_count;
    int earth_j2;
};

static uint8_t take_byte(struct input *in) {
    if (!in->size) return 0;
    --in->size;
    return *in->data++;
}

static unsigned take_u16(struct input *in) {
    const unsigned lo = take_byte(in);
    return lo | (unsigned)take_byte(in) << 8;
}

static uint64_t take_bits(struct input *in, int bytes) {
    uint64_t v = 0;
    for (int i = 0; i < bytes; ++i) v |= (uint64_t)take_byte(in) << (8 * i);
    return v;
}

/* Mostly meaningful values (a time near J2000 or a small quantity at one
 * of several scales), sometimes the awkward ones, sometimes raw bits. */
static double take_double(struct input *in, int time) {
    static const double special[] = {NAN, INFINITY, -INFINITY, 0.0, -0.0, 1e308, -1e308,
                                      5e-324, 90.0, -90.0, 180.0, 360.0};
    static const double scale[] = {1e-6, 1e-3, 0.1, 1, 30, 1000, 36525};
    const uint8_t selector = take_byte(in);
    if (selector < 24) return special[selector % 12];
    if (selector >= 232) {
        const uint64_t bits = take_bits(in, 8);
        double v;
        memcpy(&v, &bits, sizeof v);
        return v;
    }
    const double step = (int16_t)take_u16(in) * scale[selector % 7];
    return (time ? 2451545.0 : 0.0) + step;
}

static int take_int(struct input *in) {
    const uint8_t selector = take_byte(in);
    if (selector < 224) return (int)selector - 24;
    return (int)(uint32_t)take_bits(in, 4);
}

/* A NUL-terminated copy (at most 200 bytes) in its own exact allocation. */
static char *take_string(struct input *in) {
    size_t n = 0;
    while (n < in->size && n < 200 && in->data[n]) ++n;
    char *text = malloc(n + 1);
    memcpy(text, in->data, n);
    text[n] = 0;
    in->data += n < in->size ? n + 1 : n;
    in->size -= n < in->size ? n + 1 : n;
    return text;
}

/* Read a string the engine returned, so a bad pointer is caught. */
static void touch_text(const char *text) {
    volatile size_t n = text ? strlen(text) : 0;
    (void)n;
}

/* Undo process-wide settings an input may have changed. */
static void restore_settings(void) {
    vv_set_delta_t(NAN);
    vv_set_delta_t_model(VV_DELTA_T_ESPENAK_MEEUS);
    vv_set_thread_delta_t(NAN);
    vv_set_thread_delta_t_model(-1);
    vv_set_thread_user_ayanamsa(NAN, NAN);
    vv_set_user_ayanamsa(2451545.0, 0);
    vv_set_fallback(0);
    vv_set_data_check(VV_DATA_CHECK_NONE);
}

/* Load the pack named by VISHWAMITRA_VEDH_DATA once, before any input. */
static void load_pack(void) {
    const char *path = getenv("VISHWAMITRA_VEDH_DATA");
    if (path && vv_load_data(path) != VV_OK) abort();
}

#endif
