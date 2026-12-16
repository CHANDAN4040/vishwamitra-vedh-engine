/* Astronomy Engine-style extras: lunar libration, rotation axes, galactic
 * coordinates, constellations, the Galilean moons by the L1.2 theory,
 * standard atmosphere and gravity, and event searches (greatest
 * elongation, perihelion and aphelion, lunar nodes, peak magnitude, hour
 * angle and altitude). */
#include "internal.h"

#include <math.h>
#include <stddef.h>

#include "astronomy_tables.h"

static const double eps_j2000 = 84381.406 / 3600 * VV_RAD;

/* Unit or scaled vector from the mean ecliptic of date into the J2000 mean
 * equator (EQJ). */
static void date_ecliptic_to_eqj(double tt, double lon, double lat, double r, double v[3]) {
    double m[3][3];
    vv_precession_matrix((tt - VV_J2000) / 36525, m);
    const double l = lon * VV_RAD, b = lat * VV_RAD;
    const double d[3] = {r * cos(b) * cos(l), r * cos(b) * sin(l), r * sin(b)};
    double e[3];
    for (int i = 0; i < 3; ++i) e[i] = m[0][i] * d[0] + m[1][i] * d[1] + m[2][i] * d[2];
    v[0] = e[0];
    v[1] = e[1] * cos(eps_j2000) - e[2] * sin(eps_j2000);
    v[2] = e[1] * sin(eps_j2000) + e[2] * cos(eps_j2000);
}

VV_EXPORT int vv_equatorial_j2000(double jd, int body, double out[3]) {
    vv_position_result p;
    if (!out || vv_position(jd, body, &p)) return VV_INVALID;
    double v[3];
    date_ecliptic_to_eqj(vv_terrestrial(jd), p.longitude, p.latitude, 1, v);
    out[0] = vv_wrap(atan2(v[1], v[0]) / VV_RAD);
    out[1] = asin(fmax(-1, fmin(1, v[2]))) / VV_RAD;
    out[2] = p.distance_au;
    return VV_OK;
}

/* --- Galactic coordinates and constellations ------------------------- */

VV_EXPORT int vv_galactic(double ra, double dec, double out[2]) {
    /* IAU galactic frame from the J2000 mean equator (Astronomy Engine's
     * Rotation_EQJ_GAL, applied as its transpose convention). */
    static const double rot[3][3] = {
        {-0.0548624779711344, +0.4941095946388765, -0.8676668813529025},
        {-0.8734572784246782, -0.4447938112296831, -0.1980677870294097},
        {-0.4838000529948520, +0.7470034631630423, +0.4559861124470794}};
    if (!out || !isfinite(ra) || !isfinite(dec) || fabs(dec) > 90) return VV_INVALID;
    const double a = ra * VV_RAD, d = dec * VV_RAD;
    const double v[3] = {cos(d) * cos(a), cos(d) * sin(a), sin(d)};
    double g[3];
    for (int j = 0; j < 3; ++j) g[j] = rot[0][j] * v[0] + rot[1][j] * v[1] + rot[2][j] * v[2];
    out[0] = vv_wrap(atan2(g[1], g[0]) / VV_RAD);
    out[1] = asin(fmax(-1, fmin(1, g[2]))) / VV_RAD;
    return VV_OK;
}

/* J2000 mean equator to the mean equator of another TT epoch. */
static void precess_equator(double tt, const double in[3], double out[3]) {
    double m[3][3];
    vv_precession_matrix((tt - VV_J2000) / 36525, m);
    const double e[3] = {in[0], in[1] * cos(eps_j2000) + in[2] * sin(eps_j2000),
                         -in[1] * sin(eps_j2000) + in[2] * cos(eps_j2000)};
    double d[3];
    for (int i = 0; i < 3; ++i) d[i] = m[i][0] * e[0] + m[i][1] * e[1] + m[i][2] * e[2];
    const double eps = vv_obliquity(tt);
    out[0] = d[0];
    out[1] = d[1] * cos(eps) - d[2] * sin(eps);
    out[2] = d[1] * sin(eps) + d[2] * cos(eps);
}

