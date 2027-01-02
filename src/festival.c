/* Hindu festivals: the civil day on which a tithi of a lunar month is
 * observed, by the time of day its rite belongs to (karmakala).
 *
 * The rule (Nirnaya Sindhu and Dharma Sindhu, as panchangas apply it): a
 * festival falls on the day whose karmakala the tithi covers. When it
 * covers the karmakala of two days, the festival's rule chooses the first
 * (purva-viddha) or the second (para-viddha); when it covers neither (a
 * tithi that begins and ends between two karmakalas), the day on which it
 * covers more of the karmakala, else the day it begins. Months are amanta
 * and named as vv_lunar_month names them; a nija month is taken over its
 * adhik namesake unless asked. Days run sunrise to sunrise at the site.
 *
 * Karmakalas: sunrise (udaya), the five parts of the day (pratah,
 * sangava, madhyahna, aparahna, sayahna; madhyahna and aparahna are the
 * third and fourth fifths), pradosha (sunset and the first fifth of the
 * night), nishita (the eighth of the fifteen muhurtas of the night) and
 * arunodaya (the four ghatikas, 96 minutes scaled to the night, before
 * sunrise), and moonrise. */
#include "internal.h"

#include <math.h>
#include <stdlib.h>

/* The karmakala window [from, to] of the Hindu day starting at sunrise
 * (day[0] sunrise, day[1] sunset, day[2] next sunrise). */
static int kala_window(int kala, const double day[12], double lat, double lon, double out[2]) {
    const double rise = day[0], set = day[1], next = day[2];
    if (!isfinite(set)) return VV_NO_EVENT;
    const double daylen = set - rise, night = next - set;
    switch (kala) {
    case VV_KALA_SUNRISE: out[0] = out[1] = rise; return VV_OK;
    case VV_KALA_PURVAHNA: out[0] = rise; out[1] = rise + daylen / 2; return VV_OK;
    case VV_KALA_MADHYAHNA: out[0] = rise + daylen * 2 / 5; out[1] = rise + daylen * 3 / 5; return VV_OK;
    case VV_KALA_APARAHNA: out[0] = rise + daylen * 3 / 5; out[1] = rise + daylen * 4 / 5; return VV_OK;
    case VV_KALA_PRADOSHA: out[0] = set; out[1] = set + night / 5; return VV_OK;
    case VV_KALA_NISHITA: out[0] = set + night * 7 / 15; out[1] = set + night * 8 / 15; return VV_OK;
    case VV_KALA_ARUNODAYA:
        /* Before this day's sunrise: four ghatikas of the previous night,
         * taken as 4/30 of this night's length. */
        out[0] = rise - night * 4 / 30;
        out[1] = rise;
        return VV_OK;
    case VV_KALA_MOONRISE: {
        double t;
        const int status = vv_rise_transit(rise - 0.25, lat, lon, VV_MOON, VV_RISE, 0, 0, &t);
        if (status) return status;
        if (t < rise - 0.25 || t > next + 0.25) return VV_NO_EVENT;
        /* The moonrise of this civil evening: the first after sunrise - 6 h
         * that is not before noon of the next morning. */
        if (t < rise) {
            double t2;
            if (vv_rise_transit(t + 0.01, lat, lon, VV_MOON, VV_RISE, 0, 0, &t2) == VV_OK &&
                t2 < next)
                t = t2;
        }
        out[0] = out[1] = t;
        return VV_OK;
    }
    default: return VV_INVALID;
    }
}

/* Time of [a, b] within [from, to]; an instant counts as covered with a
 * nominal length of one minute. */
static double cover(double a, double b, const double w[2]) {
    if (w[0] == w[1]) return (w[0] >= a && w[0] < b) ? 1.0 / 1440 : 0;
    const double lo = fmax(a, w[0]), hi = fmin(b, w[1]);
    return hi > lo ? hi - lo : 0;
}

/* Local civil date of a UT moment at a time zone (hours east). */
static void local_date(double jd, double tz, double out[3]) {
    int y, m, d;
    double h;
    vv_revjul(jd + tz / 24, VV_GREGORIAN_CALENDAR, &y, &m, &d, &h);
    out[0] = y;
    out[1] = m;
    out[2] = d;
}

