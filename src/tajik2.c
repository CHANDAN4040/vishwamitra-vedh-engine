/* Tajika annual chart, continued: sahams (sensitive points), Harsha bala,
 * Pancha-vargiya bala, the sixteen Tajika yogas and the two annual dashas,
 * Mudda (varsha Vimshottari) and Patyayini (Tajika Neelakanthi, Hayanaratna,
 * P. V. R. Narasimha Rao, Vedic Astrology: An Integrated Approach ch. 28-30). */
#include "internal.h"

#include <math.h>

/* Traditional order Sun Moon Mars Mercury Jupiter Venus Saturn: the slot in
 * vv_chart_ex and the enum vv_body of each. */
static const int slot[7] = {0, 1, 4, 2, 5, 3, 6};
static const int body_of[7] = {VV_SUN, VV_MOON, VV_MARS, VV_MERCURY, VV_JUPITER, VV_VENUS, VV_SATURN};
/* Sign lords and exaltation signs in the traditional order. */
static const int lord_of[12] = {2, 5, 3, 1, 0, 3, 5, 2, 4, 6, 6, 4};
static const int exalt_sign[7] = {0, 1, 9, 5, 3, 11, 6};
static const double deep_exalt[7] = {10, 33, 298, 165, 95, 357, 200};
static const double deeptamsha[7] = {15, 12, 8, 7, 9, 7, 9};
static const double combust_orb[7] = {0, 12, 17, 14, 11, 10, 15};

static int sign_of(double lon) { return (int)floor(vv_wrap(lon) / 30) % 12; }

typedef struct {
    double lagna, L[7], v[7];
    int by_day, lagna_sign, sign[7], house[7];
} annual;

static int cast(double jd, double lat, double lon, int mode, annual *a) {
    double c[17], day[12];
    if (mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT || vv_chart_ex(jd, lat, lon, mode, 0, c))
        return VV_INVALID;
    const int status = vv_hindu_day(jd, lat, lon, mode, day);
    if (status) return status;
    a->by_day = jd >= day[0] && jd < day[1];
    a->lagna = vv_wrap(c[0]);
    a->lagna_sign = sign_of(a->lagna);
    for (int p = 0; p < 7; ++p) {
        a->L[p] = vv_wrap(c[1 + 2 * slot[p]]);
        a->v[p] = c[2 + 2 * slot[p]];
        a->sign[p] = sign_of(a->L[p]);
        a->house[p] = (a->sign[p] - a->lagna_sign + 12) % 12 + 1;
    }
    return VV_OK;
}

/* --- Sahams ------------------------------------------------------------- */

/* A - B + C, plus 30° when C does not fall from B onwards to A. */
static double saham(double a, double b, double c, double check) {
    double s = a - b + c;
    if (vv_wrap(check - b) > vv_wrap(a - b)) s += 30;
    return vv_wrap(s);
}

/* Day form A - B + C; by night A and B swap when swap is set. The +30°
 * test uses C unless check is given (finite). */
static double sh(const annual *x, double a, double b, double c, int swap, double check) {
    if (swap && !x->by_day) {
        const double t = a;
        a = b;
        b = t;
    }
    return saham(a, b, c, isfinite(check) ? check : c);
}

