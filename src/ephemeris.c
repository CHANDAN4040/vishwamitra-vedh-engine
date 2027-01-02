#include "internal.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "delta_t_table.h"
#include "nutation_series.h"

static const double j2000 = 2451545.0;
static const double rad = 0.017453292519943295769;
static const double lahiri_j2000 = 23.857092;
static const double kp_j2000 = 23.760240;

/* Generated data files. Each header is start and stride as f64, then
 * record count and polynomial length as u32, all little-endian. */


static uint32_t read_u32(const unsigned char *p) {
#if (defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__) || \
    defined(_M_X64) || defined(_M_IX86) || defined(_M_ARM64) || defined(_M_ARM)
    /* The packs are little-endian: one unaligned load where the host is. */
    uint32_t v;
    memcpy(&v, p, sizeof v);
    return v;
#else
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
#endif
}

static double read_f64(const unsigned char *p) {
    uint64_t bits = read_u32(p) | (uint64_t)read_u32(p + 4) << 32;
    double number;
    memcpy(&number, &bits, sizeof(number));
    return number;
}

static double read_i32(const unsigned char *p) {
    /* Two's complement; the conversion is implementation-defined in C99,
     * and every supported compiler (GCC, Clang, MSVC, Emscripten/Zig)
     * defines it as modular. A branch on the sign was 10 % slower. */
    return (double)(int32_t)read_u32(p);
}

/* A channel at a TT Julian day. The coefficients are fitted against the
 * JPL ephemerides' own time argument, TDB, so the lookup is made at
 * TDB = TT + (TDB - TT); without a table the fallback theories take TT. */
static double curve_at(int channel, double tt, double jd, double scale, double *slope) {
    const unsigned char *table = vv_channel_data(channel, jd);
    if (!table) {
        if (slope) return NAN;
        double lon, lat, dist;
        if ((channel == CH_moon || channel == CH_moon_latitude || channel == CH_moon_distance) &&
            vv_fallback_enabled() && !vv_fallback_geocentric(tt, VV_MOON, &lon, &lat, &dist))
            return channel == CH_moon ? lon : channel == CH_moon_latitude ? lat : dist;
        return NAN;
    }
    const double start = read_f64(table);
    const double interval = read_f64(table + 8);
    const uint32_t count = read_u32(table + 16);
    const uint32_t terms = read_u32(table + 20);
    const double record = (jd - start) / interval;
    if (!isfinite(record) || record < 0 || record >= count) return NAN;
    const uint32_t index = (uint32_t)record;
    const double x = 2 * (record - index) - 1;
    const unsigned char *coeffs = table + 24 + (size_t)index * terms * 4;
    double a = 0, b = 0, da = 0, db = 0;
    for (uint32_t k = terms - 1; k > 0; --k) {
        const double next = 2 * x * a - b + read_i32(coeffs + 4 * k);
        if (slope) {
            const double derivative = 2 * a + 2 * x * da - db;
            db = da;
            da = derivative;
        }
        b = a;
        a = next;
    }
    if (slope) *slope = (a + x * da - db) * 2 / (interval * scale);
    return (x * a - b + read_i32(coeffs)) / scale;
}

static double curve(int channel, double tt, double scale, double *slope) {
    return curve_at(channel, tt, tt + vv_tdb_lookup_offset(tt) / 86400, scale, slope);
}

double vv_curve(int channel, double jd, double scale) {
    return curve(channel, jd, scale, NULL);
}

/* Three channels at one TT moment, with one TDB - TT lookup (the same
 * values as three vv_curve calls). */
void vv_curve3_with_rate(const int channel[3], double tt, const double scale[3],
                         double out[3], double rate[3]) {
    const double jd = tt + vv_tdb_lookup_offset(tt) / 86400;
    for (int i = 0; i < 3; ++i) out[i] = curve_at(channel[i], tt, jd, scale[i], rate ? rate + i : NULL);
}

void vv_curve3(const int channel[3], double tt, const double scale[3], double out[3]) {
    vv_curve3_with_rate(channel, tt, scale, out, NULL);
}

double vv_curve_with_rate(int channel, double jd, double scale, double *rate) {
    return curve(channel, jd, scale, rate);
}

/* High-precision Cartesian Earth state split into integer coefficients of
 * two scales. All six channels share the same TDB grid and come from one
 * kernel. Rotate the resulting heliocentric ICRF state once at the end. */
int vv_precise_earth_j2000(double tt, double out[3], double rate[3]) {
    if (!vv_channel_loaded(CH_neo_earth_x_coarse)) return VV_NO_EVENT;
    const double tdb = tt + vv_tdb_lookup_offset(tt) / 86400;
    if (!vv_channel_data(CH_neo_earth_x_coarse, tdb)) return VV_NO_EVENT;
    for (int i = 0; i < 3; ++i) {
        const int c = CH_neo_earth_x_coarse + 2 * i;
        double coarse_rate = 0, residual_rate = 0;
        const double coarse = curve_at(c, tt, tdb, 1e9, rate ? &coarse_rate : NULL);
        const double residual = curve_at(c + 1, tt, tdb, 1e16, rate ? &residual_rate : NULL);
        out[i] = coarse + residual;
        if (rate) rate[i] = coarse_rate + residual_rate;
    }
    vv_icrf_to_j2000_ecliptic(out);
    if (rate) vv_icrf_to_j2000_ecliptic(rate);
    return VV_OK;
}

double vv_wrap(double degree) {
    double result = fmod(degree, 360);
    if (result < 0) {
        result += 360;
        /* Preserve the side of the boundary when addition rounds up. */
        if (result == 360) return nextafter(360.0, 0.0);
    }
    return result;
}

double vv_signed_angle(double degree) {
    return vv_wrap(degree + 180) - 180;
}

/* Stephenson, Morrison and Hohenkerk: the published splines to 2019, then
 * a cubic patch to their long-term parabola (reached in 2800), and the
 * parabola beyond. */