/* The observance of one tithi span [ts, te]: fills out as
 * vv_tithi_observance. */
static int observe_span(double ts, double te, int kala, int rule, double lat, double lon,
                        int mode, double tz, double out[8]) {
    /* The Hindu days around the span: the day holding its start, and the
     * next two (a tithi lasts at most about 26 hours). */
    double days[4][12], win[4][2], c[4];
    int have[4];
    double start_date[3];
    local_date(ts, tz, start_date);
    double base;
    if (vv_julday((int)start_date[0], (int)start_date[1], (int)start_date[2], 12 - tz,
                  VV_GREGORIAN_CALENDAR, &base))
        return VV_INVALID;
    int n = 0;
    for (int k = -1; k <= 2; ++k, ++n) {
        have[n] = vv_hindu_day(base + k, lat, lon, mode, days[n]) == VV_OK &&
                  kala_window(kala, days[n], lat, lon, win[n]) == VV_OK;
        c[n] = have[n] ? cover(ts, te, win[n]) : 0;
    }
    int first = -1, second = -1, best = -1;
    for (int k = 0; k < n; ++k) {
        if (c[k] <= 0) continue;
        if (first < 0) first = k;
        else if (second < 0) second = k;
        if (best < 0 || c[k] > c[best]) best = k;
    }
    int pick;
    if (first < 0) {
        /* Covers no karmakala: the day whose sunrise the tithi holds (udaya
         * tithi), else the day it begins in. */
        pick = -1;
        for (int k = 0; k < n && pick < 0; ++k)
            if (have[k] && days[k][0] >= ts && days[k][0] < te) pick = k;
        for (int k = 0; k < n && pick < 0; ++k)
            if (have[k] && days[k][0] <= ts && ts < days[k][2]) pick = k;
        if (pick < 0) return VV_NO_EVENT;
    } else if (second < 0) {
        pick = first;
    } else if (rule == VV_OBSERVE_FIRST) {
        pick = first;
    } else if (rule == VV_OBSERVE_SECOND) {
        pick = second;
    } else {   /* VV_OBSERVE_GREATER: the day it covers more of; ties the first */
        pick = c[second] > c[first] ? second : first;
    }
    local_date(days[pick][0], tz, out);
    out[3] = days[pick][0];
    out[4] = ts;
    out[5] = te;
    out[6] = win[pick][0];
    out[7] = win[pick][1];
    return VV_OK;
}

VV_EXPORT int vv_tithi_observance(int year, int month, int tithi, int kala, int rule, int flags,
                                  double lat, double lon, double tz, int mode, double out[8]) {
    if (!out || month < 1 || month > 12 || tithi < 1 || tithi > 30 || kala < VV_KALA_SUNRISE ||
        kala > VV_KALA_MOONRISE || rule < VV_OBSERVE_FIRST || rule > VV_OBSERVE_GREATER ||
        (flags != 0 && flags != VV_OBSERVE_ADHIK && flags != VV_OBSERVE_KSHAYA) ||
        !isfinite(lat) || fabs(lat) > 90 || !isfinite(lon) ||
        !isfinite(tz) || fabs(tz) > 14)
        return VV_INVALID;
    /* Every span of the tithi from mid-December of the year before to mid-
     * January after; keep the one in the month asked whose observance
     * falls in the civil year. */
    double t, end;
    if (vv_julday(year - 1, 12, 1, 0, VV_GREGORIAN_CALENDAR, &t) ||
        vv_julday(year + 1, 2, 1, 0, VV_GREGORIAN_CALENDAR, &end))
        return VV_INVALID;
    while (t < end) {
        double span[2];
        const int status = vv_next_panchang(VV_LIMB_TITHI, tithi, mode, t, end, span);
        if (status == VV_NO_EVENT) break;
        if (status) return status;
        /* Classify the tithi at its midpoint. A two-ingress lunation
         * carries both the primary and dropped names for observances.
         * An adhik request still requires an actual intercalary month. */
        double lm[12];
        if (vv_lunar_month(0.5 * (span[0] + span[1]), mode, lm)) return VV_INVALID;
        const int named = (int)lm[0] == month, dropped = (int)lm[4] == month;
        int match = lm[1] == 0 && (named || dropped);
        if (flags == VV_OBSERVE_ADHIK) match = lm[1] != 0 && named;
        if (flags == VV_OBSERVE_KSHAYA) match = dropped;
        if (match) {
            double o[8];
            const int s = observe_span(span[0], span[1], kala, rule, lat, lon, mode, tz, o);
            if (s == VV_OK && (int)o[0] == year) {
                for (int i = 0; i < 8; ++i) out[i] = o[i];
                return VV_OK;
            }
        }
        t = span[1] + 1;
    }
    return VV_NO_EVENT;
}

