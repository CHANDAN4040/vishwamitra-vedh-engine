/* Birth-chart tables of the Hindu tradition that depend only on where the
 * Moon, the lagna and the planets fall: the Avakahada chakra, the ghataka
 * chakra, the five-fold friendship of the planets, Jaimini's chara
 * karakas, and the ishtakala (time from sunrise) with local mean time. */
#include "internal.h"

#include <math.h>

static int sign_of(double lon) { return (int)floor(vv_wrap(lon) / 30) % 12; }

/* Sign lords Aries ... Pisces as enum vv_body. */
static const int sign_lord[12] = {VV_MARS, VV_VENUS, VV_MERCURY, VV_MOON, VV_SUN, VV_MERCURY,
                                  VV_VENUS, VV_MARS, VV_JUPITER, VV_SATURN, VV_SATURN,
                                  VV_JUPITER};
/* Vimshottari lords of the nakshatras, from Ashwini, repeating every nine. */
static const int nakshatra_lord[9] = {VV_KETU, VV_VENUS, VV_SUN, VV_MOON, VV_MARS,
                                      VV_RAHU, VV_JUPITER, VV_SATURN, VV_MERCURY};

/* --- Avakahada chakra -------------------------------------------------- */

/* Yoni of each nakshatra (enum vv_yoni). */
static const int yoni[27] = {1, 2, 3, 4, 4, 5, 6, 3, 6, 7, 7, 8, 9, 10,
                             9, 10, 11, 11, 5, 12, 13, 12, 14, 1, 14, 8, 2};
/* Gana: 1 Deva, 2 Manushya, 3 Rakshasa. */
static const int gana[27] = {1, 2, 3, 2, 1, 2, 1, 1, 3, 3, 2, 2, 1, 3,
                             1, 3, 1, 3, 3, 2, 2, 1, 3, 3, 2, 2, 1};
/* Nadi: 1 Adi, 2 Madhya, 3 Antya (the zig-zag of three). */
static int nadi_of(int nak) {
    static const int cycle[6] = {1, 2, 3, 3, 2, 1};
    return cycle[(nak - 1) % 6];
}
/* Paya by the Moon's nakshatra: 1 gold, 2 silver, 3 copper, 4 iron. */
static int paya_of_nakshatra(int nak) {
    if (nak == 27 || nak <= 2) return 1;
    if (nak <= 5) return 4;
    if (nak <= 17) return 2;
    return 3;
}
/* Paya by the Moon's house from the lagna (1, 6, 11 gold; 2, 5, 9
 * silver; 3, 7, 10 copper; 4, 8, 12 iron). */
static int paya_of_house(int house) {
    static const int paya[12] = {1, 2, 3, 4, 2, 1, 3, 4, 2, 3, 1, 4};
    return paya[house - 1];
}
/* Vashya of a sign and degree: 1 chatushpada, 2 manava (dvipada),
 * 3 jalachara, 4 vanachara, 5 keeta. Sagittarius is manava in its first
 * half; Capricorn chatushpada in its first half. */
static int vashya_of(int sign, double deg) {
    static const int v[12] = {1, 1, 2, 3, 4, 2, 2, 5, 0, 0, 2, 3};
    if (sign == 8) return deg < 15 ? 2 : 1;
    if (sign == 9) return deg < 15 ? 1 : 3;
    return v[sign];
}

VV_EXPORT int vv_avakahada(double jd, double lat, double lon, int mode, double out[20]) {
    double chart[17], trop[17];
    if (!out || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT ||
        vv_chart_ex(jd, lat, lon, mode, 0, chart) ||
        vv_chart_ex(jd, lat, lon, VV_TROPICAL, 0, trop))
        return VV_INVALID;
    const double moon = vv_wrap(chart[3]);
    const int nak = (int)floor(moon * 27 / 360) % 27 + 1;
    const int pada = (int)floor(moon * 108 / 360) % 4 + 1;
    const int rashi = sign_of(moon), lagna = sign_of(chart[0]);
    const int house = (rashi - lagna + 12) % 12 + 1;
    /* Element and varna follow the triplicity: fire Kshatriya, earth
     * Vaishya, air Shudra, water Brahmin. */
    static const int varna[4] = {2, 3, 4, 1};
    const double values[20] = {
        nak, pada, rashi + 1, sign_lord[rashi], nakshatra_lord[(nak - 1) % 9],
        varna[rashi % 4], vashya_of(rashi, moon - 30 * rashi), yoni[nak - 1], gana[nak - 1],
        nadi_of(nak), paya_of_nakshatra(nak), paya_of_house(house), rashi % 4 + 1,
        4 * (nak - 1) + pada, lagna + 1, sign_lord[lagna], sign_of(chart[1]) + 1,
        sign_of(trop[1]) + 1, house, moon
    };
    for (int i = 0; i < 20; ++i) out[i] = values[i];
    return VV_OK;
}

