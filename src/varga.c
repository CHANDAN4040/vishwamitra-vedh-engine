/* Divisional charts (vargas) of Parashara, and the upagrahas.
 *
 * Vargas follow Brihat Parashara Hora Shastra (BPHS, chapter 6): a sign is
 * cut into N equal parts (unequal for the trimshamsha) and each part is
 * mapped to a sign by the rule for that varga. The degree inside the varga
 * sign is the part's own fraction spread over 30°, as in Jagannatha Hora.
 *
 * The divisions outside BPHS's sixteen (5, 6, 8, 11) follow P. V. R.
 * Narasimha Rao, "Vedic Astrology: An Integrated Approach" (2005), section
 * 6.2: panchamsha 6.2.5, shashthamsha 6.2.6, ashtamsha 6.2.8, rudramsha
 * 6.2.11. vv_varga_ex adds the parivritti (cyclic) schemes for any
 * division. */
#include "internal.h"

#include <math.h>

static int sign_kind(int sign) { return sign % 3; } /* 0 movable, 1 fixed, 2 dual */

/* Trimshamsha (D30) of BPHS: unequal parts ruled by Mars, Saturn, Jupiter,
 * Mercury and Venus in odd signs (5°, 5°, 8°, 7°, 5°), reversed in even
 * signs; each part goes to the odd or even sign of its ruler. */
static void trimshamsha(int sign, double deg, int *out_sign, double *frac) {
    static const double odd_edge[6] = {0, 5, 10, 18, 25, 30};
    static const int odd_sign[5] = {0, 10, 8, 2, 6};    /* Ar Aq Sg Ge Li */
    static const double even_edge[6] = {0, 5, 12, 20, 25, 30};
    static const int even_sign[5] = {1, 5, 11, 9, 7};   /* Ta Vi Pi Cp Sc */
    const int odd = sign % 2 == 0;
    const double *edge = odd ? odd_edge : even_edge;
    const int *target = odd ? odd_sign : even_sign;
    int i = 0;
    while (i < 4 && deg >= edge[i + 1]) ++i;
    *out_sign = target[i];
    *frac = (deg - edge[i]) / (edge[i + 1] - edge[i]);
}

VV_EXPORT int vv_varga(double longitude, int division, double out[2]) {
    /* As vv_varga_ex: checked before any arithmetic, which would overflow
     * for absurd divisions (unsupported ones fall to the default below). */
    if (!out || !isfinite(longitude) || division < 1 || division > 300) return VV_INVALID;
    const double lon = vv_wrap(longitude);
    int sign = (int)floor(lon / 30) % 12;
    const double deg = lon - 30 * sign;
    const int odd = sign % 2 == 0, kind = sign_kind(sign);
    const double scaled = deg * division / 30;
    int part = (int)floor(scaled);
    if (part >= division) part = division - 1;
    double frac = scaled - part;
    int start; /* sign of the first part; part p falls in start + p */
    switch (division) {
    case 1: start = sign; break;
    case 2: /* Hora: Sun's hora is Leo, Moon's Cancer */
        out[0] = (odd ? (part ? 3 : 4) : (part ? 4 : 3)) + 1;
        out[1] = 30 * (out[0] - 1) + 30 * frac;
        if (out[1] >= out[0] * 30) out[1] = nextafter(out[0] * 30, 0.0);
        return VV_OK;
    case 3: start = sign; part *= 4; break;           /* 1st, 5th, 9th */
    case 4: start = sign; part *= 3; break;           /* 1st, 4th, 7th, 10th */
    case 5: { /* Ar Aq Sg Ge Li in odd signs, Ta Vi Pi Cp Sc in even */
        static const int odd_sign[5] = {0, 10, 8, 2, 6}, even_sign[5] = {1, 5, 11, 9, 7};
        const int target = (odd ? odd_sign : even_sign)[part];
        out[0] = target + 1;
        out[1] = 30 * target + 30 * frac;
        if (out[1] >= out[0] * 30) out[1] = nextafter(out[0] * 30, 0.0);
        return VV_OK;
    }
    case 6: start = odd ? 0 : 6; break;               /* from Aries or Libra */
    case 8: start = kind == 0 ? 0 : kind == 1 ? 8 : 4; break; /* Ar, Sg, Le */
    case 11: start = (12 - sign) % 12; break;         /* as many signs back from Ar */
    case 7: start = odd ? sign : sign + 6; break;
    case 9: start = sign * 9; break;                   /* continuous from Aries */
    case 10: start = odd ? sign : sign + 8; break;
    case 12: start = sign; break;
    case 16: case 45: start = kind == 0 ? 0 : kind == 1 ? 4 : 8; break;
    case 20: start = kind == 0 ? 0 : kind == 1 ? 8 : 4; break;
    case 24: start = odd ? 4 : 3; break;
    case 27: case 81: start = sign * division; break; /* continuous from Aries */
    case 30: {
        int target;
        trimshamsha(sign, deg, &target, &frac);
        out[0] = target + 1;
        out[1] = 30 * target + 30 * frac;
        if (out[1] >= out[0] * 30) out[1] = nextafter(out[0] * 30, 0.0);
        return VV_OK;
    }
    case 40: start = odd ? 0 : 6; break;
    case 60: start = sign; break;
    default: return VV_INVALID;
    }
    const int result = ((start + part) % 12 + 12) % 12;
    out[0] = result + 1;
    out[1] = 30 * result + 30 * frac;
    if (out[1] >= out[0] * 30) out[1] = nextafter(out[0] * 30, 0.0);
    return VV_OK;
}

