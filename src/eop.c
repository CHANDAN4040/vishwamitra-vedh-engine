/* IERS Earth orientation parameters from a finals2000A file (Bulletin A
 * columns): polar motion, UT1-UTC and length of day. While a table is
 * loaded, Delta T for dates it covers comes from it:
 * TT - UT1 = 32.184 s + (TAI - UTC) - (UT1 - UTC). */
#include "internal.h"
#include "eop_tides.h"

#include <math.h>
#include <limits.h>
#include <stdint.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    double mjd, xp, yp, dut1, lod, dx, dy, dut1_error;
    char dut1_source;
} eop_row;

static eop_row *rows;
static int count;
static int use_tides;

VV_EXPORT int vv_set_eop_tides(int enabled) {
    if (enabled != 0 && enabled != 1) return VV_INVALID;
    use_tides = enabled;
    return VV_OK;
}

VV_EXPORT int vv_eop_tidal_correction(double tt1, double tt2, double ut1, double ut2,
                                     double out[4]) {
    if (!out || !isfinite(tt1) || !isfinite(tt2)) return VV_INVALID;
    const double t = ((tt1 - VV_J2000) + tt2) / 36525;
    if (!isfinite(t) || fabs(t) > 10) return VV_INVALID;
    double era;
    if (vv_earth_rotation_angle(ut1, ut2, &era) || !isfinite(era)) return VV_INVALID;
    static const double poly[6][5] = {
        {0.014506, 4612.156534, 1.3915817, -0.00000044, -0.000029956},
        {485868.249036, 1717915923.2178, 31.8792, 0.051635, -0.00024470},
        {1287104.79305, 129596581.0481, -0.5532, 0.000136, -0.00001149},
        {335779.526232, 1739527262.8478, -12.7512, -0.001037, 0.00000417},
        {1072260.70369, 1602961601.2090, -6.3706, 0.006593, -0.00003169},
        {450160.398036, -6962890.5431, 7.4722, 0.007702, -0.00005939},
    };
    const double as2r = VV_RAD / 3600;
    double arg[6], rate[6];
    for (int i = 0; i < 6; ++i) {
        const double *p = poly[i];
        double angle = ((((p[4] * t + p[3]) * t + p[2]) * t + p[1]) * t + p[0]);
        double slope = (((4 * p[4] * t + 3 * p[3]) * t + 2 * p[2]) * t + p[1]);
        if (i == 0) {
            /* IAU 2006 GMST = ERA + polynomial precession in right ascension. */
            angle += -0.0000000368 * t * t * t * t * t;
            slope += -5 * 0.0000000368 * t * t * t * t;
        }
        arg[i] = fmod(angle, 1296000) * as2r;
        rate[i] = slope * as2r / 36525;
    }
    arg[0] += era * VV_RAD + VV_PI;
    rate[0] += 2 * VV_PI * 1.00273781191135448;

    double dx = 0, dy = 0, dut1 = 0, lod = 0;
    for (size_t i = 0; i < sizeof eop_terms / sizeof eop_terms[0]; ++i) {
        const struct eop_tidal_term *term = &eop_terms[i];
        double angle = 0, speed = 0;
        for (int k = 0; k < 6; ++k) {
            angle += term->arg[k] * arg[k];
            speed += term->arg[k] * rate[k];
        }
        const double s = sin(angle), c = cos(angle);
        dx += term->amp[0] * s + term->amp[1] * c;
        dy += term->amp[2] * s + term->amp[3] * c;
        dut1 += term->amp[4] * s + term->amp[5] * c;
        lod -= speed * (term->amp[4] * c - term->amp[5] * s);
    }
    out[0] = dx * 1e-6;
    out[1] = dy * 1e-6;
    out[2] = dut1 * 1e-6;
    out[3] = lod * 1e-3;
    return VV_OK;
}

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
            r.dut1_source = line[57];
            if (!field(line, len, 68, 78, &r.dut1_error) || r.dut1_error < 0)
                r.dut1_error = NAN;
            if (!field(line, len, 79, 86, &r.lod)) r.lod = NAN;
            /* Celestial pole offsets dX, dY (mas, Bulletin A), absent from
             * the prediction rows: NaN there. */
            if (!field(line, len, 97, 106, &r.dx)) r.dx = NAN;
            if (!field(line, len, 116, 125, &r.dy)) r.dy = NAN;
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

/* Interpolation at a UTC Julian day: four-point Lagrange (cubic) over
 * consecutive daily rows, as the IERS recommends (Conventions 2010,
 * 5.5.1, without the tidal and libration terms), and linear at the ends
 * of the table or across a gap. UT1-UTC across a leap second is joined by
 * removing the one-second step, in the scale of the day the date is in.
 * out: x, y (arcsec), UT1-UTC (s), LOD (ms), dX, dY (arcsec). */