static double delta_t_smh(double jd) {
    const double y = 2000 + (jd - 2451545.0) / 365.25;
    const int rows = (int)(sizeof(smh_splines) / sizeof(smh_splines[0]));
    if (y >= smh_splines[rows - 1][1] || y < smh_splines[0][0]) {
        const double u = (y - 1825) / 100;
        return -320 + 32.5 * u * u;
    }
    int i = 0;
    while (i < rows - 1 && y >= smh_splines[i][1]) ++i;
    const double *r = smh_splines[i];
    const double t = (y - r[0]) / (r[1] - r[0]);
    return r[2] + t * (r[3] + t * (r[4] + t * r[5]));
}

#include "offline_delta_t.h"
static int delta_t_model = VV_DELTA_T_OFFLINE;

/* Historical and predicted TT-UT approximations (seconds).
 * Espenak and Meeus, NASA Five Millennium Canon. */
static double delta_t_espenak_meeus(double jd);

static VV_THREAD_LOCAL int thread_delta_t_model = -1;
static VV_THREAD_LOCAL double thread_delta_t = NAN;
static VV_THREAD_LOCAL int thread_user_set;
static VV_THREAD_LOCAL double thread_user_t0, thread_user_value;

int vv_thread_delta_t_model(void) { return thread_delta_t_model; }

/* Called only after fixed values and external EOP have been checked. */
int vv_offline_delta_t(double jd, double *seconds, double *sigma, int *flags) {
    const int model = thread_delta_t_model >= 0 ? thread_delta_t_model : delta_t_model;
    const double mjd = jd - 2400000.5;
    int lo = 0, hi = (int)(sizeof offline_dt / sizeof offline_dt[0]) - 1;
    const double first = offline_dt[0].mjd, last = offline_dt[hi].mjd;
    if (model != VV_DELTA_T_OFFLINE || !isfinite(mjd) || mjd <= first - 365 || mjd >= 69807)
        return 0;
    if (mjd < first || mjd > last) {
        /* Smoothly return to the historical model by 2050-01-01. */
        if (!seconds) return 0; /* use the existing uncertainty model outside the table */
        const int left = mjd < first;
        const double t = left ? (first - mjd) / 365 : (mjd - last) / (69807 - last);
        const double edge = offline_dt[left ? lo : hi].seconds;
        *seconds = edge + t * t * (3 - 2 * t) * (delta_t_espenak_meeus(jd) - edge);
        return 1;
    }
    while (hi - lo > 1) {
        const int mid = (lo + hi) / 2;
        if (offline_dt[mid].mjd <= mjd) lo = mid;
        else hi = mid;
    }
    const double f = (mjd - offline_dt[lo].mjd) / (offline_dt[hi].mjd - offline_dt[lo].mjd);
    if (seconds) *seconds = (1 - f) * offline_dt[lo].seconds + f * offline_dt[hi].seconds;
    if (sigma) *sigma = (1 - f) * offline_dt[lo].sigma + f * offline_dt[hi].sigma;
    if (flags) *flags = mjd > last_observation_mjd ? VV_UNC_DELTA_T_PREDICTED : VV_UNC_DELTA_T_OBSERVED;
    return 1;
}

static double delta_t(double jd) {
    double observed;
    if (!vv_eop_delta_t(jd, &observed)) return observed;   /* IERS table loaded */
    if (vv_offline_delta_t(jd, &observed, NULL, NULL)) return observed;
    const int model = thread_delta_t_model >= 0 ? thread_delta_t_model : delta_t_model;
    return model == VV_DELTA_T_SMH2016 ? delta_t_smh(jd) : delta_t_espenak_meeus(jd);
}

VV_EXPORT int vv_set_delta_t_model(int model) {
    if (model != VV_DELTA_T_ESPENAK_MEEUS && model != VV_DELTA_T_SMH2016 &&
        model != VV_DELTA_T_OFFLINE) return VV_INVALID;
    delta_t_model = model;
    return VV_OK;
}

static double delta_t_espenak_meeus(double jd) {
    const double y = 2000 + (jd - j2000) / 365.2425;
    double t;
    if (y < -500) {
        t = (y - 1820) / 100;
        return -20 + 32 * t * t;
    }
    if (y < 500) {
        t = y / 100;
        return 10583.6 + t * (-1014.41 + t * (33.78311 + t * (-5.952053 + t *
            (-0.1798452 + t * (0.022174192 + t * 0.0090316521)))));
    }
    if (y < 1600) {
        t = (y - 1000) / 100;
        return 1574.2 + t * (-556.01 + t * (71.23472 + t * (0.319781 + t *
            (-0.8503463 + t * (-0.005050998 + t * 0.0083572073)))));
    }
    if (y < 1700) {
        t = y - 1600;
        return 120 + t * (-0.9808 + t * (-0.01532 + t / 7129));
    }
    if (y < 1800) {
        t = y - 1700;
        return 8.83 + t * (0.1603 + t * (-0.0059285 + t * (0.00013336 - t / 1174000)));
    }
    if (y < 1860) {
        t = y - 1800;
        return 13.72 + t * (-0.332447 + t * (0.0068612 + t *
            (0.0041116 + t * (-0.00037436 + t *
            (0.0000121272 + t * (-0.0000001699 + t * 0.000000000875))))));
    }
    if (y < 1900) {
        t = y - 1860;
        return 7.62 + t * (0.5737 + t * (-0.251754 + t *
            (0.01680668 + t * (-0.0004473624 + t / 233174))));
    }
    if (y < 1920) {
        t = y - 1900;
        return -2.79 + t * (1.494119 + t * (-0.0598939 + t *
            (0.0061966 - t * 0.000197)));
    }
    if (y < 1941) {
        t = y - 1920;
        return 21.2 + t * (0.84493 + t * (-0.076100 + t * 0.0020936));
    }
    if (y < 1961) {
        t = y - 1950;
        return 29.07 + t * (0.407 + t * (-1.0 / 233 + t / 2547));
    }
    if (y < 1986) {
        t = y - 1975;
        return 45.45 + t * (1.067 + t * (-1.0 / 260 - t / 718));
    }
    if (y < 2005) {
        t = y - 2000;
        return 63.86 + t * (0.3345 + t * (-0.060374 + t *
            (0.0017275 + t * (0.000651814 + t * 0.00002373599))));
    }
    if (y < 2050) {
        t = y - 2000;
        return 62.92 + t * (0.32217 + t * 0.005589);
    }
    t = (y - 1820) / 100;
    return -20 + 32 * t * t - (y < 2150 ? 0.5628 * (2150 - y) : 0);
}

