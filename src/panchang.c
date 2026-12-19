/* Panchang: tithi, nakshatra and pada, yoga, karana and the Sun's and
 * Moon's rashi, at a moment and as spans with start and end times.
 *
 * Every limb is a whole-number division of one angle that only grows:
 * the Moon's elongation from the Sun (tithi, karana), the Moon's sidereal
 * longitude (nakshatra, pada, Moon rashi), the sum of the Sun's and Moon's
 * sidereal longitudes (yoga) or the Sun's sidereal longitude (Sun rashi,
 * whose boundaries are the sankrantis). Longitudes are apparent, in the
 * mean ecliptic of date, less the chosen ayanamsa, as in vv_chart_ex. */
#include "internal.h"

#include <math.h>

typedef struct {
    double sun, moon; /* sidereal longitudes */
} pair;

static int sidereal_pair(double jd, int mode, pair *out) {
    vv_position_result sun, moon;
    double ayan;
    if (vv_position(jd, VV_SUN, &sun) || vv_position(jd, VV_MOON, &moon) ||
        vv_get_ayanamsa(jd, mode, &ayan))
        return VV_INVALID;
    out->sun = vv_wrap(sun.longitude - ayan);
    out->moon = vv_wrap(moon.longitude - ayan);
    return VV_OK;
}

/* Width of one part of the limb, in degrees, and its mean daily motion. */
static const double limb_width[VV_LIMB_COUNT] = {
    12, 360.0 / 27, 360.0 / 108, 360.0 / 27, 6, 30, 30
};
static const double limb_rate[VV_LIMB_COUNT] = {
    12.19, 13.18, 13.18, 14.17, 12.19, 13.18, 0.9856
};

static double limb_angle(int limb, const pair *p) {
    switch (limb) {
    case VV_LIMB_TITHI:
    case VV_LIMB_KARANA: return vv_wrap(p->moon - p->sun);
    case VV_LIMB_YOGA: return vv_wrap(p->moon + p->sun);
    case VV_LIMB_SUN_RASHI: return p->sun;
    default: return p->moon;
    }
}

static int angle_at(double jd, int limb, int mode, double *out) {
    pair p;
    if (sidereal_pair(jd, mode, &p)) return VV_INVALID;
    *out = limb_angle(limb, &p);
    return VV_OK;
}

/* Signed difference with no loss of precision from adding 180 degrees
 * when the two angles are already close. */
static double boundary_difference(double angle, double target) {
    const double difference = angle - target;
    if (difference >= 180) return difference - 360;
    if (difference < -180) return difference + 360;
    return difference;
}

static int refine_crossing(int limb, int mode, double target, double jd, double *out) {
    /* Pick the first representable Julian day on the new side. Both adjacent
     * spans then report the same endpoint and the end of a span is exclusive. */
    double half_width = 1e-7;
    for (int attempt = 0; attempt < 4; ++attempt, half_width *= 10) {
        double lo = jd - half_width, hi = jd + half_width, before, after;
        if (angle_at(lo, limb, mode, &before) || angle_at(hi, limb, mode, &after))
            return VV_INVALID;
        if (boundary_difference(before, target) >= 0 || boundary_difference(after, target) < 0)
            continue;
        for (;;) {
            const double mid = lo + (hi - lo) / 2;
            if (mid == lo || mid == hi) {
                *out = hi;
                return VV_OK;
            }
            double angle;
            if (angle_at(mid, limb, mode, &angle)) return VV_INVALID;
            if (boundary_difference(angle, target) < 0) lo = mid;
            else hi = mid;
        }
    }
    return VV_INVALID;
}