/* Preset festivals: amanta month and tithi (1-15 Shukla, 16-30 Krishna; a
 * Krishna paksha festival named in the purnimanta month m is amanta m - 1),
 * karmakala and rule. */
static const struct {
    int month, tithi, kala, rule;
} presets[] = {
    [VV_FEST_VASANT_PANCHAMI] = {11, 5, VV_KALA_PURVAHNA, VV_OBSERVE_FIRST},
    [VV_FEST_MAHA_SHIVARATRI] = {11, 29, VV_KALA_NISHITA, VV_OBSERVE_FIRST},
    [VV_FEST_HOLIKA_DAHAN] = {12, 15, VV_KALA_PRADOSHA, VV_OBSERVE_FIRST},
    [VV_FEST_HOLI] = {12, 15, VV_KALA_PRADOSHA, VV_OBSERVE_FIRST},   /* next day */
    [VV_FEST_CHAITRA_NAVRATRI] = {1, 1, VV_KALA_SUNRISE, VV_OBSERVE_FIRST},
    [VV_FEST_RAMA_NAVAMI] = {1, 9, VV_KALA_MADHYAHNA, VV_OBSERVE_FIRST},
    [VV_FEST_HANUMAN_JAYANTI] = {1, 15, VV_KALA_SUNRISE, VV_OBSERVE_FIRST},
    [VV_FEST_AKSHAYA_TRITIYA] = {2, 3, VV_KALA_PURVAHNA, VV_OBSERVE_FIRST},
    [VV_FEST_BUDDHA_PURNIMA] = {2, 15, VV_KALA_SUNRISE, VV_OBSERVE_FIRST},
    [VV_FEST_GURU_PURNIMA] = {4, 15, VV_KALA_SUNRISE, VV_OBSERVE_FIRST},
    [VV_FEST_NAG_PANCHAMI] = {5, 5, VV_KALA_SUNRISE, VV_OBSERVE_FIRST},
    [VV_FEST_RAKSHA_BANDHAN] = {5, 15, VV_KALA_APARAHNA, VV_OBSERVE_FIRST},
    [VV_FEST_JANMASHTAMI] = {5, 23, VV_KALA_NISHITA, VV_OBSERVE_FIRST},
    [VV_FEST_GANESH_CHATURTHI] = {6, 4, VV_KALA_MADHYAHNA, VV_OBSERVE_FIRST},
    [VV_FEST_ANANT_CHATURDASHI] = {6, 14, VV_KALA_SUNRISE, VV_OBSERVE_FIRST},
    [VV_FEST_SHARAD_NAVRATRI] = {7, 1, VV_KALA_SUNRISE, VV_OBSERVE_FIRST},
    [VV_FEST_DURGA_ASHTAMI] = {7, 8, VV_KALA_SUNRISE, VV_OBSERVE_FIRST},
    [VV_FEST_DUSSEHRA] = {7, 10, VV_KALA_APARAHNA, VV_OBSERVE_FIRST},
    [VV_FEST_SHARAD_PURNIMA] = {7, 15, VV_KALA_PRADOSHA, VV_OBSERVE_FIRST},
    [VV_FEST_KARWA_CHAUTH] = {7, 19, VV_KALA_MOONRISE, VV_OBSERVE_FIRST},
    [VV_FEST_DHANTERAS] = {7, 28, VV_KALA_PRADOSHA, VV_OBSERVE_FIRST},
    [VV_FEST_DIWALI] = {7, 30, VV_KALA_PRADOSHA, VV_OBSERVE_GREATER},
    [VV_FEST_GOVARDHAN_PUJA] = {8, 1, VV_KALA_SUNRISE, VV_OBSERVE_FIRST},
    [VV_FEST_BHAI_DOOJ] = {8, 2, VV_KALA_APARAHNA, VV_OBSERVE_GREATER},
    [VV_FEST_CHHATH] = {8, 6, VV_KALA_SUNRISE, VV_OBSERVE_FIRST},
    [VV_FEST_KARTIKA_PURNIMA] = {8, 15, VV_KALA_SUNRISE, VV_OBSERVE_FIRST},
    [VV_FEST_DURGA_SHASHTHI] = {7, 6, VV_KALA_PRADOSHA, VV_OBSERVE_FIRST},
    [VV_FEST_DURGA_SAPTAMI] = {7, 7, VV_KALA_SUNRISE, VV_OBSERVE_FIRST},
    [VV_FEST_BENGAL_MAHA_NAVAMI] = {7, 9, VV_KALA_SUNRISE, VV_OBSERVE_FIRST},
};