/* --- Ghataka chakra ---------------------------------------------------- */

/* Muhurta Chintamani (yatra prakarana) as printed in the Date panchang:
 * for each Moon sign, the month (1 Chaitra ... 12 Phalguna), tithi group
 * (1 Nanda ... 5 Purna), vara (enum vv_vara), nakshatra, yoga, karana
 * (enum vv_karana), prahara, and the ghata Chandra counted from the sign
 * for men and for women. */
static const signed char ghataka[12][9] = {
    /* Mesha */      {8, 1, 1, 10, 1, 1, 1, 1, 1},
    /* Vrishabha */  {9, 5, 7, 13, 24, 8, 4, 5, 8},
    /* Mithuna */    {4, 2, 2, 15, 19, 3, 3, 9, 7},
    /* Karka */      {10, 2, 4, 17, 13, 10, 1, 2, 9},
    /* Simha */      {3, 3, 7, 19, 8, 1, 1, 6, 4},
    /* Kanya */      {6, 5, 7, 22, 24, 3, 1, 10, 3},
    /* Tula */       {11, 4, 5, 24, 24, 4, 4, 3, 6},
    /* Vrishchika */ {7, 1, 6, 27, 17, 5, 1, 7, 2},
    /* Dhanu */      {5, 3, 6, 2, 15, 4, 1, 4, 10},
    /* Makara */     {2, 4, 3, 4, 27, 8, 4, 8, 11},
    /* Kumbha */     {1, 3, 5, 6, 10, 11, 3, 11, 5},
    /* Meena */      {12, 5, 6, 9, 15, 9, 4, 12, 12},
};

VV_EXPORT int vv_ghataka(int moon_sign, double out[9]) {
    if (!out || moon_sign < 1 || moon_sign > 12) return VV_INVALID;
    const signed char *g = ghataka[moon_sign - 1];
    for (int i = 0; i < 7; ++i) out[i] = g[i];
    out[7] = (moon_sign - 1 + g[7] - 1) % 12 + 1;
    out[8] = (moon_sign - 1 + g[8] - 1) % 12 + 1;
    return VV_OK;
}

/* --- Panchadha maitri -------------------------------------------------- */

/* Naisargika relationship, Sun to Saturn in the traditional order Sun,
 * Moon, Mars, Mercury, Jupiter, Venus, Saturn: 1 friend, 0 neutral,
 * -1 enemy, of the row planet towards the column planet (BPHS 3.55). */
const int vv_natural_relation[7][7] = {
    /*        Su  Mo  Ma  Me  Ju  Ve  Sa */
    /* Su */ { 0,  1,  1,  0,  1, -1, -1},
    /* Mo */ { 1,  0,  0,  1,  0,  0,  0},
    /* Ma */ { 1,  1,  0, -1,  1,  0,  0},
    /* Me */ { 1, -1,  0,  0,  0,  1,  0},
    /* Ju */ { 1,  1,  1, -1,  0, -1,  0},
    /* Ve */ {-1, -1,  0,  1,  0,  0,  1},
    /* Sa */ {-1, -1, -1,  1,  0,  1,  0},
};
/* vv_body of the traditional order. */
static const int traditional[7] = {VV_SUN, VV_MOON, VV_MARS, VV_MERCURY, VV_JUPITER, VV_VENUS,
                                   VV_SATURN};

VV_EXPORT int vv_maitri(double jd, int mode, double out[147]) {
    double pos[36];
    if (!out || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT || vv_positions(jd, mode, 0, pos))
        return VV_INVALID;
    int sign[7];
    for (int p = 0; p < 7; ++p) sign[p] = sign_of(pos[3 * traditional[p]]);
    for (int a = 0; a < 7; ++a)
        for (int b = 0; b < 7; ++b) {
            const int i = 7 * a + b;
            if (a == b) {
                out[i] = out[49 + i] = out[98 + i] = 0;
                continue;
            }
            const int house = (sign[b] - sign[a] + 12) % 12 + 1;
            const int temporal = (house == 2 || house == 3 || house == 4 || house == 10 ||
                                  house == 11 || house == 12) ? 1 : -1;
            out[i] = vv_natural_relation[a][b];
            out[49 + i] = temporal;
            out[98 + i] = vv_natural_relation[a][b] + temporal;
        }
    return VV_OK;
}

