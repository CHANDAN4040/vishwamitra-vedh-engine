/* Earth orientation by the IAU 2006/2000A conventions, CIO based: the
 * IAU 2000A nutation with the IAU 2006 adjustments, the Fukushima-
 * Williams precession angles with frame bias, the CIP coordinates X, Y
 * and the CIO locator s, the Earth rotation angle, Greenwich apparent
 * sidereal time, and polar motion with the TIO locator s'. The methods
 * and series follow ERFA (BSD 3-clause; see THIRD-PARTY.md), itself
 * derived from IAU SOFA; tests/check_earth.py compares every function
 * with pyerfa. These are separate from the 2000B nutation and the
 * equinox-based sidereal time used for charts, which they do not change. */
#include "internal.h"
#include "iau2000a_series.h"

#include <math.h>

#define TURNAS 1296000.0
#define AS2R (VV_RAD / 3600)
#define TWO_PI (360 * VV_RAD)

/* Julian centuries of TT from J2000 on a two-part day. */
static double centuries(double j1, double j2) {
    return ((j1 - VV_J2000) + j2) / 36525;
}

/* Fundamental arguments (IERS Conventions 2003), radians. */
static double fa_l(double t) {
    return fmod(485868.249036 + t * (1717915923.2178 + t * (31.8792 + t * (0.051635 +
                t * -0.00024470))), TURNAS) * AS2R;
}
static double fa_lp(double t) {
    return fmod(1287104.793048 + t * (129596581.0481 + t * (-0.5532 + t * (0.000136 +
                t * -0.00001149))), TURNAS) * AS2R;
}
static double fa_f(double t) {
    return fmod(335779.526232 + t * (1739527262.8478 + t * (-12.7512 + t * (-0.001037 +
                t * 0.00000417))), TURNAS) * AS2R;
}
static double fa_d(double t) {
    return fmod(1072260.703692 + t * (1602961601.2090 + t * (-6.3706 + t * (0.006593 +
                t * -0.00003169))), TURNAS) * AS2R;
}
static double fa_om(double t) {
    return fmod(450160.398036 + t * (-6962890.5431 + t * (7.4722 + t * (0.007702 +
                t * -0.00005939))), TURNAS) * AS2R;
}
static double fa_pa(double t) { return (0.024381750 + 0.00000538691 * t) * t; }
static double fa_planet(double a, double b, double t) { return fmod(a + b * t, TWO_PI); }

/* IAU 2000A nutation (radians), luni-solar and planetary, as MHB2000. */
static void nutation_2000a(double t, double *dpsi, double *deps) {
    const double ls[5] = {
        fa_l(t),
        fmod(1287104.79305 + t * (129596581.0481 + t * (-0.5532 + t * (0.000136 +
             t * -0.00001149))), TURNAS) * AS2R,
        fa_f(t),
        fmod(1072260.70369 + t * (1602961601.2090 + t * (-6.3706 + t * (0.006593 +
             t * -0.00003169))), TURNAS) * AS2R,
        fa_om(t)};
    double dp = 0, de = 0;
    for (int i = 677; i >= 0; --i) {
        double arg = 0;
        for (int k = 0; k < 5; ++k) arg += nut_ls_args[i][k] * ls[k];
        arg = fmod(arg, TWO_PI);
        const double s = sin(arg), c = cos(arg), *q = nut_ls_coef[i];
        dp += (q[0] + q[1] * t) * s + q[2] * c;
        de += (q[3] + q[4] * t) * c + q[5] * s;
    }
    const double u2r = AS2R / 1e7;
    double psi = dp * u2r, eps = de * u2r;
    /* Planetary terms, with MHB2000's own Delaunay arguments. */
    const double pl[13] = {
        fmod(2.35555598 + 8328.6914269554 * t, TWO_PI),
        fmod(1.627905234 + 8433.466158131 * t, TWO_PI),
        fmod(5.198466741 + 7771.3771468121 * t, TWO_PI),
        fmod(2.18243920 - 33.757045 * t, TWO_PI),
        fa_planet(4.402608842, 2608.7903141574, t), fa_planet(3.176146697, 1021.3285546211, t),
        fa_planet(1.753470314, 628.3075849991, t), fa_planet(6.203480913, 334.0612426700, t),
        fa_planet(0.599546497, 52.9690962641, t), fa_planet(0.874016757, 21.3299104960, t),
        fa_planet(5.481293872, 7.4781598567, t), fmod(5.321159000 + 3.8127774000 * t, TWO_PI),
        fa_pa(t)};
    dp = de = 0;
    for (int i = 686; i >= 0; --i) {
        double arg = 0;
        for (int k = 0; k < 13; ++k) arg += nut_pl_args[i][k] * pl[k];
        arg = fmod(arg, TWO_PI);
        const double s = sin(arg), c = cos(arg);
        const int *q = nut_pl_coef[i];
        dp += q[0] * s + q[1] * c;
        de += q[2] * s + q[3] * c;
    }
    *dpsi = psi + dp * u2r;
    *deps = eps + de * u2r;
}