/* Three regional observances keyed to the solar month start, or a
 * nakshatra within it. The nakshatra presets use local sunrise. */
static int regional_festival(int festival, int year, double lat, double lon,
                             double tz, int mode, double out[8]) {
    if (year < -99999 || year > 99999 || !isfinite(tz) || fabs(tz) > 14) return VV_INVALID;
    const int onam = festival == VV_FEST_ONAM;
    const int pongal = festival == VV_FEST_PONGAL;
    const int scheme = onam ? VV_SOLAR_MALAYALAM : VV_SOLAR_TAMIL;
    const int month = onam ? 5 : 10;
    double start, end;
    if (vv_julday(year, onam ? 8 : 1, 1, 0, VV_GREGORIAN_CALENDAR, &start) ||
        vv_julday(year, onam ? 10 : 3, 1, 0, VV_GREGORIAN_CALENDAR, &end))
        return VV_INVALID;
    if (pongal) {
        double span[2], solar[7], day[12], noon;
        int status = vv_next_panchang(VV_LIMB_SUN_RASHI, month, mode, start, end, span);
        if (status) return status;
        /* Evaluate after the ingress to recover the regional first day. */
        if (vv_solar_date(span[0] + 2, lat, lon, tz, mode, scheme, solar) ||
            vv_julday((int)solar[3], (int)solar[4], (int)solar[5], 12 - tz,
                      VV_GREGORIAN_CALENDAR, &noon) ||
            vv_hindu_day(noon, lat, lon, mode, day)) return VV_INVALID;
        local_date(day[0], tz, out);
        out[3] = day[0];
        out[4] = span[0];
        out[5] = span[1];
        out[6] = out[7] = day[0];
        return VV_OK;
    }
    double best = INFINITY;
    while (start < end) {
        double span[2], day[8], solar[7];
        const int status = vv_next_panchang(VV_LIMB_NAKSHATRA, onam ? 22 : 8, mode, start, end, span);
        if (status == VV_NO_EVENT) break;
        if (status) return status;
        if (observe_span(span[0], span[1], VV_KALA_SUNRISE, VV_OBSERVE_FIRST, lat, lon, mode, tz, day) == VV_OK &&
            vv_solar_date(day[3] + 0.01, lat, lon, tz, mode, scheme, solar) == VV_OK &&
            (int)solar[1] == month && (int)day[0] == year) {
            double score = 0;
            if (!onam) {
                /* Adjacent Pushya spans can both fall in Thai. Choose the
                 * full moon of Thai, using the same sunrise day boundary. */
                double full, full_date[7];
                const int full_status = vv_next_alignment(VV_MOON, VV_SUN, 180, span[0] - 4,
                                                          span[1] + 4, &full);
                if (full_status == VV_INVALID) return VV_INVALID;
                if (full_status == VV_NO_EVENT) {
                    start = span[1] + 1;
                    continue;
                }
                if (vv_solar_date(full, lat, lon, tz, mode, scheme, full_date))
                    return VV_INVALID;
                /* At a boundary retain a valid Pushya day when the only
                 * nearby full moon belongs to a neighbouring solar month. */
                score = (int)full_date[1] == month ? 0 : 1;
            }
            if (score < best) {
                best = score;
                for (int i = 0; i < 8; ++i) out[i] = day[i];
            }
        }
        start = span[1] + 1;
    }
    return isfinite(best) ? VV_OK : VV_NO_EVENT;
}