VV_EXPORT int vv_sahams(double jd, double lat, double lon, int mode, double out[36]) {
    annual x;
    if (!out) return VV_INVALID;
    const int status = cast(jd, lat, lon, mode, &x);
    if (status) return status;
    const double *P = x.L, L = x.lagna, N = NAN;
    enum { SU, MO, MA, ME, JU, VE, SA };
    const int ls = x.lagna_sign;
    const double punya = sh(&x, P[MO], P[SU], L, 1, N);
    /* Samartha: Mars - lagna lord; Jupiter when Mars owns the lagna, with
     * day and night reversed. */
    double sam;
    if (lord_of[ls] == MA) {
        annual y = x;
        y.by_day = !x.by_day;
        sam = sh(&y, P[MA], P[JU], L, 1, N);
    } else {
        sam = sh(&x, P[MA], P[lord_of[ls]], L, 1, N);
    }
    const double sastra = sh(&x, P[JU], P[SA], P[ME], 1, L);
    const int sun_lord = lord_of[x.by_day ? x.sign[SU] : x.sign[MO]];
    const double kb = x.by_day ? P[SU] : P[MO];
    const double v[36] = {
        punya,                                            /* 1 Punya */
        sh(&x, P[SU], P[MO], L, 1, N),                    /* 2 Vidya */
        sh(&x, P[JU], punya, L, 1, N),                    /* 3 Yasas */
        sh(&x, P[JU], punya, P[VE], 1, N),                /* 4 Mitra */
        sh(&x, punya, P[MA], L, 1, N),                    /* 5 Mahatmya */
        sh(&x, P[SA], P[MA], L, 1, N),                    /* 6 Asha */
        sam,                                              /* 7 Samartha */
        sh(&x, P[JU], P[SA], L, 0, N),                    /* 8 Bhratri */
        sh(&x, P[SU], P[MO], P[JU], 1, N),                /* 9 Gaurava */
        sh(&x, P[SA], P[SU], L, 1, N),                    /* 10 Pitri */
        sh(&x, P[SA], P[SU], L, 1, N),                    /* 11 Rajya */
        sh(&x, P[MO], P[VE], L, 1, N),                    /* 12 Matri */
        sh(&x, P[JU], P[MO], L, 1, N),                    /* 13 Putra */
        sh(&x, P[SA], P[JU], L, 1, N),                    /* 14 Jeeva */
        sh(&x, P[MA], P[ME], L, 1, N),                    /* 15 Karma */
        sh(&x, L, P[MO], L, 0, N),                        /* 16 Roga */
        sh(&x, P[JU], P[MA], L, 1, N),                    /* 17 Kali */
        sastra,                                           /* 18 Sastra */
        sh(&x, P[ME], P[MO], L, 1, N),                    /* 19 Bandhu */
        sh(&x, L + 210, P[MO], L, 0, N),                  /* 20 Mrityu */
        sh(&x, L + 240, P[lord_of[(ls + 8) % 12]], L, 0, N),  /* 21 Paradesa */
        sh(&x, L + 30, P[lord_of[(ls + 1) % 12]], L, 0, N),   /* 22 Artha */
        sh(&x, P[VE], P[SU], L, 1, N),                    /* 23 Paradara */
        sh(&x, P[MO], P[ME], L, 1, N),                    /* 24 Vanik */
        saham(P[SA], kb, P[sun_lord], L),                 /* 25 Karyasiddhi */
        sh(&x, P[VE], P[SA], L, 1, N),                    /* 26 Vivaha */
        sh(&x, P[SA], P[MO], L + 150, 1, L),              /* 27 Santapa */
        sh(&x, P[VE], P[MA], L, 1, N),                    /* 28 Sraddha */
        sh(&x, sastra, punya, L, 1, N),              /* 29 Preeti */
        sh(&x, P[MA], P[SA], P[ME], 1, N),                /* 30 Jadya */
        sh(&x, P[MA], P[SA], L, 0, N),                    /* 31 Vyapara */
        sh(&x, P[MA], P[SA], L, 1, N),                    /* 32 Satru */
        sh(&x, 105, P[SA], L, 1, N),                      /* 33 Jalapatana */
        sh(&x, punya, P[SA], L, 1, N),                    /* 34 Bandhana */
        sh(&x, L + 210, P[MA], L, 1, N),                  /* 35 Apamrityu */
        sh(&x, L + 300, P[lord_of[(ls + 10) % 12]], L, 0, N), /* 36 Labha */
    };
    for (int i = 0; i < 36; ++i) out[i] = v[i];
    return VV_OK;
}

/* --- Harsha bala ---------------------------------------------------------- */

static int own_or_exalted(int p, int sign) { return lord_of[sign] == p || exalt_sign[p] == sign; }

VV_EXPORT int vv_harsha_bala(double jd, double lat, double lon, int mode, double out[7]) {
    static const int joy_house[7] = {9, 3, 6, 1, 11, 5, 12};
    static const int female[7] = {0, 1, 0, 1, 0, 1, 1};
    annual x;
    if (!out) return VV_INVALID;
    const int status = cast(jd, lat, lon, mode, &x);
    if (status) return status;
    for (int p = 0; p < 7; ++p) {
        const int h = x.house[p];
        const int lower = (h >= 1 && h <= 3) || (h >= 7 && h <= 9);
        out[p] = 5.0 * ((h == joy_house[p]) + own_or_exalted(p, x.sign[p]) +
                        (female[p] ? lower : !lower) + (female[p] ? !x.by_day : x.by_day));
    }
    return VV_OK;
}

/* --- Pancha-vargiya bala ------------------------------------------------ */

