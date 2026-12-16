/* Kaal Sarp dosha and Shani's Sade Sati with the two dhaiyas. */
#include "internal.h"

#include <math.h>

static int sign_of(double lon) { return (int)floor(vv_wrap(lon) / 30) % 12; }

VV_EXPORT int vv_kaal_sarp(double jd, double lat, double lon, int mode, int true_node,
                           double out[5]) {
    double pos[36], chart[17];
    if (!out || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT ||
        vv_positions(jd, mode, true_node ? 1 : 0, pos) ||
        vv_chart_ex(jd, lat, lon, mode, true_node ? 1 : 0, chart))
        return VV_INVALID;
    static const int seven[7] = {VV_SUN, VV_MOON, VV_MARS, VV_MERCURY, VV_JUPITER, VV_VENUS,
                                 VV_SATURN};
    const double rahu = vv_wrap(pos[30]);
    const int rahu_sign = sign_of(rahu);
    /* By degree: all seven on one side of the axis. */
    int ahead = 0, behind = 0;
    /* By sign: all seven in the signs from Rahu's to Ketu's or the other
     * way, a planet in a node's own sign counting for either side. */
    int sign_ahead = 0, sign_behind = 0;
    for (int i = 0; i < 7; ++i) {
        const double d = vv_wrap(pos[3 * seven[i]] - rahu);
        if (d < 180) ++ahead;
        else ++behind;
        const int s = (sign_of(pos[3 * seven[i]]) - rahu_sign + 12) % 12;
        if (s <= 6) ++sign_ahead;
        if (s == 0 || s >= 6) ++sign_behind;
    }
    const int full = ahead == 7 || behind == 7;
    const int partial = !full && (sign_ahead == 7 || sign_behind == 7);
    const int house = (rahu_sign - sign_of(chart[0]) + 12) % 12 + 1;
    out[0] = full;
    out[1] = partial;
    /* 1: planets from Rahu towards Ketu in the order of the signs (Kaal
     * Sarp proper); 2: from Ketu towards Rahu (Kaal Amrit). */
    if (full) out[2] = ahead == 7 ? 1 : 2;
    else if (partial) out[2] = sign_ahead == 7 ? 1 : 2;
    else out[2] = 0;
    out[3] = (full || partial) ? house : 0;
    out[4] = house;
    return VV_OK;
}

/* Saturn's sidereal sign at jd, or -1 on failure. */
static int saturn_sign(double jd, int mode) {
    double pos[36];
    if (vv_positions(jd, mode, 0, pos)) return -1;
    return sign_of(pos[3 * VV_SATURN]);
}

/* Kind of a Saturn sign counted from the Moon sign: 1, 2, 3 the phases of
 * Sade Sati (12th, 1st, 2nd), 4 kantaka (4th) and 8 ashtama (8th) dhaiya,
 * else 0. */
static int kind_of(int saturn, int moon) {
    const int house = (saturn - moon + 12) % 12 + 1;
    switch (house) {
    case 12: return 1;
    case 1: return 2;
    case 2: return 3;
    case 4: return 4;
    case 8: return 8;
    default: return 0;
    }
}

VV_EXPORT int vv_sade_sati(int moon_sign, int mode, double start, double end, double out[300]) {
    if (!out || moon_sign < 1 || moon_sign > 12 || !isfinite(start) || !isfinite(end) ||
        !(end > start) || end - start > 150 * 365.25 || mode < VV_TROPICAL ||
        mode >= VV_AYANAMSA_COUNT)
        return VV_INVALID;
    const int moon = moon_sign - 1;
    for (int i = 0; i < 300; ++i) out[i] = NAN;
    const double step = 4;
    int n = 0;
    double t = start;
    int sign = saturn_sign(t, mode);
    if (sign < 0) return VV_INVALID;
    double from = start;
    int kind = kind_of(sign, moon);
    while (t < end) {
        double next = t + step;
        if (next > end) next = end;
        const int s = saturn_sign(next, mode);
        if (s < 0) return VV_INVALID;
        double change = next;
        if (s != sign) {
            double lo = t, hi = next;
            while (hi - lo > 1e-6) {
                const double mid = 0.5 * (lo + hi);
                if (saturn_sign(mid, mode) == sign) lo = mid;
                else hi = mid;
            }
            change = hi;
        }
        if (s != sign) {
            if (kind) {
                if (n == 100) return VV_INVALID; /* range too long */
                out[3 * n] = kind;
                out[3 * n + 1] = from;
                out[3 * n + 2] = change;
                ++n;
            }
            sign = s;
            kind = kind_of(sign, moon);
            from = change;
        }
        t = next;
    }
    if (kind && from < end) {
        if (n == 100) return VV_INVALID;
        out[3 * n] = kind;
        out[3 * n + 1] = from;
        out[3 * n + 2] = end;
    }
    return VV_OK;
}