VV_EXPORT int vv_constellation(double ra, double dec, int *index) {
    if (!index || !isfinite(ra) || !isfinite(dec) || fabs(dec) > 90) return VV_INVALID;
    const double a = ra * VV_RAD, d = dec * VV_RAD;
    const double v[3] = {cos(d) * cos(a), cos(d) * sin(a), sin(d)};
    double b[3];
    precess_equator(2405889.258550475, v, b);              /* B1875.0 */
    const double ra1875 = vv_wrap(atan2(b[1], b[0]) / VV_RAD) / 15;
    const double dec1875 = asin(fmax(-1, fmin(1, b[2]))) / VV_RAD;
    const double x_dec = 24 * dec1875, x_ra = 360 * ra1875;
    for (size_t i = 0; i < sizeof(constellation_bounds) / sizeof(constellation_bounds[0]); ++i) {
        const double *row = constellation_bounds[i];
        if (row[3] <= x_dec && row[1] <= x_ra && x_ra < row[2]) {
            *index = (int)row[0];
            return VV_OK;
        }
    }
    return VV_INVALID;
}

VV_EXPORT const char *vv_constellation_symbol(int index) {
    const int count = (int)(sizeof(constellation_names) / sizeof(constellation_names[0]));
    return index >= 0 && index < count ? constellation_names[index][0] : NULL;
}

VV_EXPORT const char *vv_constellation_name(int index) {
    const int count = (int)(sizeof(constellation_names) / sizeof(constellation_names[0]));
    return index >= 0 && index < count ? constellation_names[index][1] : NULL;
}

/* --- Galilean moons, L1.2 theory ------------------------------------- */

static double series_sum(const double (*terms)[3], int count, double t, int use_sin) {
    double sum = 0;
    for (int i = 0; i < count; ++i) {
        const double arg = terms[i][1] + t * terms[i][2];
        sum += terms[i][0] * (use_sin ? sin(arg) : cos(arg));
    }
    return sum;
}

/* Jupiter-centred J2000 equatorial vector (AU) of a Galilean moon. */
int vv_jovian_moon_l12(double tt, int moon, double out[3]) {
    const jupiter_moon_model *m = &jupiter_moon_models[moon];
    const double t = tt - VV_J2000 + 18262.5;    /* days from 1950-01-01 12h TT */
    const double a = series_sum(m->a, m->na, t, 0);
    double al = m->al0 + t * m->al1 + series_sum(m->l, m->nl, t, 1);
    al = fmod(al, 2 * VV_PI);
    if (al < 0) al += 2 * VV_PI;
    const double k = series_sum(m->z, m->nz, t, 0), h = series_sum(m->z, m->nz, t, 1);
    const double q = series_sum(m->zeta, m->nzeta, t, 0), p = series_sum(m->zeta, m->nzeta, t, 1);
    double ee = al + k * sin(al) - h * cos(al);
    for (int i = 0; i < 50; ++i) {
        const double ce = cos(ee), se = sin(ee);
        const double de = (al - ee + k * se - h * ce) / (1 - k * ce - h * se);
        ee += de;
        if (fabs(de) < 1e-12) break;
    }
    const double ce = cos(ee), se = sin(ee);
    const double dle = h * ce - k * se;
    const double psi = 1 / (1 + sqrt(1 - k * k - h * h));
    const double x1 = a * (ce - k - psi * h * dle);
    const double y1 = a * (se - h + psi * k * dle);
    const double f2 = 2 * sqrt(1 - q * q - p * p);
    const double v[3] = {x1 * (1 - 2 * p * p) + y1 * 2 * p * q,
                         x1 * 2 * p * q + y1 * (1 - 2 * q * q),
                         (q * y1 - x1 * p) * f2};
    for (int j = 0; j < 3; ++j)
        out[j] = jupiter_to_eqj[0][j] * v[0] + jupiter_to_eqj[1][j] * v[1] +
                 jupiter_to_eqj[2][j] * v[2];
    return VV_OK;
}

/* --- Libration and rotation axes ------------------------------------- */

