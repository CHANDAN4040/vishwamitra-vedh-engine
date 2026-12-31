/* Time scales and coordinate conversions: UTC with leap seconds, local
 * mean and apparent time, refraction in both directions, horizontal to
 * equatorial and back, and the ecliptic/equatorial rotation. */
#include "internal.h"
#include <math.h>
#include <stddef.h>

#include "tdb_series.h"

/* Sum of one group of Fairhead-Bretagnon terms, smallest first. */
static double tdb_group(int first, int count, double t) {
    double w = 0;
    for (int j = first + count - 1; j >= first; --j)
        w += tdb_terms[j][0] * sin(tdb_terms[j][1] * t + tdb_terms[j][2]);
    return w;
}

/* Geocentric TDB - TT in seconds at t Julian millennia from J2000 (TDB;
 * TT serves equally): Fairhead and Bretagnon (1990), 787 terms, with the
 * adjustment to JPL planetary masses. Bit-for-bit the value of ERFA dtdb
 * (tests/check_time.py); the series itself sets the accuracy. */
static double tdb_geocentric(double t) {
    const int t1 = TDB_T0, t2 = t1 + TDB_T1, t3 = t2 + TDB_T2, t4 = t3 + TDB_T3;
    const double wf = t * (t * (t * (t * tdb_group(t4, TDB_T4, t) + tdb_group(t3, TDB_T3, t)) +
                                tdb_group(t2, TDB_T2, t)) + tdb_group(t1, TDB_T1, t)) +
                      tdb_group(0, TDB_T0, t);
    const double wj = 0.00065e-6 * sin(6069.776754 * t + 4.021194) +
                      0.00033e-6 * sin(213.299095 * t + 5.543132) -
                      0.00196e-6 * sin(6208.294251 * t + 5.696701) -
                      0.00173e-6 * sin(74.781599 * t + 2.435900) + 0.03638e-6 * t * t;
    return wf + wj;
}

/* Observer terms (Moyer 1981, Murray 1983), up to about 2 microseconds:
 * ut the UT1 fraction of the day from 0h, elong east longitude (rad), u
 * and v the distances from the Earth's axis and equatorial plane (km). */
static double tdb_topocentric(double t, double ut, double elong, double u, double v) {
    const double tsol = fmod(ut, 1.0) * 360 * VV_RAD + elong, w = t / 3600.0;
    const double deg = VV_RAD;
    const double elsun = fmod(280.46645683 + 1296027711.03429 * w, 360.0) * deg;
    const double emsun = fmod(357.52910918 + 1295965810.481 * w, 360.0) * deg;
    const double d = fmod(297.85019547 + 16029616012.090 * w, 360.0) * deg;
    const double elj = fmod(34.35151874 + 109306899.89453 * w, 360.0) * deg;
    const double els = fmod(50.07744430 + 44046398.47038 * w, 360.0) * deg;
    return 0.00029e-10 * u * sin(tsol + elsun - els) + 0.00100e-10 * u * sin(tsol - 2 * emsun) +
           0.00133e-10 * u * sin(tsol - d) + 0.00133e-10 * u * sin(tsol + elsun - elj) -
           0.00229e-10 * u * sin(tsol + 2 * elsun + emsun) - 0.02200e-10 * v * cos(elsun + emsun) +
           0.05312e-10 * u * sin(tsol - emsun) - 0.13677e-10 * u * sin(tsol + 2 * elsun) -
           1.31840e-10 * v * cos(elsun) + 3.17679e-10 * u * sin(tsol);
}

/* TDB - TT for ephemeris lookups. The eight largest terms of the series
 * (six of T^0, two of T^1) come within 10 microseconds of the full
 * series over 1550-2650, which moves no body by more than about a metre
 * (Earth's barycentric speed is 30 km/s), far below the fit residuals.
 * They are evaluated at whole TT days and interpolated linearly between
 * (adding under 0.1 microsecond), so the many coefficient reads of one
 * day share two evaluations; the result is continuous in tt, as root
 * searches need. Each thread keeps its own four days, and a day next to
 * a kept one reuses their shared node. */
static double tdb_lookup_node(double days) {
    const double t = days / 365250.0;
    return t * tdb_group(TDB_T0, 2, t) + tdb_group(0, 6, t);
}