/* --- Chara karakas ------------------------------------------------------ */

VV_EXPORT int vv_chara_karakas(double jd, int mode, int count, double out[10]) {
    double pos[36];
    if (!out || (count != 7 && count != 8) || mode < VV_TROPICAL ||
        mode >= VV_AYANAMSA_COUNT || vv_positions(jd, mode, 0, pos))
        return VV_INVALID;
    int body[8] = {VV_SUN, VV_MOON, VV_MARS, VV_MERCURY, VV_JUPITER, VV_VENUS, VV_SATURN,
                   VV_RAHU};
    double deg[8], full[8];
    for (int i = 0; i < 8; ++i) {
        const double L = vv_wrap(pos[3 * (i < 7 ? body[i] : 10)]);
        full[i] = L;
        deg[i] = fmod(L, 30);
        if (i == 7) deg[i] = 30 - deg[i]; /* Rahu counts backwards */
    }
    /* Order by degree in the sign, highest first (stable for ties). */
    int order[8];
    for (int i = 0; i < count; ++i) order[i] = i;
    for (int i = 1; i < count; ++i)
        for (int j = i; j > 0 && deg[order[j]] > deg[order[j - 1]]; --j) {
            const int t = order[j];
            order[j] = order[j - 1];
            order[j - 1] = t;
        }
    for (int i = 0; i < 8; ++i) out[i] = NAN;
    if (count == 8) {
        for (int i = 0; i < 8; ++i) out[i] = body[order[i]];
    } else {
        /* AK, AmK, BK, MK, (no PiK), PK, GK, DK */
        static const int slot[7] = {0, 1, 2, 3, 5, 6, 7};
        for (int i = 0; i < 7; ++i) out[slot[i]] = body[order[i]];
    }
    double nav[2];
    vv_varga(full[order[0]], 9, nav);
    out[8] = nav[0];
    out[9] = deg[order[0]];
    return VV_OK;
}

/* --- Ishtakala and local mean time ------------------------------------ */

VV_EXPORT int vv_ishtakala(double jd, double lat, double lon, double zone_hours,
                           double out[7]) {
    double day[12];
    if (!out || !isfinite(zone_hours) || fabs(zone_hours) > 14) return VV_INVALID;
    const int status = vv_hindu_day(jd, lat, lon, VV_LAHIRI, day);
    if (status) return status;
    const double ghati = (jd - day[0]) * 60;
    const double total_vipala = ghati * 3600;
    const double lmt = fmod((jd + 0.5) * 24 + lon / 15, 24);
    const double values[7] = {
        day[0], ghati, floor(ghati), floor(fmod(total_vipala / 60, 60)),
        fmod(total_vipala, 60), lmt < 0 ? lmt + 24 : lmt, (lon / 15 - zone_hours) * 60
    };
    for (int i = 0; i < 7; ++i) out[i] = values[i];
    return VV_OK;
}

/* --- Aspects on bhava madhyas ------------------------------------------ */

/* Aspect angle, weight and orb, with strength weight * (1 - orb/max). */
static const double cusp_aspect[5][3] = {
    {0, 10, 15}, {180, 10, 15}, {60, 3, 6}, {45, 1, 1}, {135, 1, 1},
};

