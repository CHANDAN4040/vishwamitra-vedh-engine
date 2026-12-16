/* Mutual planetary occultations and transits: one planet's disc passing
 * over another's as seen from the Earth (Venus over Jupiter on
 * 22 November 2065, Mercury over Mars on 11 August 2079 ...). */
#include "internal.h"

#include <math.h>

static int place(double jd, int body, double out[3], double *radius, double *parallax) {
    double ph[5];
    if (vv_equatorial(jd, body, out) || vv_phenomena(jd, body, ph)) return VV_INVALID;
    *radius = ph[3] / 2;                         /* arcsec */
    *parallax = 8.794143 / out[2];               /* horizontal parallax, arcsec */
    return VV_OK;
}

/* Geocentric separation of the centres (arcsec), radii and parallaxes. */
static double separation(double jd, int a, int b, double *ra, double *rb, double *pa, double *pb,
                         double *da, double *db) {
    double p[3], q[3];
    if (place(jd, a, p, ra, pa) || place(jd, b, q, rb, pb)) return NAN;
    *da = p[2];
    *db = q[2];
    const double a1 = p[0] * VV_RAD, d1 = p[1] * VV_RAD, a2 = q[0] * VV_RAD, d2 = q[1] * VV_RAD;
    const double x = cos(d1) * sin(a1 - a2);
    const double y = cos(d2) * sin(d1) - sin(d2) * cos(d1) * cos(a1 - a2);
    const double z = sin(d2) * sin(d1) + cos(d2) * cos(d1) * cos(a1 - a2);
    return atan2(hypot(x, y), z) / VV_RAD * 3600;
}

static double sep_only(double jd, int a, int b) {
    double r1, r2, p1, p2, d1, d2;
    return separation(jd, a, b, &r1, &r2, &p1, &p2, &d1, &d2);
}

/* The moment the separation falls to (or rises from) the sum of radii. */
static double contact(int a, int b, double inside, double outside) {
    for (int i = 0; i < 50; ++i) {
        const double m = (inside + outside) / 2;
        double r1, r2, p1, p2, d1, d2;
        const double s = separation(m, a, b, &r1, &r2, &p1, &p2, &d1, &d2);
        if (s < r1 + r2) inside = m;
        else outside = m;
    }
    return (inside + outside) / 2;
}

VV_EXPORT int vv_next_planet_occultation(int first, int second, double start, double end,
                                         double out[6]) {
    if (!out || first == second || first < VV_MERCURY || first > VV_PLUTO ||
        second < VV_MERCURY || second > VV_PLUTO || !isfinite(start) || !isfinite(end) ||
        end < start)
        return VV_INVALID;
    double cursor = start - 3;
    while (cursor <= end) {
        double conj;
        int status = vv_next_alignment(first, second, 0, cursor, end + 3, &conj);
        if (status) return status;
        /* Closest approach near the conjunction in longitude (golden section). */
        double a = conj - 2, b = conj + 2;
        for (int i = 0; i < 80; ++i) {
            const double m1 = b - 0.618033988749895 * (b - a), m2 = a + 0.618033988749895 * (b - a);
            if (sep_only(m1, first, second) < sep_only(m2, first, second)) b = m2;
            else a = m1;
        }
        const double peak = (a + b) / 2;
        double r1, r2, p1, p2, d1, d2;
        const double sep = separation(peak, first, second, &r1, &r2, &p1, &p2, &d1, &d2);
        if (!isfinite(sep)) return VV_INVALID;
        if (sep < r1 + r2 + fabs(p1 - p2) && peak >= start && peak <= end) {
            out[1] = peak;
            out[3] = sep;
            out[4] = d1 < d2 ? first : second;   /* the nearer body is in front */
            if (sep < r1 + r2) {
                /* Geocentric contacts: step out until the discs separate. */
                double lo = peak, hi = peak;
                const double step = 0.02;
                while (sep_only(lo, first, second) < r1 + r2 && peak - lo < 2) lo -= step;
                while (sep_only(hi, first, second) < r1 + r2 && hi - peak < 2) hi += step;
                out[0] = contact(first, second, peak, lo);
                out[2] = contact(first, second, peak, hi);
                out[5] = 1;
            } else {
                out[0] = out[2] = NAN;
                out[5] = 2;
            }
            return VV_OK;
        }
        cursor = conj + 1;
    }
    return VV_NO_EVENT;
}