VV_EXPORT int vv_libration(double jd, double out[6]) {
    if (!out || !isfinite(jd)) return VV_INVALID;
    vv_position_result moon;
    if (vv_position(jd, VV_MOON, &moon)) return VV_INVALID;
    const double t = (vv_terrestrial(jd) - VV_J2000) / 36525;
    const double t2 = t * t, t3 = t2 * t, t4 = t2 * t2;
    const double radius = 1737.4;
    const double dist = moon.distance_au * VV_AU_KM;
    const double inc = 1.543 * VV_RAD;
    const double f = vv_wrap(93.2720950 + 483202.0175233 * t - 0.0036539 * t2 - t3 / 3526000 + t4 / 863310000) * VV_RAD;
    const double omega = vv_wrap(125.0445479 - 1934.1362891 * t + 0.0020754 * t2 + t3 / 467441 - t4 / 60616000) * VV_RAD;
    const double m = vv_wrap(357.5291092 + 35999.0502909 * t - 0.0001536 * t2 + t3 / 24490000) * VV_RAD;
    const double md = vv_wrap(134.9633964 + 477198.8675055 * t + 0.0087414 * t2 + t3 / 69699 - t4 / 14712000) * VV_RAD;
    const double d = vv_wrap(297.8501921 + 445267.1114034 * t - 0.0018819 * t2 + t3 / 545868 - t4 / 113065000) * VV_RAD;
    const double e = 1 - 0.002516 * t - 0.0000074 * t2;
    const double mlon = moon.longitude * VV_RAD, mlat = moon.latitude * VV_RAD;
    const double w = mlon - omega;
    const double a = atan2(sin(w) * cos(mlat) * cos(inc) - sin(mlat) * sin(inc), cos(w) * cos(mlat));
    const double ld = vv_signed_angle((a - f) / VV_RAD);
    const double bd = asin(-sin(w) * cos(mlat) * sin(inc) - sin(mlat) * cos(inc));
    const double k1 = (119.75 + 131.849 * t) * VV_RAD, k2 = (72.56 + 20.186 * t) * VV_RAD;
    /* Physical libration (Meeus, Astronomical Algorithms, chapter 53). */
    const double rho = -0.02752 * cos(md) - 0.02245 * sin(f) + 0.00684 * cos(md - 2 * f)
        - 0.00293 * cos(2 * f) - 0.00085 * cos(2 * f - 2 * d) - 0.00054 * cos(md - 2 * d)
        - 0.00020 * sin(md + f) - 0.00020 * cos(md + 2 * f) - 0.00020 * cos(md - f)
        + 0.00014 * cos(md + 2 * f - 2 * d);
    const double sigma = -0.02816 * sin(md) + 0.02244 * cos(f) - 0.00682 * sin(md - 2 * f)
        - 0.00279 * sin(2 * f) - 0.00083 * sin(2 * f - 2 * d) + 0.00069 * sin(md - 2 * d)
        + 0.00040 * cos(md + f) - 0.00025 * sin(2 * md) - 0.00023 * sin(md + 2 * f)
        + 0.00020 * cos(md - f) + 0.00019 * sin(md - f) + 0.00013 * sin(md + 2 * f - 2 * d)
        - 0.00010 * cos(md - 3 * f);
    const double tau = 0.02520 * e * sin(m) + 0.00473 * sin(2 * md - 2 * f) - 0.00467 * sin(md)
        + 0.00396 * sin(k1) + 0.00276 * sin(2 * md - 2 * d) + 0.00196 * sin(omega)
        - 0.00183 * cos(md - f) + 0.00115 * sin(md - 2 * d) - 0.00096 * sin(md - d)
        + 0.00046 * sin(2 * f - 2 * d) - 0.00039 * sin(md - f) - 0.00032 * sin(md - m - d)
        + 0.00027 * sin(2 * md - m - 2 * d) + 0.00023 * sin(k2) - 0.00014 * sin(2 * d)
        + 0.00014 * cos(2 * md - 2 * f) - 0.00012 * sin(md - 2 * f) - 0.00012 * sin(2 * md)
        + 0.00011 * sin(2 * md - 2 * m - 2 * d);
    out[0] = bd / VV_RAD + sigma * cos(a) - rho * sin(a);          /* latitude */
    out[1] = ld - tau + (rho * cos(a) + sigma * sin(a)) * tan(bd);  /* longitude */
    out[2] = moon.latitude;
    out[3] = moon.longitude;
    out[4] = dist;
    out[5] = 2 * atan(radius / sqrt(dist * dist - radius * radius)) / VV_RAD;
    return VV_OK;
}