double vv_tdb_lookup_offset(double tt) {
    enum { SLOTS = 4 };
    static VV_THREAD_LOCAL struct { double key[SLOTS], lo[SLOTS], hi[SLOTS]; } c = {
        {NAN, NAN, NAN, NAN}, {0}, {0}};
    const double u = tt - VV_J2000, k = floor(u);
    if (!(fabs(k) < 1e7)) return isfinite(tt) ? tdb_lookup_node(u) : 0;
    const int slot = (int)k & (SLOTS - 1);
    if (c.key[slot] != k) {
        const int before = (slot + SLOTS - 1) & (SLOTS - 1), after = (slot + 1) & (SLOTS - 1);
        c.lo[slot] = c.key[before] == k - 1 ? c.hi[before] : tdb_lookup_node(k);
        c.hi[slot] = c.key[after] == k + 1 ? c.lo[after] : tdb_lookup_node(k + 1);
        c.key[slot] = k;
    }
    return c.lo[slot] + (u - k) * (c.hi[slot] - c.lo[slot]);
}

/* Geocentric TDB - TT in seconds at a TT (or TDB) Julian day. */
double vv_tdb_minus_tt(double tt) {
    if (!isfinite(tt)) return NAN;
    return tdb_geocentric((tt - VV_J2000) / 365250.0);
}

/* TAI - UTC from 1972 (IERS Bulletin C). Each row is the UTC Julian day
 * at which the offset begins. Update when the IERS announces a new leap
 * second; none has been inserted since 2017. */
static const struct { double jd; int offset; } leap_seconds[] = {
    {2441317.5, 10}, {2441499.5, 11}, {2441683.5, 12}, {2442048.5, 13},
    {2442413.5, 14}, {2442778.5, 15}, {2443144.5, 16}, {2443509.5, 17},
    {2443874.5, 18}, {2444239.5, 19}, {2444786.5, 20}, {2445151.5, 21},
    {2445516.5, 22}, {2446247.5, 23}, {2447161.5, 24}, {2447892.5, 25},
    {2448257.5, 26}, {2448804.5, 27}, {2449169.5, 28}, {2449534.5, 29},
    {2450083.5, 30}, {2450630.5, 31}, {2451179.5, 32}, {2453736.5, 33},
    {2454832.5, 34}, {2456109.5, 35}, {2457204.5, 36}, {2457754.5, 37},
};
enum { LEAP_COUNT = sizeof leap_seconds / sizeof leap_seconds[0] };

/* Index of the last row starting at or before a UTC day, or -1 before 1972. */
static int leap_index(double jd_utc) {
    int i = LEAP_COUNT - 1;
    while (i >= 0 && jd_utc < leap_seconds[i].jd) --i;
    return i;
}

VV_EXPORT int vv_leap_seconds(double jd_utc, int *tai_minus_utc) {
    if (!tai_minus_utc || !isfinite(jd_utc)) return VV_INVALID;
    const int i = leap_index(jd_utc);
    *tai_minus_utc = i < 0 ? 0 : leap_seconds[i].offset;
    return i < 0 ? VV_NO_EVENT : VV_OK;
}

/* UT1 Julian day of a TT Julian day, inverting the Delta T model. */
static double ut_of_tt(double tt) {
    double ut = tt, dt;
    for (int i = 0; i < 3; ++i) {
        vv_delta_t(ut, &dt);
        ut = tt - dt / 86400;
    }
    return ut;
}

/* --- Time scales on two-part Julian days -------------------------- */

/* UTC 1960-1971, before leap seconds: TAI - UTC = offset + (MJD - ref)
 * * rate seconds from each start (UTC MJD), from the USNO tai-utc.dat
 * table, with the 5 ms step of 1961 January 1 (Explanatory Supplement
 * 1992, 2.58.1), as in SOFA/ERFA dat. */