VV_EXPORT int vv_navamsa_flags(double longitude, int scheme, double tolerance, double out[6]) {
    static const int bhaga[] = {21, 14, 18, 8, 19, 9, 24, 11, 23, 14, 19, 9};
    static const int elemental[] = {21, 14, 24, 7};
    static const int pushkara[4][2] = {{7, 9}, {3, 5}, {6, 8}, {1, 3}};
    double navamsa[2];
    if (!out || scheme < VV_PUSHKARA_PARIJATA || scheme > VV_PUSHKARA_ELEMENTAL ||
        !(tolerance >= 0 && tolerance <= 1) || vv_varga(longitude, 9, navamsa))
        return VV_INVALID;
    const double lon = vv_wrap(longitude);
    const int sign = (int)(lon / 30), element = sign % 4;
    const double degree = lon - 30 * sign;
    const int part = (int)(degree * 9 / 30) + 1;
    const int target = scheme == VV_PUSHKARA_PARIJATA ? bhaga[sign] : elemental[element];
    out[0] = sign + 1;
    out[1] = navamsa[0];
    out[2] = out[0] == out[1];
    out[3] = part == pushkara[element][0] || part == pushkara[element][1];
    out[4] = target;
    out[5] = fabs(degree - target) <= tolerance;
    return VV_OK;
}

/* Parivritti (cyclic) schemes: the N parts of each sign run on through the
 * zodiac from Aries, part p of sign s falling in sign (N s + p) mod 12
 * (Parashara's own rule for D9, D27 and D81). VV_VARGA_PARIVRITTI_EVEN_REVERSED
 * takes the parts of even signs in reverse order (as the Uma-Shambhu hora
 * does for D2). Any division from 1 to 300. */
/* Lords of the signs Aries to Pisces (enum vv_body), Mars for Scorpio and
 * Saturn for Aquarius. */
static const int sign_lord[12] = {VV_MARS, VV_VENUS, VV_MERCURY, VV_MOON, VV_SUN, VV_MERCURY,
                                  VV_VENUS, VV_MARS, VV_JUPITER, VV_SATURN, VV_SATURN, VV_JUPITER};