VV_EXPORT int vv_rotation_axis(double jd, int body, double out[3]) {
    if (!out || !isfinite(jd)) return VV_INVALID;
    const double d = vv_terrestrial(jd) - VV_J2000, t = d / 36525;
    double ra, dec, w;
#define S(x) sin((x) * VV_RAD)
#define C(x) cos((x) * VV_RAD)
    switch (body) {
    case VV_SUN:
        ra = 286.13; dec = 63.87; w = 84.176 + 14.1844 * d; break;
    case VV_MERCURY:
        ra = 281.0103 - 0.0328 * t; dec = 61.4155 - 0.0049 * t;
        w = 329.5988 + 6.1385108 * d + 0.01067257 * S(174.7910857 + 4.092335 * d)
            - 0.00112309 * S(349.5821714 + 8.184670 * d) - 0.00011040 * S(164.3732571 + 12.277005 * d)
            - 0.00002539 * S(339.1643429 + 16.369340 * d) - 0.00000571 * S(153.9554286 + 20.461675 * d);
        break;
    case VV_VENUS:
        ra = 272.76; dec = 67.16; w = 160.20 - 1.4813688 * d; break;
    case VV_MOON: {
        const double e1 = 125.045 - 0.0529921 * d, e2 = 250.089 - 0.1059842 * d;
        const double e3 = 260.008 + 13.0120009 * d, e4 = 176.625 + 13.3407154 * d;
        const double e5 = 357.529 + 0.9856003 * d, e6 = 311.589 + 26.4057084 * d;
        const double e7 = 134.963 + 13.0649930 * d, e8 = 276.617 + 0.3287146 * d;
        const double e9 = 34.226 + 1.7484877 * d, e10 = 15.134 - 0.1589763 * d;
        const double e11 = 119.743 + 0.0036096 * d, e12 = 239.961 + 0.1643573 * d;
        const double e13 = 25.053 + 12.9590088 * d;
        ra = 269.9949 + 0.0031 * t - 3.8787 * S(e1) - 0.1204 * S(e2) + 0.0700 * S(e3)
             - 0.0172 * S(e4) + 0.0072 * S(e6) - 0.0052 * S(e10) + 0.0043 * S(e13);
        dec = 66.5392 + 0.0130 * t + 1.5419 * C(e1) + 0.0239 * C(e2) - 0.0278 * C(e3)
              + 0.0068 * C(e4) - 0.0029 * C(e6) + 0.0009 * C(e7) + 0.0008 * C(e10) - 0.0009 * C(e13);
        w = 38.3213 + (13.17635815 - 1.4e-12 * d) * d + 3.5610 * S(e1) + 0.1208 * S(e2)
            - 0.0642 * S(e3) + 0.0158 * S(e4) + 0.0252 * S(e5) - 0.0066 * S(e6) - 0.0047 * S(e7)
            - 0.0046 * S(e8) + 0.0028 * S(e9) + 0.0052 * S(e10) + 0.0040 * S(e11)
            + 0.0019 * S(e12) - 0.0044 * S(e13);
        break;
    }
    case VV_MARS:
        ra = 317.269202 - 0.10927547 * t + 0.000068 * S(198.991226 + 19139.4819985 * t)
             + 0.000238 * S(226.292679 + 38280.8511281 * t) + 0.000052 * S(249.663391 + 57420.7251593 * t)
             + 0.000009 * S(266.183510 + 76560.6367950 * t) + 0.419057 * S(79.398797 + 0.5042615 * t);
        dec = 54.432516 - 0.05827105 * t + 0.000051 * C(122.433576 + 19139.9407476 * t)
              + 0.000141 * C(43.058401 + 38280.8753272 * t) + 0.000031 * C(57.663379 + 57420.7517205 * t)
              + 0.000005 * C(79.476401 + 76560.6495004 * t) + 1.591274 * C(166.325722 + 0.5042615 * t);
        w = 176.049863 + 350.891982443297 * d + 0.000145 * S(129.071773 + 19140.0328244 * t)
            + 0.000157 * S(36.352167 + 38281.0473591 * t) + 0.000040 * S(56.668646 + 57420.9295360 * t)
            + 0.000001 * S(67.364003 + 76560.2552215 * t) + 0.000001 * S(104.792680 + 95700.4387578 * t)
            + 0.584542 * S(95.391654 + 0.5042615 * t);
        break;
    case VV_JUPITER: {
        const double ja = 99.360714 + 4850.4046 * t, jb = 175.895369 + 1191.9605 * t;
        const double jc = 300.323162 + 262.5475 * t, jd2 = 114.012305 + 6070.2476 * t;
        const double je = 49.511251 + 64.3000 * t;
        ra = 268.056595 - 0.006499 * t + 0.000117 * S(ja) + 0.000938 * S(jb) + 0.001432 * S(jc)
             + 0.000030 * S(jd2) + 0.002150 * S(je);
        dec = 64.495303 + 0.002413 * t + 0.000050 * C(ja) + 0.000404 * C(jb) + 0.000617 * C(jc)
              - 0.000013 * C(jd2) + 0.000926 * C(je);
        w = 284.95 + 870.536 * d;
        break;
    }
    case VV_SATURN:
        ra = 40.589 - 0.036 * t; dec = 83.537 - 0.004 * t; w = 38.90 + 810.7939024 * d; break;
    case VV_URANUS:
        ra = 257.311; dec = -15.175; w = 203.81 - 501.1600928 * d; break;
    case VV_NEPTUNE: {
        const double n = 357.85 + 52.316 * t;
        ra = 299.36 + 0.70 * S(n); dec = 43.46 - 0.51 * C(n);
        w = 249.978 + 541.1397757 * d - 0.48 * S(n);
        break;
    }
    case VV_PLUTO:
        ra = 132.993; dec = -6.163; w = 302.695 + 56.3625225 * d; break;
    case VV_EARTH: {
        /* The true celestial pole of date expressed in the J2000 equator. */
        const double tt = vv_terrestrial(jd);
        double dpsi, deps;
        vv_nutation_deg(tt, &dpsi, &deps);
        const double eps = vv_obliquity(tt) + deps * VV_RAD;
        double v[3];
        date_ecliptic_to_eqj(tt, 90 - dpsi, 90 - eps / VV_RAD, 1, v);
        ra = atan2(v[1], v[0]) / VV_RAD;
        dec = asin(fmax(-1, fmin(1, v[2]))) / VV_RAD;
        w = 190.41375788700253 + 360.9856122880876 * (jd - VV_J2000);
        break;
    }
    default:
        return VV_INVALID;
    }
#undef S
#undef C
    out[0] = vv_wrap(ra);
    out[1] = dec;
    out[2] = vv_wrap(w);
    return VV_OK;
}