static const struct { double mjd, offset, ref, rate; } drift_utc[] = {
    {36934, 1.4178180, 37300, 0.0012960}, {37300, 1.4228180, 37300, 0.0012960},
    {37512, 1.3728180, 37300, 0.0012960}, {37665, 1.8458580, 37665, 0.0011232},
    {38334, 1.9458580, 37665, 0.0011232}, {38395, 3.2401300, 38761, 0.0012960},
    {38486, 3.3401300, 38761, 0.0012960}, {38639, 3.4401300, 38761, 0.0012960},
    {38761, 3.5401300, 38761, 0.0012960}, {38820, 3.6401300, 38761, 0.0012960},
    {38942, 3.7401300, 38761, 0.0012960}, {39004, 3.8401300, 38761, 0.0012960},
    {39126, 4.3131700, 39126, 0.0025920}, {39887, 4.2131700, 39126, 0.0025920},
};
enum { DRIFT_COUNT = sizeof drift_utc / sizeof drift_utc[0] };

/* TAI - UTC is known (IERS Bulletin C 72: no leap second at the end of
 * December 2026) for UTC before this MJD, 2027 July 1; later dates keep
 * the last value and are flagged. */
static const double leap_known_until = 61587;

/* TAI - UTC in seconds at UTC MJD day (0h) plus fraction fd, or -1 when
 * UTC is not defined (before 1960). */
static int tai_minus_utc(double day, double fd, double *seconds) {
    if (day < drift_utc[0].mjd) return -1;
    if (day < leap_seconds[0].jd - 2400000.5) {
        int i = DRIFT_COUNT - 1;
        while (day < drift_utc[i].mjd) --i;
        *seconds = drift_utc[i].offset + (day + fd - drift_utc[i].ref) * drift_utc[i].rate;
    } else {
        *seconds = leap_seconds[leap_index(day + 2400000.5)].offset;
    }
    return 0;
}

/* Split a two-part UTC Julian day (in SOFA's convention, where the day
 * containing a leap second has 86401 SI seconds) into MJD day and
 * fraction, larger part first. */
static void utc_day(double u1, double u2, double *d1, double *day, double *fd) {
    *d1 = u1 - 2400000.5;
    *day = floor(*d1 + u2);
    *fd = (*d1 - *day) + u2;
    if (*fd < 0) { *day -= 1; *fd += 1; }
    if (*fd >= 1) { *day += 1; *fd -= 1; }
}

/* UTC to TAI on two-part Julian days (same algorithm as SOFA utctai).
 * Returns -1 before 1960, else a bit set of vv_time_flag. */
static int utc_to_tai(double u1, double u2, double *a1, double *a2) {
    const int swap = fabs(u2) > fabs(u1);
    if (swap) { const double w = u1; u1 = u2; u2 = w; }
    double d1, day, fd, dat0, dat12, dat24;
    utc_day(u1, u2, &d1, &day, &fd);
    if (tai_minus_utc(day, 0, &dat0) || tai_minus_utc(day, 0.5, &dat12) ||
        tai_minus_utc(day + 1, 0, &dat24))
        return -1;
    /* Per-day drift (before 1972) and any step at the end of the day. */
    const double dlod = 2 * (dat12 - dat0), dleap = dat24 - (dat0 + dlod);
    fd *= (86400 + dleap) / 86400;
    fd *= (86400 + dlod) / 86400;
    const double r2 = (day - d1) + fd + dat0 / 86400;
    *a1 = swap ? r2 : u1;
    *a2 = swap ? u1 : r2;
    return day + 1 >= leap_known_until ? VV_TIME_LEAP_UNKNOWN : 0;
}

/* TAI to UTC by iterating utc_to_tai (as SOFA taiutc). */
static int tai_to_utc(double a1, double a2, double *u1, double *u2) {
    const int swap = fabs(a2) > fabs(a1);
    if (swap) { const double w = a1; a1 = a2; a2 = w; }
    /* UTC began at 1960 January 1 0h, TAI 0.943482 s later. */
    const double start = drift_utc[0].mjd + 2400000.5;
    double dat;
    tai_minus_utc(drift_utc[0].mjd, 0, &dat);
    if ((a1 - start) + a2 < dat / 86400 - 1e-12) return -1;   /* 0.1 microsecond */
    double w1 = a1, w2 = a2, g1, g2;
    int status = 0;
    for (int i = 0; i < 3; ++i) {
        /* A guess rounding to just before the start is held at it. */
        if ((w1 - start) + w2 < 0) w2 = start - w1;
        status = utc_to_tai(w1, w2, &g1, &g2);
        if (status < 0) return status;
        w2 += a1 - g1;
        w2 += a2 - g2;
    }
    *u1 = swap ? w2 : w1;
    *u2 = swap ? w1 : w2;
    return status;
}