/* IAU 2000A nutation with the IAU 2006 precession adjustments (radians). */
static void nutation_2006a(double t, double *dpsi, double *deps) {
    double dp, de;
    nutation_2000a(t, &dp, &de);
    const double fj2 = -2.7774e-6 * t;
    *dpsi = dp + dp * (0.4697e-6 + fj2);
    *deps = de + de * fj2;
}

/* IAU 2006/2000A nutation in degrees at a TT Julian day, the last two
 * moments kept per thread (for VV_FLG_IAU2000A). */
void vv_nutation_2006a_deg(double tt, double *dpsi, double *deps) {
    static VV_THREAD_LOCAL struct { double tt[2], psi[2], eps[2]; int next; } c = {
        {NAN, NAN}, {0, 0}, {0, 0}, 0};
    for (int i = 0; i < 2; ++i)
        if (c.tt[i] == tt) {
            *dpsi = c.psi[i];
            *deps = c.eps[i];
            return;
        }
    double dp, de;
    nutation_2006a((tt - 2451545.0) / 36525, &dp, &de);
    *dpsi = dp / VV_RAD;
    *deps = de / VV_RAD;
    c.tt[c.next] = tt;
    c.psi[c.next] = *dpsi;
    c.eps[c.next] = *deps;
    c.next ^= 1;
}

static void identity(double r[3][3]) {
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r[i][j] = i == j;
}

/* Rotations of the reference frame about x, y and z, applied on the left. */
static void rot_x(double a, double r[3][3]) {
    const double s = sin(a), c = cos(a);
    for (int j = 0; j < 3; ++j) {
        const double r1 = c * r[1][j] + s * r[2][j], r2 = -s * r[1][j] + c * r[2][j];
        r[1][j] = r1;
        r[2][j] = r2;
    }
}
static void rot_y(double a, double r[3][3]) {
    const double s = sin(a), c = cos(a);
    for (int j = 0; j < 3; ++j) {
        const double r0 = c * r[0][j] - s * r[2][j], r2 = s * r[0][j] + c * r[2][j];
        r[0][j] = r0;
        r[2][j] = r2;
    }
}
static void rot_z(double a, double r[3][3]) {
    const double s = sin(a), c = cos(a);
    for (int j = 0; j < 3; ++j) {
        const double r0 = c * r[0][j] + s * r[1][j], r1 = -s * r[0][j] + c * r[1][j];
        r[0][j] = r0;
        r[1][j] = r1;
    }
}

/* GCRS to true equator and equinox of date: bias, IAU 2006 precession
 * (Fukushima-Williams angles) and IAU 2006/2000A nutation. */