/* The moment the limb's angle reaches target, starting from guess. */
static int crossing(int limb, int mode, double target, double guess, double *out) {
    double jd = guess;
    for (int i = 0; i < 40; ++i) {
        double a, before, after;
        const double h = limb == VV_LIMB_SUN_RASHI ? 0.05 : 0.01;
        if (angle_at(jd, limb, mode, &a) || angle_at(jd - h, limb, mode, &before) ||
            angle_at(jd + h, limb, mode, &after))
            return VV_INVALID;
        const double rate = vv_signed_angle(after - before) / (2 * h);
        if (!(rate > 0)) return VV_INVALID;
        double step = boundary_difference(a, target) / rate;
        /* Keep each step inside one part, so Newton cannot jump a boundary. */
        const double limit = 0.5 * limb_width[limb] / limb_rate[limb];
        if (step > limit) step = limit;
        if (step < -limit) step = -limit;
        jd -= step;
        if (fabs(step) < 1e-8)
            return refine_crossing(limb, mode, target, jd, out);
    }
    return VV_INVALID;
}

static int valid_limb(int limb, int mode) {
    return limb >= 0 && limb < VV_LIMB_COUNT && mode >= VV_TROPICAL && mode < VV_AYANAMSA_COUNT;
}

/* Karana (1-11) of the half-tithi index 0-59: the fixed Kimstughna in the
 * first half of Shukla Pratipada, the seven movable karanas Bava to Vishti
 * eight times over, then Shakuni, Chatushpada and Naga. */
static int karana_of(int half) {
    if (half == 0) return VV_KIMSTUGHNA;
    if (half >= 57) return VV_SHAKUNI + (half - 57);
    return VV_BAVA + (half - 1) % 7;
}

VV_EXPORT int vv_panchang(double jd, int mode, double out[12]) {
    pair p;
    if (!out || !isfinite(jd) || !valid_limb(0, mode) || sidereal_pair(jd, mode, &p))
        return VV_INVALID;
    const double elongation = vv_wrap(p.moon - p.sun);
    const double yoga = vv_wrap(p.moon + p.sun);
    const double nak = 360.0 / 27;
    const int half = (int)floor(elongation / 6) % 60;
    out[0] = floor(elongation / 12) + 1;
    out[1] = fmod(elongation, 12) / 12;
    out[2] = floor(p.moon / nak) + 1;
    out[3] = fmod(p.moon, nak) / nak;
    out[4] = (int)floor(p.moon / (nak / 4)) % 4 + 1;
    out[5] = floor(yoga / nak) + 1;
    out[6] = fmod(yoga, nak) / nak;
    out[7] = karana_of(half);
    out[8] = half + 1;
    out[9] = p.sun;
    out[10] = p.moon;
    out[11] = elongation;
    return VV_OK;
}

VV_EXPORT int vv_panchang_span(double jd, int limb, int mode, double out[3]) {
    if (!out || !isfinite(jd) || !valid_limb(limb, mode)) return VV_INVALID;
    double a;
    if (angle_at(jd, limb, mode, &a)) return VV_INVALID;
    const double w = limb_width[limb];
    const int count = (int)lround(360 / w);
    const int index = (int)floor(a / w) % count;
    const double rate = limb_rate[limb];
    double start, end;
    if (crossing(limb, mode, index * w, jd - fmod(a, w) / rate, &start) ||
        crossing(limb, mode, vv_wrap((index + 1) * w), jd + (w - fmod(a, w)) / rate, &end))
        return VV_INVALID;
    if (start > jd || end <= jd) return VV_INVALID;
    out[0] = limb == VV_LIMB_KARANA ? karana_of(index) : index + 1;
    out[1] = start;
    out[2] = end;
    return VV_OK;
}