/* UT1 - UTC (s) and TAI - UTC (s) from a loaded IERS table at a UTC
 * Julian day, or non-zero where the table does not cover it. */
static int observed_ut1(double jd_utc, double *dut1, double *dat) {
    double e[4];
    if (vv_eop(jd_utc, e) != VV_OK) return -1;
    double day = floor(jd_utc - 2400000.5);
    if (tai_minus_utc(day, jd_utc - 2400000.5 - day, dat)) return -1;
    *dut1 = e[2];
    return 0;
}

/* TT to UT1: IERS UT1 - UTC where loaded, else the Delta T model. */
static int tt_to_ut1(double t1, double t2, double *r1, double *r2) {
    double a1 = t1, a2 = t2 - 32.184 / 86400, u1, u2, dut1, dat;
    if (tai_to_utc(a1, a2, &u1, &u2) >= 0 && observed_ut1(u1 + u2, &dut1, &dat) == 0) {
        *r1 = t1;
        *r2 = t2 - (32.184 + dat - dut1) / 86400;
        return 0;
    }
    double dt, ut = t1 + t2;
    for (int i = 0; i < 3; ++i) {
        vv_delta_t(ut, &dt);
        ut = t1 + t2 - dt / 86400;
    }
    *r1 = t1;
    *r2 = t2 - dt / 86400;
    return VV_TIME_UT1_MODEL;
}

/* UT1 to TT, the inverse of tt_to_ut1. */
static int ut1_to_tt(double u1, double u2, double *r1, double *r2) {
    double utc = u1 + u2, dut1 = 0, dat = 0;
    int observed = 1;
    for (int i = 0; i < 3 && observed; ++i) {
        if (observed_ut1(utc, &dut1, &dat)) observed = 0;
        else utc = u1 + u2 - dut1 / 86400;
    }
    if (observed) {
        *r1 = u1;
        *r2 = u2 + (32.184 + dat - dut1) / 86400;
        return 0;
    }
    double dt;
    vv_delta_t(u1 + u2, &dt);
    *r1 = u1;
    *r2 = u2 + dt / 86400;
    return VV_TIME_UT1_MODEL;
}

/* Geocentric TDB - TT on a two-part day. */
static double tdb_tt_2(double j1, double j2) {
    return tdb_geocentric(((j1 - VV_J2000) + j2) / 365250.0);
}

/* Any scale to TT; flags as vv_time_convert. */
static int to_tt(int scale, double j1, double j2, double *t1, double *t2) {
    switch (scale) {
    case VV_SCALE_TT:
        *t1 = j1; *t2 = j2;
        return 0;
    case VV_SCALE_TAI:
        *t1 = j1; *t2 = j2 + 32.184 / 86400;
        return 0;
    case VV_SCALE_TDB: {
        double w = j2;
        for (int i = 0; i < 3; ++i) w = j2 - tdb_tt_2(j1, w) / 86400;
        *t1 = j1; *t2 = w;
        return 0;
    }
    case VV_SCALE_UT1:
        return ut1_to_tt(j1, j2, t1, t2);
    case VV_SCALE_UTC: {
        double a1, a2;
        const int status = utc_to_tai(j1, j2, &a1, &a2);
        if (status < 0) {   /* before 1960: UTC taken as UT1 */
            return ut1_to_tt(j1, j2, t1, t2) | VV_TIME_UTC_AS_UT1;
        }
        *t1 = a1; *t2 = a2 + 32.184 / 86400;
        return status;
    }
    }
    return -1;
}