VV_EXPORT int vv_varga_ex(double longitude, int division, int scheme, double out[2]) {
    if (!out || !isfinite(longitude)) return VV_INVALID;
    if (scheme == VV_VARGA_PARASHARA) return vv_varga(longitude, division, out);
    if (division < 1 || division > 300 || scheme < VV_VARGA_PARIVRITTI || scheme > VV_VARGA_D10_REVERSE_REVERSE ||
        (scheme == VV_VARGA_JAGANNATHA && division != 3) ||
        ((scheme == VV_VARGA_KASHINATHA || scheme == VV_VARGA_RAMAN_HORA) && division != 2) ||
        ((scheme == VV_VARGA_NADI || scheme == VV_VARGA_KALACHAKRA) && division != 9) ||
        (scheme >= VV_VARGA_D10_FORWARD_REVERSE && division != 10))
        return VV_INVALID;
    const double lon = vv_wrap(longitude);
    const int sign = (int)floor(lon / 30) % 12;
    const double scaled = (lon - 30 * sign) * division / 30;
    int part = (int)floor(scaled);
    if (part >= division) part = division - 1;
    double frac = scaled - part;
    const int odd = sign % 2 == 0;
    long result;
    switch (scheme) {
    case VV_VARGA_KALACHAKRA:
        result = vv_kalachakra_amsa(9 * sign + part);
        break;
    case VV_VARGA_D10_FORWARD_REVERSE:
    case VV_VARGA_D10_REVERSE_REVERSE:
        result = odd ? sign + part : sign + 12 +
            (scheme == VV_VARGA_D10_FORWARD_REVERSE ? 8 : 4) - part;
        break;
    case VV_VARGA_PARIVRITTI_EVEN_REVERSED:
        if (!odd) {
            part = division - 1 - part;
            frac = 1 - frac;
        }
        /* fall through */
    case VV_VARGA_PARIVRITTI:
        result = (long)division * sign + part;
        break;
    case VV_VARGA_SOMANATHA: {
        /* Odd signs run on from Aries, even signs back from Pisces, each
         * pair of signs taking the next division parts. */
        const long k = (long)division * (sign / 2) + part;
        result = odd ? k : 11 - k % 12 + 12;
        break;
    }
    case VV_VARGA_JAGANNATHA: {
        /* From the movable sign of the sign's element, then its 5th, 9th. */
        static const int movable[4] = {0, 9, 6, 3};   /* fire Ar, earth Cp, air Li, water Cn */
        result = movable[sign % 4] + 4 * part;
        break;
    }
    case VV_VARGA_RAMAN_HORA:
    case VV_VARGA_KASHINATHA: {
        /* The two signs of the sign's lord in Kashinatha's order (as
         * Jagannatha Hora tabulates it): Sun Leo, Moon Cancer, Mercury Virgo
         * then Gemini, Venus Libra then Taurus, Mars Scorpio then Aries,
         * Jupiter Pisces then Sagittarius, Saturn Aquarius then Capricorn;
         * that order in odd signs, reversed in even. */
        static const int first_of[7] = {4, 3, 5, 6, 7, 11, 10};    /* Su Mo Me Ve Ma Ju Sa */
        static const int second_of[7] = {4, 3, 2, 1, 0, 8, 9};
        /* Raman uses the eleventh sign's lord for the second half.
         * first_of and second_of are the day and night domiciles. */
        const int ruler_sign = scheme == VV_VARGA_RAMAN_HORA && part ? (sign + 10) % 12 : sign;
        const int lord = sign_lord[ruler_sign];
        const int first = odd ? first_of[lord] : second_of[lord];
        const int second = odd ? second_of[lord] : first_of[lord];
        result = part ? second : first;
        break;
    }
    default: { /* VV_VARGA_NADI: water and earth signs counted backward */
        static const int seed[4] = {0, 9, 6, 3}, direction[4] = {1, -1, 1, -1};
        result = seed[sign % 4] + direction[sign % 4] * part + 12;
        break;
    }
    }
    const int target = (int)(result % 12);
    out[0] = target + 1;
    out[1] = 30 * target + 30 * frac;
    /* A reversed part starts just inside the upper edge of its sign. */
    const double upper = 30.0 * (target + 1);
    if (out[1] >= upper) out[1] = nextafter(upper, 0.0);
    return VV_OK;
}

static int varga_chart(double jd, double lat, double lon, int mode, int true_node, int division,
                       int scheme, double out[20]) {
    double chart[17], v[2];
    if (!out || vv_varga_ex(0, division, scheme, v) ||
        vv_chart_ex(jd, lat, lon, mode, true_node, chart))
        return VV_INVALID;
    double points[10];
    points[0] = chart[0];
    for (int i = 0; i < 8; ++i) points[1 + i] = chart[1 + 2 * i];
    points[9] = vv_wrap(chart[15] + 180); /* Ketu */
    for (int i = 0; i < 10; ++i) {
        vv_varga_ex(points[i], division, scheme, v);
        out[2 * i] = v[0];
        out[2 * i + 1] = v[1];
    }
    return VV_OK;
}