VV_EXPORT int vv_next_panchang(int limb, int value, int mode, double start, double end,
                               double out[2]) {
    if (!out || !valid_limb(limb, mode) || !isfinite(start) || !isfinite(end) || end < start)
        return VV_INVALID;
    const int count = (int)lround(360 / limb_width[limb]);
    const int top = limb == VV_LIMB_KARANA ? VV_KIMSTUGHNA : count;
    if (value < 1 || value > top) return VV_INVALID;
    double span[3];
    if (vv_panchang_span(start, limb, mode, span)) return VV_INVALID;
    double cursor = span[1] < start ? span[2] : span[1];
    /* Step span by span, jumping ahead with the mean motion when the
     * wanted part is still far away. */
    while (cursor <= end) {
        if (vv_panchang_span(cursor + 1e-5, limb, mode, span)) return VV_INVALID;
        if ((int)span[0] == value && span[1] >= start - 1e-7) {
            if (span[1] > end) return VV_NO_EVENT;
            out[0] = span[1];
            out[1] = span[2];
            return VV_OK;
        }
        int ahead = limb == VV_LIMB_KARANA ? 0 : (value - (int)span[0] + count) % count;
        if (ahead > 2) {
            double a;
            const double w = limb_width[limb];
            const double target = (value - 1) * w;
            double guess;
            if (angle_at(span[2], limb, mode, &a)) return VV_INVALID;
            guess = span[2] + vv_wrap(target - a) / limb_rate[limb];
            if (crossing(limb, mode, target, guess, &cursor)) return VV_INVALID;
            cursor -= 2e-5;
            if (cursor < span[2]) cursor = span[2];
        } else {
            cursor = span[2];
        }
    }
    return VV_NO_EVENT;
}

/* --- Hindu day ------------------------------------------------------------ */

/* The sunrise at or before jd: the start of the Hindu day containing jd. */
static int sunrise_before(double jd, double lat, double lon, double *out) {
    double rise;
    for (double back = 1.05; back < 4; back += 0.5) {
        int status = vv_rise_transit(jd - back, lat, lon, VV_SUN, VV_RISE, 0, 0, &rise);
        if (status) return status;
        if (rise > jd) continue;
        /* Move forward to the last sunrise that is not after jd. */
        for (int i = 0; i < 4; ++i) {
            double next;
            status = vv_rise_transit(rise + 0.01, lat, lon, VV_SUN, VV_RISE, 0, 0, &next);
            if (status == VV_NO_EVENT || next > jd) break;
            if (status) return status;
            rise = next;
        }
        *out = rise;
        return VV_OK;
    }
    return VV_NO_EVENT;
}

VV_EXPORT int vv_hindu_day(double jd, double lat, double lon, int mode, double out[12]) {
    if (!out || !isfinite(jd) || !isfinite(lat) || !isfinite(lon) || fabs(lat) > 90 ||
        !valid_limb(0, mode))
        return VV_INVALID;
    double rise, set, next;
    int status = sunrise_before(jd, lat, lon, &rise);
    if (status) return status;
    if ((status = vv_rise_transit(rise + 0.01, lat, lon, VV_SUN, VV_RISE, 0, 0, &next)) ||
        (status = vv_rise_transit(rise + 0.01, lat, lon, VV_SUN, VV_SET, 0, 0, &set)))
        return status;
    double a[12], b[12];
    if (vv_panchang(rise, mode, a) || vv_panchang(next, mode, b)) return VV_INVALID;
    /* Weekday of the local date at sunrise; JD 0.5 began a Monday. */
    const long day = (long)floor(rise + 0.5 + lon / 360);
    const int monday0 = (int)(((day % 7) + 7) % 7);
    const int t0 = (int)a[0], t1 = (int)b[0];
    const int advance = (t1 - t0 + 30) % 30;
    out[0] = rise;
    out[1] = set < next ? set : NAN;
    out[2] = next;
    out[3] = (monday0 + 1) % 7 + 1;
    out[4] = t0;
    out[5] = advance == 2 ? t0 % 30 + 1 : 0;
    out[6] = advance == 0;
    out[7] = a[2];
    out[8] = a[5];
    out[9] = a[7];
    out[10] = (set - rise) * 24;
    out[11] = (next - set) * 24;
    return VV_OK;
}

/* --- Lunar month and era ---------------------------------------------- */

static int sun_rashi_at(double jd, int mode, int *rashi) {
    pair p;
    if (sidereal_pair(jd, mode, &p)) return VV_INVALID;
    *rashi = (int)floor(p.sun / 30) % 12 + 1;
    return VV_OK;
}