/* A caller may replace the Delta T model, for example with an observed
 * IERS value. NaN restores table/model selection. */
static double delta_t_override = NAN;

VV_EXPORT int vv_set_delta_t(double seconds) {
    if (!isnan(seconds) && (!isfinite(seconds) || fabs(seconds) > 1e8)) return VV_INVALID;
    delta_t_override = seconds;
    return VV_OK;
}

/* Settings for the calling thread only, ahead of the process-wide ones. */
VV_EXPORT int vv_set_thread_delta_t(double seconds) {
    if (!isnan(seconds) && (!isfinite(seconds) || fabs(seconds) > 1e8)) return VV_INVALID;
    thread_delta_t = seconds;
    return VV_OK;
}

VV_EXPORT int vv_set_thread_delta_t_model(int model) {
    if (model != -1 && model != VV_DELTA_T_ESPENAK_MEEUS && model != VV_DELTA_T_SMH2016 &&
        model != VV_DELTA_T_OFFLINE)
        return VV_INVALID;
    thread_delta_t_model = model;
    return VV_OK;
}

/* Non-zero while the caller has fixed Delta T (process or thread). */
int vv_delta_t_overridden(void) {
    return !isnan(thread_delta_t) || !isnan(delta_t_override);
}

static double effective_delta_t(double jd) {
    if (!isnan(thread_delta_t)) return thread_delta_t;
    return isnan(delta_t_override) ? delta_t(jd) : delta_t_override;
}

/* 0 from a loaded IERS table, 1 from the Delta T model, 2 set by the caller. */
int vv_delta_t_source(double jd) {
    if (!isnan(thread_delta_t) || !isnan(delta_t_override)) return 2;
    double observed;
    return vv_eop_delta_t(jd, &observed) ? 1 : 0;
}

VV_EXPORT int vv_delta_t(double jd, double *seconds) {
    if (!seconds || !isfinite(jd)) return VV_INVALID;
    *seconds = effective_delta_t(jd);
    return VV_OK;
}

double vv_terrestrial(double jd) {
    return jd + effective_delta_t(jd) / 86400;
}

/* IAU 2000B nutation (77 luni-solar terms and the fixed planetary offset)
 * with the IAU 2006 adjustments, in degrees: within 1 mas of IAU 2006/2000A
 * near the present and 0.03" anywhere in 1550-2650. */
static void nutation_exact(double tt, double *dpsi, double *deps);

/* The same with the last two moments kept per thread: a horizontal
 * position needs the nutation for its equatorial place and again for the
 * sidereal time at the same moment (69 % of a sunrise search). */
void vv_nutation_deg(double tt, double *dpsi, double *deps) {
    static VV_THREAD_LOCAL struct { double tt[2], psi[2], eps[2]; int next; } c = {
        {NAN, NAN}, {0, 0}, {0, 0}, 0};
    for (int i = 0; i < 2; ++i)
        if (c.tt[i] == tt) {
            *dpsi = c.psi[i];
            *deps = c.eps[i];
            return;
        }
    nutation_exact(tt, dpsi, deps);
    c.tt[c.next] = tt;
    c.psi[c.next] = *dpsi;
    c.eps[c.next] = *deps;
    c.next ^= 1;
}

static void nutation_exact(double tt, double *dpsi, double *deps) {
    const double t = (tt - j2000) / 36525;
    const double turn = 1296000.0, arcsec = rad / 3600;
    const double fundamental[5] = {
        fmod(485868.249036 + 1717915923.2178 * t, turn) * arcsec,   /* l  */
        fmod(1287104.79305 + 129596581.0481 * t, turn) * arcsec,    /* l' */
        fmod(335779.526232 + 1739527262.8478 * t, turn) * arcsec,   /* F  */
        fmod(1072260.70369 + 1602961601.2090 * t, turn) * arcsec,   /* D  */
        fmod(450160.398036 - 6962890.5431 * t, turn) * arcsec,      /* Om */
    };
    /* sin and cos of -4..4 times each argument, so that each term's angle
     * comes from products instead of its own sine (5 sincos, not 77; the
     * terms agree with direct evaluation to 1e-15). */
    double sm[5][9], cm[5][9];
    for (int k = 0; k < 5; ++k) {
        const double s1 = sin(fundamental[k]), c1 = cos(fundamental[k]);
        sm[k][4] = 0;
        cm[k][4] = 1;
        for (int m = 1; m <= 4; ++m) {
            sm[k][4 + m] = sm[k][3 + m] * c1 + cm[k][3 + m] * s1;
            cm[k][4 + m] = cm[k][3 + m] * c1 - sm[k][3 + m] * s1;
            sm[k][4 - m] = -sm[k][4 + m];
            cm[k][4 - m] = cm[k][4 + m];
        }
    }
    double dp = 0, de = 0;
    for (int i = 76; i >= 0; --i) {
        double sa = 0, ca = 1;
        for (int k = 0; k < 5; ++k) {
            const int m = nutation_arguments[i][k] + 4;
            const double s2 = sa * cm[k][m] + ca * sm[k][m];
            ca = ca * cm[k][m] - sa * sm[k][m];
            sa = s2;
        }
        const double *c = nutation_coefficients[i];
        dp += (c[0] + c[1] * t) * sa + c[2] * ca;
        de += (c[3] + c[4] * t) * ca + c[5] * sa;
    }
    /* 0.1 microarcsec to arcsec, then the fixed planetary offsets. */
    double psi = dp * 1e-7 - 0.000135, eps = de * 1e-7 + 0.000388;
    const double fj2 = -2.7774e-6 * t;
    psi *= 1 + 0.4697e-6 + fj2;
    eps *= 1 + fj2;
    *dpsi = psi / 3600;
    *deps = eps / 3600;
}

VV_EXPORT int vv_nutation(double jd, double *dpsi, double *deps) {
    if (!dpsi || !deps || !isfinite(jd)) return VV_INVALID;
    vv_nutation_deg(vv_terrestrial(jd), dpsi, deps);
    return isfinite(*dpsi) && isfinite(*deps) ? VV_OK : VV_INVALID;
}