VV_EXPORT int vv_varga_chart(double jd, double lat, double lon, int mode, int true_node,
                             int division, double out[20]) {
    return varga_chart(jd, lat, lon, mode, true_node, division, VV_VARGA_PARASHARA, out);
}

VV_EXPORT int vv_varga_chart_ex(double jd, double lat, double lon, int mode, int true_node,
                                int division, int scheme, double out[20]) {
    return varga_chart(jd, lat, lon, mode, true_node, division, scheme, out);
}

/* --- Upagrahas -------------------------------------------------------- */

static int ascendant(double jd, double lat, double lon, int mode, double *out) {
    double chart[17];
    if (vv_chart_ex(jd, lat, lon, mode, 0, chart)) return VV_INVALID;
    *out = chart[0];
    return VV_OK;
}

/* Planets in weekday order: Sun, Moon, Mars, Mercury, Jupiter, Venus,
 * Saturn. The day (or night) is cut into eight parts ruled in this order
 * from the vara lord (at night from the fifth lord from it); the eighth
 * part has no lord. Returns the part (0-7) ruled by a planet. */
static int part_of(int vara, int night, int planet) {
    const int first = (vara - 1 + (night ? 4 : 0)) % 7;
    return (planet - first + 7) % 7;
}

/* Kerala (Prasna Marga) Mandi: ghatikas after sunrise or sunset, out of
 * 30, scaled to the actual length of the day or night. Sunday first. */
static const int mandi_day_ghati[7] = {26, 22, 18, 14, 10, 6, 2};
static const int mandi_night_ghati[7] = {10, 6, 2, 26, 22, 18, 14};

VV_EXPORT int vv_upagrahas(double jd, double lat, double lon, int mode, double out[13]) {
    if (!out || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT) return VV_INVALID;
    double day[12];
    const int status = vv_hindu_day(jd, lat, lon, mode, day);
    if (status) return status;
    if (!isfinite(day[1])) return VV_NO_EVENT;
    const int vara = (int)day[3];
    const int night = jd >= day[1];
    const double from = night ? day[1] : day[0], to = night ? day[2] : day[1];
    const double part = (to - from) / 8;
    /* Gulika: the ascendant at the start, middle and end of Saturn's part. */
    const double saturn = from + part_of(vara, night, 6) * part;
    if (ascendant(saturn, lat, lon, mode, &out[0]) ||
        ascendant(saturn + part / 2, lat, lon, mode, &out[1]) ||
        ascendant(saturn + part, lat, lon, mode, &out[2]))
        return VV_INVALID;
    const int ghati = night ? mandi_night_ghati[vara - 1] : mandi_day_ghati[vara - 1];
    if (ascendant(from + (to - from) * ghati / 30, lat, lon, mode, &out[3])) return VV_INVALID;
    /* The Sun's shadow points (BPHS 3.61-65). */
    double chart[17];
    if (vv_chart_ex(jd, lat, lon, mode, 0, chart)) return VV_INVALID;
    const double dhuma = vv_wrap(chart[1] + 133 + 20.0 / 60);
    out[4] = dhuma;
    out[5] = vv_wrap(360 - dhuma);                 /* Vyatipata */
    out[6] = vv_wrap(out[5] + 180);                /* Parivesha */
    out[7] = vv_wrap(360 - out[6]);                /* Indrachapa */
    out[8] = vv_wrap(out[7] + 16 + 40.0 / 60);     /* Upaketu */
    /* Kala, Mrityu, Ardhaprahara and Yamaghantaka: the ascendant at the
     * start of the parts of the Sun, Mars, Mercury and Jupiter. */
    static const int lords[4] = {0, 2, 3, 4};
    for (int i = 0; i < 4; ++i)
        if (ascendant(from + part_of(vara, night, lords[i]) * part, lat, lon, mode, &out[9 + i]))
            return VV_INVALID;
    return VV_OK;
}

/* --- Ashtakavarga ------------------------------------------------------- */

/* Benefic places (houses counted from each contributor) of BPHS ch. 66-72,
 * as bit masks of houses 1-12. Rows: the planet whose ashtakavarga it is,
 * Sun, Moon, Mars, Mercury, Jupiter, Venus, Saturn. Columns: contributor
 * Sun, Moon, Mars, Mercury, Jupiter, Venus, Saturn, Lagna. */
