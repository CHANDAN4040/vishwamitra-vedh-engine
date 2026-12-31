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
enum { SUN_NAKSHATRA = VV_LIMB_COUNT };
static const double limb_width[VV_LIMB_COUNT + 1] = {
    12, 360.0 / 27, 360.0 / 108, 360.0 / 27, 6, 30, 30, 360.0 / 27
};
static const double limb_rate[VV_LIMB_COUNT + 1] = {
    12.19, 13.18, 13.18, 14.17, 12.19, 13.18, 0.9856, 0.9856
};

static double limb_angle(int limb, const pair *p) {
    switch (limb) {
    case VV_LIMB_TITHI:
    case VV_LIMB_KARANA: return vv_wrap(p->moon - p->sun);
    case VV_LIMB_YOGA: return vv_wrap(p->moon + p->sun);
    case VV_LIMB_SUN_RASHI:
    case SUN_NAKSHATRA: return p->sun;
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
        const double h = limb_rate[limb] < 1 ? 0.05 : 0.01;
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

static int panchang_span(double jd, int limb, int mode, double out[3]) {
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

VV_EXPORT int vv_panchang_span(double jd, int limb, int mode, double out[3]) {
    if (!out || !isfinite(jd) || !valid_limb(limb, mode)) return VV_INVALID;
    return panchang_span(jd, limb, mode, out);
}

VV_EXPORT int vv_gandanta(double jd, int mode, double orb, double out[5]) {
    double p[12];
    if (!out || !(orb >= 0 && orb <= 10.0 / 3) || vv_panchang(jd, mode, p)) return VV_INVALID;
    const int nak = (int)p[2], edge = (nak - 1) % 9;
    out[0] = nak;
    out[1] = edge == 0 || edge == 8;
    out[2] = 0;
    out[3] = out[4] = NAN;
    if (!out[1]) return VV_OK;

    double span[3];
    if (vv_panchang_span(jd, VV_LIMB_NAKSHATRA, mode, span)) return VV_INVALID;
    const double junction = edge == 0 ? (nak - 1) / 9 * 120.0 : vv_wrap(nak / 9 * 120.0);
    const double at = edge == 0 ? span[1] : span[2];
    out[2] = orb > 0 ? fabs(vv_signed_angle(p[10] - junction)) <= orb
                      : fabs(jd - at) <= 48.0 / 1440;
    out[3] = junction;
    out[4] = at;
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

/* Muhurta Chintamani weekday table. A negative slot counts from sunset.
 * The Saturday slots are contiguous and are written as one interval. */
static const int durmuhurta[7][2] = {
    {14, 0}, {9, 12}, {4, -7}, {8, 0}, {6, 12}, {4, 9}, {1, 2}
};
/* Almanac Tyajya variant: Ardra 21, Hasta 21, both Mula windows.
 * Amrita follows the Prashna Marga commentary with Anuradha at 34. */
static const int varjyam[27] = {
    50,24,30,40,14,21,30,20,32,30,20,18,21,20,14,14,10,14,20,24,20,10,10,18,16,24,30
};
static const int amrit[27] = {
    42,48,54,52,38,35,54,44,56,54,44,42,45,44,38,38,34,38,44,48,44,34,34,42,40,48,54
};
#define NAK(n) (1u << ((n) - 1))
static int yoga_present(int kind, int weekday, int nak, int tithi, int sun_nak) {
    static const unsigned sarvartha[7] = {
        NAK(13) | NAK(19) | NAK(12) | NAK(21) | NAK(26) | NAK(8) | NAK(1),
        NAK(22) | NAK(4) | NAK(5) | NAK(8) | NAK(17),
        NAK(1) | NAK(26) | NAK(3) | NAK(9),
        NAK(4) | NAK(17) | NAK(13) | NAK(3) | NAK(5),
        NAK(27) | NAK(17) | NAK(1) | NAK(7) | NAK(8),
        NAK(27) | NAK(17) | NAK(1) | NAK(7) | NAK(22),
        NAK(22) | NAK(4) | NAK(15)
    };
    static const int amrit_siddhi[7] = {13, 5, 1, 17, 8, 27, 4};
    if (kind == VV_PERIOD_SARVARTHA_SIDDHI) return (sarvartha[weekday] & NAK(nak)) != 0;
    if (kind == VV_PERIOD_AMRIT_SIDDHI)
        return nak == amrit_siddhi[weekday] && tithi != weekday + 5;
    if (kind == VV_PERIOD_RAVI_YOGA) {
        const int distance = (nak - sun_nak + 27) % 27 + 1;
        return ((NAK(4) | NAK(6) | NAK(9) | NAK(10) | NAK(13) | NAK(20)) & NAK(distance)) != 0;
    }
    if ((weekday != 0 && weekday != 2 && weekday != 6) ||
        (tithi != 2 && tithi != 7 && tithi != 12)) return 0;
    const unsigned two = NAK(5) | NAK(14) | NAK(23);
    const unsigned three = NAK(3) | NAK(7) | NAK(12) | NAK(16) | NAK(21) | NAK(25);
    return ((kind == VV_PERIOD_DWIPUSHKAR ? two : three) & NAK(nak)) != 0;
}
#undef NAK

static int add_period(double out[16], int *count, double from, double to,
                      double rise, double next) {
    from = fmax(from, rise);
    to = fmin(to, next);
    if (!(to > from)) return VV_OK;
    if (*count && from <= out[2 * *count - 1]) {
        out[2 * *count - 1] = fmax(to, out[2 * *count - 1]);
        return VV_OK;
    }
    if (*count == 8) return VV_INVALID;
    out[2 * *count] = from;
    out[2 * *count + 1] = to;
    ++*count;
    return VV_OK;
}

static int refresh_span(double jd, int limb, int mode, double span[3]) {
    return jd < span[2] ? VV_OK : panchang_span(jd, limb, mode, span);
}

VV_EXPORT int vv_panchang_periods(double jd, double lat, double lon, int mode, int kind,
                                  double out[16]) {
    if (!out || !valid_limb(0, mode) || kind < VV_PERIOD_DURMUHURTA ||
        kind > VV_PERIOD_TRIPUSHKAR) return VV_INVALID;
    double rise, set, next;
    int vara;
    const int status = day_frame(jd, lat, lon, &rise, &set, &next, &vara);
    if (status) return status;
    if (next - rise > 2) return VV_NO_EVENT;
    for (int i = 0; i < 16; ++i) out[i] = NAN;
    int count = 0;
    if (kind == VV_PERIOD_DURMUHURTA) {
        for (int i = 0; i < 2; ++i) {
            const int slot = durmuhurta[vara - 1][i];
            if (!slot) break;
            const double unit = (slot > 0 ? set - rise : next - set) / 15;
            const double base = slot > 0 ? rise : set;
            const int part = slot > 0 ? slot : -slot;
            if (add_period(out, &count, base + (part - 1) * unit,
                           base + part * unit, rise, next)) return VV_INVALID;
        }
        return VV_OK;
    }
    const int kaal = kind == VV_PERIOD_VARJYAM || kind == VV_PERIOD_AMRIT_KAAL;
    const int needs_tithi = kind == VV_PERIOD_AMRIT_SIDDHI || kind >= VV_PERIOD_DWIPUSHKAR;
    const int needs_sun = kind == VV_PERIOD_RAVI_YOGA;
    double moon[3] = {0, 0, -INFINITY}, tithi[3] = {1, 0, INFINITY}, sun[3] = {1, 0, INFINITY};
    if (needs_tithi) tithi[2] = -INFINITY;
    if (needs_sun) sun[2] = -INFINITY;
    for (double from = rise; from < next;) {
        if (refresh_span(from, VV_LIMB_NAKSHATRA, mode, moon) ||
            refresh_span(from, VV_LIMB_TITHI, mode, tithi) ||
            refresh_span(from, SUN_NAKSHATRA, mode, sun)) return VV_INVALID;
        const int nak = (int)moon[0];
        const double to = fmin(next, fmin(moon[2], fmin(tithi[2], sun[2])));
        if (!(to > from)) return VV_INVALID;
        if (kaal) {
            const double unit = (moon[2] - moon[1]) / 60;
            if (nak < 1 || nak > 27) return VV_INVALID;
            const int part = kind == VV_PERIOD_VARJYAM ? varjyam[nak - 1] : amrit[nak - 1];
            if (add_period(out, &count, moon[1] + part * unit,
                           moon[1] + (part + 4) * unit, rise, next)) return VV_INVALID;
            if (kind == VV_PERIOD_VARJYAM && nak == 19 &&
                add_period(out, &count, moon[1] + 56 * unit, moon[2], rise, next))
                return VV_INVALID;
        } else if (yoga_present(kind, vara - 1, nak, ((int)tithi[0] - 1) % 15 + 1, (int)sun[0]) &&
                   add_period(out, &count, from, to, rise, next)) return VV_INVALID;
        from = to;
    }
    return VV_OK;
}

VV_EXPORT int vv_panchang_bala(int birth_nak, int transit_nak, int birth_rashi,
                               int transit_rashi, double out[4]) {
    if (!out || birth_nak < 1 || birth_nak > 27 || transit_nak < 1 || transit_nak > 27 ||
        birth_rashi < 1 || birth_rashi > 12 || transit_rashi < 1 || transit_rashi > 12)
        return VV_INVALID;
    const int tara = (transit_nak - birth_nak + 27) % 9 + 1;
    const int moon = (transit_rashi - birth_rashi + 12) % 12 + 1;
    out[0] = tara;
    out[1] = tara == 2 || tara == 4 || tara == 6 || tara == 8 || tara == 9;
    out[2] = moon;
    out[3] = moon == 1 || moon == 3 || moon == 6 || moon == 7 || moon == 10 || moon == 11;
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

VV_EXPORT int vv_gowri_panchangam(double jd, double lat, double lon, double out[48]) {
    /* Pambu Panchangam table as published by Drik Panchang, Sunday first. */
    static const unsigned char day[7][8] = {
        {VV_GOWRI_UTHI, VV_GOWRI_AMIRDHA, VV_GOWRI_ROGAM, VV_GOWRI_LAABAM,
         VV_GOWRI_DHANAM, VV_GOWRI_SUGAM, VV_GOWRI_SORAM, VV_GOWRI_VISHAM},
        {VV_GOWRI_AMIRDHA, VV_GOWRI_VISHAM, VV_GOWRI_ROGAM, VV_GOWRI_LAABAM,
         VV_GOWRI_DHANAM, VV_GOWRI_SUGAM, VV_GOWRI_SORAM, VV_GOWRI_UTHI},
        {VV_GOWRI_ROGAM, VV_GOWRI_LAABAM, VV_GOWRI_DHANAM, VV_GOWRI_SUGAM,
         VV_GOWRI_SORAM, VV_GOWRI_UTHI, VV_GOWRI_VISHAM, VV_GOWRI_AMIRDHA},
        {VV_GOWRI_LAABAM, VV_GOWRI_DHANAM, VV_GOWRI_SUGAM, VV_GOWRI_SORAM,
         VV_GOWRI_VISHAM, VV_GOWRI_UTHI, VV_GOWRI_AMIRDHA, VV_GOWRI_ROGAM},
        {VV_GOWRI_DHANAM, VV_GOWRI_SUGAM, VV_GOWRI_SORAM, VV_GOWRI_UTHI,
         VV_GOWRI_AMIRDHA, VV_GOWRI_VISHAM, VV_GOWRI_ROGAM, VV_GOWRI_LAABAM},
        {VV_GOWRI_SUGAM, VV_GOWRI_SORAM, VV_GOWRI_UTHI, VV_GOWRI_VISHAM,
         VV_GOWRI_AMIRDHA, VV_GOWRI_ROGAM, VV_GOWRI_LAABAM, VV_GOWRI_DHANAM},
        {VV_GOWRI_SORAM, VV_GOWRI_UTHI, VV_GOWRI_VISHAM, VV_GOWRI_AMIRDHA,
         VV_GOWRI_ROGAM, VV_GOWRI_LAABAM, VV_GOWRI_DHANAM, VV_GOWRI_SUGAM}
    };
    static const unsigned char night[7][8] = {
        {VV_GOWRI_DHANAM, VV_GOWRI_SUGAM, VV_GOWRI_SORAM, VV_GOWRI_VISHAM,
         VV_GOWRI_UTHI, VV_GOWRI_AMIRDHA, VV_GOWRI_ROGAM, VV_GOWRI_LAABAM},
        {VV_GOWRI_SUGAM, VV_GOWRI_SORAM, VV_GOWRI_UTHI, VV_GOWRI_AMIRDHA,
         VV_GOWRI_VISHAM, VV_GOWRI_ROGAM, VV_GOWRI_LAABAM, VV_GOWRI_DHANAM},
        {VV_GOWRI_SORAM, VV_GOWRI_UTHI, VV_GOWRI_VISHAM, VV_GOWRI_AMIRDHA,
         VV_GOWRI_ROGAM, VV_GOWRI_LAABAM, VV_GOWRI_DHANAM, VV_GOWRI_SUGAM},
        {VV_GOWRI_UTHI, VV_GOWRI_AMIRDHA, VV_GOWRI_ROGAM, VV_GOWRI_LAABAM,
         VV_GOWRI_DHANAM, VV_GOWRI_SUGAM, VV_GOWRI_SORAM, VV_GOWRI_VISHAM},
        {VV_GOWRI_AMIRDHA, VV_GOWRI_VISHAM, VV_GOWRI_ROGAM, VV_GOWRI_LAABAM,
         VV_GOWRI_DHANAM, VV_GOWRI_SUGAM, VV_GOWRI_SORAM, VV_GOWRI_UTHI},
        {VV_GOWRI_ROGAM, VV_GOWRI_LAABAM, VV_GOWRI_DHANAM, VV_GOWRI_SUGAM,
         VV_GOWRI_SORAM, VV_GOWRI_UTHI, VV_GOWRI_VISHAM, VV_GOWRI_AMIRDHA},
        {VV_GOWRI_LAABAM, VV_GOWRI_DHANAM, VV_GOWRI_SUGAM, VV_GOWRI_SORAM,
         VV_GOWRI_UTHI, VV_GOWRI_VISHAM, VV_GOWRI_AMIRDHA, VV_GOWRI_SORAM}
    };
    double rise, set, next;
    int vara;
    if (!out) return VV_INVALID;
    const int status = day_frame(jd, lat, lon, &rise, &set, &next, &vara);
    if (status != VV_OK) return status;
    if (!(rise < set && set < next) || next - rise > 2) return VV_NO_EVENT;
    const double frame[3] = {rise, set, next};
    const unsigned char *kinds[2] = {day[vara - 1], night[vara - 1]};
    for (int period = 0; period < 2; ++period) {
        const double start = frame[period], end = frame[period + 1];
        const double step = (end - start) / 8;
        for (int i = 0; i < 8; ++i) {
            double *row = &out[3 * (8 * period + i)];
            row[0] = kinds[period][i];
            row[1] = start + i * step;
            row[2] = i == 7 ? end : start + (i + 1) * step;
        }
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