VV_EXPORT int vv_bhava_aspects(double jd, double lat, double lon, int mode, int one_sided,
                               double out[168]) {
    double pos[36], madhya[12];
    if (!out || (one_sided != 0 && one_sided != 1) || mode < VV_TROPICAL ||
        mode >= VV_AYANAMSA_COUNT || vv_positions(jd, mode, 0, pos) ||
        vv_houses(jd, lat, lon, VV_PORPHYRY, mode, madhya))
        return VV_INVALID;
    for (int p = 0; p < 7; ++p)
        for (int h = 0; h < 12; ++h) {
            double *o = out + 24 * p + 2 * h;
            o[0] = NAN;
            o[1] = 0;
            const double d = vv_wrap(madhya[h] - pos[3 * traditional[p]]);
            for (int a = 0; a < 5; ++a) {
                const double *asp = cusp_aspect[a];
                double orb;
                if (one_sided) orb = fabs(d - asp[0]); /* no wrap at 0/360 */
                else {
                    orb = fabs(d - asp[0]);
                    if (360 - orb < orb) orb = 360 - orb;
                    const double back = fabs(360 - d - asp[0]);
                    if (back < orb) orb = back;
                }
                if (orb <= asp[2]) {
                    const double s = asp[1] * (1 - orb / asp[2]);
                    if (s > o[1]) {
                        o[0] = asp[0];
                        o[1] = s;
                    }
                }
            }
        }
    return VV_OK;
}

/* --- Ashtakoota milan ---------------------------------------------------- */

/* Yoni koota points (rows and columns in enum vv_yoni order). */
static const signed char yoni_points[14][14] = {
    {4, 2, 2, 3, 2, 2, 2, 1, 0, 1, 3, 3, 2, 1}, {2, 4, 3, 3, 2, 2, 2, 2, 3, 1, 2, 3, 2, 0},
    {2, 3, 4, 2, 1, 2, 1, 3, 3, 1, 2, 0, 3, 1}, {3, 3, 2, 4, 2, 1, 1, 1, 1, 2, 2, 2, 0, 2},
    {2, 2, 1, 2, 4, 2, 1, 2, 2, 1, 0, 2, 1, 1}, {2, 2, 2, 1, 2, 4, 0, 2, 2, 1, 3, 3, 2, 1},
    {2, 2, 1, 1, 1, 0, 4, 2, 2, 2, 2, 2, 1, 2}, {1, 2, 3, 1, 2, 2, 2, 4, 3, 0, 3, 2, 2, 1},
    {0, 3, 3, 1, 2, 2, 2, 3, 4, 1, 2, 2, 2, 1}, {1, 1, 1, 2, 1, 1, 2, 0, 1, 4, 1, 1, 2, 1},
    {3, 2, 2, 2, 0, 3, 2, 3, 2, 1, 4, 2, 2, 1}, {3, 3, 0, 2, 2, 3, 2, 2, 2, 1, 2, 4, 3, 2},
    {2, 2, 3, 0, 1, 2, 1, 2, 2, 2, 2, 3, 4, 2}, {1, 0, 1, 2, 1, 1, 2, 1, 1, 1, 1, 2, 2, 4},
};
/* Vashya koota points, groom's vashya (row) with the bride's (column),
 * in enum vv_vashya order. */
static const double vashya_points[5][5] = {
    {2, 1, 1, 0.5, 1}, {1, 2, 0.5, 0, 1}, {1, 0.5, 2, 1, 1}, {0, 0, 0, 2, 0}, {1, 1, 1, 0, 2},
};
/* Gana koota points, groom's gana (row) with the bride's (column). */
static const double gana_points[3][3] = {{6, 6, 0}, {5, 6, 0}, {1, 0, 6}};
/* vv_body -> traditional order index (Sun to Saturn). */
static int trad_index(int body) {
    for (int i = 0; i < 7; ++i)
        if (traditional[i] == body) return i;
    return 0;
}

static int tara_good(int from, int to) {
    int r = ((to - from + 27) % 27 + 1) % 9;
    if (r == 0) r = 9;
    return r != 3 && r != 5 && r != 7;
}

