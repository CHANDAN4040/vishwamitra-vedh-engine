/* Pack-free apparent geocentric positions in the mean ecliptic of date.
 * The modern range uses VSOP87E, Moshier's lunar series and compact
 * DE440 adjustments. Schlyter's elements and perturbations, with
 * Standish's approximate Pluto elements, remain the wide-range backup. */
#include "internal.h"

#include <math.h>

static int enabled;

VV_EXPORT int vv_set_fallback(int on) {
    if (on != 0 && on != 1) return VV_INVALID;
    enabled = on;
    return VV_OK;
}

/* Per call (vv_calc_ex): VV_FLG_STRICT turns the fallback off for this
 * thread, and every use is counted so the caller can be told. */
static VV_THREAD_LOCAL int strict, used;

int vv_fallback_enabled(void) { return enabled && !strict; }

void vv_model_begin(int strict_call, int *saved_strict, int *saved_used) {
    *saved_strict = strict;
    *saved_used = used;
    strict = strict_call || strict;
    used = 0;
}

int vv_model_end(int saved_strict, int saved_used) {
    const int fallback = used;
    strict = saved_strict;
    used = saved_used || fallback;
    return fallback;
}

void vv_fallback_note_use(void) { used = 1; }

VV_EXPORT int vv_fallback_used(void) {
    const int was = used;
    used = 0;
    return was;
}

static double rev(double x) { return x - 360 * floor(x / 360); }
static double sind(double x) { return sin(x * VV_RAD); }
static double cosd(double x) { return cos(x * VV_RAD); }

/* Eccentric anomaly (degrees) by Newton iteration. */
static double kepler(double m, double e) {
    double ea = m + e / VV_RAD * sind(m) * (1 + e * cosd(m));
    for (int i = 0; i < 20; ++i) {
        const double d = (ea - e / VV_RAD * sind(ea) - m) / (1 - e * cosd(ea));
        ea -= d;
        if (fabs(d) < 1e-9) break;
    }
    return ea;
}

/* Position from elements: ecliptic longitude, latitude (degrees) and
 * distance (in the unit of a). */
static void from_elements(double n, double i, double w, double a, double e, double m,
                          double *lon, double *lat, double *r) {
    const double ea = kepler(rev(m), e);
    const double xv = a * (cosd(ea) - e), yv = a * sqrt(1 - e * e) * sind(ea);
    const double v = atan2(yv, xv) / VV_RAD;
    *r = sqrt(xv * xv + yv * yv);
    const double x = *r * (cosd(n) * cosd(v + w) - sind(n) * sind(v + w) * cosd(i));
    const double y = *r * (sind(n) * cosd(v + w) + cosd(n) * sind(v + w) * cosd(i));
    const double z = *r * sind(v + w) * sind(i);
    *lon = rev(atan2(y, x) / VV_RAD);
    *lat = atan2(z, sqrt(x * x + y * y)) / VV_RAD;
}

/* Elements of date (Schlyter): N, i, w, a, e, M with d in days from
 * 1999 Dec 31.0 TT. Rows: Mercury, Venus, Mars, Jupiter, Saturn, Uranus,
 * Neptune. */