double vv_obliquity(double tt) {
    const double t = (tt - j2000) / 36525;
    const double iau = rad * (84381.406 + t * (-46.836769 + t *
        (-0.0001831 + t * (0.00200340 + t * (-0.000000576 - 0.0000000434 * t))))) / 3600;
    const double w = vv_longterm_weight(t);
    return w == 0 ? iau : iau + w * (vv_longterm_obliquity(t) - iau);
}

static double ayanamsa(double tt, double epoch_angle) {
    const double t = (tt - j2000) / 36525;
    return epoch_angle + t * (5028.796195 + t * (1.1054348 + t *
        (0.00007964 + t * (-0.000023857 - 0.0000000383 * t)))) / 3600 +
           vv_precession_longitude_correction(t);
}

double vv_local_sidereal_time(double jd, double lon) {
    const double d = jd - j2000;
    const double t = (vv_terrestrial(jd) - j2000) / 36525;
    const double earth_rotation = 360 * fmod(0.7790572732640 + 1.00273781191135448 * d, 1);
    const double precession = (0.014506 + t * (4612.156534 + t *
        (1.3915817 + t * (-0.00000044 + t * (-0.000029956 - 0.0000000368 * t))))) / 3600;
    return rad * vv_wrap(earth_rotation + precession + lon);
}

/* Apparent local sidereal time (radians), true obliquity (radians) and the
 * nutation in longitude (degrees) used to bring true-equinox angles back to
 * the mean equinox of date that the planetary channels use. */
typedef struct { double theta, eps, dpsi; } true_frame;

static true_frame frame_at(double jd, double lon) {
    const double tt = vv_terrestrial(jd);
    double dpsi, deps;
    vv_nutation_deg(tt, &dpsi, &deps);
    const double eps = vv_obliquity(tt) + deps * rad;
    return (true_frame){
        vv_local_sidereal_time(jd, lon) + dpsi * rad * cos(eps), eps, dpsi};
}

double vv_apparent_sidereal_time(double jd, double lon) {
    return frame_at(jd, lon).theta;
}

void vv_true_frame(double jd, double lon, double *theta, double *eps, double *dpsi) {
    const true_frame f = frame_at(jd, lon);
    *theta = f.theta;
    *eps = f.eps;
    *dpsi = f.dpsi;
}

static double ascendant(double theta, double latitude, double eps) {
    const double tilt = tan(latitude) * sin(eps);
    const double intersection = atan2(cos(theta), -sin(theta) * cos(eps) - tilt) / rad;
    const double east = cos(eps) + sin(theta) * tilt;
    return vv_wrap(intersection + (east < 0 ? 180 : 0));
}

double vv_ascendant_angle(double theta, double latitude, double eps) {
    return ascendant(theta, latitude, eps);
}

static double tropical(double tt, int body) {
    if (body == VV_MOON && !vv_channel_loaded(CH_prec_moon_x)) return vv_curve(CH_moon, tt, 1e6);
    if (body < 7) {
        double lon, lat, dist;
        return vv_apparent_geocentric(tt, body, &lon, &lat, &dist) ? NAN : lon;
    }
    const double t = (tt - j2000) / 36525;
    return 125.0445479 + t * (-1934.1362891 + t *
        (0.0020754 + t * (1.0 / 467441 - t / 60616000)));
}

static double sidereal(double tt, int body, double epoch_angle) {
    return vv_wrap(tropical(tt, body) - ayanamsa(tt, epoch_angle));
}

static int valid(double jd, double lat, double lon) {
    return isfinite(jd) && isfinite(lat) && isfinite(lon) &&
           fabs(lat) < 90 && fabs(lon) <= 180;
}

VV_EXPORT int vv_chart(double jd, double lat, double lon, double out[17]) {
    if (!out || !valid(jd, lat, lon)) return VV_INVALID;
    const double tt = vv_terrestrial(jd);
    const true_frame f = frame_at(jd, lon);
    if (!isfinite(f.theta) || !isfinite(f.eps)) return VV_INVALID;
    out[0] = vv_wrap(ascendant(f.theta, lat * rad, f.eps) - f.dpsi
                  - ayanamsa(tt, lahiri_j2000));
    for (int i = 0; i < 8; ++i) {
        const double now = sidereal(tt, i, lahiri_j2000);
        const double before = sidereal(tt - 0.005, i, lahiri_j2000);
        const double after = sidereal(tt + 0.005, i, lahiri_j2000);
        if (!isfinite(now) || !isfinite(before) || !isfinite(after)) return VV_INVALID;
        out[1 + 2 * i] = now;
        out[2 + 2 * i] = vv_signed_angle(after - before) / 0.01;
    }
    return VV_OK;
}

/* Geocentric equatorial vector projected on the observer's zenith.
 * Lunar upper-limb events include ellipsoidal parallax and standard
 * atmospheric refraction. Solar events use geometric disc center. */
static double horizon_offset(double jd, double lat, double lon, int moon) {
    const double tt = vv_terrestrial(jd);
    const double lambda = rad * tropical(tt, moon);
    const double beta = moon ? rad * vv_curve(CH_moon_latitude, tt, 1e6) : 0;
    const double eps = vv_obliquity(tt);
    const double theta = vv_local_sidereal_time(jd, lon);
    const double x = cos(beta) * cos(lambda);
    const double ecliptic_y = cos(beta) * sin(lambda);
    const double ecliptic_z = sin(beta);
    const double y = ecliptic_y * cos(eps) - ecliptic_z * sin(eps);
    const double z = ecliptic_y * sin(eps) + ecliptic_z * cos(eps);
    const double altitude = x * cos(lat) * cos(theta) +
                            y * cos(lat) * sin(theta) + z * sin(lat);
    if (!moon) return altitude;
    const double distance = vv_curve(CH_moon_distance, tt, 1e10) * 149597870.7;
    const double earth_radius = 6378.137 * (1 - sin(lat) * sin(lat) / 298.257223563);
    const double limb_refraction = asin(1737.4 / distance) + (34.0 / 60) * rad;
    return altitude - earth_radius / distance + sin(limb_refraction);
}