/* Egyptian terms (hadda): lord (traditional order) and end degree. */
static const int hadda[12][5][2] = {
    {{4, 6}, {5, 12}, {3, 20}, {2, 25}, {6, 30}},  {{5, 8}, {3, 14}, {4, 22}, {6, 27}, {2, 30}},
    {{3, 6}, {4, 12}, {5, 17}, {2, 24}, {6, 30}},  {{2, 7}, {5, 13}, {3, 19}, {4, 26}, {6, 30}},
    {{4, 6}, {5, 11}, {6, 18}, {3, 24}, {2, 30}},  {{3, 7}, {5, 17}, {4, 21}, {2, 28}, {6, 30}},
    {{6, 6}, {3, 14}, {4, 21}, {5, 28}, {2, 30}},  {{2, 7}, {5, 11}, {3, 19}, {4, 24}, {6, 30}},
    {{4, 12}, {5, 17}, {3, 21}, {6, 26}, {2, 30}}, {{3, 7}, {4, 14}, {5, 22}, {6, 26}, {2, 30}},
    {{3, 7}, {5, 13}, {4, 20}, {2, 25}, {6, 30}},  {{5, 12}, {4, 16}, {3, 19}, {2, 28}, {6, 30}},
};

/* Share of a varga's full strength for planet p in a division ruled by
 * lord: own 1, friend 3/4, neutral 1/2, enemy 1/4. */
static double share(int p, int lord) {
    if (p == lord) return 1;
    const int r = vv_natural_relation[p][lord];
    return r > 0 ? 0.75 : r < 0 ? 0.25 : 0.5;
}

VV_EXPORT int vv_pancha_vargiya_bala(double jd, double lat, double lon, int mode,
                                     double out[42]) {
    annual x;
    if (!out) return VV_INVALID;
    const int status = cast(jd, lat, lon, mode, &x);
    if (status) return status;
    for (int p = 0; p < 7; ++p) {
        double d3[2], d9[2];
        vv_varga(x.L[p], 3, d3);
        vv_varga(x.L[p], 9, d9);
        const double deg = x.L[p] - 30 * x.sign[p];
        int h = 0;
        while (h < 4 && deg >= hadda[x.sign[p]][h][1]) ++h;
        const double from_debil = fabs(vv_signed_angle(x.L[p] - deep_exalt[p] - 180));
        double *row = out + 6 * p;
        row[0] = 30 * share(p, lord_of[x.sign[p]]);
        row[1] = from_debil / 9;
        row[2] = 15 * share(p, hadda[x.sign[p]][h][0]);
        row[3] = 10 * share(p, lord_of[(int)d3[0] - 1]);
        row[4] = 5 * share(p, lord_of[(int)d9[0] - 1]);
        row[5] = (row[0] + row[1] + row[2] + row[3] + row[4]) / 4;
    }
    return VV_OK;
}

/* --- Tajika yogas --------------------------------------------------------- */

static int aspected(const annual *x, int a, int b) {
    const int h = (x->sign[b] - x->sign[a] + 12) % 12 + 1;
    return !(h == 2 || h == 6 || h == 8 || h == 12);
}

static int relation(const annual *x, int a, int b) {
    double v[7];
    for (int p = 0; p < 7; ++p) v[p] = fabs(x->v[p]);
    return vv_tajik_relation(x->L, v, a, b);
}

static int faster(const annual *x, int a, int b) { return fabs(x->v[a]) >= fabs(x->v[b]) ? a : b; }

static int debilitated(int p, int sign) { return (exalt_sign[p] + 6) % 12 == sign; }

static int combust(const annual *x, int p) {
    return p != 0 && fabs(vv_signed_angle(x->L[p] - x->L[0])) <= combust_orb[p];
}

/* Strong: own or exaltation sign. Weak: debilitated, in an enemy's sign,
 * combust or retrograde. */
static int strong(const annual *x, int p) { return own_or_exalted(p, x->sign[p]); }
static int weak(const annual *x, int p) {
    const int lord = lord_of[x->sign[p]];
    return debilitated(p, x->sign[p]) || (lord != p && vv_natural_relation[p][lord] < 0) ||
           combust(x, p) || x->v[p] < 0;
}

/* Moon's relation with planet p were it at the start of the next sign. */
static int moon_next_sign(const annual *x, int p) {
    annual y = *x;
    y.L[1] = 30.0 * ((x->sign[1] + 1) % 12);
    y.sign[1] = (x->sign[1] + 1) % 12;
    return relation(&y, 1, p) == 1;
}