VV_EXPORT int vv_ashtakoota(double groom_moon, double bride_moon, double out[11]) {
    if (!out || !isfinite(groom_moon) || !isfinite(bride_moon)) return VV_INVALID;
    const double gm = vv_wrap(groom_moon), bm = vv_wrap(bride_moon);
    const int gs = sign_of(gm), bs = sign_of(bm);
    const int gn = (int)floor(gm * 27 / 360) % 27, bn = (int)floor(bm * 27 / 360) % 27;
    static const int varna[4] = {2, 3, 4, 1}; /* 1 Brahmin (highest) ... 4 Shudra */
    const double varna_k = varna[gs % 4] <= varna[bs % 4] ? 1 : 0;
    const double vashya_k = vashya_points[vashya_of(gs, gm - 30 * gs) - 1]
                                         [vashya_of(bs, bm - 30 * bs) - 1];
    const double tara_k = 1.5 * (tara_good(bn, gn) + tara_good(gn, bn));
    const double yoni_k = yoni_points[yoni[gn] - 1][yoni[bn] - 1];
    const int gl = trad_index(sign_lord[gs]), bl = trad_index(sign_lord[bs]);
    double maitri_k;
    if (gl == bl) maitri_k = 5;
    else {
        const int a = vv_natural_relation[gl][bl], b = vv_natural_relation[bl][gl];
        const int lo = a < b ? a : b, hi = a < b ? b : a;
        if (lo == 1) maitri_k = 5;
        else if (lo == 0 && hi == 1) maitri_k = 4;
        else if (lo == 0) maitri_k = 3;
        else if (hi == 1) maitri_k = 1;
        else if (hi == 0) maitri_k = 0.5;
        else maitri_k = 0;
    }
    const double gana_k = gana_points[gana[gn] - 1][gana[bn] - 1];
    const int d = (gs - bs + 12) % 12 + 1; /* groom's sign counted from the bride's */
    const int bhakoot_bad = d == 2 || d == 12 || d == 5 || d == 9 || d == 6 || d == 8;
    const double bhakoot_k = bhakoot_bad ? 0 : 7;
    const int nadi_same = nadi_of(gn + 1) == nadi_of(bn + 1);
    const double nadi_k = nadi_same ? 0 : 8;
    const double values[11] = {
        varna_k, vashya_k, tara_k, yoni_k, maitri_k, gana_k, bhakoot_k, nadi_k,
        varna_k + vashya_k + tara_k + yoni_k + maitri_k + gana_k + bhakoot_k + nadi_k,
        nadi_same, bhakoot_bad
    };
    for (int i = 0; i < 11; ++i) out[i] = values[i];
    return VV_OK;
}

/* --- Manglik (kuja) dosha ------------------------------------------------ */

VV_EXPORT int vv_manglik(double jd, double lat, double lon, int mode, double out[10]) {
    double chart[17];
    if (!out || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT ||
        vv_chart_ex(jd, lat, lon, mode, 0, chart))
        return VV_INVALID;
    const int mars = sign_of(chart[9]);
    const int from[3] = {sign_of(chart[0]), sign_of(chart[3]), sign_of(chart[7])};
    for (int i = 0; i < 3; ++i) {
        const int house = (mars - from[i] + 12) % 12 + 1;
        const int north = house == 1 || house == 4 || house == 7 || house == 8 || house == 12;
        out[i] = house;
        out[3 + i] = north || house == 2;
        out[6 + i] = north;
    }
    /* Mars in Mesha or Vrishchika (own) or Makara (exaltation). */
    out[9] = mars == 0 || mars == 7 || mars == 9;
    return VV_OK;
}

/* --- Nakshatra chakras: Sarvatobhadra, Kalanala, Shoola ----------------- */

/* Nakshatra (1-28, Abhijit the 22nd) of a sidereal longitude: Uttara
 * Ashadha ends at 276°40', Abhijit runs to 280°53'20" (the last pada of
 * Uttara Ashadha and the first fifteenth of Shravana). */
static int nakshatra28(double lon) {
    const double span = 360.0 / 27;
    lon = vv_wrap(lon);
    if (lon < 20 * span + 10) return (int)floor(lon / span) + 1;
    if (lon < 21 * span + span / 15) return 22;
    return (int)floor(lon / span) + 2;
}

/* The nine grahas Sun, Moon, Mars, Mercury, Jupiter, Venus, Saturn, Rahu,
 * Ketu (mean nodes): sidereal longitudes. */
static int graha_longitudes(double jd, int mode, double L[9]) {
    double c[17];
    if (mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT || vv_chart_ex(jd, 0, 0, mode, 0, c))
        return VV_INVALID;
    static const int slot[7] = {0, 1, 4, 2, 5, 3, 6};
    for (int p = 0; p < 7; ++p) L[p] = vv_wrap(c[1 + 2 * slot[p]]);
    L[7] = vv_wrap(c[15]);
    L[8] = vv_wrap(c[15] + 180);
    return VV_OK;
}

/* Cell of nakshatra n (1-28) on the outer ring of the 9 x 9 grid: Krittika
 * to Ashlesha along the top (east), Magha to Vishakha down the right,
 * Anuradha to Shravana leftwards along the bottom, Dhanishtha to Bharani
 * up the left. */