static const double element[7][12] = {
    {48.3313, 3.24587e-5, 7.0047, 5.00e-8, 29.1241, 1.01444e-5, 0.387098, 0, 0.205635, 5.59e-10,
     168.6562, 4.0923344368},
    {76.6799, 2.46590e-5, 3.3946, 2.75e-8, 54.8910, 1.38374e-5, 0.723330, 0, 0.006773, -1.302e-9,
     48.0052, 1.6021302244},
    {49.5574, 2.11081e-5, 1.8497, -1.78e-8, 286.5016, 2.92961e-5, 1.523688, 0, 0.093405, 2.516e-9,
     18.6021, 0.5240207766},
    {100.4542, 2.76854e-5, 1.3030, -1.557e-7, 273.8777, 1.64505e-5, 5.20256, 0, 0.048498,
     4.469e-9, 19.8950, 0.0830853001},
    {113.6634, 2.38980e-5, 2.4886, -1.081e-7, 339.3939, 2.97661e-5, 9.55475, 0, 0.055546,
     -9.499e-9, 316.9670, 0.0334442282},
    {74.0005, 1.3978e-5, 0.7733, 1.9e-8, 96.6612, 3.0565e-5, 19.18171, -1.55e-8, 0.047318,
     7.45e-9, 142.5905, 0.011725806},
    {131.7806, 3.0173e-5, 1.7700, -2.55e-7, 272.8461, -6.027e-6, 30.05826, 3.313e-8, 0.008606,
     2.15e-9, 260.2471, 0.005995147},
};

static void sun_of(double d, double *lon, double *r, double *m) {
    const double w = 282.9404 + 4.70935e-5 * d, e = 0.016709 - 1.151e-9 * d;
    *m = rev(356.0470 + 0.9856002585 * d);
    const double ea = kepler(*m, e);
    const double xv = cosd(ea) - e, yv = sqrt(1 - e * e) * sind(ea);
    *lon = rev(atan2(yv, xv) / VV_RAD + w);
    *r = sqrt(xv * xv + yv * yv);
}

/* Heliocentric longitude, latitude, distance of a planet (vv_body). */
static void planet_of(double d, int body, double *lon, double *lat, double *r) {
    const double mj = rev(19.8950 + 0.0830853001 * d), ms = rev(316.9670 + 0.0334442282 * d);
    const double mu = rev(142.5905 + 0.011725806 * d);
    if (body == VV_PLUTO) {
        /* JPL approximate Keplerian elements (Standish, 1800-2050), J2000
         * ecliptic and equinox, carried to the equinox of date. */
        const double t = d / 36525 - 0.0000273785;   /* centuries from J2000 */
        const double a = 39.48211675 - 0.00031596 * t, e = 0.24882730 + 0.00005170 * t;
        const double i = 17.14001206 + 0.00004818 * t;
        const double l = 238.92903833 + 145.20780515 * t, peri = 224.06891629 - 0.04062942 * t;
        const double node = 110.30393684 - 0.01183482 * t;
        const double prec = 1.396971 * t;
        from_elements(node + prec, i, peri - node, a, e, l - peri, lon, lat, r);
        (void)mj; (void)ms; (void)mu;
        return;
    }
    static const int row_of[10] = {-1, -1, 0, 1, 2, 3, 4, 5, 6, -1};
    const double *el = element[row_of[body]];
    from_elements(el[0] + el[1] * d, el[2] + el[3] * d, el[4] + el[5] * d, el[6] + el[7] * d,
                  el[8] + el[9] * d, el[10] + el[11] * d, lon, lat, r);
    if (body == VV_JUPITER)
        *lon += -0.332 * sind(2 * mj - 5 * ms - 67.6) - 0.056 * sind(2 * mj - 2 * ms + 21) +
                0.042 * sind(3 * mj - 5 * ms + 21) - 0.036 * sind(mj - 2 * ms) +
                0.022 * cosd(mj - ms) + 0.023 * sind(2 * mj - 3 * ms + 52) -
                0.016 * sind(mj - 5 * ms - 69);
    if (body == VV_SATURN) {
        *lon += 0.812 * sind(2 * mj - 5 * ms - 67.6) - 0.229 * cosd(2 * mj - 4 * ms - 2) +
                0.119 * sind(mj - 2 * ms - 3) + 0.046 * sind(2 * mj - 6 * ms - 69) +
                0.014 * sind(mj - 3 * ms + 32);
        *lat += -0.020 * cosd(2 * mj - 4 * ms - 2) + 0.018 * sind(2 * mj - 6 * ms - 49);
    }
    if (body == VV_URANUS)
        *lon += 0.040 * sind(ms - 2 * mu + 6) + 0.035 * sind(ms - 3 * mu + 33) -
                0.015 * sind(mj - mu + 20);
}

