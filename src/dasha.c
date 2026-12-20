/* Nakshatra dashas: Vimshottari (120 years), Yogini (36 years) and
 * Ashtottari (108 years).
 *
 * The first mahadasha is ruled by the lord of the Moon's birth nakshatra
 * and has already run in proportion to the part of the nakshatra the Moon
 * has crossed. Each period divides into sub-periods of every lord in turn,
 * from its own lord, in proportion to their years. */
#include "internal.h"

#include <math.h>

typedef struct {
    int count;
    int lord[9];
    double years[9];
    double total;
} dasha_system;

static const dasha_system vimshottari = {
    9,
    {VV_KETU, VV_VENUS, VV_SUN, VV_MOON, VV_MARS, VV_RAHU, VV_JUPITER, VV_SATURN, VV_MERCURY},
    {7, 20, 6, 10, 7, 18, 16, 19, 17},
    120
};
/* Ashtottari: Ardra to Ashlesha Sun, Magha to Uttara Phalguni Moon, Hasta
 * to Vishakha Mars, Anuradha to Mula Mercury, Purva Ashadha to Shravana
 * (with Abhijit) Saturn, Dhanishtha to Purva Bhadrapada Jupiter, Uttara
 * Bhadrapada to Bharani Rahu, Krittika to Mrigashira Venus (BPHS). */
static const dasha_system ashtottari = {
    8,
    {VV_SUN, VV_MOON, VV_MARS, VV_MERCURY, VV_SATURN, VV_JUPITER, VV_RAHU, VV_VENUS},
    {6, 15, 8, 17, 10, 19, 12, 21},
    108
};
/* Where each Ashtottari lord's group of nakshatras begins (sidereal
 * degrees, from Ardra) and its extent. */
static const double ashtottari_start[8] = {200.0 / 3, 120, 160, 640.0 / 3,
                                           760.0 / 3, 880.0 / 3, 1000.0 / 3, 80.0 / 3};
static const double ashtottari_span[8] = {160.0 / 3, 40, 160.0 / 3, 40, 40, 40, 160.0 / 3, 40};
/* Tribhagi: Vimshottari with each period a third as long (40 years). */
static const dasha_system tribhagi = {
    9,
    {VV_KETU, VV_VENUS, VV_SUN, VV_MOON, VV_MARS, VV_RAHU, VV_JUPITER, VV_SATURN, VV_MERCURY},
    {7.0 / 3, 20.0 / 3, 2, 10.0 / 3, 7.0 / 3, 6, 16.0 / 3, 19.0 / 3, 17.0 / 3},
    40
};
static const dasha_system yogini = {
    8,
    {VV_MANGALA, VV_PINGALA, VV_DHANYA, VV_BHRAMARI, VV_BHADRIKA, VV_ULKA, VV_SIDDHA,
     VV_SANKATA},
    {1, 2, 3, 4, 5, 6, 7, 8},
    36
};

typedef struct {
    const dasha_system *sys;
    double year;      /* days */
    double first;     /* start of the first mahadasha (before birth) */
    int first_index;  /* its lord's place in the order */
} dasha_frame;

static int frame_at(double birth, int system, int mode, double year_days, dasha_frame *f) {
    if (system == VV_VIMSHOTTARI) f->sys = &vimshottari;
    else if (system == VV_YOGINI) f->sys = &yogini;
    else if (system == VV_ASHTOTTARI) f->sys = &ashtottari;
    else if (system == VV_TRIBHAGI) f->sys = &tribhagi;
    else return VV_INVALID;
    if (year_days == 0) year_days = 365.25;
    if (!isfinite(birth) || !vv_year_days_ok(year_days)) return VV_INVALID;
    double p[12];
    if (vv_panchang(birth, mode, p)) return VV_INVALID;
    const int nak = (int)p[2] - 1;   /* 0 Ashwini ... 26 Revati */
    double elapsed = p[3];
    if (system == VV_ASHTOTTARI) {
        /* The balance runs over the lord's whole group of nakshatras. */
        const double moon = vv_wrap(p[10]);
        f->first_index = 7;
        for (int i = 0; i < 8; ++i)
            if (vv_wrap(moon - ashtottari_start[i]) < ashtottari_span[i]) {
                f->first_index = i;
                break;
            }
        elapsed = vv_wrap(moon - ashtottari_start[f->first_index]) /
                  ashtottari_span[f->first_index];
    } else {
        /* Ashwini begins Ketu's dasha and Bhramari's yogini. */
        f->first_index = system == VV_YOGINI ? (nak + 3) % 8 : nak % 9;
    }
    f->year = year_days;
    f->first = birth - elapsed * f->sys->years[f->first_index] * year_days;
    return VV_OK;
}

/* Children of a period [start, end) ruled by the lord at index: the k-th
 * child's index, start and end. */