/* TT to any scale. */
static int from_tt(int scale, double t1, double t2, double *j1, double *j2) {
    switch (scale) {
    case VV_SCALE_TT:
        *j1 = t1; *j2 = t2;
        return 0;
    case VV_SCALE_TAI:
        *j1 = t1; *j2 = t2 - 32.184 / 86400;
        return 0;
    case VV_SCALE_TDB:
        *j1 = t1; *j2 = t2 + tdb_tt_2(t1, t2) / 86400;
        return 0;
    case VV_SCALE_UT1:
        return tt_to_ut1(t1, t2, j1, j2);
    case VV_SCALE_UTC: {
        const int status = tai_to_utc(t1, t2 - 32.184 / 86400, j1, j2);
        if (status < 0) return tt_to_ut1(t1, t2, j1, j2) | VV_TIME_UTC_AS_UT1;
        return status;
    }
    }
    return -1;
}

VV_EXPORT int vv_time_convert(double jd1, double jd2, int from_scale, int to_scale, double out[2],
                              int *flags) {
    if (!out || !isfinite(jd1) || !isfinite(jd2) || from_scale < VV_SCALE_UTC ||
        from_scale > VV_SCALE_UT1 || to_scale < VV_SCALE_UTC || to_scale > VV_SCALE_UT1)
        return VV_INVALID;
    int f = 0;
    if (from_scale == to_scale) {
        out[0] = jd1;
        out[1] = jd2;
    } else {
        /* Keep sub-day corrections in the smaller part, regardless of input
         * order, and return the components in their original order. */
        const int swapped = fabs(jd2) > fabs(jd1);
        double t1, t2;
        const int a = to_tt(from_scale, swapped ? jd2 : jd1, swapped ? jd1 : jd2, &t1, &t2);
        const int b = a < 0 ? -1 : from_tt(to_scale, t1, t2, &out[swapped], &out[1 - swapped]);
        if (a < 0 || b < 0) return VV_INVALID;
        f = a | b;
    }
    if (flags) *flags = f;
    return isfinite(out[0]) && isfinite(out[1]) ? VV_OK : VV_INVALID;
}

VV_EXPORT int vv_tdb_minus_tt_at(double jd1, double jd2, double lat, double lon,
                                 double height, double *seconds) {
    if (!seconds || !isfinite(jd1) || !isfinite(jd2)) return VV_INVALID;
    const double t = ((jd1 - VV_J2000) + jd2) / 365250.0;
    double w = tdb_geocentric(t);
    if (!isnan(lat)) {
        if (!isfinite(lat) || fabs(lat) > 90 || !isfinite(lon) || fabs(lon) > 180 ||
            !isfinite(height))
            return VV_INVALID;
        /* WGS84 geodetic position to distances from the axis and equator. */
        const double a = 6378.137, f = 1 / 298.257223563, e2 = f * (2 - f);
        const double phi = lat * VV_RAD, h = height / 1000;
        const double n = a / sqrt(1 - e2 * sin(phi) * sin(phi));
        double u1, u2;
        tt_to_ut1(jd1, jd2, &u1, &u2);
        const double x = (u1 - 0.5 - floor(u1 - 0.5)) + u2;   /* UT1 days from 0h */
        w += tdb_topocentric(t, x - floor(x), lon * VV_RAD, (n + h) * cos(phi),
                             (n * (1 - e2) + h) * sin(phi));
    }
    *seconds = w;
    return isfinite(w) ? VV_OK : VV_INVALID;
}

VV_EXPORT int vv_utc_to_jd(int year, int month, int day, int hour, int minute,
                           double second, int calendar, double out[2]) {
    if (!out || hour < 0 || hour > 23 || minute < 0 || minute > 59 || !isfinite(second) ||
        second < 0 || second >= 61)
        return VV_INVALID;
    double jd0;
    if (vv_julday(year, month, day, 0, calendar, &jd0)) return VV_INVALID;
    int y, m, d;
    double h;
    vv_revjul(jd0, calendar, &y, &m, &d, &h);
    if (y != year || m != month || d != day) return VV_INVALID;   /* no such date */
    const int i = leap_index(jd0);
    if (second >= 60) {
        /* Only 23:59:60 on a day followed by a new offset exists. */
        const int next = leap_index(jd0 + 1);
        if (hour != 23 || minute != 59 || i < 0 || next != i + 1 || leap_seconds[next].offset != leap_seconds[i].offset + 1) return VV_INVALID;
    }
    if (i < 0) {
        /* Before 1972 UTC followed UT1 within a fraction of a second. */
        out[1] = jd0 + (hour + minute / 60.0 + second / 3600) / 24;
        double dt;
        vv_delta_t(out[1], &dt);
        out[0] = out[1] + dt / 86400;
        return VV_OK;
    }
    const double tai_utc = leap_seconds[i].offset;
    out[0] = jd0 + (hour * 3600.0 + minute * 60.0 + second + tai_utc + 32.184) / 86400;
    out[1] = ut_of_tt(out[0]);
    return VV_OK;
}