/* Sunrise-based fasting profiles. Keep the Ashtami span even when the
 * tithi lies entirely between two sunrises and the fast falls on Navami. */
static int janmashtami(int festival, int year, double lat, double lon, double tz,
                        int mode, double out[8]) {
    const int status = vv_tithi_observance(year, 5, 23, VV_KALA_SUNRISE, VV_OBSERVE_FIRST,
                                           0, lat, lon, tz, mode, out);
    if (status) return status;
    double day[12];
    if (vv_hindu_day(out[3] + 0.01, lat, lon, mode, day)) return VV_NO_EVENT;
    const int skipped = out[3] < out[4];
    int later = skipped;
    if (!skipped && day[2] < out[5]) {
        later = 1;
        if (festival == VV_FEST_JANMASHTAMI_ISKCON) {
            double next[12], p[12];
            if (vv_hindu_day(day[2] + 0.01, lat, lon, mode, next)) return VV_NO_EVENT;
            /* Compare Rohini at sunrise, then at the middle of the night. */
            const double times[] = {day[0], next[0], (day[1] + day[2]) / 2,
                                    (next[1] + next[2]) / 2};
            int rohini[4];
            for (int i = 0; i < 4; ++i) {
                if (vv_panchang(times[i], mode, p)) return VV_INVALID;
                rohini[i] = (int)p[2] == 4;
            }
            if (rohini[0] != rohini[1]) later = rohini[1];
            else if (rohini[2] != rohini[3]) later = rohini[3];
            else {
                const int weekday = (int)floor(day[2] + tz / 24 + 1.5) % 7;
                later = weekday == 1 || weekday == 3;
            }
        }
    }
    if (later) {
        local_date(day[2], tz, out);
        out[3] = out[6] = out[7] = day[2];
    }
    return (int)out[0] == year ? VV_OK : VV_NO_EVENT;
}

VV_EXPORT int vv_festival(int festival, int year, double lat, double lon, double tz, int mode,
                          double out[8]) {
    if (!out || festival < VV_FEST_VASANT_PANCHAMI || festival >= VV_FEST_COUNT) return VV_INVALID;
    if (festival == VV_FEST_JANMASHTAMI_VAISHNAVA || festival == VV_FEST_JANMASHTAMI_ISKCON)
        return janmashtami(festival, year, lat, lon, tz, mode, out);
    if (festival >= VV_FEST_ONAM && festival <= VV_FEST_THAIPUSAM)
        return regional_festival(festival, year, lat, lon, tz, mode, out);
    const int status = vv_tithi_observance(year, presets[festival].month, presets[festival].tithi,
                                           presets[festival].kala, presets[festival].rule, 0,
                                           lat, lon, tz, mode, out);
    if (status) return status;
    if (festival == VV_FEST_HOLIKA_DAHAN || festival == VV_FEST_HOLI ||
        festival == VV_FEST_RAKSHA_BANDHAN) {
        /* Bhadra (Vishti karana, the first half of Purnima) is avoided:
         * when it fills the first day's karmakala, the rite moves to the
         * next day if Purnima lasts there at least six ghatikas after
         * sunrise (Raksha Bandhan) or three quarters of the day (Holika
         * Dahan, three prahars), as Dharma Sindhu has it. */
        const double bhadra_end = 0.5 * (out[4] + out[5]);
        if (bhadra_end >= fmin(out[5], out[7])) {   /* Bhadra holds all the covered part */
            double day[12], w[2];
            if (vv_hindu_day(out[3] + 1.001, lat, lon, mode, day)) return VV_INVALID;
            const double daylen = day[1] - day[0];
            const double need = festival == VV_FEST_RAKSHA_BANDHAN ? 0.1 : 0.75 * daylen;
            if (isfinite(daylen) && out[5] - day[0] >= need &&
                kala_window(presets[festival].kala, day, lat, lon, w) == VV_OK) {
                local_date(day[0], tz, out);
                out[3] = day[0];
                out[6] = w[0];
                out[7] = w[1];
            }
        }
    }
    if (festival != VV_FEST_HOLI) return VV_OK;
    /* Holi: the day after Holika Dahan. */
    double day[12];
    if (vv_hindu_day(out[3] + 1.001, lat, lon, mode, day)) return VV_INVALID;
    local_date(day[0], tz, out);
    out[3] = day[0];
    out[6] = out[7] = day[0];
    return VV_OK;
}