/* --- Atmosphere and gravity ------------------------------------------ */

VV_EXPORT int vv_atmosphere(double elevation, double out[3]) {
    if (!out || !isfinite(elevation) || elevation < -500 || elevation > 100000) return VV_INVALID;
    const double p0 = 101325, t0 = 288.15, t1 = 216.65;
    double temperature, pressure;
    if (elevation <= 11000) {
        temperature = t0 - 0.0065 * elevation;
        pressure = p0 * pow(t0 / temperature, -5.25577);
    } else if (elevation <= 20000) {
        temperature = t1;
        pressure = 22632.0 * exp(-0.00015768832 * (elevation - 11000));
    } else {
        temperature = t1 + 0.001 * (elevation - 20000);
        pressure = 5474.87 * pow(t1 / temperature, 34.16319);
    }
    out[0] = pressure;
    out[1] = temperature;
    out[2] = (pressure / temperature) / (p0 / t0);
    return VV_OK;
}

VV_EXPORT int vv_observer_gravity(double lat, double height, double *g) {
    if (!g || !isfinite(lat) || !isfinite(height) || fabs(lat) > 90) return VV_INVALID;
    const double s2 = pow(sin(lat * VV_RAD), 2);
    const double g0 = 9.7803253359 * (1 + 0.00193185265241 * s2) / sqrt(1 - 0.00669437999013 * s2);
    *g = g0 * (1 - (3.15704e-07 - 2.10269e-09 * s2) * height + 7.37452e-14 * height * height);
    return VV_OK;
}

/* --- Searches ---------------------------------------------------------- */

typedef double (*scalar_fn)(double jd, const void *context, int *ok);

/* First zero of f in (start, end] where f goes from negative to positive
 * (direction > 0), positive to negative (direction < 0) or either (0). */
