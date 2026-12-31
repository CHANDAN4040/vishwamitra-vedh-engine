/* Muhurta search: the windows between two moments where the panchang,
 * the lagna and a set of doshas allow an undertaking.
 *
 * A rule is a set of allowed nakshatras, tithis, varas and lagnas plus
 * flags for doshas to avoid. vv_muhurta_preset gives common rules for some
 * undertakings (after Muhurta Chintamani as usually applied); any rule can
 * be passed to vv_muhurta_search. */
#include "internal.h"

#include <math.h>
#include <stddef.h>

typedef struct {
    int nakshatras, tithis, varas, lagnas, flags;
} rule_t;

/* Bit masks: nakshatra n (1-27) bit n-1, tithi t (1-30) bit t-1, vara v
 * (1 Ravi ... 7 Shani) bit v-1, lagna sign s (1-12) bit s-1. */
#define NAK(n) (1 << ((n) - 1))
#define BOTH(t) ((1 << ((t) - 1)) | (1 << ((t) + 14)))
#define GOOD_TITHIS (BOTH(2) | BOTH(3) | BOTH(5) | BOTH(7) | BOTH(10) | BOTH(11) | BOTH(13))
#define GOOD_VARAS ((1 << 1) | (1 << 3) | (1 << 4) | (1 << 5)) /* Mon, Wed, Thu, Fri */
#define ALL_LAGNAS 0xFFF

VV_EXPORT int vv_muhurta_preset(int kind, double out[5]) {
    rule_t r;
    switch (kind) {
    case VV_MUHURTA_VIVAH:
        r.nakshatras = NAK(4) | NAK(5) | NAK(10) | NAK(12) | NAK(13) | NAK(15) | NAK(17) |
                       NAK(19) | NAK(21) | NAK(26) | NAK(27);
        r.tithis = GOOD_TITHIS;
        r.varas = GOOD_VARAS;
        r.lagnas = ALL_LAGNAS;
        r.flags = VV_AVOID_BHADRA | VV_AVOID_KHARMAS | VV_AVOID_ASTA | VV_AVOID_CHATURMAS |
                  VV_AVOID_ADHIK | VV_LAGNA_SHUDDHI;
        break;
    case VV_MUHURTA_GRIHA_PRAVESH:
        r.nakshatras = NAK(4) | NAK(5) | NAK(12) | NAK(14) | NAK(17) | NAK(21) | NAK(23) |
                       NAK(24) | NAK(26) | NAK(27);
        r.tithis = GOOD_TITHIS;
        r.varas = GOOD_VARAS;
        r.lagnas = (1 << 1) | (1 << 4) | (1 << 7) | (1 << 10); /* fixed signs */
        r.flags = VV_AVOID_BHADRA | VV_AVOID_RAHU_KAAL | VV_AVOID_PANCHAK | VV_AVOID_KHARMAS |
                  VV_AVOID_ASTA | VV_AVOID_CHATURMAS | VV_AVOID_ADHIK | VV_LAGNA_SHUDDHI;
        break;
    case VV_MUHURTA_VAHAN:
        r.nakshatras = NAK(1) | NAK(4) | NAK(5) | NAK(7) | NAK(8) | NAK(13) | NAK(14) |
                       NAK(15) | NAK(17) | NAK(22) | NAK(23) | NAK(24) | NAK(27);
        r.tithis = GOOD_TITHIS | BOTH(6) | (1 << 14);
        r.varas = GOOD_VARAS;
        r.lagnas = ALL_LAGNAS;
        r.flags = VV_AVOID_BHADRA | VV_AVOID_RAHU_KAAL | VV_DAYTIME;
        break;
    case VV_MUHURTA_VYAPAR:
        r.nakshatras = NAK(1) | NAK(4) | NAK(5) | NAK(8) | NAK(12) | NAK(13) | NAK(14) |
                       NAK(17) | NAK(21) | NAK(22) | NAK(26) | NAK(27);
        r.tithis = GOOD_TITHIS;
        r.varas = GOOD_VARAS;
        r.lagnas = ALL_LAGNAS;
        r.flags = VV_AVOID_BHADRA | VV_AVOID_RAHU_KAAL | VV_DAYTIME;
        break;
    case VV_MUHURTA_NAMKARAN:
        r.nakshatras = NAK(1) | NAK(4) | NAK(5) | NAK(7) | NAK(8) | NAK(12) | NAK(13) |
                       NAK(14) | NAK(15) | NAK(17) | NAK(21) | NAK(22) | NAK(23) | NAK(24) |
                       NAK(26) | NAK(27);
        r.tithis = GOOD_TITHIS;
        r.varas = GOOD_VARAS;
        r.lagnas = ALL_LAGNAS;
        r.flags = VV_AVOID_BHADRA | VV_AVOID_RAHU_KAAL | VV_DAYTIME;
        break;
    case VV_MUHURTA_MUNDAN:
        r.nakshatras = NAK(1) | NAK(5) | NAK(7) | NAK(8) | NAK(13) | NAK(14) | NAK(15) |
                       NAK(18) | NAK(22) | NAK(23) | NAK(24) | NAK(27);
        r.tithis = GOOD_TITHIS;
        r.varas = GOOD_VARAS;
        r.lagnas = ALL_LAGNAS;
        r.flags = VV_AVOID_BHADRA | VV_AVOID_RAHU_KAAL | VV_AVOID_KHARMAS | VV_AVOID_ADHIK |
                  VV_DAYTIME;
        break;
    default:
        return VV_INVALID;
    }
    if (!out) return VV_INVALID;
    out[0] = r.nakshatras;
    out[1] = r.tithis;
    out[2] = r.varas;
    out[3] = r.lagnas;
    out[4] = r.flags;
    return VV_OK;
}