/* Amanta month (1 Chaitra ... 12 Phalguna) that begins at the new moon
 * start and ends at end: named after the rashi the Sun enters during it
 * (Mesha: Chaitra). No sankranti makes it adhik and gives it the name of
 * the following month; two make it kshaya. */
static int month_name(double start, double end, int mode, int *name, int *adhik, int *kshaya) {
    int r0, r1;
    if (sun_rashi_at(start, mode, &r0) || sun_rashi_at(end, mode, &r1)) return VV_INVALID;
    const int entered = (r1 - r0 + 12) % 12;
    *name = r0 % 12 + 1;
    *adhik = entered == 0;
    *kshaya = entered == 2 ? *name % 12 + 1 : 0;
    return VV_OK;
}

static int new_moons(double jd, int mode, double *start, double *end) {
    double span[3];
    if (vv_panchang_span(jd, VV_LIMB_TITHI, mode, span)) return VV_INVALID;
    const int tithi = (int)span[0];
    /* Start of tithi 1 at or before jd, then the next one. */
    if (crossing(VV_LIMB_TITHI, mode, 0, span[1] - (tithi - 1) * 0.984, start)) return VV_INVALID;
    if (*start > jd + 1e-7 && crossing(VV_LIMB_TITHI, mode, 0, *start - 29.53, start))
        return VV_INVALID;
    return crossing(VV_LIMB_TITHI, mode, 0, *start + 29.53, end);
}

VV_EXPORT int vv_lunar_month(double jd, int mode, double out[12]) {
    if (!out || !isfinite(jd) || !valid_limb(0, mode)) return VV_INVALID;
    double start, end, after_end;
    int name, adhik, kshaya, next_name, next_adhik, next_kshaya;
    if (new_moons(jd, mode, &start, &end) ||
        crossing(VV_LIMB_TITHI, mode, 0, end + 29.53, &after_end) ||
        month_name(start, end, mode, &name, &adhik, &kshaya) ||
        month_name(end, after_end, mode, &next_name, &next_adhik, &next_kshaya))
        return VV_INVALID;
    double now[12];
    if (vv_panchang(jd, mode, now)) return VV_INVALID;
    const int krishna = now[0] > 15;
    /* Purnimanta months run from full moon to full moon: the Krishna
     * paksha belongs to the next month. An adhik month is inserted whole,
     * from new moon to new moon, in both reckonings. */
    int purnimanta = name, purnimanta_adhik = adhik;
    if (krishna && !adhik) {
        purnimanta = next_name;
        purnimanta_adhik = 0;
    }
    /* Vikram and Shaka years begin with the amanta Chaitra (adhik Chaitra
     * included), which starts in February to April. Count from the
     * calendar year in which this month starts: Pausha to Phalguna that
     * start before July belong to the year begun the spring before. */
    int year, month, day;
    double hour;
    if (vv_revjul(start, VV_GREGORIAN_CALENDAR, &year, &month, &day, &hour)) return VV_INVALID;
    const int vikram = year + 57 - (name >= 10 && month <= 6 ? 1 : 0);
    const int shaka = vikram - 135;
    out[0] = name;
    out[1] = adhik;
    out[2] = start;
    out[3] = end;
    out[4] = kshaya;
    out[5] = purnimanta;
    out[6] = purnimanta_adhik;
    out[7] = vikram;
    out[8] = shaka;
    out[9] = ((shaka + 11) % 60 + 60) % 60 + 1;
    out[10] = (name - 1) / 2 + 1;
    out[11] = vikram + 3044;
    return VV_OK;
}

/* --- Muhurta ---------------------------------------------------------- */

/* Sunrise, sunset, next sunrise and vara of the Hindu day containing jd. */
static int day_frame(double jd, double lat, double lon, double *rise, double *set,
                     double *next, int *vara) {
    double day[12];
    const int status = vv_hindu_day(jd, lat, lon, VV_LAHIRI, day);
    if (status) return status;
    if (!isfinite(day[1])) return VV_NO_EVENT;
    *rise = day[0];
    *set = day[1];
    *next = day[2];
    *vara = (int)day[3];
    return VV_OK;
}