VV_EXPORT int vv_jd_to_utc(double jd_tt, int calendar, int *year, int *month, int *day,
                           int *hour, int *minute, double *second) {
    if (!year || !month || !day || !hour || !minute || !second || !isfinite(jd_tt))
        return VV_INVALID;
    double utc = jd_tt - (leap_seconds[0].offset + 32.184) / 86400;
    if (utc < leap_seconds[0].jd) {
        utc = ut_of_tt(jd_tt);
    } else {
        int i = LEAP_COUNT - 1;
        while (i > 0 && jd_tt - (leap_seconds[i].offset + 32.184) / 86400 < leap_seconds[i].jd)
            --i;
        utc = jd_tt - (leap_seconds[i].offset + 32.184) / 86400;
        /* Inside an inserted second the clock reads 23:59:60. */
        if (i + 1 < LEAP_COUNT) {
            const double boundary = leap_seconds[i + 1].jd;
            const double start = boundary + (leap_seconds[i].offset + 32.184) / 86400;
            const double stop = boundary + (leap_seconds[i + 1].offset + 32.184) / 86400;
            if (jd_tt >= start && jd_tt < stop) {
                double unused;
                if (vv_revjul(boundary - 1, calendar, year, month, day, &unused)) return VV_INVALID;
                *hour = 23;
                *minute = 59;
                *second = 60 + fmin((jd_tt - start) * 86400, 0.999999);
                return VV_OK;
            }
        }
    }
    double h;
    if (vv_revjul(utc, calendar, year, month, day, &h))
        return VV_INVALID;
    double s = h * 3600;
    /* Round to 1 µs so 12:00:00 does not print as 11:59:59.999999. */
    s = floor(s * 1e6 + 0.5) / 1e6;
    if (s >= 86400) {
        /* Rounded up into the next day. */
        if (vv_revjul(floor(utc + 0.5) + 0.5, calendar, year, month, day, &h))
            return VV_INVALID;
        s -= 86400;
    }
    *hour = (int)(s / 3600);
    s -= *hour * 3600.0;
    *minute = (int)(s / 60);
    *second = s - *minute * 60.0;
    return VV_OK;
}

VV_EXPORT int vv_lmt_to_lat(double jd_lmt, double lon, double *jd_lat) {
    if (!jd_lat || !isfinite(jd_lmt) || !isfinite(lon) || fabs(lon) > 180) return VV_INVALID;
    double e;
    if (vv_equation_of_time(jd_lmt - lon / 360, &e)) return VV_INVALID;
    *jd_lat = jd_lmt + e / 1440;
    return VV_OK;
}

VV_EXPORT int vv_lat_to_lmt(double jd_lat, double lon, double *jd_lmt) {
    if (!jd_lmt || !isfinite(jd_lat) || !isfinite(lon) || fabs(lon) > 180) return VV_INVALID;
    double lmt = jd_lat, e;
    for (int i = 0; i < 4; ++i) {
        if (vv_equation_of_time(lmt - lon / 360, &e)) return VV_INVALID;
        lmt = jd_lat - e / 1440;
    }
    *jd_lmt = lmt;
    return VV_OK;
}

/* Refraction in degrees. Saemundsson (true to apparent) and Bennett
 * (apparent to true), scaled for pressure and temperature, each refined
 * so the two directions invert each other. */
static double saemundsson(double h) { return 1.02 / tan((h + 10.3 / (h + 5.11)) * VV_RAD) / 60; }
static double bennett(double h) { return 1 / tan((h + 7.31 / (h + 4.4)) * VV_RAD) / 60; }