static int find_crossing(scalar_fn f, const void *context, double start, double end,
                         double step, int direction, double *event) {
    if (!(end > start) || !isfinite(start) || !isfinite(end)) return VV_INVALID;
    int ok = 1;
    double a = start, fa = f(a, context, &ok);
    if (!ok) return VV_INVALID;
    while (a < end) {
        const double b = fmin(a + step, end);
        const double fb = f(b, context, &ok);
        if (!ok) return VV_INVALID;
        const int up = fa < 0 && fb >= 0, down = fa > 0 && fb <= 0;
        if ((direction >= 0 && up) || (direction <= 0 && down)) {
            double lo = a, hi = b, flo = fa;
            for (int i = 0; i < 60 && hi - lo > 1e-7; ++i) {
                const double mid = (lo + hi) / 2;
                const double fm = f(mid, context, &ok);
                if (!ok) return VV_INVALID;
                if ((flo < 0) == (fm < 0)) { lo = mid; flo = fm; } else hi = mid;
            }
            *event = (lo + hi) / 2;
            return VV_OK;
        }
        a = b;
        fa = fb;
    }
    return VV_NO_EVENT;
}

typedef struct { int body; double lat, lon, value; } search_context;

static double derivative(double (*g)(double, const search_context *, int *), double jd,
                         const search_context *c, int *ok) {
    const double h = 0.01;
    return (g(jd + h, c, ok) - g(jd - h, c, ok)) / (2 * h);
}

static double elongation(double jd, const search_context *c, int *ok) {
    double ph[5];
    if (vv_phenomena(jd, c->body, ph)) { *ok = 0; return 0; }
    return ph[2];
}

static double elongation_rate(double jd, const void *context, int *ok) {
    return derivative(elongation, jd, context, ok);
}

VV_EXPORT int vv_next_max_elongation(int body, double start, double end, double out[2]) {
    if (!out || (body != VV_MERCURY && body != VV_VENUS)) return VV_INVALID;
    const search_context c = {body, 0, 0, 0};
    double event;
    const int status = find_crossing(elongation_rate, &c, start, end, 2, -1, &event);
    if (status) return status;
    int ok = 1;
    out[0] = event;
    out[1] = elongation(event, &c, &ok);
    return ok ? VV_OK : VV_INVALID;
}

static double helio_distance(double jd, const search_context *c, int *ok) {
    vv_position_result p;
    if (vv_heliocentric_position(jd, c->body, 1, &p)) { *ok = 0; return 0; }
    return p.distance_au;
}

static double distance_rate(double jd, const void *context, int *ok) {
    const search_context *c = context;
    const double rate = derivative(helio_distance, jd, c, ok);
    return c->value > 0 ? -rate : rate;     /* aphelion: rate turns negative */
}

VV_EXPORT int vv_next_planet_apsis(int body, int aphelion, double start, double end,
                                   double out[2]) {
    if (!out || !((body >= VV_MERCURY && body <= VV_PLUTO) || body == VV_EARTH))
        return VV_INVALID;
    const search_context c = {body, 0, 0, aphelion ? 1 : 0};
    static const double step[] = {2, 5, 10, 20, 50, 100, 200, 200, 200};
    const int index = body == VV_EARTH ? 2 : body - VV_MERCURY;
    double event;
    const int status = find_crossing(distance_rate, &c, start, end, step[index], 1, &event);
    if (status) return status;
    int ok = 1;
    out[0] = event;
    out[1] = helio_distance(event, &c, &ok);
    return ok ? VV_OK : VV_INVALID;
}

static double moon_latitude(double jd, const void *context, int *ok) {
    (void)context;
    vv_position_result p;
    if (vv_position(jd, VV_MOON, &p)) { *ok = 0; return 0; }
    return p.latitude;
}

VV_EXPORT int vv_next_moon_node(double start, double end, double *event, int *ascending) {
    if (!event || !ascending) return VV_INVALID;
    const int status = find_crossing(moon_latitude, NULL, start, end, 1, 0, event);
    if (status) return status;
    int ok = 1;
    *ascending = moon_latitude(*event + 0.01, NULL, &ok) > 0;
    return ok ? VV_OK : VV_INVALID;
}

static double magnitude(double jd, const search_context *c, int *ok) {
    double ph[5];
    if (vv_phenomena(jd, c->body, ph)) { *ok = 0; return 0; }
    return ph[4];
}

