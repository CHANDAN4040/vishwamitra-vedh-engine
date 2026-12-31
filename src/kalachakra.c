/* Kalachakra dasha (BPHS 46, as worked in P. V. R. Narasimha Rao's
 * "Vedic Astrology: An Integrated Approach", ch. 24).
 *
 * Each nakshatra pada of the Moon names a run of nine signs. The padas of
 * the savya nakshatras form one cycle of eight runs (the Ashwini group's
 * four padas, then the Bharani group's), the apasavya nakshatras another
 * (the Rohini group's, then the Mrigashira group's); dashas follow the
 * runs and carry on into the next run of the cycle. Signs run Mesha 7,
 * Vrishabha 16, Mithuna 9, Karka 21, Simha 5, Kanya 9, Tula 16, Vrishchika
 * 7, Dhanu 10, Makara 4, Kumbha 4, Meena 10 years. */
#include "internal.h"

#include <math.h>

static const int sign_years[12] = {7, 16, 9, 21, 5, 9, 16, 7, 10, 4, 4, 10};

/* Runs of nine signs (0 Mesha ... 11 Meena) for padas 1-4 of each group. */
static const signed char runs[2][8][9] = {
    {   /* savya: Ashwini group, then Bharani group */
        {0, 1, 2, 3, 4, 5, 6, 7, 8}, {9, 10, 11, 7, 6, 5, 3, 4, 2},
        {1, 0, 11, 10, 9, 8, 0, 1, 2}, {3, 4, 5, 6, 7, 8, 9, 10, 11},
        {7, 6, 5, 3, 4, 2, 1, 0, 11}, {10, 9, 8, 0, 1, 2, 3, 4, 5},
        {6, 7, 8, 9, 10, 11, 7, 6, 5}, {3, 4, 2, 1, 0, 11, 10, 9, 8},
    },
    {   /* apasavya: Rohini group, then Mrigashira group */
        {8, 9, 10, 11, 0, 1, 2, 4, 3}, {5, 6, 7, 11, 10, 9, 8, 7, 6},
        {5, 4, 3, 2, 1, 0, 8, 9, 10}, {11, 0, 1, 2, 4, 3, 5, 6, 7},
        {11, 10, 9, 8, 7, 6, 5, 4, 3}, {2, 1, 0, 8, 9, 10, 11, 0, 1},
        {2, 4, 3, 5, 6, 7, 11, 10, 9}, {8, 7, 6, 5, 4, 3, 2, 1, 0},
    },
};

/* Group of each nakshatra (0 Ashwini ... 26 Revati): 0 Ashwini group and
 * 1 Bharani group (savya), 2 Rohini group and 3 Mrigashira group
 * (apasavya). */
static const signed char group_of[27] = {0, 1, 0, 2, 3, 3, 0, 1, 0, 2, 3, 3, 0, 1,
                                         0, 2, 3, 3, 0, 1, 0, 2, 3, 3, 0, 1, 1};

/* Absolute pada 0..107, using the same direction as the dasha. */
int vv_kalachakra_amsa(int pada) {
    static const int other[12] = {7,6,5,3,4,2,1,0,11,10,9,8};
    const int sign = pada % 12;
    return group_of[pada / 4] < 2 ? sign : other[sign];
}

static int sign_at(int cycle, int position) {
    position %= 72;
    return runs[cycle][position / 9][position % 9];
}

typedef struct {
    int cycle, position;  /* position of the first dasha in its 72-sign cycle */
    double balance;       /* years of the first dasha left at birth */
} kalachakra_start;

static int start_of(double birth, int mode, kalachakra_start *k) {
    double pos[36];
    if (mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT || vv_positions(birth, mode, 0, pos))
        return VV_INVALID;
    const double pada_width = 40.0 / 3 / 4;
    const double moon = vv_wrap(pos[3]);
    const int pada_number = (int)floor(moon / pada_width) % 108;  /* 0 .. 107 */
    const int nakshatra = pada_number / 4, pada = pada_number % 4;
    const int group = group_of[nakshatra];
    k->cycle = group >= 2;
    const int run = (group % 2) * 4 + pada;
    double total = 0;
    for (int i = 0; i < 9; ++i) total += sign_years[runs[k->cycle][run][i]];
    /* Years of the run already lived, as the part of the pada crossed. */
    double lived = (moon - pada_number * pada_width) / pada_width * total;
    int i = 0;
    while (i < 8 && lived >= sign_years[runs[k->cycle][run][i]]) lived -= sign_years[runs[k->cycle][run][i++]];
    k->position = run * 9 + i;
    k->balance = sign_years[runs[k->cycle][run][i]] - lived;
    return VV_OK;
}

VV_EXPORT int vv_kalachakra_dasha(double birth, int mode, double year_days, double out[90]) {
    kalachakra_start k;
    if (year_days == 0) year_days = 365.25;
    if (!out || !vv_year_days_ok(year_days) || !isfinite(birth) || start_of(birth, mode, &k))
        return VV_INVALID;
    double t = birth - (sign_years[sign_at(k.cycle, k.position)] - k.balance) * year_days;
    for (int n = 0; n < 30; ++n) {
        const int s = sign_at(k.cycle, k.position + n);
        out[3 * n] = s + 1;
        out[3 * n + 1] = t;
        t += sign_years[s] * year_days;
        out[3 * n + 2] = t;
    }
    return VV_OK;
}

VV_EXPORT int vv_kalachakra_antardasha(double birth, int mode, double year_days, int index,
                                       double out[27]) {
    kalachakra_start k;
    if (year_days == 0) year_days = 365.25;
    if (!out || !vv_year_days_ok(year_days) || index < 0 || index >= 30 || !isfinite(birth) ||
        start_of(birth, mode, &k))
        return VV_INVALID;
    double t = birth - (sign_years[sign_at(k.cycle, k.position)] - k.balance) * year_days;
    for (int n = 0; n < index; ++n) t += sign_years[sign_at(k.cycle, k.position + n)] * year_days;
    const int first = k.position + index;
    const double dasha = sign_years[sign_at(k.cycle, first)];
    double total = 0;
    for (int i = 0; i < 9; ++i) total += sign_years[sign_at(k.cycle, first + i)];
    for (int i = 0; i < 9; ++i) {
        const int s = sign_at(k.cycle, first + i);
        out[3 * i] = s + 1;
        out[3 * i + 1] = t;
        t += dasha * sign_years[s] / total * year_days;
        out[3 * i + 2] = t;
    }
    return VV_OK;
}