static int horizon_event(double jd, double lat, double lon, int moon,
                         int direction, double limit, double *event) {
    const double latitude = lat * rad;
    const int intervals = (int)ceil(limit * 288);
    double left = jd;
    double low = direction * horizon_offset(left, latitude, lon, moon);
    if (!isfinite(low)) return VV_INVALID;
    for (int i = 1; i <= intervals; ++i) {
        double right = jd + limit * i / intervals;
        const double high = direction * horizon_offset(right, latitude, lon, moon);
        if (!isfinite(high)) return VV_INVALID;
        if (low <= 0 && high >= 0 && (low < 0 || high > 0)) {
            while (right - left > 1e-7) {
                double mid = (left + right) / 2;
                if (direction * horizon_offset(mid, latitude, lon, moon) < 0)
                    left = mid;
                else
                    right = mid;
            }
            *event = (left + right) / 2;
            return VV_OK;
        }
        left = right;
        low = high;
    }
    return VV_NO_EVENT;
}

VV_EXPORT int vv_day(double jd, double lat, double lon, double out[4]) {
    if (!out || !valid(jd, lat, lon)) return VV_INVALID;
    int status = horizon_event(jd, lat, lon, 0, 1, 1.1, &out[0]);
    if (status) return status;
    out[1] = 0;
    status = horizon_event(out[0] + 1e-5, lat, lon, 0, -1, 1.1, &out[1]);
    if (status == VV_INVALID) return status;
    const double tt = vv_terrestrial(out[0]);
    out[2] = sidereal(tt, 0, lahiri_j2000);
    out[3] = sidereal(tt, 1, lahiri_j2000);
    return isfinite(out[2]) && isfinite(out[3]) ? VV_OK : VV_INVALID;
}

VV_EXPORT int vv_moonrise(double jd, double lat, double lon, double out[1]) {
    if (!out || !valid(jd, lat, lon)) return VV_INVALID;
    return horizon_event(jd, lat, lon, 1, 1, 1.1, out);
}

/* Placidus divides each diurnal semiarc. Solve the intersection of the
 * ecliptic with the required fraction of that semiarc: first by the
 * classical fixed-point iteration on right ascension (a few steps), and by
 * bisection between left and right (degrees) when that does not settle
 * inside the bracket, as near the polar circles. */
static double placidus_bisect(double left, double right, double theta, double lat,
                              double eps, double fraction);

static double placidus(double left, double right, double theta, double lat,
                       double eps, double fraction) {
    const double ce = cos(eps), se = sin(eps), tl = tan(lat);
    double l = (left + right) / 2 * rad;
    for (int i = 0; i < 40; ++i) {
        const double decl = asin(sin(l) * se);
        const double x = -tl * tan(decl);
        if (!(fabs(x) <= 1)) break;
        const double ra = theta - fraction * acos(x);
        const double next = atan2(sin(ra), cos(ra) * ce);
        const double change = remainder(next - l, 2 * VV_PI);
        l += change;
        if (fabs(change) < 1e-14) {
            /* Back into the bracket's turn, and accept only inside it. */
            const double d = left + vv_wrap(l / rad - left);
            if (d <= right + 1e-9) return d;
            break;
        }
    }
    return placidus_bisect(left, right, theta, lat, eps, fraction);
}

static double placidus_bisect(double left, double right, double theta, double lat,
                              double eps, double fraction) {
    for (int i = 0; i < 44; ++i) {
        const double mid = (left + right) / 2;
        const double l = mid * rad;
        const double ra = atan2(sin(l) * cos(eps), cos(l));
        const double decl = asin(sin(l) * sin(eps));
        const double arc = acos(-tan(lat) * tan(decl));
        const double phase = vv_signed_angle((theta - ra - fraction * arc) / rad);
        if (phase > 0) left = mid;
        else right = mid;
    }
    return (left + right) / 2;
}

/* Tropical Placidus cusps 1-12 (true equinox of date). */
static void placidus_cusps(double theta, double latitude, double eps, double out[12]) {
    const double mc = vv_wrap(atan2(sin(theta), cos(theta) * cos(eps)) / rad);
    const double asc = mc + vv_wrap(ascendant(theta, latitude, eps) - mc);
    const double desc = asc - 180;
    out[0] = asc;
    out[1] = placidus(desc, mc, theta, latitude, eps, 2.0 / 3) + 180;
    out[2] = placidus(desc, mc, theta, latitude, eps, 1.0 / 3) + 180;
    out[3] = mc + 180;
    out[4] = placidus(mc, asc, theta, latitude, eps, -1.0 / 3) + 180;
    out[5] = placidus(mc, asc, theta, latitude, eps, -2.0 / 3) + 180;
    for (int i = 0; i < 6; ++i) {
        out[i] = vv_wrap(out[i]);
        out[i + 6] = vv_wrap(out[i] + 180);
    }
}

VV_EXPORT int vv_kp(double jd, double lat, double lon, double out[20]) {
    if (!out || !valid(jd, lat, lon)) return VV_INVALID;
    const double tt = vv_terrestrial(jd);
    const true_frame f = frame_at(jd, lon);
    const double eps = f.eps, theta = f.theta;
    const double latitude = lat * rad;
    if (!isfinite(theta) || !isfinite(eps)) return VV_INVALID;
    if (fabs(latitude) + eps >= 90 * rad) return VV_UNDEFINED_HOUSES;
    const double ayan = ayanamsa(tt, kp_j2000) + f.dpsi;
    placidus_cusps(theta, latitude, eps, out);
    for (int i = 0; i < 12; ++i) out[i] = vv_wrap(out[i] - ayan);
    for (int i = 0; i < 8; ++i) {
        out[12 + i] = sidereal(tt, i, kp_j2000);
        if (!isfinite(out[12 + i])) return VV_INVALID;
    }
    return VV_OK;
}