VV_EXPORT int vv_tajik_yogas(double jd, double lat, double lon, int mode, double out[51]) {
    annual x;
    if (!out) return VV_INVALID;
    const int status = cast(jd, lat, lon, mode, &x);
    if (status) return status;
    for (int i = 0; i < 51; ++i) out[i] = 0;
    int kendra = 0, apoklima = 0;
    for (int p = 0; p < 7; ++p) {
        if (x.house[p] % 3 == 0) ++apoklima;
        else ++kendra;
    }
    out[0] = kendra == 7;
    out[1] = apoklima == 7;
    /* The Moon's Ithasala with anyone. */
    int moon_applies = 0;
    for (int p = 2; p < 7; ++p) moon_applies |= relation(&x, 1, p) == 1;
    for (int a = 0; a < 7; ++a)
        for (int b = a + 1; b < 7; ++b) {
            int bits = 0;
            const int r = relation(&x, a, b);
            if (r == 1) bits |= VV_ITHASALA;
            if (r == 2) bits |= VV_ISHARAPHA;
            if (!aspected(&x, a, b)) {
                for (int c = 0; c < 7; ++c) {
                    if (c == a || c == b || relation(&x, c, a) != 1 || relation(&x, c, b) != 1)
                        continue;
                    if (fabs(x.v[c]) > fabs(x.v[a]) && fabs(x.v[c]) > fabs(x.v[b])) bits |= VV_NAKTA;
                    if (fabs(x.v[c]) < fabs(x.v[a]) && fabs(x.v[c]) < fabs(x.v[b])) bits |= VV_YAMAYA;
                }
            }
            const int f = faster(&x, a, b), s = f == a ? b : a;
            if (r == 1) {
                /* Manahoo: Mars or Saturn, outside the pair, joined to the
                 * faster planet by sign or an inimical (4, 7, 10) aspect
                 * within their orbs. */
                for (int m = 2; m <= 6; m += 4) {
                    if (m == a || m == b) continue;
                    const int h = (x.sign[m] - x.sign[f] + 12) % 12;
                    const double gap = fabs(fmod(x.L[m], 30) - fmod(x.L[f], 30));
                    if (h % 3 == 0 && gap <= 0.5 * (deeptamsha[m] + deeptamsha[f])) bits |= VV_MANAHOO;
                }
                if (a != 1 && b != 1) {
                    if (relation(&x, 1, a) == 1 || relation(&x, 1, b) == 1) bits |= VV_KAMBOOLA;
                    else if (!moon_applies && fmod(x.L[1], 30) >= 29 &&
                             (moon_next_sign(&x, a) || moon_next_sign(&x, b)))
                        bits |= VV_GAIRI_KAMBOOLA;
                    else if (!moon_applies) bits |= VV_KHALLASARA;
                }
                if (combust(&x, a) || combust(&x, b) || x.v[a] < 0 || x.v[b] < 0 ||
                    debilitated(a, x.sign[a]) || debilitated(b, x.sign[b]))
                    bits |= VV_RADDA;
                if (strong(&x, s) && weak(&x, f)) bits |= VV_DUHPHALI_KUTTHA;
                if (weak(&x, a) && weak(&x, b))
                    for (int c = 0; c < 7; ++c)
                        if (c != a && c != b && strong(&x, c) &&
                            (relation(&x, c, a) == 1 || relation(&x, c, b) == 1))
                            bits |= VV_DUTTHOTTHA_DAVIRA;
                if (x.house[a] % 3 != 0 && x.house[b] % 3 != 0 && !weak(&x, a) && !weak(&x, b) &&
                    (strong(&x, a) || strong(&x, b)))
                    bits |= VV_KUTTHA;
                const int bad_a = weak(&x, a) || x.house[a] == 6 || x.house[a] == 8 || x.house[a] == 12;
                const int bad_b = weak(&x, b) || x.house[b] == 6 || x.house[b] == 8 || x.house[b] == 12;
                if (bad_a && bad_b) bits |= VV_DURUPHA;
            } else if (fmod(x.L[f], 30) >= 29 && x.v[f] > 0) {
                /* Tambira: no Ithasala now, but the faster planet, in the
                 * last degree of its sign, forms one from the next sign. */
                annual y = x;
                y.sign[f] = (x.sign[f] + 1) % 12;
                y.L[f] = 30.0 * y.sign[f];
                if (relation(&y, f, s) == 1) bits |= VV_TAMBIRA;
            }
            out[2 + 7 * a + b] = out[2 + 7 * b + a] = bits;
        }
    return VV_OK;
}

/* --- Mudda dasha ---------------------------------------------------------- */

static const int vim_lord[9] = {VV_KETU, VV_VENUS, VV_SUN, VV_MOON, VV_MARS,
                                VV_RAHU, VV_JUPITER, VV_SATURN, VV_MERCURY};
static const double vim_years[9] = {7, 20, 6, 10, 7, 18, 16, 19, 17};

static double year_length(double year_days) { return year_days > 0 ? year_days : 365.25; }