/* Ekadashis of the year: the Smarta day is the first whose sunrise falls
 * in the Ekadashi; when Ekadashi holds two sunrises the second is the
 * Vaishnava (gauna) day, and Smartas too keep the second when Dashami
 * still runs at the first day's arunodaya (96 minutes before sunrise,
 * scaled); when it holds none, the day it begins. With
 * VV_EKADASHI_VAISHNAVA, a day whose arunodaya touches Dashami is always
 * passed over for the next. */
VV_EXPORT int vv_next_ekadashi(double start, double lat, double lon, double tz, int mode,
                               int flags, double out[8]) {
    if (!out || !isfinite(start) || (flags & ~VV_EKADASHI_VAISHNAVA)) return VV_INVALID;
    /* The nearer of the next Shukla (11) and Krishna (26) Ekadashi. */
    double span[2], a[2], b[2];
    const int sa = vv_next_panchang(VV_LIMB_TITHI, 11, mode, start, start + 40, a);
    const int sb = vv_next_panchang(VV_LIMB_TITHI, 26, mode, start, start + 40, b);
    if (sa && sb) return sa;
    if (sb || (!sa && a[0] < b[0])) { span[0] = a[0]; span[1] = a[1]; }
    else { span[0] = b[0]; span[1] = b[1]; }
    int status;
    double o[8];
    const int rule = (flags & VV_EKADASHI_VAISHNAVA) ? VV_OBSERVE_SECOND : VV_OBSERVE_FIRST;
    status = observe_span(span[0], span[1], VV_KALA_SUNRISE, rule, lat, lon, mode, tz, o);
    if (status) return status;
    {
        /* Dashami-viddha: Dashami still running at arunodaya. Vaishnavas
         * always pass such a day over; Smartas do when Ekadashi also holds
         * the next sunrise (Drik Panchang: Padmini Ekadashi, 27 May 2026). */
        double day[12], w[2];
        if (vv_hindu_day(o[3] + 0.01, lat, lon, mode, day) ||
            kala_window(VV_KALA_ARUNODAYA, day, lat, lon, w))
            return VV_INVALID;
        const int vaishnava = (flags & VV_EKADASHI_VAISHNAVA) != 0;
        if (span[0] > w[0] && (vaishnava || span[1] > day[2])) {
            double next[12];
            if (vv_hindu_day(day[2] + 0.01, lat, lon, mode, next)) return VV_INVALID;
            local_date(next[0], tz, o);
            o[3] = next[0];
            o[6] = o[7] = next[0];
        }
    }
    for (int i = 0; i < 8; ++i) out[i] = o[i];
    return VV_OK;
}

/* --- Regional solar calendars ------------------------------------------- */

/* The civil day on which a solar month begins, by the regional rule for
 * the moment s of its sankranti (Sewell and Dikshit, The Indian Calendar,
 * 1896, art. 28; Drik Panchang's statements of the same):
 * Tamil, the sunset rule: the same day if s is before sunset, else the next;
 * Malayalam, the afternoon rule: the same day if s is in the first three
 *   fifths of the daytime, else the next;
 * Odia: the same day if s is before (Hindu) midnight, else the next;
 * Bengali, the midnight rule: the next day if s is before midnight, else
 *   the day after.
 * Midnight is the middle of the night, sunset to sunrise. Returns the UT
 * sunrise of that day. */
static int month_start(double s, int scheme, double lat, double lon, int mode, double *start) {
    double day[12];
    if (vv_hindu_day(s, lat, lon, mode, day)) return VV_INVALID;
    if (!isfinite(day[1])) return VV_NO_EVENT;
    const double rise = day[0], set = day[1], next = day[2];
    const double midnight = 0.5 * (set + next);
    int shift;
    switch (scheme) {
    case VV_SOLAR_TAMIL: shift = s < set ? 0 : 1; break;
    case VV_SOLAR_MALAYALAM: shift = s < rise + (set - rise) * 3 / 5 ? 0 : 1; break;
    case VV_SOLAR_ODIA: shift = s < midnight ? 0 : 1; break;
    default: shift = s < midnight ? 1 : 2; break;   /* Bengali */
    }
    double d = shift == 0 ? rise : next;
    if (shift == 2) {
        if (vv_hindu_day(next + 0.01, lat, lon, mode, day)) return VV_INVALID;
        d = day[2];
    }
    *start = d;
    return VV_OK;
}