#define H(a) (1u << ((a) - 1))
#define H2(a, b) (H(a) | H(b))
#define H3(a, b, c) (H2(a, b) | H(c))
#define H4(a, b, c, d) (H2(a, b) | H2(c, d))
static const unsigned benefic[7][8] = {
    /* Sun 48 */
    {H4(1, 2, 4, 7) | H4(8, 9, 10, 11), H4(3, 6, 10, 11), H4(1, 2, 4, 7) | H4(8, 9, 10, 11),
     H4(3, 5, 6, 9) | H3(10, 11, 12), H4(5, 6, 9, 11), H3(6, 7, 12),
     H4(1, 2, 4, 7) | H4(8, 9, 10, 11), H4(3, 4, 6, 10) | H2(11, 12)},
    /* Moon 49 */
    {H4(3, 6, 7, 8) | H2(10, 11), H4(1, 3, 6, 7) | H2(10, 11), H4(2, 3, 5, 6) | H3(9, 10, 11),
     H4(1, 3, 4, 5) | H4(7, 8, 10, 11), H4(1, 4, 7, 8) | H3(10, 11, 12),
     H4(3, 4, 5, 7) | H3(9, 10, 11), H4(3, 5, 6, 11), H4(3, 6, 10, 11)},
    /* Mars 39 */
    {H4(3, 5, 6, 10) | H(11), H3(3, 6, 11), H4(1, 2, 4, 7) | H3(8, 10, 11), H4(3, 5, 6, 11),
     H4(6, 10, 11, 12), H4(6, 8, 11, 12), H4(1, 4, 7, 8) | H3(9, 10, 11),
     H4(1, 3, 6, 10) | H(11)},
    /* Mercury 54 */
    {H4(5, 6, 9, 11) | H(12), H4(2, 4, 6, 8) | H2(10, 11), H4(1, 2, 4, 7) | H4(8, 9, 10, 11),
     H4(1, 3, 5, 6) | H4(9, 10, 11, 12), H4(6, 8, 11, 12), H4(1, 2, 3, 4) | H4(5, 8, 9, 11),
     H4(1, 2, 4, 7) | H4(8, 9, 10, 11), H4(1, 2, 4, 6) | H3(8, 10, 11)},
    /* Jupiter 56 */
    {H4(1, 2, 3, 4) | H4(7, 8, 9, 10) | H(11), H4(2, 5, 7, 9) | H(11),
     H4(1, 2, 4, 7) | H3(8, 10, 11), H4(1, 2, 4, 5) | H4(6, 9, 10, 11),
     H4(1, 2, 3, 4) | H4(7, 8, 10, 11), H4(2, 5, 6, 9) | H2(10, 11), H4(3, 5, 6, 12),
     H4(1, 2, 4, 5) | H4(6, 7, 9, 10) | H(11)},
    /* Venus 52 */
    {H3(8, 11, 12), H4(1, 2, 3, 4) | H4(5, 8, 9, 11) | H(12), H4(3, 5, 6, 9) | H2(11, 12),
     H4(3, 5, 6, 9) | H(11), H4(5, 8, 9, 10) | H(11), H4(1, 2, 3, 4) | H4(5, 8, 9, 10) | H(11),
     H4(3, 4, 5, 8) | H3(9, 10, 11), H4(1, 2, 3, 4) | H4(5, 8, 9, 11)},
    /* Saturn 39 */
    {H4(1, 2, 4, 7) | H3(8, 10, 11), H3(3, 6, 11), H4(3, 5, 6, 10) | H2(11, 12),
     H4(6, 8, 9, 10) | H2(11, 12), H4(5, 6, 11, 12), H3(6, 11, 12), H4(3, 5, 6, 11),
     H4(1, 3, 4, 6) | H2(10, 11)},
};

/* Signs of Sun, Moon, Mars, Mercury, Jupiter, Venus, Saturn and Lagna. */
static int contributor_signs(double jd, double lat, double lon, int mode, int sign[8]) {
    double chart[17];
    if (vv_chart_ex(jd, lat, lon, mode, 0, chart)) return VV_INVALID;
    static const int slot[7] = {0, 1, 4, 2, 5, 3, 6}; /* chart order: Su Mo Me Ve Ma Ju Sa */
    for (int i = 0; i < 7; ++i) sign[i] = (int)floor(chart[1 + 2 * slot[i]] / 30) % 12;
    sign[7] = (int)floor(chart[0] / 30) % 12;
    return VV_OK;
}