VV_EXPORT int vv_refraction(double altitude, double pressure_hpa, double temperature_c,
                            int direction, double *out) {
    if (!out || !isfinite(altitude) || fabs(altitude) > 90 || !isfinite(pressure_hpa) ||
        pressure_hpa < 0 || !isfinite(temperature_c) || temperature_c <= -273.0 ||
        (direction != VV_TRUE_TO_APPARENT && direction != VV_APPARENT_TO_TRUE))
        return VV_INVALID;
    const double k = pressure_hpa / 1010 * 283 / (273 + temperature_c);
    if (!isfinite(k)) return VV_INVALID;
    if (direction == VV_TRUE_TO_APPARENT) {
        /* Below about -1.9° (true) the object stays below the horizon. */
        if (altitude < -1.9 || k == 0) { *out = altitude; return VV_OK; }
        double app = altitude + k * saemundsson(altitude);
        for (int i = 0; i < 3; ++i) app = altitude + k * bennett(fmax(app, -1.9));
        if (!isfinite(app) || fabs(app) > 90) return VV_INVALID;
        *out = app;
    } else {
        if (altitude < -1.7 || k == 0) { *out = altitude; return VV_OK; }
        const double value = altitude - k * bennett(altitude);
        if (!isfinite(value) || fabs(value) > 90) return VV_INVALID;
        *out = value;
    }
    return VV_OK;
}

VV_EXPORT int vv_horizontal_to_equatorial(double jd, double lat, double lon, double azimuth,
                                          double altitude, double out[2]) {
    if (!out || !isfinite(jd) || !isfinite(lat) || fabs(lat) > 90 || !isfinite(lon) ||
        fabs(lon) > 180 || !isfinite(azimuth) || !isfinite(altitude) || fabs(altitude) > 90)
        return VV_INVALID;
    const double theta = vv_apparent_sidereal_time(jd, lon);
    if (!isfinite(theta)) return VV_INVALID;
    const double phi = lat * VV_RAD, a = azimuth * VV_RAD, h = altitude * VV_RAD;
    const double dec = asin(fmax(-1, fmin(1, sin(phi) * sin(h) + cos(phi) * cos(h) * cos(a))));
    const double ha = atan2(-sin(a) * cos(h), cos(phi) * sin(h) - sin(phi) * cos(h) * cos(a));
    out[0] = vv_wrap(theta / VV_RAD - ha / VV_RAD);
    out[1] = dec / VV_RAD;
    return VV_OK;
}

VV_EXPORT int vv_equatorial_to_horizontal(double jd, double lat, double lon, double ra,
                                          double dec, double out[2]) {
    if (!out || !isfinite(jd) || !isfinite(lat) || fabs(lat) > 90 || !isfinite(lon) ||
        fabs(lon) > 180 || !isfinite(ra) || !isfinite(dec) || fabs(dec) > 90)
        return VV_INVALID;
    const double theta = vv_apparent_sidereal_time(jd, lon);
    if (!isfinite(theta)) return VV_INVALID;
    const double phi = lat * VV_RAD, d = dec * VV_RAD;
    const double ha = theta - ra * VV_RAD;
    const double alt = asin(fmax(-1, fmin(1, sin(phi) * sin(d) + cos(phi) * cos(d) * cos(ha))));
    const double az = atan2(-cos(d) * sin(ha), sin(d) * cos(phi) - cos(d) * sin(phi) * cos(ha));
    out[0] = vv_wrap(az / VV_RAD);
    out[1] = alt / VV_RAD;
    return VV_OK;
}

VV_EXPORT int vv_cotrans(double lon, double lat, double eps, double out[2]) {
    if (!out || !isfinite(lon) || !isfinite(lat) || fabs(lat) > 90 || !isfinite(eps))
        return VV_INVALID;
    const double l = lon * VV_RAD, b = lat * VV_RAD, e = eps * VV_RAD;
    const double x = cos(b) * cos(l), y = cos(b) * sin(l), z = sin(b);
    const double y2 = y * cos(e) + z * sin(e), z2 = -y * sin(e) + z * cos(e);
    out[0] = vv_wrap(atan2(y2, x) / VV_RAD);
    out[1] = asin(fmax(-1, fmin(1, z2))) / VV_RAD;
    return VV_OK;
}
