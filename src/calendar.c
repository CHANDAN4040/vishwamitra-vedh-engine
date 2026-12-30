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
    /* Beyond 1e8 days (as vv_revjul) the day number loses its units digit. */
    if (!weekday || !isfinite(jd) || fabs(jd) > 1e8) return VV_INVALID;
    /* 0 = Monday ... 6 = Sunday, as in Swiss Ephemeris. */
    const double days = floor(jd + 0.5);
    *weekday = (int)(days - 7 * floor(days / 7));
    return VV_OK;
}

/* --- Other civil calendars ---------------------------------------------- */

/* Day number (Julian day at noon) of a proleptic Gregorian date. */
static long gregorian_day(int y, int m, int d) {
    return (long)floor(julian_day(y, m, d, 12, 1) + 0.5);
}

/* Inverse calendars cover all dates accepted by vv_julday. */
static int gregorian_of(long n, int out[3]) {
    if (n < gregorian_day(-100000, 1, 1) || n > gregorian_day(100000, 12, 31))
        return VV_INVALID;
    int y, m, d;
    double h;
    vv_revjul((double)n, VV_GREGORIAN_CALENDAR, &y, &m, &d, &h);
    out[0] = y;
    out[1] = m;
    out[2] = d;
    return VV_OK;
}

static int gleap(int y) { return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0); }

/* Indian national calendar (Calendar Reform Committee, 1957): Saka year =
 * Gregorian year - 78 from Chaitra 1, which is 22 March (21 March in a
 * Gregorian leap year); Chaitra has 30 days (31 in a leap year), Vaisakha
 * to Bhadra 31, Asvina to Phalguna 30. */
static int national_month_length(int saka, int month) {
    if (month == 1) return gleap(saka + 78) ? 31 : 30;
    return month <= 6 ? 31 : 30;
}

static long national_new_year(int saka) {
    const int g = saka + 78;
    return gregorian_day(g, 3, gleap(g) ? 21 : 22);
}

VV_EXPORT int vv_national_from_gregorian(int year, int month, int day, double out[3]) {
    double jd;
    if (!out || vv_julday(year, month, day, 12, VV_GREGORIAN_CALENDAR, &jd)) return VV_INVALID;
    const long n = (long)floor(jd + 0.5);
    int saka = year - 78;
    if (n < national_new_year(saka)) --saka;
    long rest = n - national_new_year(saka);
    int m = 1;
    while (rest >= national_month_length(saka, m)) rest -= national_month_length(saka, m++);
    out[0] = saka;
    out[1] = m;
    out[2] = rest + 1;
    return VV_OK;
}

VV_EXPORT int vv_national_to_gregorian(int year, int month, int day, double out[3]) {
    if (!out || month < 1 || month > 12 || year < -100079 || year > 99922 || day < 1 ||
        day > national_month_length(year, month))
        return VV_INVALID;
    long n = national_new_year(year) + day - 1;
    for (int m = 1; m < month; ++m) n += national_month_length(year, m);
    int g[3];
    if (gregorian_of(n, g)) return VV_INVALID;
    for (int i = 0; i < 3; ++i) out[i] = g[i];
    return VV_OK;
}

/* Tabular Islamic (Hijri) calendar: months of 30 and 29 days alternately,
 * Dhu al-Hijjah 30 in the 11 leap years 2, 5, 7, 10, 13, 16, 18, 21, 24,
 * 26, 29 of each 30-year cycle; 1 Muharram 1 AH = 16 July 622 (Julian),
 * JD 1948439.5 (the civil or "Friday" epoch). Religious observance by
 * moon sighting can differ by a day or two. */
static const long hijri_epoch = 1948440;   /* day number of 1 Muharram 1 */

static long hijri_day(int y, int m, int d) {
    return d + (long)ceil(29.5 * (m - 1)) + (y - 1) * 354L + (long)floor((3 + 11.0 * y) / 30) +
           hijri_epoch - 1;
}

VV_EXPORT int vv_hijri_from_gregorian(int year, int month, int day, double out[3]) {
    double jd;
    if (!out || vv_julday(year, month, day, 12, VV_GREGORIAN_CALENDAR, &jd)) return VV_INVALID;
    const long n = (long)floor(jd + 0.5);
    int y = (int)floor((30.0 * (n - hijri_epoch) + 10646) / 10631);
    int m = (int)fmin(12, ceil((n - (29 + hijri_day(y, 1, 1))) / 29.5) + 1);
    if (m < 1) m = 1;
    out[0] = y;
    out[1] = m;
    out[2] = (double)(n - hijri_day(y, m, 1) + 1);
    return VV_OK;
}