VV_EXPORT int vv_ashtakavarga(double jd, double lat, double lon, int mode, double out[96]) {
    int sign[8];
    if (!out || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT ||
        contributor_signs(jd, lat, lon, mode, sign))
        return VV_INVALID;
    /* Rows in enum vv_body order (Sun, Moon, Mercury, Venus, Mars,
     * Jupiter, Saturn); the table is in weekday order. */
    static const int table_row[7] = {0, 1, 3, 5, 2, 4, 6};
    for (int i = 0; i < 96; ++i) out[i] = 0;
    for (int row = 0; row < 7; ++row) {
        const int t = table_row[row];
        for (int c = 0; c < 8; ++c)
            for (int house = 1; house <= 12; ++house)
                if (benefic[t][c] & H(house)) {
                    const int s = (sign[c] + house - 1) % 12;
                    out[12 * row + s] += 1;
                    out[84 + s] += 1;
                }
    }
    return VV_OK;
}

VV_EXPORT int vv_prastara_ashtakavarga(double jd, double lat, double lon, int mode, int body,
                                       double out[96]) {
    int sign[8];
    /* enum vv_body (Sun ... Saturn) -> row of the weekday-order table */
    static const int table_row[7] = {0, 1, 3, 5, 2, 4, 6};
    if (!out || body < VV_SUN || body > VV_SATURN || mode < VV_TROPICAL ||
        mode >= VV_AYANAMSA_COUNT || contributor_signs(jd, lat, lon, mode, sign))
        return VV_INVALID;
    const int t = table_row[body];
    for (int c = 0; c < 8; ++c)
        for (int s = 0; s < 12; ++s) {
            const int house = (s - sign[c] + 12) % 12 + 1;
            out[12 * c + s] = (benefic[t][c] & H(house)) ? 1 : 0;
        }
    return VV_OK;
}


VV_EXPORT int vv_shodhya_pinda(double jd, double lat, double lon, int mode, int body,
                                double out[27]) {
    static const int table_row[] = {0, 1, 3, 5, 2, 4, 6};
    static const int pairs[5][2] = {{0, 7}, {1, 6}, {2, 5}, {8, 11}, {9, 10}};
    static const int rashi_weight[] = {7, 10, 8, 4, 10, 6, 7, 8, 9, 5, 11, 12};
    static const int graha_weight[] = {5, 5, 8, 5, 10, 7, 5}; /* weekday order */
    int signs[8], occupied[12] = {0};
    if (!out || body < VV_SUN || body > VV_SATURN || contributor_signs(jd, lat, lon, mode, signs))
        return VV_INVALID;
    for (int i = 0; i < 7; ++i) occupied[signs[i]] = 1;
    for (int s = 0; s < 12; ++s) {
        int bindus = 0;
        for (int i = 0; i < 8; ++i) {
            const int house = (s - signs[i] + 12) % 12 + 1;
            bindus += !!(benefic[table_row[body]][i] & H(house));
        }
        out[s] = bindus;
    }
    for (int s = 0; s < 4; ++s) {
        const double smallest = fmin(out[s], fmin(out[s + 4], out[s + 8]));
        for (int i = s; i < 12; i += 4) out[i] -= smallest;
    }
    double *reduced = out + 12;
    for (int s = 0; s < 12; ++s) reduced[s] = out[s];
    for (int i = 0; i < 5; ++i) {
        int a = pairs[i][0], b = pairs[i][1];
        if (reduced[a] == 0 || reduced[b] == 0 || (occupied[a] && occupied[b])) continue;
        if (!occupied[a] && !occupied[b]) {
            reduced[a] = reduced[b] = reduced[a] == reduced[b] ? 0 : fmin(reduced[a], reduced[b]);
        } else {
            if (!occupied[a]) { const int swap = a; a = b; b = swap; }
            reduced[b] = fmax(0, reduced[b] - reduced[a]);
        }
    }
    out[24] = out[25] = 0;
    for (int s = 0; s < 12; ++s) out[24] += reduced[s] * rashi_weight[s];
    for (int i = 0; i < 7; ++i) out[25] += reduced[signs[i]] * graha_weight[i];
    out[26] = out[24] + out[25];
    return VV_OK;
}
