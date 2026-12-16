/* Civil calendar conversion: Julian day from a calendar date and back, in
 * the Gregorian, Julian or historical (Julian before 15 October 1582)
 * calendar. Astronomical year numbering: 1 BC is year 0. */
#include "internal.h"

#include <math.h>

/* First Gregorian day: 15 October 1582 = JD 2299160.5. */
static const double gregorian_start = 2299160.5;

static int gregorian_date(int year, int month, int day) {
    if (year != 1582) return year > 1582;
    if (month != 10) return month > 10;
    return day >= 15;
}

static int days_in_month(int year, int month, int gregorian) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month != 2) return days[month - 1];
    const int leap = gregorian
        ? (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0))
        : ((year % 4 + 4) % 4 == 0);
    return 28 + leap;
}

static double julian_day(int year, int month, int day, double hour, int gregorian) {
    if (month <= 2) {
        year -= 1;
        month += 12;
    }
    double b = 0;
    if (gregorian) {
        const double a = floor(year / 100.0);
        b = 2 - a + floor(a / 4);
    }
    return floor(365.25 * (year + 4716)) + floor(30.6001 * (month + 1)) +
           day + b - 1524.5 + hour / 24;
}

VV_EXPORT int vv_julday(int year, int month, int day, double hour, int calendar,
                        double *jd) {
    if (!jd || !isfinite(hour) || hour < 0 || hour >= 24 || month < 1 || month > 12 ||
        year < -100000 || year > 100000 || calendar < VV_JULIAN_CALENDAR ||
        calendar > VV_HISTORICAL_CALENDAR)
        return VV_INVALID;
    int gregorian = calendar == VV_GREGORIAN_CALENDAR;
    if (calendar == VV_HISTORICAL_CALENDAR) {
        /* 5 to 14 October 1582 never happened in the historical calendar. */
        if (year == 1582 && month == 10 && day > 4 && day < 15) return VV_INVALID;
        gregorian = gregorian_date(year, month, day);
    }
    if (day < 1 || day > days_in_month(year, month, gregorian)) return VV_INVALID;
    *jd = julian_day(year, month, day, hour, gregorian);
    return VV_OK;
}

VV_EXPORT int vv_revjul(double jd, int calendar, int *year, int *month, int *day,
                        double *hour) {
    if (!year || !month || !day || !hour || !isfinite(jd) || fabs(jd) > 1e8 ||
        calendar < VV_JULIAN_CALENDAR || calendar > VV_HISTORICAL_CALENDAR)
        return VV_INVALID;
    const int gregorian = calendar == VV_GREGORIAN_CALENDAR ||
        (calendar == VV_HISTORICAL_CALENDAR && jd >= gregorian_start);
    const double shifted = jd + 0.5;
    const double z = floor(shifted);
    double f = shifted - z;
    double a = z;
    if (gregorian) {
        const double alpha = floor((z - 1867216.25) / 36524.25);
        a = z + 1 + alpha - floor(alpha / 4);
    }
    const double b = a + 1524;
    const double c = floor((b - 122.1) / 365.25);
    const double d = floor(365.25 * c);
    const double e = floor((b - d) / 30.6001);
    *day = (int)(b - d - floor(30.6001 * e));
    *month = (int)(e < 14 ? e - 1 : e - 13);
    *year = (int)(*month > 2 ? c - 4716 : c - 4715);
    *hour = f * 24;
    if (*hour >= 24) *hour = nextafter(24.0, 0.0);
    return VV_OK;
}

VV_EXPORT int vv_day_of_week(double jd, int *weekday) {
    if (!weekday || !isfinite(jd)) return VV_INVALID;
    /* 0 = Monday ... 6 = Sunday, as in Swiss Ephemeris. */
    const double days = floor(jd + 0.5);
    *weekday = (int)(days - 7 * floor(days / 7));
    return VV_OK;
}
