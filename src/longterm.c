/* Long-term precession (Vondrak, Capitaine and Wallace 2011, with the 2012
 * corrigendum), valid for +/-200,000 years, ported from ERFA ltpecl.c and
 * ltpequ.c (BSD-3-Clause, derived from SOFA; see THIRD-PARTY.md). The
 * engine keeps IAU 2006 within 1300-2700, where its data pack was fitted,
 * and blends to this model by 1000 and 3000 (they differ by 0.05" there). */
#include "internal.h"

#include <math.h>

static const double arcsec = VV_RAD / 3600;

/* Ecliptic pole in the GCRS-aligned J2000 equatorial frame. */
static void ecliptic_pole(double epj, double v[3]) {
    static const double eps0 = 84381.406 * VV_RAD / 3600;
    static const double pqpol[2][4] = {
        {5851.607687, -0.1189000, -0.00028913, 0.000000101},
        {-1600.886300, 1.1689818, -0.00000020, -0.000000437}};
    static const double pqper[8][5] = {
        {708.15, -5486.751211, -684.661560, 667.666730, -5523.863691},
        {2309.00, -17.127623, 2446.283880, -2354.886252, -549.747450},
        {1620.00, -617.517403, 399.671049, -428.152441, -310.998056},
        {492.20, 413.442940, -356.652376, 376.202861, 421.535876},
        {1183.00, 78.614193, -186.387003, 184.778874, -36.776172},
        {622.00, -180.732815, -316.800070, 335.321713, -145.278396},
        {882.00, -87.676083, 198.296701, -185.138669, -34.744450},
        {547.00, 46.140315, 101.135679, -120.972830, 22.885731}};
    const double t = (epj - 2000) / 100;
    double p = 0, q = 0, w = 2 * VV_PI * t;
    for (int i = 0; i < 8; ++i) {
        const double a = w / pqper[i][0], s = sin(a), c = cos(a);
        p += c * pqper[i][1] + s * pqper[i][3];
        q += c * pqper[i][2] + s * pqper[i][4];
    }
    w = 1;
    for (int i = 0; i < 4; ++i) {
        p += pqpol[0][i] * w;
        q += pqpol[1][i] * w;
        w *= t;
    }
    p *= arcsec;
    q *= arcsec;
    w = 1 - p * p - q * q;
    w = w < 0 ? 0 : sqrt(w);
    v[0] = p;
    v[1] = -q * cos(eps0) - w * sin(eps0);
    v[2] = -q * sin(eps0) + w * cos(eps0);
}

/* Equator pole in the same frame. */
static void equator_pole(double epj, double v[3]) {
    static const double xypol[2][4] = {
        {5453.282155, 0.4252841, -0.00037173, -0.000000152},
        {-73750.930350, -0.7675452, -0.00018725, 0.000000231}};
    static const double xyper[14][5] = {
        {256.75, -819.940624, 75004.344875, 81491.287984, 1558.515853},
        {708.15, -8444.676815, 624.033993, 787.163481, 7774.939698},
        {274.20, 2600.009459, 1251.136893, 1251.296102, -2219.534038},
        {241.45, 2755.175630, -1102.212834, -1257.950837, -2523.969396},
        {2309.00, -167.659835, -2660.664980, -2966.799730, 247.850422},
        {492.20, 871.855056, 699.291817, 639.744522, -846.485643},
        {396.10, 44.769698, 153.167220, 131.600209, -1393.124055},
        {288.90, -512.313065, -950.865637, -445.040117, 368.526116},
        {231.10, -819.415595, 499.754645, 584.522874, 749.045012},
        {1610.00, -538.071099, -145.188210, -89.756563, 444.704518},
        {620.00, -189.793622, 558.116553, 524.429630, 235.934465},
        {157.87, -402.922932, -23.923029, -13.549067, 374.049623},
        {220.30, 179.516345, -165.405086, -210.157124, -171.330180},
        {1200.00, -9.814756, 9.344131, -44.919798, -22.899655}};
    const double t = (epj - 2000) / 100;
    double x = 0, y = 0, w = 2 * VV_PI * t;
    for (int i = 0; i < 14; ++i) {
        const double a = w / xyper[i][0], s = sin(a), c = cos(a);
        x += c * xyper[i][1] + s * xyper[i][3];
        y += c * xyper[i][2] + s * xyper[i][4];
    }
    w = 1;
    for (int i = 0; i < 4; ++i) {
        x += xypol[0][i] * w;
        y += xypol[1][i] * w;
        w *= t;
    }
    x *= arcsec;
    y *= arcsec;
    v[0] = x;
    v[1] = y;
    w = 1 - x * x - y * y;
    v[2] = w < 0 ? 0 : sqrt(w);
}

static void cross(const double a[3], const double b[3], double c[3]) {
    c[0] = a[1] * b[2] - a[2] * b[1];
    c[1] = a[2] * b[0] - a[0] * b[2];
    c[2] = a[0] * b[1] - a[1] * b[0];
}

/* Rows: equinox, ecliptic y axis, ecliptic pole of date. */
static void rows(double epj, double r[3][3]) {
    double p[3];
    equator_pole(epj, p);
    ecliptic_pole(epj, r[2]);
    cross(p, r[2], r[0]);
    const double n = sqrt(r[0][0] * r[0][0] + r[0][1] * r[0][1] + r[0][2] * r[0][2]);
    for (int i = 0; i < 3; ++i) r[0][i] /= n;
    cross(r[2], r[0], r[1]);
}

double vv_longterm_weight(double t) {
    const double a = fabs(t);
    if (a <= 7) return 0;
    if (a >= 10) return 1;
    const double x = (a - 7) / 3;
    return x * x * (3 - 2 * x);
}

void vv_longterm_precession(double t, double m[3][3]) {
    double r[3][3], r0[3][3];
    rows(2000 + t * 100, r);
    rows(2000, r0);
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            m[i][j] = r[i][0] * r0[j][0] + r[i][1] * r0[j][1] + r[i][2] * r0[j][2];
}

double vv_longterm_obliquity(double t) {
    double p[3], z[3];
    equator_pole(2000 + t * 100, p);
    ecliptic_pole(2000 + t * 100, z);
    return acos(fmax(-1, fmin(1, p[0] * z[0] + p[1] * z[1] + p[2] * z[2])));
}