static void bias_precession_nutation(double t, double r[3][3]) {
    const double gamb = (-0.052928 + (10.556378 + (0.4932044 + (-0.00031238 +
                        (-0.000002788 + 0.0000000260 * t) * t) * t) * t) * t) * AS2R;
    const double phib = (84381.412819 + (-46.811016 + (0.0511268 + (0.00053289 +
                        (-0.000000440 - 0.0000000176 * t) * t) * t) * t) * t) * AS2R;
    const double psib = (-0.041775 + (5038.481484 + (1.5584175 + (-0.00018522 +
                        (-0.000026452 - 0.0000000148 * t) * t) * t) * t) * t) * AS2R;
    const double epsa = (84381.406 + (-46.836769 + (-0.0001831 + (0.00200340 +
                        (-0.000000576 - 0.0000000434 * t) * t) * t) * t) * t) * AS2R;
    double dp, de;
    nutation_2006a(t, &dp, &de);
    identity(r);
    rot_z(gamb, r);
    rot_x(phib, r);
    rot_z(-(psib + dp), r);
    rot_x(-(epsa + de), r);
}

/* CIO locator s (radians) given the CIP X and Y. */
static double cio_locator(double t, double x, double y) {
    const double fa[8] = {fa_l(t), fa_lp(t), fa_f(t), fa_d(t), fa_om(t),
                          fa_planet(3.176146697, 1021.3285546211, t),
                          fa_planet(1.753470314, 628.3075849991, t), fa_pa(t)};
    const int counts[5] = {S06_T0, S06_T1, S06_T2, S06_T3, S06_T4};
    double w[6];
    for (int k = 0; k < 6; ++k) w[k] = s06_polynomial[k];
    int first = 0;
    for (int g = 0; g < 5; ++g) {
        for (int i = first + counts[g] - 1; i >= first; --i) {
            double a = 0;
            for (int k = 0; k < 8; ++k) a += s06_args[i][k] * fa[k];
            w[g] += s06_coef[i][0] * sin(a) + s06_coef[i][1] * cos(a);
        }
        first += counts[g];
    }
    return (w[0] + (w[1] + (w[2] + (w[3] + (w[4] + w[5] * t) * t) * t) * t) * t) * AS2R -
           x * y / 2;
}

/* Earth rotation angle (radians, 0 to 2 pi) at a two-part UT1 day. */
static double rotation_angle(double u1, double u2) {
    const double d1 = u1 < u2 ? u1 : u2, d2 = u1 < u2 ? u2 : u1;
    const double t = d1 + (d2 - VV_J2000);
    const double f = fmod(d1, 1.0) + fmod(d2, 1.0);
    const double theta = fmod(TWO_PI * (f + 0.7790572732640 + 0.00273781191135448 * t), TWO_PI);
    return theta < 0 ? theta + TWO_PI : theta;
}

/* Celestial to intermediate matrix from X, Y and s. */
static void celestial_to_intermediate(double x, double y, double s, double r[3][3]) {
    const double r2 = x * x + y * y;
    const double e = r2 > 0 ? atan2(y, x) : 0, d = atan(sqrt(r2 / (1 - r2)));
    identity(r);
    rot_z(e, r);
    rot_y(d, r);
    rot_z(-(e + s), r);
}

static int finite_all(const double *v, int n) {
    for (int i = 0; i < n; ++i)
        if (!isfinite(v[i])) return 0;
    return 1;
}

VV_EXPORT int vv_nutation_iau2006a(double jd1, double jd2, double *dpsi, double *deps) {
    if (!dpsi || !deps || !isfinite(jd1) || !isfinite(jd2)) return VV_INVALID;
    double dp, de;
    nutation_2006a(centuries(jd1, jd2), &dp, &de);
    *dpsi = dp / VV_RAD;
    *deps = de / VV_RAD;
    return VV_OK;
}

VV_EXPORT int vv_cip(double jd1, double jd2, double out[3]) {
    if (!out || !isfinite(jd1) || !isfinite(jd2)) return VV_INVALID;
    const double t = centuries(jd1, jd2);
    double r[3][3];
    bias_precession_nutation(t, r);
    out[0] = r[2][0] / AS2R;
    out[1] = r[2][1] / AS2R;
    out[2] = cio_locator(t, r[2][0], r[2][1]) / AS2R;
    return VV_OK;
}

VV_EXPORT int vv_earth_rotation_angle(double ut1_1, double ut1_2, double *degrees) {
    if (!degrees || !isfinite(ut1_1) || !isfinite(ut1_2)) return VV_INVALID;
    *degrees = rotation_angle(ut1_1, ut1_2) / VV_RAD;
    return VV_OK;
}