VV_EXPORT int vv_position(double jd, int body, vv_position_result *out) {
    if (!out || !isfinite(jd) || body < 0 || body >= VV_BODY_COUNT) return VV_INVALID;
    const double tt = vv_terrestrial(jd);
    double longitude, latitude, distance;
    if (body == VV_MOON && !vv_channel_loaded(CH_prec_moon_x)) {
        longitude = vv_wrap(vv_curve(CH_moon, tt, 1e6));
        latitude = vv_curve(CH_moon_latitude, tt, 1e6);
        distance = vv_curve(CH_moon_distance, tt, 1e10);
    } else if (vv_apparent_geocentric(tt, body, &longitude, &latitude, &distance)) {
        return VV_INVALID;
    }
    if (!isfinite(longitude) || !isfinite(latitude) || !isfinite(distance) || distance <= 0)
        return VV_INVALID;
    *out = (vv_position_result){longitude, latitude, distance};
    return VV_OK;
}

VV_EXPORT int vv_lunar_nodes(double jd, double *mean_north, double *true_north) {
    if (!isfinite(jd) || !mean_north || !true_north) return VV_INVALID;
    const double tt = vv_terrestrial(jd);
    const double longitude = vv_true_node_at(tt);
    if (!isfinite(longitude)) return VV_INVALID;
    *mean_north = vv_wrap(tropical(tt, 7));
    *true_north = longitude;
    return VV_OK;
}

/* Ayanamsa values at J2000 (TT) for definitions that move with general
 * precession. Published constants of each school, expressed at J2000. */
static const double epoch_angles[] = {
    0, 23.857092, 23.760240, 22.410791, 24.740300,
    20.057541028, 28.359678628, 22.478803028, 22.762137028,
    20.895058864, 20.680424914, 20.895059751, 20.657427371,
    20.103388404, 23.005763304, 20.575846995, 23.842323260,
    23.863481231, 23.780364985, 23.856789016, 27.815752802,
    19.992959411, 20.247788122,
};

typedef struct { double ra, dec, pm_ra, pm_dec, sidereal; } anchor_star;

/* J2000 ICRS (SIMBAD/Hipparcos) and the star's defining sidereal longitude. */
static const anchor_star anchors[] = {
    {201.298247, -11.161322, -42.35, -30.67, 180.0},           /* Spica */
    {18.432833, 7.575361, 145.06, -55.69, 359.0 + 50.0 / 60},  /* zeta Psc */
    {131.171248, 18.154306, -17.67, -228.81, 106.0},          /* delta Cnc */
    {263.402167, -37.103824, -8.53, -30.80, 240.0},           /* lambda Sco */
    {266.404988, -28.936178, 0.0, 0.0, 240.0},                /* Galactic centre (Sgr A*) */
};

/* Later precessing definitions, as their J2000 values (Swiss Ephemeris
 * definitions), in enum order from VV_BABYL_KUGLER1. */
static const double more_epoch_angles[] = {
    23.533639863, 24.933639863, 25.783639863, 24.733639863,
    24.522527935, 24.615752774, 24.758923883,
    30.017793877, 25.000019094, 22.795609299,
};

/* Ayanamsa that is zero at the given TT epoch. */
static double from_epoch(double tt, double epoch) {
    return ayanamsa(tt, 0) - ayanamsa(epoch, 0);
}

/* Unit vector of an ICRS direction in the mean ecliptic of date. */
static void ecliptic_of_date(double tt, double ra, double dec, double v[3]) {
    double lambda, beta;
    const double a = ra * rad, d = dec * rad;
    vv_precess_icrs((tt - j2000) / 36525, cos(d) * cos(a), cos(d) * sin(a), sin(d),
                    &lambda, &beta);
    v[0] = cos(beta) * cos(lambda);
    v[1] = cos(beta) * sin(lambda);
    v[2] = sin(beta);
}

/* Ascending node of the galactic equator on the ecliptic of date. */
static double galactic_node(double tt, double pole_ra, double pole_dec) {
    double p[3];
    ecliptic_of_date(tt, pole_ra, pole_dec, p);
    return vv_wrap(atan2(p[0], -p[1]) / rad);
}

static double user_t0 = 2451545.0, user_value = 0;

VV_EXPORT int vv_set_user_ayanamsa(double t0, double value_at_t0) {
    if (!isfinite(t0) || !isfinite(value_at_t0)) return VV_INVALID;
    user_t0 = t0;
    user_value = value_at_t0;
    return VV_OK;
}

VV_EXPORT int vv_set_thread_user_ayanamsa(double t0, double value_at_t0) {
    if (isnan(t0) || isnan(value_at_t0)) {
        thread_user_set = 0;
        return VV_OK;
    }
    if (!isfinite(t0) || !isfinite(value_at_t0)) return VV_INVALID;
    thread_user_set = 1;
    thread_user_t0 = t0;
    thread_user_value = value_at_t0;
    return VV_OK;
}

void vv_user_ayanamsa_epoch(double *t0, double *value) {
    *t0 = thread_user_set ? thread_user_t0 : user_t0;
    *value = thread_user_set ? thread_user_value : user_value;
}

