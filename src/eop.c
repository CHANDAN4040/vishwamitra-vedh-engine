/* IERS Earth orientation parameters from a finals2000A file (Bulletin A
 * columns): polar motion, UT1-UTC and length of day. While a table is
 * loaded, Delta T for dates it covers comes from it:
 * TT - UT1 = 32.184 s + (TAI - UTC) - (UT1 - UTC). */
#include "internal.h"

#include <math.h>
#include <limits.h>
#include <stdint.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { double mjd, xp, yp, dut1, lod; } eop_row;

static eop_row *rows;
static int count;

static int field(const char *line, size_t len, int from, int to, double *out) {
    char buf[24];
    int n = 0;
    if ((size_t)to > len) return 0;
    for (int i = from; i < to; ++i)
        if (line[i] != ' ' && n < 23) buf[n++] = line[i];
    buf[n] = 0;
    if (!n) return 0;
    char *end;
    errno = 0;
    *out = strtod(buf, &end);
    return end != buf && *end == 0 && errno != ERANGE && isfinite(*out);
}

static int parse(const char *text, size_t size) {
    eop_row *list = NULL;
    int n = 0, capacity = 0;
    size_t pos = 0;
    while (pos < size) {
        size_t end = pos;
        while (end < size && text[end] != '\n') ++end;
        const char *line = text + pos;
        const size_t len = end - pos;
        eop_row r;
        /* MJD, polar motion x and y (arcsec), UT1-UTC (s), LOD (ms). */
        if (field(line, len, 7, 15, &r.mjd) && field(line, len, 18, 27, &r.xp) &&
            field(line, len, 37, 46, &r.yp) && field(line, len, 58, 68, &r.dut1)) {
            if (!field(line, len, 79, 86, &r.lod)) r.lod = NAN;
            if (n && r.mjd <= list[n - 1].mjd) { free(list); return VV_INVALID; }
            if (n == capacity) {
                if (capacity > INT_MAX / 2) { free(list); return VV_INVALID; }
                capacity = capacity ? 2 * capacity : 1024;
                if ((size_t)capacity > SIZE_MAX / sizeof *list) { free(list); return VV_INVALID; }
                eop_row *grown = realloc(list, (size_t)capacity * sizeof *list);
                if (!grown) { free(list); return VV_INVALID; }
                list = grown;
            }
            list[n++] = r;
        }
        pos = end < size ? end + 1 : size;
    }
    if (n < 2) { free(list); return VV_INVALID; }
    free(rows);
    rows = list;
    count = n;
    return VV_OK;
}

VV_EXPORT int vv_load_eop_memory(const char *text, size_t size) {
    if (!text) return VV_INVALID;
    return parse(text, size);
}

VV_EXPORT int vv_load_eop(const char *path) {
    if (!path) return VV_INVALID;
    FILE *f = fopen(path, "rb");
    if (!f) return VV_INVALID;
    if (fseek(f, 0, SEEK_END)) { fclose(f); return VV_INVALID; }
    const long size = ftell(f);
    if (size <= 0 || fseek(f, 0, SEEK_SET)) { fclose(f); return VV_INVALID; }
    char *buf = malloc((size_t)size);
    if (!buf) { fclose(f); return VV_INVALID; }
    const size_t got = fread(buf, 1, (size_t)size, f);
    fclose(f);
    const int status = got == (size_t)size ? parse(buf, got) : VV_INVALID;
    free(buf);
    return status;
}

VV_EXPORT void vv_unload_eop(void) {
    free(rows);
    rows = NULL;
    count = 0;
}

/* Linear interpolation at a UTC Julian day; UT1-UTC across a leap second
 * is joined by removing the one-second step. */
VV_EXPORT int vv_eop(double jd, double out[4]) {
    if (!out || !isfinite(jd) || count < 2) return VV_INVALID;
    const double mjd = jd - 2400000.5;
    if (mjd < rows[0].mjd || mjd > rows[count - 1].mjd) return VV_NO_EVENT;
    int lo = 0, hi = count - 1;
    while (hi - lo > 1) {
        const int mid = (lo + hi) / 2;
        if (rows[mid].mjd <= mjd) lo = mid;
        else hi = mid;
    }
    const eop_row *a = &rows[lo], *b = &rows[hi];
    const double f = b->mjd > a->mjd ? (mjd - a->mjd) / (b->mjd - a->mjd) : 0;
    double db = b->dut1;
    if (db - a->dut1 > 0.5) db -= 1;
    if (db - a->dut1 < -0.5) db += 1;
    const double dut1 = a->dut1 + f * (db - a->dut1);
    out[0] = a->xp + f * (b->xp - a->xp);
    out[1] = a->yp + f * (b->yp - a->yp);
    out[2] = f < 1 ? dut1 : b->dut1;
    out[3] = a->lod + f * (b->lod - a->lod);
    return VV_OK;
}

VV_EXPORT int vv_eop_range(double *first, double *last) {
    if (!first || !last || count < 2) return VV_INVALID;
    *first = rows[0].mjd + 2400000.5;
    *last = rows[count - 1].mjd + 2400000.5;
    return VV_OK;
}

/* Delta T from the loaded table, or non-zero when it does not cover jd. */
int vv_eop_delta_t(double jd, double *seconds) {
    double e[4];
    int leap;
    if (count < 2 || vv_eop(jd, e) || vv_leap_seconds(jd, &leap)) return VV_INVALID;
    *seconds = 32.184 + leap - e[2];
    return VV_OK;
}