typedef struct {
    double lat, lon;
    int mode;
    rule_t rule;
    int birth_nak, birth_rashi, bala;
    /* Hindu day cache */
    double day_start, day_end, sunrise, sunset, rahu_start, rahu_end;
    int vara;
    /* lunar month cache */
    double month_start, month_end;
    int month, adhik;
} search_t;

static int refresh_day(search_t *s, double jd) {
    if (jd >= s->day_start && jd < s->day_end) return VV_OK;
    double day[12], m[14];
    int status = vv_hindu_day(jd, s->lat, s->lon, s->mode, day);
    if (status) return status;
    if ((status = vv_muhurta(jd, s->lat, s->lon, m))) return status;
    s->day_start = day[0];
    s->day_end = day[2];
    s->sunrise = day[0];
    s->sunset = day[1];
    s->vara = (int)day[3];
    s->rahu_start = m[0];
    s->rahu_end = m[1];
    return VV_OK;
}

static int refresh_month(search_t *s, double jd) {
    if (jd >= s->month_start && jd < s->month_end) return VV_OK;
    double m[12];
    if (vv_lunar_month(jd, s->mode, m)) return VV_INVALID;
    s->month = (int)m[0];
    s->adhik = (int)m[1];
    s->month_start = m[2];
    s->month_end = m[3];
    return VV_OK;
}

/* 1 if the moment passes the rule, 0 if not, negative on failure. */
static int passes(search_t *s, double jd) {
    if (refresh_day(s, jd)) return -1;
    const rule_t *r = &s->rule;
    if (!(r->varas & (1 << (s->vara - 1)))) return 0;
    if ((r->flags & VV_DAYTIME) && !(jd >= s->sunrise && jd < s->sunset)) return 0;
    if ((r->flags & VV_AVOID_RAHU_KAAL) && jd >= s->rahu_start && jd < s->rahu_end) return 0;
    double c[17];
    if (vv_search_chart(jd, s->lat, s->lon, s->mode, r->flags, c)) return -1;
    /* c: lagna, then Sun, Moon, Mercury, Venus, Mars, Jupiter, Saturn, Rahu
     * as longitude and speed. */
    const double sun = vv_wrap(c[1]), moon = vv_wrap(c[3]);
    const double elong = vv_wrap(moon - sun);
    const int tithi = (int)floor(elong / 12) + 1;
    const int nak = (int)floor(moon * 27 / 360) % 27 + 1;
    const int lagna = (int)floor(vv_wrap(c[0]) / 30) % 12;
    if (!(r->tithis & (1 << (tithi - 1)))) return 0;
    if (!(r->nakshatras & (1 << (nak - 1)))) return 0;
    if (!(r->lagnas & (1 << lagna))) return 0;
    if (s->bala) {
        double strength[4];
        const int sign = (int)floor(moon / 30) % 12 + 1;
        if (vv_panchang_bala(s->birth_nak, nak, s->birth_rashi, sign, strength)) return -1;
        if ((s->bala & VV_REQUIRE_TARABALA) && !strength[1]) return 0;
        if ((s->bala & VV_REQUIRE_CHANDRABALA) && !strength[3]) return 0;
    }
    if (r->flags & VV_AVOID_BHADRA) {
        const int half = (int)floor(elong / 6); /* 0-59 */
        if (half >= 1 && half <= 56 && (half - 1) % 7 == 6) return 0;
    }
    if ((r->flags & VV_AVOID_PANCHAK) && moon >= 300) return 0;
    if ((r->flags & VV_AVOID_KHARMAS) && ((sun >= 240 && sun < 270) || sun >= 330)) return 0;
    if (r->flags & VV_AVOID_ASTA) {
        const double ju = fabs(vv_signed_angle(c[11] - c[1]));
        const double ve = fabs(vv_signed_angle(c[7] - c[1]));
        if (ju < 11 || ve < (c[8] < 0 ? 8 : 10)) return 0;
    }
    if (r->flags & (VV_AVOID_CHATURMAS | VV_AVOID_ADHIK)) {
        if (refresh_month(s, jd)) return -1;
        if ((r->flags & VV_AVOID_ADHIK) && s->adhik) return 0;
    }
    if (r->flags & VV_AVOID_CHATURMAS) {
        /* Devshayani (Ashadha Shukla 11) to Prabodhini (Kartika Shukla 11) */
        if ((s->month == 4 && tithi >= 11) || s->month == 5 || s->month == 6 ||
            s->month == 7 || (s->month == 8 && tithi < 11))
            return 0;
    }
    if (r->flags & VV_LAGNA_SHUDDHI) {
        /* No malefic in the 7th or 8th; the Moon not in the 6th, 8th, 12th. */
        const double malefic[5] = {c[1], c[9], c[13], c[15], c[15] + 180};
        for (int i = 0; i < 5; ++i) {
            const int h = ((int)floor(vv_wrap(malefic[i]) / 30) - lagna + 12) % 12 + 1;
            if (h == 7 || h == 8) return 0;
        }
        const int hm = ((int)floor(moon / 30) - lagna + 12) % 12 + 1;
        if (hm == 6 || hm == 8 || hm == 12) return 0;
    }
    return 1;
}