static int ayanamsa_at(double jd, double tt, int mode, double *degrees) {
    if (mode == VV_USER_AYANAMSA) {
        double t0, value;
        vv_user_ayanamsa_epoch(&t0, &value);
        *degrees = vv_wrap(value + ayanamsa(tt, 0) - ayanamsa(t0, 0));
        /* A t0 far outside the precession model's range gives no angle. */
        return isfinite(*degrees) ? VV_OK : VV_INVALID;
    }
    if (mode == VV_TROPICAL) {
        *degrees = 0;
        return VV_OK;
    }
    if (mode < VV_GALACTIC_CENTER_0SAG) {
        *degrees = ayanamsa(tt, epoch_angles[mode]);
        return isfinite(*degrees) ? VV_OK : VV_INVALID;
    }
    if (mode >= VV_BABYL_KUGLER1 && mode <= VV_VALENS_MOON) {
        *degrees = ayanamsa(tt, more_epoch_angles[mode - VV_BABYL_KUGLER1]);
        return isfinite(*degrees) ? VV_OK : VV_INVALID;
    }
    if (mode >= VV_EPOCH_J2000 && mode <= VV_EPOCH_B1950) {
        static const double epochs[] = {2451545.0, 2415020.0, 2433282.4235};
        *degrees = vv_wrap(from_epoch(tt, epochs[mode - VV_EPOCH_J2000]));
        return isfinite(*degrees) ? VV_OK : VV_INVALID;
    }
    if (mode >= VV_GALEQU_IAU1958 && mode <= VV_GALEQU_MULA) {
        /* IAU 1958 north galactic pole in J2000 coordinates, and the pole
         * that reproduces Swiss Ephemeris's "true" galactic equator. */
        const int iau = mode == VV_GALEQU_IAU1958;
        const double node = galactic_node(tt, iau ? 192.85948 : 192.90345166,
                                          iau ? 27.12825 : 27.1039481);
        if (!isfinite(node)) return VV_INVALID;
        *degrees = vv_wrap(node - (mode == VV_GALEQU_MULA ? 246 + 40.0 / 60 : 240));
        return VV_OK;
    }
    if (mode == VV_GALCENT_MULA_WILHELM) {
        /* The galactic centre's hour circle meets the ecliptic at 6°40'
         * Sagittarius. */
        vv_position_result where;
        const anchor_star *centre = &anchors[4];
        if (vv_star_position(jd, centre->ra, centre->dec, 0, 0, &where)) return VV_INVALID;
        const double eps = vv_obliquity(tt);
        const double l = where.longitude * rad, b = where.latitude * rad;
        const double x = cos(b) * cos(l);
        const double y = cos(b) * sin(l) * cos(eps) - sin(b) * sin(eps);
        const double alpha = atan2(y, x);
        const double foot = atan2(sin(alpha), cos(alpha) * cos(eps)) / rad;
        *degrees = vv_wrap(foot - (246 + 40.0 / 60));
        return VV_OK;
    }
    const anchor_star *star;
    double sidereal_longitude;
    switch (mode) {
    case VV_GALACTIC_CENTER_0SAG: star = &anchors[4]; sidereal_longitude = 240; break;
    case VV_GALCENT_RGILBRAND:
        star = &anchors[4]; sidereal_longitude = 240 + 4.376941017; break;
    case VV_GALCENT_COCHRANE: star = &anchors[4]; sidereal_longitude = 270; break;
    case VV_TRUE_SHEORAN:
        star = &anchors[2]; sidereal_longitude = 106 - 2.507357783; break;
    default:
        star = &anchors[mode - VV_TRUE_CITRA];
        sidereal_longitude = star->sidereal;
    }
    vv_position_result where;
    if (vv_star_position(jd, star->ra, star->dec, star->pm_ra, star->pm_dec, &where))
        return VV_INVALID;
    *degrees = vv_wrap(where.longitude - sidereal_longitude);
    return VV_OK;
}

VV_EXPORT int vv_get_ayanamsa(double jd, int mode, double *degrees) {
    if (!degrees || !isfinite(jd) || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT)
        return VV_INVALID;
    return ayanamsa_at(jd, vv_terrestrial(jd), mode, degrees);
}

static int chart_fields(double jd, double lat, double lon, int mode, int true_node,
                        int search, int flags, double out[17]);

VV_EXPORT int vv_chart_ex(double jd, double lat, double lon, int mode, int true_node,
                          double out[17]) {
    if (true_node != 0 && true_node != 1) return VV_INVALID;
    return chart_fields(jd, lat, lon, mode, true_node, 0, 0, out);
}

/* Only populate slots consumed by the active muhurta filters. */
int vv_search_chart(double jd, double lat, double lon, int mode, int flags, double out[17]) {
    return chart_fields(jd, lat, lon, mode, 0, 1, flags, out);
}

static int chart_fields(double jd, double lat, double lon, int mode, int true_node, int search, int flags,
                          double out[17]) {
    if (!out || !valid(jd, lat, lon) || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT)
        return VV_INVALID;
    const double tt = vv_terrestrial(jd);
    double ayan;
    if (ayanamsa_at(jd, tt, mode, &ayan)) return VV_INVALID;
    const true_frame f = frame_at(jd, lon);
    if (!isfinite(f.theta) || !isfinite(f.eps)) return VV_INVALID;
    out[0] = vv_wrap(ascendant(f.theta, lat * rad, f.eps) - f.dpsi - ayan);
    /* The ayanamsa changes by under 0.0001° a day; the speed uses tropical
     * differences, so it stays the apparent motion against the stars. */
    for (int i = 0; i < 8; ++i) {
        double now, before, after;
        if (search && i != VV_SUN && i != VV_MOON &&
            !((flags & VV_AVOID_ASTA) && (i == VV_VENUS || i == VV_JUPITER)) &&
            !((flags & VV_LAGNA_SHUDDHI) && (i == VV_MARS || i == VV_SATURN || i == 7)))
            continue;
        if (search && i != VV_VENUS) {
            now = tropical(tt, i);
            if (!isfinite(now)) return VV_INVALID;
            out[1 + 2 * i] = vv_wrap(now - ayan);
            continue;
        }
        if (i == 7 && true_node) {
            now = vv_true_node_at(tt);
            before = vv_true_node_at(tt - 0.005);
            after = vv_true_node_at(tt + 0.005);
        } else {
            now = tropical(tt, i);
            before = tropical(tt - 0.005, i);
            after = tropical(tt + 0.005, i);
        }
        if (!isfinite(now) || !isfinite(before) || !isfinite(after)) return VV_INVALID;
        out[1 + 2 * i] = vv_wrap(now - ayan);
        out[2 + 2 * i] = vv_signed_angle(after - before) / 0.01;
    }
    return VV_OK;
}

/* Intersect a house plane with the ecliptic. The plane runs through
 * north/south horizon points and the appropriate division point. */
static double quadrant_cusp(double theta, double lat, double eps, int system, int house) {
    const double a = -house * 30 * rad;
    const double nx = -sin(lat) * cos(theta), ny = -sin(lat) * sin(theta), nz = cos(lat);
    const double mx = cos(theta) * (system == VV_CAMPANUS ? cos(lat) : 1);
    const double my = sin(theta) * (system == VV_CAMPANUS ? cos(lat) : 1);
    const double mz = system == VV_CAMPANUS ? sin(lat) : 0;
    const double x = -sin(theta) * cos(a) + mx * sin(a);
    const double y = cos(theta) * cos(a) + my * sin(a);
    const double z = mz * sin(a);
    const double plane_x = ny * z - nz * y;
    const double plane_y = nz * x - nx * z;
    const double plane_z = nx * y - ny * x;
    const double lambda = atan2(plane_x, -(plane_y * cos(eps) + plane_z * sin(eps)));
    const double projection = x * cos(lambda) + (y * cos(eps) + z * sin(eps)) * sin(lambda);
    return vv_wrap(lambda / rad + (projection < 0 ? 180 : 0));
}