/* The sankrantis around a moment: which -1 the one before the current
 * rashi's, 0 the current rashi's entry, 1 and 2 the next two; the rashi
 * (1-12) the Sun enters and the moment (UT). */
static int sankranti_around(double jd, int mode, int which, double *moment, int *rashi) {
    double span[3];
    if (vv_panchang_span(jd, VV_LIMB_SUN_RASHI, mode, span)) return VV_INVALID;
    for (int k = 0; k < which; ++k)
        if (vv_panchang_span(span[2] + 1e-4, VV_LIMB_SUN_RASHI, mode, span)) return VV_INVALID;
    if (which < 0 && vv_panchang_span(span[1] - 1, VV_LIMB_SUN_RASHI, mode, span))
        return VV_INVALID;
    *moment = span[1];
    *rashi = (int)span[0];
    return VV_OK;
}

VV_EXPORT int vv_solar_date(double jd, double lat, double lon, double tz, int mode, int scheme,
                            double out[7]) {
    if (!out || !isfinite(jd) || scheme < VV_SOLAR_TAMIL || scheme > VV_SOLAR_BENGALI ||
        !isfinite(lat) || fabs(lat) > 90 || !isfinite(lon) || !isfinite(tz) || fabs(tz) > 14)
        return VV_INVALID;
    /* The Hindu day holding jd, and the month starts around it. */
    double today[12];
    if (vv_hindu_day(jd, lat, lon, mode, today)) return VV_INVALID;
    double best_start = -INFINITY, next_start = INFINITY;
    int best_rashi = 0;
    for (int which = -1; which <= 2; ++which) {
        double s, start;
        int rashi;
        if (sankranti_around(today[0], mode, which, &s, &rashi) ||
            month_start(s, scheme, lat, lon, mode, &start))
            return VV_INVALID;
        if (start <= today[0] + 0.01 && start > best_start) {
            best_start = start;
            best_rashi = rashi;
        } else if (start > today[0] + 0.01 && start < next_start) {
            next_start = start;
        }
    }
    if (!isfinite(best_start) || !isfinite(next_start)) return VV_INVALID;
    double date[3], first[3];
    local_date(today[0], tz, date);
    local_date(best_start, tz, first);
    double a, b;
    vv_julday((int)date[0], (int)date[1], (int)date[2], 12, VV_GREGORIAN_CALENDAR, &a);
    vv_julday((int)first[0], (int)first[1], (int)first[2], 12, VV_GREGORIAN_CALENDAR, &b);
    double end_date[3], c;
    local_date(next_start, tz, end_date);
    vv_julday((int)end_date[0], (int)end_date[1], (int)end_date[2], 12, VV_GREGORIAN_CALENDAR, &c);
    /* Years: Tamil and Odia count the Shaka year from Mesha (Gregorian
     * year of its Mesha month less 78), Bengali the Bangabda (less 593),
     * Malayalam the Kollam era from Chingam, the Simha month (less 824).
     * Months from Makara (10) begin in the Gregorian year after the year's
     * first month, and for Malayalam also Mesha to Karka (1-4). */
    const int later = best_rashi >= 10 || (scheme == VV_SOLAR_MALAYALAM && best_rashi <= 4);
    const int year_start = (int)first[0] - later;
    const int year = year_start - (scheme == VV_SOLAR_MALAYALAM ? 824
                                   : scheme == VV_SOLAR_BENGALI ? 593 : 78);
    out[0] = year;
    out[1] = best_rashi;
    out[2] = floor(a - b + 0.5) + 1;
    out[3] = first[0];
    out[4] = first[1];
    out[5] = first[2];
    out[6] = floor(c - b + 0.5);
    return VV_OK;
}
