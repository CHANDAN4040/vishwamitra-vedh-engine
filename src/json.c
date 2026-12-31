/* A whole chart as one JSON document: lagna, grahas with nakshatra, pada,
 * house and KP lords, panchang, the running Vimshottari dashas and the
 * yogas present. The text lives in a per-thread buffer until the thread's
 * next call. */
#include "internal.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

enum { JSON_SIZE = 32768 };
static VV_THREAD_LOCAL char buffer[JSON_SIZE];

typedef struct {
    size_t used;
    int overflow;
} writer;

static void put(writer *w, const char *format, ...) {
    if (w->overflow) return;
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(buffer + w->used, JSON_SIZE - w->used, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= JSON_SIZE - w->used) w->overflow = 1;
    else w->used += (size_t)n;
}

static const char *body_name(int body) {
    static const char *const names[] = {"Sun", "Moon", "Mercury", "Venus", "Mars", "Jupiter",
                                        "Saturn"};
    if (body >= VV_SUN && body <= VV_SATURN) return names[body];
    if (body == VV_RAHU) return "Rahu";
    if (body == VV_KETU) return "Ketu";
    return "?";
}

static void point(writer *w, double lon, double lagna_sign) {
    lon = vv_wrap(lon);
    const int sign = (int)floor(lon / 30) % 12;
    double lords[4];
    vv_kp_lords(lon, lords);
    put(w, "\"longitude\":%.7f,\"sign\":%d,\"degree\":%.7f,\"nakshatra\":%d,\"pada\":%d,"
           "\"sign_lord\":\"%s\",\"star_lord\":\"%s\",\"sub_lord\":\"%s\"",
        lon, sign + 1, lon - 30 * sign, (int)floor(lon * 27 / 360) % 27 + 1,
        (int)floor(lon * 108 / 360) % 4 + 1, body_name((int)lords[0]),
        body_name((int)lords[1]), body_name((int)lords[2]));
    if (lagna_sign >= 0) put(w, ",\"house\":%d", (sign - (int)lagna_sign + 12) % 12 + 1);
}

VV_EXPORT int vv_chart_json(double jd, double lat, double lon, int mode, const char **json) {
    if (!json) return VV_INVALID;
    *json = NULL;
    double c[17], ayan = 0, pan[12], day[12], dasha[15], yogas[77];
    if (vv_chart_ex(jd, lat, lon, mode, 1, c) || vv_panchang(jd, mode, pan) ||
        vv_get_ayanamsa(jd, mode, &ayan))
        return VV_INVALID;
    const int have_day = vv_hindu_day(jd, lat, lon, mode, day) == VV_OK;
    const int have_dasha = vv_dasha(jd, VV_VIMSHOTTARI, mode, 0, jd, dasha) == VV_OK;
    const int have_yogas = vv_yogas(jd, lat, lon, mode, yogas) == VV_OK;
    writer w = {0, 0};
    const int lagna = (int)floor(vv_wrap(c[0]) / 30) % 12;
    put(&w, "{\"jd\":%.8f,\"latitude\":%.6f,\"longitude\":%.6f,\"ayanamsa_mode\":%d,"
            "\"ayanamsa\":%.7f,\"lagna\":{", jd, lat, lon, mode, ayan);
    point(&w, c[0], -1);
    put(&w, "},\"grahas\":[");
    static const int order[9] = {VV_SUN, VV_MOON, VV_MARS, VV_MERCURY, VV_JUPITER, VV_VENUS,
                                 VV_SATURN, VV_RAHU, VV_KETU};
    static const int slot[9] = {0, 1, 4, 2, 5, 3, 6, 7, 7};
    for (int i = 0; i < 9; ++i) {
        double L = c[1 + 2 * slot[i]], speed = c[2 + 2 * slot[i]];
        if (order[i] == VV_KETU) L += 180;
        put(&w, "%s{\"name\":\"%s\",", i ? "," : "", body_name(order[i]));
        point(&w, L, lagna);
        put(&w, ",\"speed\":%.7f,\"retrograde\":%s}", speed, speed < 0 ? "true" : "false");
    }
    put(&w, "],\"panchang\":{\"tithi\":%d,\"paksha\":\"%s\",\"nakshatra\":%d,\"yoga\":%d,"
            "\"karana\":%d", (int)pan[0], pan[0] <= 15 ? "shukla" : "krishna", (int)pan[2],
        (int)pan[5], (int)pan[7]);
    if (have_day)
        put(&w, ",\"vara\":%d,\"sunrise\":%.8f,\"sunset\":%.8f", (int)day[3], day[0], day[1]);
    put(&w, "}");
    if (have_dasha) {
        put(&w, ",\"vimshottari\":[");
        static const char *const level[5] = {"maha", "antar", "pratyantar", "sookshma", "prana"};
        for (int i = 0; i < 5; ++i)
            put(&w, "%s{\"level\":\"%s\",\"lord\":\"%s\",\"start\":%.8f,\"end\":%.8f}",
                i ? "," : "", level[i], body_name((int)dasha[3 * i]), dasha[3 * i + 1],
                dasha[3 * i + 2]);
        put(&w, "]");
    }
    if (have_yogas) {
        put(&w, ",\"yogas\":[");
        int first = 1;
        for (int i = 0; i < 77; ++i) {
            if (yogas[i] <= 0) continue;
            const char *name;
            vv_yoga_name(i, &name);
            put(&w, "%s{\"name\":\"%s\",\"count\":%d}", first ? "" : ",", name, (int)yogas[i]);
            first = 0;
        }
        put(&w, "]");
    }
    put(&w, "}");
    if (w.overflow) return VV_INVALID;
    /* All floats in this schema are fixed-point object values. Probe
     * printf itself, leaving the caller's numeric locale untouched. */
    char probe[32];
    int len = snprintf(probe, sizeof probe, "%.1f", 1.5);
    if (len < 3 || (size_t)len >= sizeof probe) return VV_INVALID;
    if (len != 3 || probe[1] != '.') {
        size_t width = (size_t)len - 2;
        char *dst = buffer;
        for (const char *p = buffer; *p; ++p) {
            if (p > buffer && p[-1] >= '0' && p[-1] <= '9' &&
                !strncmp(p, probe + 1, width) && p[width] >= '0' && p[width] <= '9') {
                *dst++ = '.';
                p += width - 1;
            } else {
                *dst++ = *p;
            }
        }
        *dst = 0;
    }
    *json = buffer;
    return VV_OK;
}
