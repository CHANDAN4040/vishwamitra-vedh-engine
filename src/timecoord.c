/* Time scales and coordinate conversions: UTC with leap seconds, local
 * mean and apparent time, refraction in both directions, horizontal to
 * equatorial and back, and the ecliptic/equatorial rotation. */
#include "internal.h"
#include <math.h>
#include <stddef.h>

/* Geocentric TDB-TT approximation in seconds, using the seven-term
 * periodic expression in USNO Circular 179, equation 2.6.
 * Not a full Fairhead-Bretagnon model; no observer-dependent terms.
 * Keep the correction in seconds to avoid single-JD cancellation.
 * Internal only until the data-pack time scale is verified. */
double vv_tdb_minus_tt(double tt) {
    if (!isfinite(tt)) return NAN;
    const double t = (tt - VV_J2000) / 36525.0;
    return 0.001657 * sin(628.3076 * t + 6.2401)
         + 0.000022 * sin(575.3385 * t + 4.2970)
         + 0.000014 * sin(1256.6152 * t + 6.1969)
         + 0.000005 * sin(606.9777 * t + 4.0212)
         + 0.000005 * sin(52.9691 * t + 0.4444)
         + 0.000002 * sin(21.3299 * t + 5.5431)
         + 0.000010 * t * sin(628.3076 * t + 4.2490);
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
        double jd;
        vv_julday(*year, *month, *day, 24, calendar, &jd);
        vv_revjul(jd, calendar, year, month, day, &h);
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
        pressure_hpa < 0 || !isfinite(temperature_c) || temperature_c <= -273.15 ||
        (direction != VV_TRUE_TO_APPARENT && direction != VV_APPARENT_TO_TRUE))
        return VV_INVALID;
    const double k = pressure_hpa / 1010 * 283 / (273 + temperature_c);
    if (direction == VV_TRUE_TO_APPARENT) {
        /* Below about -1.9° (true) the object stays below the horizon. */
        if (altitude < -1.9 || k == 0) { *out = altitude; return VV_OK; }
        double app = altitude + k * saemundsson(altitude);
        for (int i = 0; i < 3; ++i) app = altitude + k * bennett(fmax(app, -1.9));
        *out = app;
    } else {
        if (altitude < -1.7 || k == 0) { *out = altitude; return VV_OK; }
        *out = altitude - k * bennett(altitude);
    }
    return VV_OK;
}

VV_EXPORT int vv_horizontal_to_equatorial(double jd, double lat, double lon, double azimuth,
                                          double altitude, double out[2]) {
    if (!out || !isfinite(jd) || !isfinite(lat) || fabs(lat) > 90 || !isfinite(lon) ||
        fabs(lon) > 180 || !isfinite(azimuth) || !isfinite(altitude) || fabs(altitude) > 90)
        return VV_INVALID;
    const double phi = lat * VV_RAD, a = azimuth * VV_RAD, h = altitude * VV_RAD;
    const double dec = asin(fmax(-1, fmin(1, sin(phi) * sin(h) + cos(phi) * cos(h) * cos(a))));
    const double ha = atan2(-sin(a) * cos(h), cos(phi) * sin(h) - sin(phi) * cos(h) * cos(a));
    out[0] = vv_wrap(vv_apparent_sidereal_time(jd, lon) / VV_RAD - ha / VV_RAD);
    out[1] = dec / VV_RAD;
    return VV_OK;
}

VV_EXPORT int vv_equatorial_to_horizontal(double jd, double lat, double lon, double ra,
                                          double dec, double out[2]) {
    if (!out || !isfinite(jd) || !isfinite(lat) || fabs(lat) > 90 || !isfinite(lon) ||
        fabs(lon) > 180 || !isfinite(ra) || !isfinite(dec) || fabs(dec) > 90)
        return VV_INVALID;
    const double phi = lat * VV_RAD, d = dec * VV_RAD;
    const double ha = vv_apparent_sidereal_time(jd, lon) - ra * VV_RAD;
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