static int interpolate(double jd, double out[6], double *ut1_error, int *ut1_flags) {
    if (!out || !isfinite(jd) || count < 2) return VV_INVALID;
    const double mjd = jd - 2400000.5;
    if (mjd < rows[0].mjd || mjd > rows[count - 1].mjd) return VV_NO_EVENT;
    int lo = 0, hi = count - 1;
    while (hi - lo > 1) {
        const int mid = (lo + hi) / 2;
        if (rows[mid].mjd <= mjd) lo = mid;
        else hi = mid;
    }
    if (rows[hi].mjd <= mjd) lo = hi;
    if (rows[lo].mjd == mjd || lo == count - 1) {
        const eop_row *r = &rows[lo];
        const double v[6] = {r->xp, r->yp, r->dut1, r->lod, r->dx / 1000, r->dy / 1000};
        for (int k = 0; k < 6; ++k) out[k] = v[k];
        if (ut1_error) {
            *ut1_error = r->dut1_error;
            *ut1_flags = r->dut1_source == 'P' ? VV_UNC_DELTA_T_PREDICTED
                       : r->dut1_source == 'I' ? VV_UNC_DELTA_T_OBSERVED : 0;
        }
        return VV_OK;
    }
    int first = lo, n = 2;
    if (lo >= 1 && lo + 2 < count && rows[lo + 2].mjd - rows[lo - 1].mjd <= 3.0 + 1e-9) {
        first = lo - 1;
        n = 4;
    }
    for (int k = 0; k < 6; ++k) out[k] = 0;
    if (ut1_error) {
        *ut1_error = 0;
        *ut1_flags = VV_UNC_DELTA_T_OBSERVED;
    }
    /* Across missing days a jump need not coincide with the right row.
     * Put both samples on the requested day's UTC offset before weighting.
     * Retain the measured-step fallback for unlisted future leaps. */
    int left = 0, right = 0, at = 0;
    const int leap_gap = n == 2 && rows[hi].mjd - rows[lo].mjd > 1.0 &&
        vv_leap_seconds(2400000.5 + rows[lo].mjd, &left) == VV_OK &&
        vv_leap_seconds(2400000.5 + rows[hi].mjd, &right) == VV_OK &&
        left != right && vv_leap_seconds(jd, &at) == VV_OK;
    for (int i = 0; i < n; ++i) {
        const eop_row *r = &rows[first + i];
        double w = 1;
        for (int j = 0; j < n; ++j)
            if (j != i) w *= (mjd - rows[first + j].mjd) / (r->mjd - rows[first + j].mjd);
        double dut1 = r->dut1;
        if (leap_gap) {
            dut1 += at - (i == 0 ? left : right);
        } else {
            if (dut1 - rows[lo].dut1 > 0.5) dut1 -= 1;
            if (dut1 - rows[lo].dut1 < -0.5) dut1 += 1;
        }
        const double v[6] = {r->xp, r->yp, dut1, r->lod, r->dx / 1000, r->dy / 1000};
        for (int k = 0; k < 6; ++k) out[k] += w * v[k];
        if (ut1_error && w != 0) {
            /* The file gives per-row errors, without their correlations.
             * The triangle inequality bounds the interpolated error. */
            *ut1_error += fabs(w) * r->dut1_error;
            if (r->dut1_source == 'P') *ut1_flags = VV_UNC_DELTA_T_PREDICTED;
            else if (r->dut1_source != 'I') *ut1_flags &= ~VV_UNC_DELTA_T_OBSERVED;
        }
    }
    return VV_OK;
}

static int eop_values(double jd, double out[6]) {
    const int status = interpolate(jd, out, NULL, NULL);
    if (status || !use_tides) return status;
    int leap;
    if (vv_leap_seconds(jd, &leap) != VV_OK) return VV_OK;
    double tt[2], correction[4];
    if (vv_time_convert(jd, 0, VV_SCALE_UTC, VV_SCALE_TT, tt, NULL) == VV_OK &&
        vv_eop_tidal_correction(tt[0], tt[1], tt[0], tt[1] - (32.184 + leap - out[2]) / 86400,
                                correction) == VV_OK)
        for (int i = 0; i < 4; ++i) out[i] += correction[i];
    return VV_OK;
}

VV_EXPORT int vv_eop(double jd, double out[4]) {
    double v[6];
    if (!out) return VV_INVALID;
    const int status = eop_values(jd, v);
    if (status == VV_OK)
        for (int k = 0; k < 4; ++k) out[k] = v[k];
    return status;
}

VV_EXPORT int vv_eop_full(double jd, double out[6]) {
    return eop_values(jd, out);
}

int vv_eop_ut1_uncertainty(double jd, double *error, int *flags) {
    double values[6];
    int leap;
    if (vv_leap_seconds(jd, &leap) != VV_OK) return VV_INVALID;
    return interpolate(jd, values, error, flags);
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