/* Part (1-8) of the day ruled by Rahu, Yama and Gulika, by vara (Sunday
 * first). */
static const int rahu_part[7] = {8, 2, 7, 5, 6, 4, 3};
static const int yama_part[7] = {5, 4, 3, 2, 1, 7, 6};
static const int gulika_part[7] = {7, 6, 5, 4, 3, 2, 1};

VV_EXPORT int vv_muhurta(double jd, double lat, double lon, double out[14]) {
    if (!out) return VV_INVALID;
    double rise, set, next;
    int vara;
    const int status = day_frame(jd, lat, lon, &rise, &set, &next, &vara);
    if (status) return status;
    const double part = (set - rise) / 8;
    const double day_muhurta = (set - rise) / 15, night_muhurta = (next - set) / 15;
    const int *parts[3] = {rahu_part, yama_part, gulika_part};
    for (int i = 0; i < 3; ++i) {
        out[2 * i] = rise + (parts[i][vara - 1] - 1) * part;
        out[2 * i + 1] = out[2 * i] + part;
    }
    out[6] = rise + 7 * day_muhurta;        /* Abhijit: 8th muhurta of the day */
    out[7] = rise + 8 * day_muhurta;
    out[8] = next - 2 * night_muhurta;      /* Brahma: 14th muhurta of the night */
    out[9] = next - night_muhurta;
    out[10] = rise + 10 * day_muhurta;      /* Vijaya: 11th muhurta of the day */
    out[11] = rise + 11 * day_muhurta;
    out[12] = set + 7 * night_muhurta;      /* Nishita: 8th muhurta of the night */
    out[13] = set + 8 * night_muhurta;
    return VV_OK;
}

/* Lords in Chaldean order (Sun, Venus, Mercury, Moon, Saturn, Jupiter,
 * Mars); the choghadiyas Udveg to Rog follow the same order. */
static const int chaldean[7] = {VV_SUN, VV_VENUS, VV_MERCURY, VV_MOON, VV_SATURN, VV_JUPITER,
                                VV_MARS};

/* Index in that order of the lord of a vara (1 Sunday ... 7 Saturday). */
static int vara_lord(int vara) { return 3 * (vara - 1) % 7; }

VV_EXPORT int vv_choghadiya(double jd, double lat, double lon, double out[48]) {
    if (!out) return VV_INVALID;
    double rise, set, next;
    int vara;
    const int status = day_frame(jd, lat, lon, &rise, &set, &next, &vara);
    if (status) return status;
    const int day0 = vara_lord(vara), night0 = vara_lord((vara + 3) % 7 + 1);
    for (int i = 0; i < 16; ++i) {
        const int night = i >= 8, k = i % 8;
        const double from = night ? set : rise, length = ((night ? next : set) - from) / 8;
        const int index = night ? ((night0 - 2 * k) % 7 + 7) % 7 : (day0 + k) % 7;
        out[3 * i] = index + 1;
        out[3 * i + 1] = from + k * length;
        out[3 * i + 2] = from + (k + 1) * length;
    }
    return VV_OK;
}

VV_EXPORT int vv_hora(double jd, double lat, double lon, double out[72]) {
    if (!out) return VV_INVALID;
    double rise, set, next;
    int vara;
    const int status = day_frame(jd, lat, lon, &rise, &set, &next, &vara);
    if (status) return status;
    const int first = vara_lord(vara);
    for (int i = 0; i < 24; ++i) {
        const int night = i >= 12, k = i % 12;
        const double from = night ? set : rise, length = ((night ? next : set) - from) / 12;
        out[3 * i] = chaldean[(first + i) % 7];
        out[3 * i + 1] = from + k * length;
        out[3 * i + 2] = from + (k + 1) * length;
    }
    return VV_OK;
}