static int mudda_start(double birth, double annual_jd, int mode, double year_days, int *first,
                       double *start) {
    double c[17];
    /* NaN passes a plain comparison; ages beyond a thousand years are no
     * annual chart either (and would overflow the year count). */
    if (!(annual_jd >= birth && annual_jd - birth < 365250) ||
        (year_days != 0 && !vv_year_days_ok(year_days)) || mode < VV_TROPICAL ||
        mode >= VV_AYANAMSA_COUNT ||
        vv_chart_ex(birth, 0, 0, mode, 0, c))
        return VV_INVALID;
    const double nak = vv_wrap(c[3]) / (360.0 / 27);
    const int age = (int)floor((annual_jd - birth) / 365.256363 + 0.5);
    *first = ((int)floor(nak) + age) % 9;
    const double frac = nak - floor(nak);
    *start = annual_jd - frac * vim_years[*first] / 120 * year_length(year_days);
    return VV_OK;
}

VV_EXPORT int vv_mudda_dasha(double birth, double annual_jd, int mode, double year_days,
                             double out[27]) {
    int first;
    double t;
    if (!out || mudda_start(birth, annual_jd, mode, year_days, &first, &t)) return VV_INVALID;
    const double year = year_length(year_days);
    for (int i = 0; i < 9; ++i) {
        const int k = (first + i) % 9;
        out[3 * i] = vim_lord[k];
        out[3 * i + 1] = t;
        t += vim_years[k] / 120 * year;
        out[3 * i + 2] = t;
    }
    return VV_OK;
}

VV_EXPORT int vv_mudda_antardasha(double birth, double annual_jd, int mode, double year_days,
                                  int index, double out[27]) {
    double main[27];
    if (!out || index < 0 || index > 8 || vv_mudda_dasha(birth, annual_jd, mode, year_days, main))
        return VV_INVALID;
    int k = 0;
    while (vim_lord[k] != (int)main[3 * index]) ++k;
    double t = main[3 * index + 1];
    const double span = main[3 * index + 2] - t;
    for (int i = 0; i < 9; ++i) {
        const int j = (k + i) % 9;
        out[3 * i] = vim_lord[j];
        out[3 * i + 1] = t;
        t += span * vim_years[j] / 120;
        out[3 * i + 2] = t;
    }
    return VV_OK;
}

/* --- Patyayini dasha ------------------------------------------------------ */

static int patyayini(double jd, double lat, double lon, int mode, int lord[8], double part[8]) {
    annual x;
    const int status = cast(jd, lat, lon, mode, &x);
    if (status) return status;
    double deg[8];
    for (int p = 0; p < 7; ++p) {
        lord[p] = body_of[p];
        deg[p] = fmod(x.L[p], 30);
    }
    lord[7] = -1;
    deg[7] = fmod(x.lagna, 30);
    /* Order by degrees in the sign (krisamsha). */
    for (int i = 1; i < 8; ++i)
        for (int j = i; j > 0 && deg[j] < deg[j - 1]; --j) {
            double td = deg[j];
            deg[j] = deg[j - 1];
            deg[j - 1] = td;
            int tl = lord[j];
            lord[j] = lord[j - 1];
            lord[j - 1] = tl;
        }
    if (deg[7] <= 0) return VV_INVALID;
    for (int i = 7; i >= 0; --i) part[i] = (deg[i] - (i ? deg[i - 1] : 0)) / deg[7];
    return VV_OK;
}

VV_EXPORT int vv_patyayini_dasha(double jd, double lat, double lon, int mode, double year_days,
                                 double out[24]) {
    int lord[8];
    double part[8];
    if (!out) return VV_INVALID;
    const int status = patyayini(jd, lat, lon, mode, lord, part);
    if (status) return status;
    double t = jd;
    for (int i = 0; i < 8; ++i) {
        out[3 * i] = lord[i];
        out[3 * i + 1] = t;
        t += part[i] * year_length(year_days);
        out[3 * i + 2] = t;
    }
    return VV_OK;
}

VV_EXPORT int vv_patyayini_antardasha(double jd, double lat, double lon, int mode,
                                      double year_days, int index, double out[24]) {
    int lord[8];
    double part[8];
    if (!out || index < 0 || index > 7) return VV_INVALID;
    const int status = patyayini(jd, lat, lon, mode, lord, part);
    if (status) return status;
    double t = jd;
    for (int i = 0; i < index; ++i) t += part[i] * year_length(year_days);
    const double span = part[index] * year_length(year_days);
    for (int i = 0; i < 8; ++i) {
        const int k = (index + i) % 8;
        out[3 * i] = lord[k];
        out[3 * i + 1] = t;
        t += part[k] * span;
        out[3 * i + 2] = t;
    }
    return VV_OK;
}