VV_EXPORT int vv_hijri_to_gregorian(int year, int month, int day, double out[3]) {
    if (!out || month < 1 || month > 12 || year < -104000 || year > 104000) return VV_INVALID;
    /* Leap when (11 y + 14) mod 30 < 11, with a mathematical (never
     * negative) remainder, so years before 1 AH count too. */
    const int leap = ((11 * year + 14) % 30 + 30) % 30 < 11;
    const int length = month == 12 ? 29 + leap : 30 - (month + 1) % 2;
    if (day < 1 || day > length) return VV_INVALID;
    int g[3];
    if (gregorian_of(hijri_day(year, month, day), g)) return VV_INVALID;
    for (int i = 0; i < 3; ++i) out[i] = g[i];
    return VV_OK;
}

/* Nanakshahi calendar (Pal Singh Purewal, adopted 2003): year = Gregorian
 * year - 1468 from Chet 1 = 14 March; Chet to Sawan 31 days, Bhadon to
 * Phagun 30, Phagun 31 in the year that holds a Gregorian 29 February. */
static int nanakshahi_month_length(int ns, int month) {
    if (month == 12) return gleap(ns + 1469) ? 31 : 30;
    return month <= 5 ? 31 : 30;
}

VV_EXPORT int vv_nanakshahi_from_gregorian(int year, int month, int day, double out[3]) {
    double jd;
    if (!out || vv_julday(year, month, day, 12, VV_GREGORIAN_CALENDAR, &jd)) return VV_INVALID;
    const long n = (long)floor(jd + 0.5);
    int ns = year - 1468;
    if (n < gregorian_day(ns + 1468, 3, 14)) --ns;
    long rest = n - gregorian_day(ns + 1468, 3, 14);
    int m = 1;
    while (rest >= nanakshahi_month_length(ns, m)) rest -= nanakshahi_month_length(ns, m++);
    out[0] = ns;
    out[1] = m;
    out[2] = rest + 1;
    return VV_OK;
}

VV_EXPORT int vv_nanakshahi_to_gregorian(int year, int month, int day, double out[3]) {
    if (!out || month < 1 || month > 12 || year < -101469 || year > 98532 ||
        day < 1 || day > nanakshahi_month_length(year, month))
        return VV_INVALID;
    long n = gregorian_day(year + 1468, 3, 14) + day - 1;
    for (int m = 1; m < month; ++m) n += nanakshahi_month_length(year, m);
    int g[3];
    if (gregorian_of(n, g)) return VV_INVALID;
    for (int i = 0; i < 3; ++i) out[i] = g[i];
    return VV_OK;
}

/* --- Historical switch from the Julian to the Gregorian calendar -------- */

/* First Gregorian day (year, month, day, Gregorian) in each region. */
static const int switch_dates[][3] = {
    [VV_SWITCH_ROME] = {1582, 10, 15},     /* Italy, Spain, Portugal, Poland */
    [VV_SWITCH_FRANCE] = {1582, 12, 20},
    [VV_SWITCH_BRITAIN] = {1752, 9, 14},   /* Britain and its colonies, British India */
    [VV_SWITCH_SWEDEN] = {1753, 3, 1},
    [VV_SWITCH_JAPAN] = {1873, 1, 1},
    [VV_SWITCH_CHINA] = {1912, 1, 1},
    [VV_SWITCH_RUSSIA] = {1918, 2, 14},
    [VV_SWITCH_GREECE] = {1923, 3, 1},
    [VV_SWITCH_TURKEY] = {1926, 1, 1},
};

VV_EXPORT int vv_gregorian_switch(int region, double *jd) {
    if (!jd || region < VV_SWITCH_ROME || region > VV_SWITCH_TURKEY) return VV_INVALID;
    *jd = julian_day(switch_dates[region][0], switch_dates[region][1], switch_dates[region][2], 0, 1);
    return VV_OK;
}

VV_EXPORT int vv_julday_switch(int year, int month, int day, double hour, double first_gregorian,
                               double *jd) {
    if (!jd || !isfinite(first_gregorian)) return VV_INVALID;
    double g, j;
    if (vv_julday(year, month, day, hour, VV_GREGORIAN_CALENDAR, &g) == VV_OK &&
        g >= first_gregorian) {
        *jd = g;
        return VV_OK;
    }
    if (vv_julday(year, month, day, hour, VV_JULIAN_CALENDAR, &j) == VV_OK &&
        j < first_gregorian) {
        *jd = j;
        return VV_OK;
    }
    return VV_INVALID;   /* a date the switch skipped, or not a date */
}

VV_EXPORT int vv_revjul_switch(double jd, double first_gregorian, int *year, int *month, int *day,
                               double *hour) {
    if (!isfinite(first_gregorian)) return VV_INVALID;
    return vv_revjul(jd, jd >= first_gregorian ? VV_GREGORIAN_CALENDAR : VV_JULIAN_CALENDAR, year,
                     month, day, hour);
}