VV_EXPORT int vv_houses(double jd, double lat, double lon, int system, int mode, double out[12]) {
    if (!out || !valid(jd, lat, lon) || system < VV_WHOLE_SIGN || system >= VV_HOUSE_SYSTEM_COUNT)
        return VV_INVALID;
    double offset;
    if (vv_get_ayanamsa(jd, mode, &offset)) return VV_INVALID;
    const true_frame f = frame_at(jd, lon);
    const double eps = f.eps, theta = f.theta, latitude = lat * rad;
    if (!isfinite(theta) || !isfinite(eps)) return VV_INVALID;
    offset += f.dpsi;
    const double asc = ascendant(theta, latitude, eps);
    if (system == VV_WHOLE_SIGN || system == VV_EQUAL) {
        double origin = vv_wrap(asc - offset);
        if (system == VV_WHOLE_SIGN) origin = 30 * floor(origin / 30);
        for (int i = 0; i < 12; ++i) out[i] = vv_wrap(origin + 30 * i);
        return VV_OK;
    }
    if (system == VV_PLACIDUS) {
        /* The cusps alone (vv_kp adds eight planets, which houses never use). */
        if (fabs(latitude) + eps >= 90 * rad) return VV_UNDEFINED_HOUSES;
        double cusps[12];
        placidus_cusps(theta, latitude, eps, cusps);
        for (int i = 0; i < 12; ++i) out[i] = vv_wrap(cusps[i] - offset);
        return VV_OK;
    }
    const double mc = vv_wrap(atan2(sin(theta), cos(theta) * cos(eps)) / rad);
    /* Right ascension measured on the equator, projected to the ecliptic
     * through the celestial poles (Meridian) or ecliptic poles (Morinus). */
    if (system == VV_MERIDIAN || system == VV_MORINUS) {
        for (int i = 0; i < 12; ++i) {
            const double a = theta + (i + 3) * 30 * rad;
            const double l = system == VV_MERIDIAN
                ? atan2(sin(a), cos(a) * cos(eps))
                : atan2(sin(a) * cos(eps), cos(a));
            out[i] = vv_wrap(l / rad - offset);
        }
        return VV_OK;
    }
    if (system >= VV_VEHLOW)
        return vv_more_houses(jd, system, theta, latitude, eps, asc, mc, offset, out);
    if (fabs(latitude) + eps >= 90 * rad) return VV_UNDEFINED_HOUSES;
    if (system == VV_TOPOCENTRIC || system == VV_KOCH) {
        /* Cusps 11, 12, 2 and 3 are ascendants for shifted RAMC values.
         * Topocentric (Polich-Page) shifts by 30° steps on poles whose
         * latitude tangent is one or two thirds of the observer's. Koch
         * adds thirds of the MC degree's ascensional difference. */
        const double one = atan(tan(latitude) / 3), two = atan(2 * tan(latitude) / 3);
        double ad3 = 0;
        if (system == VV_KOCH) {
            const double decl = asin(sin(mc * rad) * sin(eps));
            ad3 = asin(fmax(-1, fmin(1, tan(latitude) * tan(decl)))) / 3;
        }
        const int koch = system == VV_KOCH;
        const double c11 = ascendant(theta - 60 * rad - 2 * ad3, koch ? latitude : one, eps);
        const double c12 = ascendant(theta - 30 * rad - ad3, koch ? latitude : two, eps);
        const double c2 = ascendant(theta + 30 * rad + ad3, koch ? latitude : two, eps);
        const double c3 = ascendant(theta + 60 * rad + 2 * ad3, koch ? latitude : one, eps);
        const double first[] = {asc, c2, c3, vv_wrap(mc + 180), vv_wrap(c11 + 180), vv_wrap(c12 + 180)};
        for (int i = 0; i < 6; ++i) {
            out[i] = vv_wrap(first[i] - offset);
            out[i + 6] = vv_wrap(out[i] + 180);
        }
        return VV_OK;
    }
    if (system == VV_ALCABITIUS) {
        /* Trisect the Ascendant degree's diurnal and nocturnal semi-arcs
         * in right ascension, then project through the celestial poles. */
        const double decl = asin(sin(asc * rad) * sin(eps));
        const double day = acos(fmax(-1, fmin(1, -tan(latitude) * tan(decl))));
        const double night = 180 * rad - day;
        const double ra[] = {0, day / 3, 2 * day / 3, 180 * rad, 180 * rad - 2 * night / 3, 180 * rad - night / 3};
        for (int i = 0; i < 6; ++i) {
            const double a = theta + ra[i];
            out[(i + 9) % 12] = vv_wrap(atan2(sin(a), cos(a) * cos(eps)) / rad - offset);
            out[(i + 3) % 12] = vv_wrap(out[(i + 9) % 12] + 180);
        }
        out[0] = vv_wrap(asc - offset);
        out[6] = vv_wrap(out[0] + 180);
        return VV_OK;
    }
    if (system == VV_PORPHYRY || system == VV_SRIPATI) {
        const double angular[] = {asc, vv_wrap(mc + 180), vv_wrap(asc + 180), mc, asc};
        for (int i = 0; i < 12; ++i) {
            const int quadrant = i / 3;
            const double span = vv_wrap(angular[quadrant + 1] - angular[quadrant]);
            out[i] = vv_wrap(angular[quadrant] + (i % 3) * span / 3 - offset);
        }
        if (system == VV_SRIPATI) {
            double madhya[12];
            memcpy(madhya, out, sizeof(madhya));
            for (int i = 0; i < 12; ++i) {
                const double previous = madhya[(i + 11) % 12];
                out[i] = vv_wrap(previous + vv_wrap(madhya[i] - previous) / 2);
            }
        }
        return VV_OK;
    }
    for (int i = 0; i < 12; ++i)
        out[i] = vv_wrap(quadrant_cusp(theta, latitude, eps, system, i) - offset);
    return VV_OK;
}