static double magnitude_rate(double jd, const void *context, int *ok) {
    return derivative(magnitude, jd, context, ok);
}

VV_EXPORT int vv_next_peak_magnitude(int body, double start, double end, double out[2]) {
    if (!out || body < VV_MERCURY || body > VV_PLUTO) return VV_INVALID;
    const search_context c = {body, 0, 0, 0};
    double event;
    int ok = 1;
    /* Brightest: the magnitude stops falling and starts rising. Venus's
     * shallow brightening around superior conjunction is not counted: its
     * greatest brilliancy comes near 39° from the Sun. */
    for (;;) {
        const int status = find_crossing(magnitude_rate, &c, start, end, 1, 1, &event);
        if (status) return status;
        if (body != VV_VENUS || elongation(event, &c, &ok) > 20 || !ok) break;
        start = event + 1;
    }
    if (!ok) return VV_INVALID;
    out[0] = event;
    out[1] = magnitude(event, &c, &ok);
    return ok ? VV_OK : VV_INVALID;
}

static double hour_angle_offset(double jd, const void *context, int *ok) {
    const search_context *c = context;
    double eq[3];
    if (vv_equatorial(jd, c->body, eq)) { *ok = 0; return 0; }
    const double ha = vv_apparent_sidereal_time(jd, c->lon) / VV_RAD - eq[0];
    return vv_signed_angle(ha - c->value * 15);
}

VV_EXPORT int vv_next_hour_angle(int body, double lat, double lon, double hours,
                                 double start, double *event) {
    if (!event || !isfinite(hours) || hours < 0 || hours >= 24 || fabs(lat) >= 90 ||
        fabs(lon) > 180 || body < VV_SUN || body > VV_PLUTO)
        return VV_INVALID;
    const search_context c = {body, lat, lon, hours};
    /* The offset rises through zero once per (synodic) day. */
    return find_crossing(hour_angle_offset, &c, start, start + 1.2, 0.02, 1, event);
}

static double altitude_offset(double jd, const void *context, int *ok) {
    const search_context *c = context;
    double hz[2];
    if (vv_horizontal(jd, c->lat, c->lon, c->body, 0, hz)) { *ok = 0; return 0; }
    return hz[1] - c->value;
}

VV_EXPORT int vv_next_altitude(int body, double lat, double lon, double altitude, int rising,
                               double start, double end, double *event) {
    if (!event || !isfinite(altitude) || fabs(altitude) > 90 || body < VV_SUN || body > VV_PLUTO)
        return VV_INVALID;
    const search_context c = {body, lat, lon, altitude};
    return find_crossing(altitude_offset, &c, start, end, 1.0 / 48, rising ? 1 : -1, event);
}

/* --- Time ------------------------------------------------------------ */

VV_EXPORT int vv_sidereal_time(double jd, double lon, int apparent, double *hours) {
    if (!hours || !isfinite(jd) || !isfinite(lon) || fabs(lon) > 180) return VV_INVALID;
    const double theta = apparent ? vv_apparent_sidereal_time(jd, lon)
                                  : vv_local_sidereal_time(jd, lon);
    *hours = vv_wrap(theta / VV_RAD) / 15;
    return VV_OK;
}

VV_EXPORT int vv_equation_of_time(double jd, double *minutes) {
    /* Meeus, Astronomical Algorithms, eq. 28.3: apparent minus mean solar
     * time. */
    if (!minutes || !isfinite(jd)) return VV_INVALID;
    double sun[3], dpsi, deps;
    if (vv_equatorial(jd, VV_SUN, sun)) return VV_INVALID;
    const double tt = vv_terrestrial(jd);
    const double tau = (tt - VV_J2000) / 365250;
    const double l0 = 280.4664567 + tau * (360007.6982779 + tau * (0.03032028 +
        tau * (1.0 / 49931 + tau * (-1.0 / 15300 - tau / 2000000))));
    vv_nutation_deg(tt, &dpsi, &deps);
    const double eps = vv_obliquity(tt) + deps * VV_RAD;
    *minutes = vv_signed_angle(l0 - 0.0057183 - sun[0] + dpsi * cos(eps)) * 4;
    return VV_OK;
}