static int search_windows(double start, double end, double lat, double lon, int mode,
                                     int nakshatras, int tithis, int varas, int lagnas, int flags,
                                     int birth_nak, int birth_rashi, int bala, int seconds, double *resume, double out[200]) {
    if (!out || !isfinite(start) || !isfinite(end) || !(end > start) || end - start > 400 ||
        mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT ||
        (bala & ~(VV_REQUIRE_TARABALA | VV_REQUIRE_CHANDRABALA)) ||
        ((bala & VV_REQUIRE_TARABALA) && (birth_nak < 1 || birth_nak > 27)) ||
        ((bala & VV_REQUIRE_CHANDRABALA) && (birth_rashi < 1 || birth_rashi > 12)))
        return VV_INVALID;
    search_t s = {.lat = lat, .lon = lon, .mode = mode,
                  .rule = {nakshatras, tithis, varas, lagnas, flags},
                  .birth_nak = (bala & VV_REQUIRE_TARABALA) ? birth_nak : 1,
                  .birth_rashi = (bala & VV_REQUIRE_CHANDRABALA) ? birth_rashi : 1,
                  .bala = bala, .day_start = INFINITY, .month_start = INFINITY};
    for (int i = 0; i < 200; ++i) out[i] = NAN;
    const double step = seconds / 86400.0;
    if (resume) *resume = NAN;
    int n = 0, inside = 0;
    double from = start, t = start;
    int prev = passes(&s, t);
    if (prev < 0) return VV_INVALID;
    if (prev) inside = 1;
    while (t < end) {
        double next = t + step;
        if (!(next > t)) return VV_INVALID;
        if (next > end) next = end;
        const int now = passes(&s, next);
        if (now < 0) return VV_INVALID;
        if (now != prev) {
            /* Find the change to a second. */
            double lo = t, hi = next;
            while (hi - lo > 1.0 / 86400) {
                const double mid = 0.5 * (lo + hi);
                const int m = passes(&s, mid);
                if (m < 0) return VV_INVALID;
                if (m == prev) lo = mid;
                else hi = mid;
            }
            if (prev) {
                out[2 * n] = from;
                out[2 * n + 1] = hi;
                if (++n == 100) {
                    /* next is a sampled, rejected instant. Continuing there
                     * preserves the grid without repeating the last window. */
                    if (resume && next < end) *resume = next;
                    return VV_OK;
                }
            } else {
                from = hi;
            }
            inside = now;
        }
        prev = now;
        t = next;
    }
    if (inside && from < end && n < 100) {
        out[2 * n] = from;
        out[2 * n + 1] = end;
    }
    return VV_OK;
}


VV_EXPORT int vv_muhurta_search_bala(double start, double end, double lat, double lon, int mode,
                                     int nakshatras, int tithis, int varas, int lagnas, int flags,
                                     int birth_nak, int birth_rashi, int bala, double out[200]) {
    return search_windows(start, end, lat, lon, mode, nakshatras, tithis, varas, lagnas,
                          flags, birth_nak, birth_rashi, bala, 300, NULL, out);
}

VV_EXPORT int vv_muhurta_search_page(double start, double end, double lat, double lon, int mode,
                                     int nakshatras, int tithis, int varas, int lagnas, int flags,
                                     int birth_nak, int birth_rashi, int bala, int seconds, double out[201]) {
    if (!out || seconds < 10 || seconds > 300) return VV_INVALID;
    return search_windows(start, end, lat, lon, mode, nakshatras, tithis, varas, lagnas,
                          flags, birth_nak, birth_rashi, bala, seconds, out + 200, out);
}

VV_EXPORT int vv_muhurta_search(double start, double end, double lat, double lon, int mode,
                                int nakshatras, int tithis, int varas, int lagnas, int flags,
                                double out[200]) {
    return vv_muhurta_search_bala(start, end, lat, lon, mode, nakshatras, tithis, varas,
                                  lagnas, flags, 0, 0, 0, out);
}