VV_EXPORT int vv_gast_iau2006a(double ut1_1, double ut1_2, double tt1, double tt2,
                               double *degrees) {
    if (!degrees || !isfinite(ut1_1) || !isfinite(ut1_2) || !isfinite(tt1) || !isfinite(tt2))
        return VV_INVALID;
    const double t = centuries(tt1, tt2);
    double r[3][3];
    bias_precession_nutation(t, r);
    const double s = cio_locator(t, r[2][0], r[2][1]);
    /* Equation of the origins: the CIO-to-equinox angle along the CIP equator. */
    const double x = r[2][0], ax = x / (1 + r[2][2]);
    const double xs = 1 - ax * x, ys = -ax * r[2][1], zs = -x;
    const double p = r[0][0] * xs + r[0][1] * ys + r[0][2] * zs;
    const double q = r[1][0] * xs + r[1][1] * ys + r[1][2] * zs;
    const double eo = p != 0 || q != 0 ? s - atan2(q, p) : s;
    double g = fmod(rotation_angle(ut1_1, ut1_2) - eo, TWO_PI);
    if (g < 0) g += TWO_PI;
    *degrees = g / VV_RAD;
    return VV_OK;
}

VV_EXPORT int vv_celestial_to_terrestrial(double tt1, double tt2, double ut1_1, double ut1_2,
                                          double xp, double yp, double dx, double dy,
                                          double out[9]) {
    const double in[8] = {tt1, tt2, ut1_1, ut1_2, xp, yp, dx, dy};
    if (!out || !finite_all(in, 8)) return VV_INVALID;
    const double t = centuries(tt1, tt2);
    double npb[3][3], c2i[3][3], pom[3][3], m[3][3];
    bias_precession_nutation(t, npb);
    const double x = npb[2][0], y = npb[2][1], s = cio_locator(t, x, y);
    /* Observed celestial pole offsets are added to the modelled X and Y. */
    celestial_to_intermediate(x + dx * AS2R, y + dy * AS2R, s, c2i);
    /* Earth rotation, then polar motion with the TIO locator s'. */
    rot_z(rotation_angle(ut1_1, ut1_2), c2i);
    identity(pom);
    rot_z(-47e-6 * t * AS2R, pom);
    rot_y(-xp * AS2R, pom);
    rot_x(-yp * AS2R, pom);
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            m[i][j] = pom[i][0] * c2i[0][j] + pom[i][1] * c2i[1][j] + pom[i][2] * c2i[2][j];
    for (int i = 0; i < 9; ++i) out[i] = m[i / 3][i % 3];
    return VV_OK;
}

VV_EXPORT int vv_celestial_to_terrestrial_utc(double utc1, double utc2, double out[9],
                                              int *flags) {
    if (!out || !isfinite(utc1) || !isfinite(utc2)) return VV_INVALID;
    double tt[2], ut1[2], eop[6] = {0, 0, 0, 0, 0, 0};
    int f1 = 0, f2 = 0;
    if (vv_time_convert(utc1, utc2, VV_SCALE_UTC, VV_SCALE_TT, tt, &f1) ||
        vv_time_convert(utc1, utc2, VV_SCALE_UTC, VV_SCALE_UT1, ut1, &f2))
        return VV_INVALID;
    int f = f1 | f2;
    if (vv_eop_full(utc1 + utc2, eop) != VV_OK) {
        eop[0] = eop[1] = eop[4] = eop[5] = 0;
        f |= VV_TIME_POLE_MODEL;
    }
    /* A table without celestial pole offsets gives NaN there: use none. */
    if (!isfinite(eop[4]) || !isfinite(eop[5])) {
        eop[4] = eop[5] = 0;
        f |= VV_TIME_POLE_MODEL;
    }
    if (flags) *flags = f;
    return vv_celestial_to_terrestrial(tt[0], tt[1], ut1[0], ut1[1], eop[0], eop[1], eop[4],
                                       eop[5], out);
}
