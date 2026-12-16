/* Gochar (transits) over a birth chart: each change of a planet's sidereal
 * sign or nakshatra between two moments, with the house it enters from the
 * natal lagna and Moon and the Ashtakavarga bindus there. */
#include "internal.h"

#include <math.h>

static int slot_of(int body) {
    if (body >= VV_SUN && body <= VV_PLUTO) return body;
    if (body == VV_RAHU) return 10;
    if (body == VV_KETU) return 11;
    return -1;
}

/* Sidereal longitude of a body (mean nodes). */
static int longitude(double jd, int mode, int slot, double *lon) {
    double pos[36];
    if (vv_positions(jd, mode, 0, pos)) return VV_INVALID;
    *lon = vv_wrap(pos[3 * slot]);
    return VV_OK;
}

/* Sign * 27 + nakshatra: changes when either does. */
static int state_of(double lon) {
    return (int)floor(lon / 30) % 12 * 27 + (int)floor(lon * 27 / 360) % 27;
}

VV_EXPORT int vv_gochar(double birth, double lat, double lon, int mode, int body, double start,
                        double end, double out[400]) {
    const int slot = slot_of(body);
    if (!out || slot < 0 || !isfinite(start) || !isfinite(end) || !(end > start) ||
        end - start > 40 * 365.25 || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT)
        return VV_INVALID;
    double natal[17], av[96];
    if (vv_chart_ex(birth, lat, lon, mode, 0, natal) || vv_ashtakavarga(birth, lat, lon, mode, av))
        return VV_INVALID;
    const int lagna = (int)floor(vv_wrap(natal[0]) / 30) % 12;
    const int moon = (int)floor(vv_wrap(natal[3]) / 30) % 12;
    /* vv_ashtakavarga rows are Sun ... Saturn in enum vv_body order. */
    const int bav_row = body >= VV_SUN && body <= VV_SATURN ? body : -1;
    double step;
    switch (body) {
    case VV_MOON: step = 0.04; break;
    case VV_SUN: case VV_MERCURY: case VV_VENUS: step = 0.25; break;
    case VV_MARS: step = 0.5; break;
    default: step = 1;
    }
    for (int i = 0; i < 400; ++i) out[i] = NAN;
    int n = 0;
    double L;
    if (longitude(start, mode, slot, &L)) return VV_INVALID;
    int state = state_of(L);
    double t = start, when = start;
    for (;;) {
        /* Record the state entered at `when`. */
        const int sign = state / 27, nak = state % 27;
        double *o = out + 8 * n;
        o[0] = when;
        o[1] = sign + 1;
        o[2] = nak + 1;
        o[3] = (sign - lagna + 12) % 12 + 1;
        o[4] = (sign - moon + 12) % 12 + 1;
        o[5] = bav_row >= 0 ? av[12 * bav_row + sign] : NAN;
        o[6] = av[84 + sign];
        o[7] = (int)floor((L - nak * 40.0 / 3) * 3 / 10) % 4 + 1; /* pada entered */
        if (++n == 50) break;
        /* Find the next change. */
        int next_state = state;
        double next = t;
        while (next_state == state) {
            if (t >= end) return VV_OK;
            next = t + step;
            if (next > end) next = end;
            double x;
            if (longitude(next, mode, slot, &x)) return VV_INVALID;
            next_state = state_of(x);
            if (next_state == state) t = next;
        }
        double lo = t, hi = next;
        while (hi - lo > 1.0 / 86400) {
            const double mid = 0.5 * (lo + hi);
            double x;
            if (longitude(mid, mode, slot, &x)) return VV_INVALID;
            if (state_of(x) == state) lo = mid;
            else hi = mid;
        }
        if (longitude(hi, mode, slot, &L)) return VV_INVALID;
        state = state_of(L);
        when = hi;
        t = hi;
    }
    return VV_OK;
}