static void nakshatra_cell(int n, int *r, int *c) {
    static const int order[28] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
                                  17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 1, 2};
    int k = 0;
    while (order[k] != n) ++k;
    if (k < 7) *r = 0, *c = 1 + k;
    else if (k < 14) *r = 1 + (k - 7), *c = 8;
    else if (k < 21) *r = 8, *c = 7 - (k - 14);
    else *r = 7 - (k - 21), *c = 0;
}

/* What a cell holds: nakshatra 1-28, or sign 101-112, or 0. */
static int sbc_cell(int r, int c) {
    if (r == 0 || r == 8 || c == 0 || c == 8) {
        if ((r == 0 || r == 8) && (c == 0 || c == 8)) return 0;
        for (int n = 1; n <= 28; ++n) {
            int rr, cc;
            nakshatra_cell(n, &rr, &cc);
            if (rr == r && cc == c) return n;
        }
        return 0;
    }
    /* Signs on the ring two cells in, corners left for vowels. */
    static const int ring2[12][2] = {{3, 2}, {2, 3}, {2, 4}, {2, 5}, {3, 6}, {4, 6},
                                     {5, 6}, {6, 5}, {6, 4}, {6, 3}, {5, 2}, {4, 2}};
    for (int s = 0; s < 12; ++s)
        if (ring2[s][0] == r && ring2[s][1] == c) return 101 + s;
    return 0;
}

VV_EXPORT int vv_sarvatobhadra(double jd, int mode, double out[49]) {
    double L[9];
    if (!out || graha_longitudes(jd, mode, L)) return VV_INVALID;
    for (int i = 0; i < 49; ++i) out[i] = 0;
    int hit[49] = {0};
    for (int g = 0; g < 9; ++g) {
        const int n = nakshatra28(L[g]);
        out[40 + g] = n;
        int r0, c0;
        nakshatra_cell(n, &r0, &c0);
        /* Straight across, and the two diagonals, from the planet's cell. */
        const int dr = r0 == 0 ? 1 : r0 == 8 ? -1 : 0;
        const int dc = c0 == 0 ? 1 : c0 == 8 ? -1 : 0;
        const int dirs[3][2] = {{dr, dc}, {dr ? dr : -1, dc ? dc : -1}, {dr ? dr : 1, dc ? dc : 1}};
        for (int d = 0; d < 3; ++d) {
            int r = r0, c = c0;
            while (r >= 0 && r < 9 && c >= 0 && c < 9) {
                const int v = sbc_cell(r, c);
                if (v >= 1 && v <= 28) hit[v - 1] |= 1 << g;
                else if (v > 100) hit[28 + v - 101] |= 1 << g;
                r += dirs[d][0];
                c += dirs[d][1];
            }
        }
    }
    for (int i = 0; i < 40; ++i) out[i] = hit[i];
    return VV_OK;
}

VV_EXPORT int vv_kalanala(double jd, double birth, int mode, double out[5]) {
    double L[9], B[9];
    if (!out || graha_longitudes(jd, mode, L) || graha_longitudes(birth, mode, B))
        return VV_INVALID;
    const int sun = nakshatra28(L[0]), janma = nakshatra28(B[1]);
    const int pos = (janma - sun + 28) % 28 + 1;
    out[0] = sun;
    out[1] = janma;
    out[2] = pos;
    if (pos <= 2 || pos == 28) out[3] = 1;                 /* fear */
    else if (pos == 9 || pos == 21) out[3] = 3;            /* recovery */
    else if (pos >= 11 && pos <= 19) out[3] = 4;           /* danger */
    else out[3] = 2;                                       /* gains */
    out[4] = pos == 1 || pos == 9 || pos == 15 || pos == 21;
    return VV_OK;
}

VV_EXPORT int vv_shoola_chakra(double jd, double birth, int mode, double out[10]) {
    double L[9], B[9];
    if (!out || graha_longitudes(jd, mode, L) || graha_longitudes(birth, mode, B))
        return VV_INVALID;
    const int janma = nakshatra28(B[1]);
    int mask = 0;
    for (int g = 0; g < 9; ++g) {
        const int pos = (nakshatra28(L[g]) - janma + 28) % 28 + 1;
        out[g] = pos;
        if (pos == 1 || pos == 9 || pos == 15 || pos == 21) mask |= 1 << g;
    }
    out[9] = mask;
    return VV_OK;
}

/* Kota Paala by pada, in the 27-star order. The 28-star layout inserts
 * Abhijit separately, with Venus as its Paala. */
