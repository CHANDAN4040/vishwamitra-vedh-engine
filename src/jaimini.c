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
    double asc;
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
    c->asc = vv_wrap(chart[0]);
    c->lagna = sign_of(c->asc);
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

static int arudha_projection(int from, int anchor) {
    const int count = (anchor - from + 12) % 12;
    const int sign = (anchor + count) % 12;
    return sign == from || sign == (from + 6) % 12 ? (sign + 9) % 12 : sign;
}

VV_EXPORT int vv_arudha(double jd, double lat, double lon, int mode, double out[12]) {
    jaimini_chart c;
    if (!out || load_chart(jd, lat, lon, mode, &c)) return VV_INVALID;
    for (int h = 0; h < 12; ++h) {
        const int sign = (c.lagna + h) % 12;
        out[h] = arudha_projection(sign, c.sign[sign_lord(&c, sign)]) + 1;
    }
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
    if (!out || !vv_year_days_ok(year_days) || !isfinite(birth) || load_chart(birth, lat, lon, mode, &c))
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

/* --- Narayana dasha ------------------------------------------------------ */

/* P. V. R. Narasimha Rao, "Vedic Astrology: An Integrated Approach", ch. 15
 * and 18 (after Sanjay Rath and Jaimini). Rahu is exalted in Vrishabha and
 * Mithuna and debilitated in Vrishchika and Dhanu; Ketu the reverse. */
static int exalted(int p, int s) {
    if (p == RA) return s == 1 || s == 2;
    if (p == KE) return s == 7 || s == 8;
    return s == exalted_in[p];
}

static int debilitated(int p, int s) {
    if (p == RA) return s == 7 || s == 8;
    if (p == KE) return s == 1 || s == 2;
    return s == debilitated_in[p];
}

/* Degrees advanced in the sign; the nodes move backward. */
static double advance(const jaimini_chart *c, int p) {
    const double d = fmod(c->lon[p], 30);
    return (p == RA || p == KE) ? 30 - d : d;
}

static int planets_in(const jaimini_chart *c, int s) {
    int n = 0;
    for (int q = 0; q < 9; ++q) n += c->sign[q] == s;
    return n;
}

static int aspects_sign(const jaimini_chart *c, int p, int s) {
    int t[3];
    rashi_aspects(c->sign[p], t);
    return t[0] == s || t[1] == s || t[2] == s;
}

/* Jupiter, Mercury and the given lord, counted when in sign s or aspecting
 * it by rashi drishti. */
static int jupiter_mercury_lord(const jaimini_chart *c, int s, int lord) {
    const int who[3] = {JU, ME, lord};
    int n = 0;
    for (int i = 0; i < 3; ++i) n += c->sign[who[i]] == s || aspects_sign(c, who[i], s);
    return n;
}

static int modality_rank(int s) { return s % 3 == 2 ? 3 : s % 3 == 1 ? 2 : 1; }

static int narayana_years(const jaimini_chart *c, int s);
static int stronger_planet(const jaimini_chart *c, int a, int b, int during);

/* Lord of sign s; for Vrishchika and Kumbha the stronger of the two lords:
 * the one outside the sign when the other is in it; then more planets with
 * it; then more of Jupiter, Mercury and its dispositor with or aspecting
 * it; then exalted; then in the stronger kind of sign (dual, fixed,
 * movable); then (for antardashas) the one giving the longer dasha to its
 * sign; then the one further advanced in its sign. */
static int stronger_planet(const jaimini_chart *c, int a, int b, int during) {
    if (a == b) return a;
    const int ca = company(c, a), cb = company(c, b);
    if (ca != cb) return ca > cb ? a : b;
    const int ja = jupiter_mercury_lord(c, c->sign[a], lord_of[c->sign[a]]);
    const int jb = jupiter_mercury_lord(c, c->sign[b], lord_of[c->sign[b]]);
    if (ja != jb) return ja > jb ? a : b;
    const int ea = exalted(a, c->sign[a]), eb = exalted(b, c->sign[b]);
    if (ea != eb) return ea ? a : b;
    const int ma = modality_rank(c->sign[a]), mb = modality_rank(c->sign[b]);
    if (ma != mb) return ma > mb ? a : b;
    if (during) {
        const int ya = narayana_years(c, c->sign[a]), yb = narayana_years(c, c->sign[b]);
        if (ya != yb) return ya > yb ? a : b;
    }
    return advance(c, a) > advance(c, b) ? a : b;
}

static int pvr_lord(const jaimini_chart *c, int s, int during) {
    int a, b;
    if (s == 7) a = MA, b = KE;
    else if (s == 10) a = SA, b = RA;
    else return lord_of[s];
    const int a_in = c->sign[a] == s, b_in = c->sign[b] == s;
    if (a_in != b_in) return a_in ? b : a;
    return stronger_planet(c, a, b, during);
}

/* The stronger of two signs: more planets; then more of Jupiter, Mercury
 * and the sign's lord in or aspecting it; then holding an exalted planet;
 * then its lord in a sign of the other parity; then dual over fixed over
 * movable; then its lord further advanced in its sign. */
static int stronger_sign(const jaimini_chart *c, int r1, int r2) {
    const int n1 = planets_in(c, r1), n2 = planets_in(c, r2);
    if (n1 != n2) return n1 > n2 ? r1 : r2;
    const int j1 = jupiter_mercury_lord(c, r1, lord_of[r1]);
    const int j2 = jupiter_mercury_lord(c, r2, lord_of[r2]);
    if (j1 != j2) return j1 > j2 ? r1 : r2;
    int e1 = 0, e2 = 0;
    for (int q = 0; q < 9; ++q) {
        if (c->sign[q] == r1 && exalted(q, r1)) e1 = 1;
        if (c->sign[q] == r2 && exalted(q, r2)) e2 = 1;
    }
    if (e1 != e2) return e1 ? r1 : r2;
    const int o1 = (r1 % 2) != (c->sign[lord_of[r1]] % 2);
    const int o2 = (r2 % 2) != (c->sign[lord_of[r2]] % 2);
    if (o1 != o2) return o1 ? r1 : r2;
    const int m1 = modality_rank(r1), m2 = modality_rank(r2);
    if (m1 != m2) return m1 > m2 ? r1 : r2;
    return advance(c, pvr_lord(c, r1, 0)) > advance(c, pvr_lord(c, r2, 0)) ? r1 : r2;
}

VV_EXPORT int vv_graha_arudhas(double jd, int mode, int true_node, int division, int scheme,
                               double out[9]) {
    double positions[36];
    if (!out || (true_node != 0 && true_node != 1) || vv_positions(jd, mode, true_node, positions))
        return VV_INVALID;
    static const int slot[9] = {VV_SUN, VV_MOON, VV_MARS, VV_MERCURY, VV_JUPITER, VV_VENUS,
                                 VV_SATURN, 10, 11};
    static const int domicile[9][2] = {{4, 4}, {3, 3}, {0, 7}, {2, 5}, {8, 11}, {1, 6},
                                         {9, 10}, {10, 10}, {7, 7}};
    jaimini_chart c = {0};
    for (int p = 0; p < 9; ++p) {
        double varga[2];
        if (vv_varga_ex(positions[3 * slot[p]], division, scheme, varga)) return VV_INVALID;
        c.sign[p] = (int)varga[0] - 1;
        c.lon[p] = varga[1];
    }
    for (int p = 0; p < 9; ++p) {
        const int a = domicile[p][0], b = domicile[p][1];
        const int anchor = a == b ? a : stronger_sign(&c, a, b);
        out[p] = arudha_projection(c.sign[p], anchor) + 1;
    }
    return VV_OK;
}

/* Years of a Narayana dasha: signs from the dasha sign to its lord less
 * one (forward for odd-footed signs, backward for even-footed), 12 when
 * the lord is in the sign, one more when the lord is exalted and one less
 * when debilitated. */
static int narayana_years(const jaimini_chart *c, int s) {
    const int lord = pvr_lord(c, s, 0);
    const int ls = c->sign[lord];
    int n = savya(s) ? (ls - s + 12) % 12 : (s - ls + 12) % 12;
    if (n == 0) n = 12;
    if (exalted(lord, ls)) n += 1;
    else if (debilitated(lord, ls)) n -= 1;
    return n;
}

/* Order of the 12 dashas from seed: movable signs one after another,
 * fixed signs every 6th (8th backward), dual signs by trines; forward for
 * odd-footed seeds, backward for even-footed ones, reversed when Ketu is
 * in the seed; with Saturn there (and not Ketu), always one after another
 * forward. */
static void narayana_order(const jaimini_chart *c, int seed, int order[12]) {
    int forward = savya(seed);
    int consecutive = seed % 3 == 0;
    if (c->sign[KE] == seed) forward = !forward;
    else if (c->sign[SA] == seed) forward = 1, consecutive = 1;
    int s = seed;
    for (int k = 0; k < 12; ++k) {
        order[k] = s;
        int step;
        if (consecutive) step = forward ? 1 : 11;
        else if (seed % 3 == 1) step = forward ? 7 : 5;
        else step = (k % 3 == 2) ? (forward ? 11 : 1) : (forward ? 8 : 4);
        s = (s + step) % 12;
    }
}

VV_EXPORT int vv_narayana_dasha(double birth, double lat, double lon, int mode, double year_days,
                                double out[72]) {
    jaimini_chart c;
    if (year_days == 0) year_days = 365.25;
    if (!out || !vv_year_days_ok(year_days) || !isfinite(birth) || load_chart(birth, lat, lon, mode, &c))
        return VV_INVALID;
    int order[12];
    narayana_order(&c, stronger_sign(&c, c.lagna, (c.lagna + 6) % 12), order);
    double t = birth;
    for (int cycle = 0; cycle < 2; ++cycle)
        for (int k = 0; k < 12; ++k) {
            const int first = narayana_years(&c, order[k]);
            int years = cycle == 0 ? first : 12 - first;
            if (years < 0) years = 0;
            double *o = out + 3 * (12 * cycle + k);
            if (years == 0) {
                o[0] = o[1] = o[2] = NAN;
                continue;
            }
            o[0] = order[k] + 1;
            o[1] = t;
            t += years * year_days;
            o[2] = t;
        }
    return VV_OK;
}

static void narayana_children(const jaimini_chart *c, int sign, int order[12]) {
    const int seed = stronger_sign(c, sign, (sign + 6) % 12);
    const int start = c->sign[pvr_lord(c, seed, 1)];
    int step = start % 2 == 0 ? 1 : 11;  /* odd signs (Mesha, Mithuna, ...) forward */
    if (c->sign[SA] == seed) step = 1;
    if (c->sign[KE] == seed) step = 12 - step;
    for (int k = 0; k < 12; ++k) order[k] = (start + step * k) % 12;
}

VV_EXPORT int vv_narayana_antardasha(double birth, double lat, double lon, int mode, int sign,
                                     double out[12]) {
    jaimini_chart c;
    if (!out || sign < 1 || sign > 12 || !isfinite(birth) || load_chart(birth, lat, lon, mode, &c))
        return VV_INVALID;
    int order[12];
    narayana_children(&c, sign - 1, order);
    for (int k = 0; k < 12; ++k) out[k] = order[k] + 1;
    return VV_OK;
}

/* --- Sthira and Shoola dashas ---------------------------------------- */

static int jaimini_sign_dignity(int p, int s) {
    const int lord = lord_of[s];
    if (debilitated(p, s)) return 0;
    return lord == p || exalted(p, s) || vv_natural_relation[p][lord] > 0;
}

/* Brahma: of the 6th, 8th and 12th lords from the stronger of the lagna
 * and the 7th (nodes left out), score one each for standing in a friendly,
 * own or exaltation sign, in an odd sign and in the first seven houses
 * from that sign; the stronger of the two best scorers. */
static int brahma(const jaimini_chart *c) {
    const int ref = stronger_sign(c, c->lagna, (c->lagna + 6) % 12);
    int cand[3], score[3], n = 0;
    static const int offset[3] = {5, 7, 11};
    for (int i = 0; i < 3; ++i) {
        const int l = pvr_lord(c, (ref + offset[i]) % 12, 0);
        if (l == RA || l == KE) continue;
        int dup = 0;
        for (int j = 0; j < n; ++j) dup |= cand[j] == l;
        if (dup) continue;
        const int s = c->sign[l];
        cand[n] = l;
        score[n] = jaimini_sign_dignity(l, s) + (s % 2 == 0) + ((s - ref + 12) % 12 <= 6);
        ++n;
    }
    if (n == 0) return -1;
    /* Stable sort by score, highest first. */
    for (int i = 1; i < n; ++i)
        for (int j = i; j > 0 && score[j] > score[j - 1]; --j) {
            int t = score[j]; score[j] = score[j - 1]; score[j - 1] = t;
            t = cand[j]; cand[j] = cand[j - 1]; cand[j - 1] = t;
        }
    return n == 1 ? cand[0] : stronger_planet(c, cand[0], cand[1], 0);
}

static const int body_of_place[7] = {VV_SUN, VV_MOON, VV_MARS, VV_MERCURY, VV_JUPITER, VV_VENUS,
                                     VV_SATURN};

VV_EXPORT int vv_sthira_dasha(double birth, double lat, double lon, int mode, double year_days,
                              double out[37]) {
    jaimini_chart c;
    if (year_days == 0) year_days = 365.25;
    if (!out || !vv_year_days_ok(year_days) || !isfinite(birth) || load_chart(birth, lat, lon, mode, &c))
        return VV_INVALID;
    const int b = brahma(&c);
    if (b < 0) return VV_INVALID;
    out[0] = body_of_place[b];
    double t = birth;
    for (int k = 0; k < 12; ++k) {
        const int s = (c.sign[b] + k) % 12;
        out[1 + 3 * k] = s + 1;
        out[2 + 3 * k] = t;
        t += (7 + s % 3) * year_days;
        out[3 + 3 * k] = t;
    }
    return VV_OK;
}

VV_EXPORT int vv_shoola_dasha(double birth, double lat, double lon, int mode, double year_days,
                              double out[36]) {
    jaimini_chart c;
    if (year_days == 0) year_days = 365.25;
    if (!out || !vv_year_days_ok(year_days) || !isfinite(birth) || load_chart(birth, lat, lon, mode, &c))
        return VV_INVALID;
    const int seed = stronger_sign(&c, c.lagna, (c.lagna + 6) % 12);
    for (int k = 0; k < 12; ++k) {
        out[3 * k] = (seed + k) % 12 + 1;
        out[3 * k + 1] = birth + 9 * k * year_days;
        out[3 * k + 2] = birth + 9 * (k + 1) * year_days;
    }
    return VV_OK;
}

VV_EXPORT int vv_shoola_antardasha(double birth, double lat, double lon, int mode, int sign,
                                   double out[12]) {
    jaimini_chart c;
    if (!out || sign < 1 || sign > 12 || !isfinite(birth) || load_chart(birth, lat, lon, mode, &c))
        return VV_INVALID;
    const int seed = stronger_sign(&c, sign - 1, (sign + 5) % 12);
    for (int k = 0; k < 12; ++k) out[k] = (seed + k) % 12 + 1;
    return VV_OK;
}

/* --- Additional BPHS sign dashas ---------------------------------------- */

static void kendradi_order(const jaimini_chart *c, int seed, int step, int order[12]) {
    for (int group = 0; group < 3; ++group) {
        int *signs = order + 4 * group;
        for (int i = 0; i < 4; ++i) {
            const int sign = (seed + step * (group + 3 * i)) % 12;
            int j = i;
            while (j > 0 && stronger_sign(c, sign, signs[j - 1]) == sign) {
                signs[j] = signs[j - 1];
                --j;
            }
            signs[j] = sign;
        }
    }
}

static int rashi_seed(const jaimini_chart *c, int system) {
    if (system == VV_TRIKONA) {
        const int lagna_or_fifth = stronger_sign(c, (c->lagna + 4) % 12, c->lagna);
        return stronger_sign(c, (c->lagna + 8) % 12, lagna_or_fifth);
    }
    if (system == VV_KENDRADI_ATMAKARAKA) {
        int karaka = SU;
        /* Seven-karaka scheme, same order and tie rule as vv_chara_karakas. */
        for (int p = MO; p <= SA; ++p)
            if (advance(c, p) > advance(c, karaka)) karaka = p;
        return c->sign[karaka];
    }
    return stronger_sign(c, (c->lagna + 6) % 12, c->lagna);
}

static int rashi_tradition_valid(int system, int tradition) {
    if (system < VV_YOGARDHA || system > VV_PARYAYA) return 0;
    switch (tradition) {
    case VV_RASHI_DEFAULT: return 1;
    case VV_RASHI_SUDASA_PLANET_DIRECTION: return system == VV_SUDASA;
    case VV_RASHI_CHAKRA_SEASONAL: return system == VV_CHAKRA_DASHA;
    case VV_RASHI_NAVAMSA_ADARSHA: return system == VV_NAVAMSA_DASHA;
    case VV_RASHI_VARNADA_SEED_DIRECTION: return system == VV_VARNADA_DASHA;
    default: return 0;
    }
}

static void grouped_order(int seed, int step, int stride, int order[12]) {
    int k = 0;
    for (int group = 0; group < stride; ++group)
        for (int offset = group; offset < 12; offset += stride)
            order[k++] = (seed + step * offset) % 12;
}

static void drig_order(const jaimini_chart *c, int order[12]) {
    int k = 0;
    for (int house = 8; house <= 10; ++house) {
        const int sign = (c->lagna + house) % 12;
        const int step = savya(sign) ? 1 : 11;
        int aspects[3];
        rashi_aspects(sign, aspects);
        order[k++] = sign;
        for (int i = 1; i < 12; ++i) {
            const int candidate = (sign + step * i) % 12;
            if (candidate == aspects[0] || candidate == aspects[1] || candidate == aspects[2])
                order[k++] = candidate;
        }
    }
}

static int chakra_seed(const jaimini_chart *c, double birth, double lat, double lon, int mode,
                       int tradition, int *seed) {
    double day[12];
    const int status = vv_hindu_day(birth, lat, lon, mode, day);
    if (status != VV_OK) return status;
    if (!isfinite(day[1])) return VV_NO_EVENT;
    const double night = day[2] - day[1];
    double dawn = 5.0 / 60, dusk = dawn, next_dawn = dawn;
    if (tradition == VV_RASHI_CHAKRA_SEASONAL) {
        double previous[12];
        const int prev_status = vv_hindu_day(day[0] - 0.01, lat, lon, mode, previous);
        if (prev_status != VV_OK) return prev_status;
        if (!isfinite(previous[1])) return VV_NO_EVENT;
        dawn = (day[0] - previous[1]) / 6;
        dusk = next_dawn = night / 6;
    }
    const int twilight = birth - day[0] < dawn || fabs(birth - day[1]) < dusk ||
                         day[2] - birth < next_dawn;
    *seed = twilight ? (c->lagna + 1) % 12 :
            birth < day[1] ? c->sign[lord_of[c->lagna]] : c->lagna;
    return VV_OK;
}

static void paryaya_order(const jaimini_chart *c, int order[12]) {
    const int stride = c->lagna % 3 == 0 ? 3 : c->lagna % 3 == 1 ? 6 : 4;
    int seed = c->lagna;
    for (int i = stride; i < 12; i += stride)
        seed = stronger_sign(c, (c->lagna + i) % 12, seed);
    const int forward = savya(seed) != (c->sign[SA] == seed);
    grouped_order(seed, forward ? 1 : 11, stride, order);
}

static int rashi_periods(const jaimini_chart *c, double birth, double lat, double lon, int mode,
                         int system, int tradition, double year_days, double out[36]) {
    int seed = c->lagna, step = 1, varnada = 0;
    int order[12];
    double balance = 1;
    switch (system) {
    case VV_SUDASA: {
        const double sree = vv_sree_lagna(c->asc, c->lon[MO]);
        seed = sign_of(sree);
        balance = 1 - fmod(sree, 30) / 30;
        step = seed % 2 == 0 ? 1 : 11;
        if (tradition == VV_RASHI_SUDASA_PLANET_DIRECTION) {
            if (c->sign[SA] == seed) step = 1;
            if (c->sign[KE] == seed) step = 12 - step;
        }
        grouped_order(seed, step, 3, order);
        break;
    }
    case VV_DRIG:
        drig_order(c, order);
        break;
    case VV_CHAKRA_DASHA: {
        const int status = chakra_seed(c, birth, lat, lon, mode, tradition, &seed);
        if (status != VV_OK) return status;
        grouped_order(seed, 1, 1, order);
        break;
    }
    case VV_VARNADA_DASHA: {
        double lagnas[15];
        const int status = vv_special_lagnas(birth, lat, lon, mode, lagnas);
        if (status != VV_OK) return status;
        varnada = sign_of(lagnas[7]);
        seed = stronger_sign(c, sign_of(lagnas[1]), c->lagna);
        const int direction_sign = tradition == VV_RASHI_VARNADA_SEED_DIRECTION ? seed : c->lagna;
        grouped_order(seed, direction_sign % 2 == 0 ? 1 : 11, 1, order);
        break;
    }
    case VV_NAVAMSA_DASHA: {
        double nav[2];
        if (vv_varga(c->asc, 9, nav) != VV_OK) return VV_INVALID;
        seed = (int)nav[0] - 1;
        if (tradition == VV_RASHI_NAVAMSA_ADARSHA && seed % 2 != 0) {
            static const int counterpart[6] = {6, 10, 2, 0, 4, 8};
            seed = counterpart[seed / 2];
        }
        grouped_order(seed, seed % 2 == 0 ? 1 : 11, 1, order);
        break;
    }
    case VV_PARYAYA:
        paryaya_order(c, order);
        break;
    default:
        seed = rashi_seed(c, system);
        step = seed % 2 == 0 ? 1 : 11;
        if (system == VV_KENDRADI_LAGNA || system == VV_KENDRADI_ATMAKARAKA)
            kendradi_order(c, seed, step, order);
        else
            grouped_order(seed, step, system == VV_MANDUKA ? 3 : 1, order);
    }

    double t = birth;
    for (int k = 0; k < 12; ++k) {
        const int sign = order[k];
        const int fixed = 7 + sign % 3;
        double years;
        switch (system) {
        case VV_MANDUKA: years = fixed; break;
        case VV_YOGARDHA: years = (chara_years(c, sign) + fixed) / 2.0; break;
        case VV_CHAKRA_DASHA: years = 10; break;
        case VV_NAVAMSA_DASHA: years = 9; break;
        case VV_VARNADA_DASHA: years = (sign + 12 - varnada) % 12; break;
        case VV_SUDASA:
        case VV_DRIG:
        case VV_PARYAYA: years = narayana_years(c, sign); break;
        default: years = chara_years(c, sign);
        }
        /* The initial Sudasa interval starts at birth and contains its
         * remaining fraction, matching the worked book schedule. */
        if (k == 0) years *= balance;
        out[3 * k] = sign + 1;
        out[3 * k + 1] = t;
        t += years * year_days;
        out[3 * k + 2] = t;
    }
    return VV_OK;
}

VV_EXPORT int vv_rashi_dasha_ex(double birth, double lat, double lon, int mode, int system,
                              int tradition, double year_days, double out[36]) {
    jaimini_chart c;
    if (year_days == 0) year_days = 365.25;
    if (!out || !rashi_tradition_valid(system, tradition) || !vv_year_days_ok(year_days) ||
        !isfinite(birth) || load_chart(birth, lat, lon, mode, &c))
        return VV_INVALID;
    return rashi_periods(&c, birth, lat, lon, mode, system, tradition, year_days, out);
}

VV_EXPORT int vv_rashi_dasha(double birth, double lat, double lon, int mode, int system,
                            double year_days, double out[36]) {
    return vv_rashi_dasha_ex(birth, lat, lon, mode, system, VV_RASHI_DEFAULT, year_days, out);
}

VV_EXPORT int vv_rashi_antardasha(double birth, double lat, double lon, int mode, int system,
                                 int tradition, double year_days, int period, double out[36]) {
    jaimini_chart c;
    if (year_days == 0) year_days = 365.25;
    if (!out || period < 0 || period >= 12 || !rashi_tradition_valid(system, tradition) ||
        !vv_year_days_ok(year_days) || !isfinite(birth) || load_chart(birth, lat, lon, mode, &c))
        return VV_INVALID;
    double parents[36];
    const int status = rashi_periods(&c, birth, lat, lon, mode, system, tradition, year_days, parents);
    if (status != VV_OK) return status;
    const int sign = (int)parents[3 * period] - 1;
    const double start = parents[3 * period + 1], end = parents[3 * period + 2];
    if (start == end) return VV_NO_EVENT;
    int order[12];
    if (system == VV_CHAKRA_DASHA)
        grouped_order(c.sign[lord_of[sign]], 1, 1, order);
    else if (system == VV_VARNADA_DASHA)
        grouped_order(sign, sign % 2 == 0 ? 1 : 11, 1, order);
    else
        narayana_children(&c, sign, order);
    /* Sudasa at birth is the tail of a full period. Preserve the original
     * subdivisions and mark antardashas that already ended as NaN. */
    double full_start = start;
    if (system == VV_SUDASA && period == 0)
        full_start = end - narayana_years(&c, sign) * year_days;
    for (int k = 0; k < 12; ++k) {
        const double child_end = k == 11 ? end : full_start + (end - full_start) * (k + 1) / 12;
        if (child_end <= start) {
            out[3 * k] = out[3 * k + 1] = out[3 * k + 2] = NAN;
        } else {
            const double child_start = full_start + (end - full_start) * k / 12;
            out[3 * k] = order[k] + 1;
            out[3 * k + 1] = fmax(start, child_start);
            out[3 * k + 2] = child_end;
        }
    }
    return VV_OK;
}

/* --- Argala ---------------------------------------------------------- */

VV_EXPORT int vv_argala(double jd, double lat, double lon, int mode, double out[180]) {
    /* Argala houses and the houses obstructing them (BPHS 31). */
    static const int from[5] = {2, 4, 11, 5, 3}, against[5] = {12, 10, 3, 9, 0};
    jaimini_chart c;
    if (!out || !isfinite(jd) || load_chart(jd, lat, lon, mode, &c)) return VV_INVALID;
    for (int s = 0; s < 12; ++s)
        for (int k = 0; k < 5; ++k) {
            int cause = 0, block = 0, n_cause = 0, n_block = 0;
            for (int p = 0; p < 9; ++p) {
                const int h = (c.sign[p] - s + 12) % 12 + 1;
                const int malefic = p == SU || p == MA || p == SA || p == RA || p == KE;
                if (h == from[k] && (k < 4 || malefic)) cause |= 1 << p, ++n_cause;
                if (against[k] && h == against[k]) block |= 1 << p, ++n_block;
            }
            double *o = out + 15 * s + 3 * k;
            o[0] = cause;
            o[1] = block;
            o[2] = n_cause > n_block;
        }
    return VV_OK;
}