static void moon_of(double d, double *lon, double *lat, double *dist_au) {
    const double n = 125.1228 - 0.0529538083 * d, w = 318.0634 + 0.1643573223 * d;
    const double mm = rev(115.3654 + 13.0649929509 * d);
    double r;
    from_elements(n, 5.1454, w, 60.2666, 0.054900, mm, lon, lat, &r);
    double sl, sr, ms;
    sun_of(d, &sl, &sr, &ms);
    const double lm = rev(n + w + mm), ls = rev(282.9404 + 4.70935e-5 * d + ms);
    const double dd = lm - ls, f = lm - n;
    *lon += -1.274 * sind(mm - 2 * dd) + 0.658 * sind(2 * dd) - 0.186 * sind(ms) -
            0.059 * sind(2 * mm - 2 * dd) - 0.057 * sind(mm - 2 * dd + ms) +
            0.053 * sind(mm + 2 * dd) + 0.046 * sind(2 * dd - ms) + 0.041 * sind(mm - ms) -
            0.035 * sind(dd) - 0.031 * sind(mm + ms) - 0.015 * sind(2 * f - 2 * dd) +
            0.011 * sind(mm - 4 * dd);
    *lat += -0.173 * sind(f - 2 * dd) - 0.055 * sind(mm - f - 2 * dd) -
            0.046 * sind(mm + f - 2 * dd) + 0.033 * sind(f + 2 * dd) + 0.017 * sind(2 * mm + f);
    r += -0.58 * cosd(mm - 2 * dd) - 0.46 * cosd(2 * dd);
    *lon = rev(*lon);
    *dist_au = r * 6378.137 / VV_AU_KM;
}

/* Apparent geocentric longitude, latitude (degrees) and distance (AU) in
 * the mean ecliptic of date. */
int vv_fallback_geocentric(double tt, int body, double *lon, double *lat, double *dist) {
    vv_fallback_note_use();
    if (body < VV_SUN || body > VV_PLUTO) return VV_INVALID;
    const double d = tt - 2451543.5;
    if (body == VV_MOON) {
        if (tt >= 1221000.5 && tt < 2798525.5) {
            const double tdb = tt + vv_tdb_lookup_offset(tt) / 86400;
            vv_analytic_moon(tdb - .00257 / 173.1446326742403, lon, lat, dist);
            if (tt >= 2287185.5 && tt < 2688975.5) vv_adjust_analytic_moon(tt, lon, lat);
        } else {
            moon_of(d, lon, lat, dist);
        }
        return VV_OK;
    }
    /* Julian days bounding the verified VSOP87 interval (1550–2650). */
    if (tt >= 2287185.5 && tt < 2688975.5) {
        vv_analytic_planet(tt, body, lon, lat, dist);
        return VV_OK;
    }
    double l, b, r, sl, sr, ms;
    sun_of(d, &sl, &sr, &ms);
    if (body == VV_SUN) {
        l = sl;
        b = 0;
        r = sr;
    } else {
        double hl, hb, hr;
        planet_of(d, body, &hl, &hb, &hr);
        const double x = hr * cosd(hb) * cosd(hl) + sr * cosd(sl);
        const double y = hr * cosd(hb) * sind(hl) + sr * sind(sl);
        const double z = hr * sind(hb);
        l = rev(atan2(y, x) / VV_RAD);
        b = atan2(z, sqrt(x * x + y * y)) / VV_RAD;
        r = sqrt(x * x + y * y + z * z);
    }
    /* Annual aberration (Earth's circular velocity). */
    const double k = 20.49552 / 3600;
    l -= k * cosd(sl - l) / cosd(b);
    b -= k * sind(sl - l) * sind(b);
    *lon = rev(l);
    *lat = b;
    *dist = r;
    return VV_OK;
}