static const int kota_paala[27][4] = {
    {VV_VENUS,   VV_VENUS,   VV_VENUS,   VV_MOON},
    {VV_MOON,    VV_MOON,    VV_MOON,    VV_MOON},
    {VV_SUN,     VV_SUN,     VV_SUN,     VV_SUN},
    {VV_SUN,     VV_MOON,    VV_MOON,    VV_MOON},
    {VV_MOON,    VV_MOON,    VV_MARS,    VV_MARS},
    {VV_MARS,    VV_MARS,    VV_MARS,    VV_VENUS},
    {VV_MARS,    VV_MARS,    VV_RAHU,    VV_RAHU},
    {VV_RAHU,    VV_RAHU,    VV_RAHU,    VV_MERCURY},
    {VV_MERCURY, VV_MERCURY, VV_MERCURY, VV_MERCURY},
    {VV_SATURN,  VV_SATURN,  VV_SATURN,  VV_SATURN},
    {VV_SATURN,  VV_MERCURY, VV_MERCURY, VV_MERCURY},
    {VV_MERCURY, VV_MERCURY, VV_SATURN,  VV_SATURN},
    {VV_SATURN,  VV_RAHU,    VV_MERCURY, VV_MERCURY},
    {VV_SATURN,  VV_SATURN,  VV_MOON,    VV_MOON},
    {VV_MOON,    VV_MOON,    VV_MOON,    VV_JUPITER},
    {VV_JUPITER, VV_JUPITER, VV_JUPITER, VV_JUPITER},
    {VV_JUPITER, VV_JUPITER, VV_JUPITER, VV_JUPITER},
    {VV_JUPITER, VV_MOON,    VV_MOON,    VV_MOON},
    {VV_MOON,    VV_MOON,    VV_SATURN,  VV_SATURN},
    {VV_SATURN,  VV_JUPITER, VV_SATURN,  VV_MERCURY},
    {VV_SATURN,  VV_SATURN,  VV_VENUS,   VV_VENUS},
    {VV_MERCURY, VV_MERCURY, VV_MERCURY, VV_MERCURY},
    {VV_MERCURY, VV_MERCURY, VV_MERCURY, VV_MERCURY},
    {VV_MERCURY, VV_RAHU,    VV_RAHU,    VV_RAHU},
    {VV_RAHU,    VV_RAHU,    VV_JUPITER, VV_JUPITER},
    {VV_JUPITER, VV_JUPITER, VV_VENUS,   VV_VENUS},
    {VV_JUPITER, VV_JUPITER, VV_VENUS,   VV_VENUS},
};

VV_EXPORT int vv_kota_chakra(double jd, double birth, int mode, double out[49]) {
    double natal[36], transit[36];
    if (!out || vv_positions(birth, mode, 0, natal) || vv_positions(jd, mode, 0, transit))
        return VV_INVALID;
    const double moon = vv_wrap(natal[3 * VV_MOON]);
    const int janma = nakshatra28(moon);
    const int quarter = (int)floor(moon * 108 / 360) % 108;
    const int pada = janma == 22 ? 0 : quarter % 4 + 1;
    const int paala = pada == 0 ? VV_VENUS : kota_paala[quarter / 4][pada - 1];
    out[0] = janma;
    out[1] = pada;
    out[2] = sign_lord[sign_of(moon)];
    out[3] = paala;
    static const int ring[7] = {VV_KOTA_BAHYA, VV_KOTA_PRAKARA, VV_KOTA_MADHYA, VV_KOTA_STAMBHA,
                                 VV_KOTA_MADHYA, VV_KOTA_PRAKARA, VV_KOTA_BAHYA};
    for (int p = 0; p < 9; ++p) {
        const int index = p < 7 ? traditional[p] : p + 3;
        const int star = nakshatra28(transit[3 * index]);
        const int from_birth = (star - janma + 28) % 28;
        const int side = from_birth % 7;
        const int retrograde = p >= 7 || transit[3 * index + 2] < 0;
        const int inward = (side < 4) != retrograde;
        double *row = out + 4 + 5 * p;
        row[0] = star;
        row[1] = from_birth + 1;
        row[2] = ring[side];
        row[3] = inward ? VV_KOTA_INWARD : VV_KOTA_OUTWARD;
        row[4] = retrograde;
    }
    return VV_OK;
}
