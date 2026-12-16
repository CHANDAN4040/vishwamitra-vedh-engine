/* Jaimini astrology: rashi drishti, arudha padas and Chara dasha.
 *
 * Signs are counted 0 (Mesha) to 11 (Meena) inside this file and 1 to 12
 * in the public results. Vrishchika and Kumbha have two lords (Mars and
 * Ketu, Saturn and Rahu); the stronger is chosen by the common rules
 * (Jaimini Sutras as taught by K. N. Rao): a lord in another sign wins
 * over one in the sign itself; then the one with more planets with it;
 * then the exalted one; then the one further advanced in its sign. */
#include "internal.h"

#include <math.h>

static int sign_of(double lon) { return (int)floor(vv_wrap(lon) / 30) % 12; }

/* Sign lords as indices into the place table below (0 Sun ... 6 Saturn,
 * 7 Rahu, 8 Ketu). */
enum { SU, MO, MA, ME, JU, VE, SA, RA, KE };
static const int lord_of[12] = {MA, VE, ME, MO, SU, ME, VE, MA, JU, SA, SA, JU};
static const int exalted_in[9] = {0, 1, 9, 5, 3, 11, 6, 1, 7};
static const int debilitated_in[9] = {6, 7, 3, 11, 9, 5, 0, 7, 1};

typedef struct {
    double lon[9];
    int sign[9];
    int lagna;
} jaimini_chart;

static int load_chart(double jd, double lat, double lon, int mode, jaimini_chart *c) {
    double chart[17];
    if (mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT ||
        vv_chart_ex(jd, lat, lon, mode, 0, chart))
        return VV_INVALID;
    /* vv_chart_ex order: Sun, Moon, Mercury, Venus, Mars, Jupiter, Saturn, Rahu */
    static const int slot[8] = {SU, MO, ME, VE, MA, JU, SA, RA};
    for (int i = 0; i < 8; ++i) c->lon[slot[i]] = vv_wrap(chart[1 + 2 * i]);
    c->lon[KE] = vv_wrap(c->lon[RA] + 180);
    for (int i = 0; i < 9; ++i) c->sign[i] = sign_of(c->lon[i]);
    c->lagna = sign_of(chart[0]);
    return VV_OK;
}

static int company(const jaimini_chart *c, int p) {
    int n = 0;
    for (int q = 0; q < 9; ++q)
        if (q != p && c->sign[q] == c->sign[p]) ++n;
    return n;
}

/* Lord of sign s (place index), with the stronger of two for Vrishchika
 * and Kumbha. */
static int sign_lord(const jaimini_chart *c, int s) {
    int a, b;
    if (s == 7) a = MA, b = KE;
    else if (s == 10) a = SA, b = RA;
    else return lord_of[s];
    const int a_in = c->sign[a] == s, b_in = c->sign[b] == s;
    if (a_in != b_in) return a_in ? b : a;
    const int ca = company(c, a), cb = company(c, b);
    if (ca != cb) return ca > cb ? a : b;
    const int ea = c->sign[a] == exalted_in[a], eb = c->sign[b] == exalted_in[b];
    if (ea != eb) return ea ? a : b;
    return fmod(c->lon[a], 30) >= fmod(c->lon[b], 30) ? a : b;
}

/* --- Rashi drishti ------------------------------------------------------- */

static void rashi_aspects(int s, int out[3]) {
    int n = 0;
    const int kind = s % 3; /* 0 movable, 1 fixed, 2 dual */
    for (int t = 0; t < 12 && n < 3; ++t) {
        if (t == s) continue;
        const int k = t % 3;
        const int adjacent = (t == (s + 1) % 12) || (t == (s + 11) % 12);
        if ((kind == 0 && k == 1 && !adjacent) || (kind == 1 && k == 0 && !adjacent) ||
            (kind == 2 && k == 2))
            out[n++] = t;
    }
}

VV_EXPORT int vv_rashi_drishti(int sign, double out[3]) {
    if (!out || sign < 1 || sign > 12) return VV_INVALID;
    int t[3];
    rashi_aspects(sign - 1, t);
    for (int i = 0; i < 3; ++i) out[i] = t[i] + 1;
    return VV_OK;
}

/* --- Arudha padas -------------------------------------------------------- */

static int arudha_of(const jaimini_chart *c, int s) {
    const int lord_sign = c->sign[sign_lord(c, s)];
    const int count = (lord_sign - s + 12) % 12; /* signs past the house */
    int pada = (lord_sign + count) % 12;
    if (pada == s || pada == (s + 6) % 12) pada = (pada + 9) % 12;
    return pada;
}

VV_EXPORT int vv_arudha(double jd, double lat, double lon, int mode, double out[12]) {
    jaimini_chart c;
    if (!out || load_chart(jd, lat, lon, mode, &c)) return VV_INVALID;
    for (int h = 0; h < 12; ++h) out[h] = arudha_of(&c, (c.lagna + h) % 12) + 1;
    return VV_OK;
}

/* --- Chara dasha --------------------------------------------------------- */

/* Savya (odd-footed) signs count forward: Mesha, Vrishabha, Mithuna, Tula,
 * Vrishchika, Dhanu. */
static int savya(int s) { return s <= 2 || (s >= 6 && s <= 8); }

static int chara_years(const jaimini_chart *c, int s) {
    const int lord = sign_lord(c, s);
    const int ls = c->sign[lord];
    int n = savya(s) ? (ls - s + 12) % 12 : (s - ls + 12) % 12;
    if (n == 0) n = 12;
    if (ls == exalted_in[lord]) n += 1;
    else if (ls == debilitated_in[lord]) n -= 1;
    if (n > 12) n = 12;
    if (n < 1) n = 1;
    return n;
}

VV_EXPORT int vv_chara_dasha(double birth, double lat, double lon, int mode, double year_days,
                             double out[72]) {
    jaimini_chart c;
    if (year_days == 0) year_days = 365.25;
    if (!out || !(year_days > 0) || !isfinite(birth) || load_chart(birth, lat, lon, mode, &c))
        return VV_INVALID;
    const int forward = savya((c.lagna + 8) % 12);
    double t = birth;
    for (int cycle = 0; cycle < 2; ++cycle)
        for (int k = 0; k < 12; ++k) {
            const int s = forward ? (c.lagna + k) % 12 : (c.lagna - k + 12) % 12;
            const int first = chara_years(&c, s);
            const int years = cycle == 0 ? first : 12 - first;
            double *o = out + 3 * (12 * cycle + k);
            if (years == 0) {
                o[0] = o[1] = o[2] = NAN;
                continue;
            }
            o[0] = s + 1;
            o[1] = t;
            t += years * year_days;
            o[2] = t;
        }
    return VV_OK;
}