static void child(const dasha_frame *f, int index, double start, double end, int k,
                  int *ci, double *cs, double *ce) {
    const dasha_system *s = f->sys;
    double t = start;
    int i = index;
    for (int j = 0; j < k; ++j, i = (i + 1) % s->count)
        t += (end - start) * s->years[i] / s->total;
    *ci = i;
    *cs = t;
    *ce = t + (end - start) * s->years[i] / s->total;
}

/* The mahadasha containing jd (cycles repeat after the total years). */
static void maha_at(const dasha_frame *f, double jd, int *index, double *start, double *end) {
    const dasha_system *s = f->sys;
    const double cycle = s->total * f->year;
    double t = f->first + floor((jd - f->first) / cycle) * cycle;
    int i = f->first_index;
    for (;;) {
        const double next = t + s->years[i] * f->year;
        if (jd < next) break;
        t = next;
        i = (i + 1) % s->count;
    }
    *index = i;
    *start = t;
    *end = t + s->years[i] * f->year;
}

VV_EXPORT int vv_dasha(double birth, int system, int mode, double year_days, double jd,
                       double out[15]) {
    dasha_frame f;
    if (!out || !isfinite(jd) || frame_at(birth, system, mode, year_days, &f)) return VV_INVALID;
    /* Beyond a million years the day count cannot place a period. */
    if (jd < f.first || jd - f.first > 3.6525e8) return VV_INVALID;
    int index;
    double start, end;
    maha_at(&f, jd, &index, &start, &end);
    for (int level = 0; level < 5; ++level) {
        out[3 * level] = f.sys->lord[index];
        out[3 * level + 1] = start;
        out[3 * level + 2] = end;
        if (level == 4) break;
        int ci = index;
        double cs = start, ce = end;
        for (int k = 0; k < f.sys->count; ++k) {
            child(&f, index, start, end, k, &ci, &cs, &ce);
            if (jd < ce || k == f.sys->count - 1) break;
        }
        index = ci;
        start = cs;
        end = ce;
    }
    return VV_OK;
}

VV_EXPORT int vv_dasha_list(double birth, int system, int mode, double year_days, double jd,
                            int level, double out[27]) {
    double chain[15];
    if (!out || level < 1 || level > 5 ||
        vv_dasha(birth, system, mode, year_days, jd, chain))
        return VV_INVALID;
    dasha_frame f;
    frame_at(birth, system, mode, year_days, &f);
    int index;
    double start, end;
    if (level == 1) {
        /* The mahadashas of the cycle containing jd, from its first lord. */
        const double cycle = f.sys->total * f.year;
        start = f.first + floor((jd - f.first) / cycle) * cycle;
        end = start + cycle;
        index = f.first_index;
        for (int k = 0; k < 9; ++k) {
            if (k < f.sys->count) {
                const int i = (index + k) % f.sys->count;
                out[3 * k] = f.sys->lord[i];
                out[3 * k + 1] = start;
                start += f.sys->years[i] * f.year;
                out[3 * k + 2] = start;
            } else {
                out[3 * k] = out[3 * k + 1] = out[3 * k + 2] = NAN;
            }
        }
        (void)end;
        return VV_OK;
    }
    /* Sub-periods of the running period one level up. */
    const int parent = level - 2;
    start = chain[3 * parent + 1];
    end = chain[3 * parent + 2];
    index = 0;
    while (f.sys->lord[index] != (int)chain[3 * parent]) ++index;
    for (int k = 0; k < 9; ++k) {
        if (k < f.sys->count) {
            int ci;
            double cs, ce;
            child(&f, index, start, end, k, &ci, &cs, &ce);
            out[3 * k] = f.sys->lord[ci];
            out[3 * k + 1] = cs;
            out[3 * k + 2] = ce;
        } else {
            out[3 * k] = out[3 * k + 1] = out[3 * k + 2] = NAN;
        }
    }
    return VV_OK;
}

/* --- Sudarshan Chakra ---------------------------------------------------- */

VV_EXPORT int vv_sudarshan(double birth, double lat, double lon, int mode, double jd,
                           double out[6]) {
    double c[17];
    /* Up to a thousand years from birth (the year count is an int). */
    if (!out || !(jd >= birth && jd - birth < 365250) || vv_chart_ex(birth, lat, lon, mode, 0, c))
        return VV_INVALID;
    const double years = (jd - birth) / 365.2422;
    const int year = (int)floor(years);
    const int month = (int)floor((years - year) * 12);
    const double from[3] = {c[0], c[3], c[1]}; /* lagna, Moon, Sun */
    for (int i = 0; i < 3; ++i) {
        const int base = (int)floor(vv_wrap(from[i]) / 30) % 12;
        const int active = (base + year) % 12;
        out[i] = active + 1;
        out[3 + i] = (active + month) % 12 + 1;
    }
    return VV_OK;
}

