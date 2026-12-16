/* Varshaphala (Tajika annual chart): the sidereal solar return, Muntha,
 * the five office-bearers (panchadhikari) and the Ithasala, Isharaf,
 * Ikkabala and Induvara yogas (Tajika Neelakanthi). */
#include "internal.h"

#include <math.h>

static int sign_of(double lon) { return (int)floor(vv_wrap(lon) / 30) % 12; }

static const int sign_lord[12] = {VV_MARS, VV_VENUS, VV_MERCURY, VV_MOON, VV_SUN, VV_MERCURY,
                                  VV_VENUS, VV_MARS, VV_JUPITER, VV_SATURN, VV_SATURN,
                                  VV_JUPITER};
/* Tri-rashi pati of the year's ascendant: by day, by night. */
static const int tri_rashi[12][2] = {
    {VV_SUN, VV_JUPITER},   {VV_VENUS, VV_MOON},    {VV_SATURN, VV_MERCURY},
    {VV_VENUS, VV_MARS},    {VV_JUPITER, VV_SUN},   {VV_MOON, VV_VENUS},
    {VV_MERCURY, VV_SATURN}, {VV_MARS, VV_VENUS},   {VV_SATURN, VV_SATURN},
    {VV_MARS, VV_MARS},     {VV_JUPITER, VV_JUPITER}, {VV_MOON, VV_MOON},
};
/* Traditional order Sun ... Saturn, their slot in vv_chart_ex and their
 * deeptamsha (orb of light, degrees). */
static const int chart_slot[7] = {0, 1, 4, 2, 5, 3, 6};
static const double deeptamsha[7] = {15, 12, 8, 7, 9, 7, 9};

/* Sidereal Sun and its daily motion. */
static int sun_at(double jd, int mode, double *lon, double *speed) {
    double pos[36];
    if (vv_positions(jd, mode, 0, pos)) return VV_INVALID;
    *lon = pos[0];
    *speed = pos[2];
    return VV_OK;
}

VV_EXPORT int vv_varshphal(double birth, double birth_lat, double birth_lon, double lat,
                           double lon, int mode, int age, double out[61]) {
    double natal[17], sun0, speed;
    if (!out || age < 0 || age > 150 || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT ||
        vv_chart_ex(birth, birth_lat, birth_lon, mode, 0, natal) ||
        sun_at(birth, mode, &sun0, &speed))
        return VV_INVALID;
    /* Solar return: the Sun back on its sidereal birth longitude. */
    double t = birth + age * 365.256363;
    for (int i = 0; i < 20; ++i) {
        double s;
        if (sun_at(t, mode, &s, &speed)) return VV_INVALID;
        const double step = vv_signed_angle(s - sun0) / speed;
        t -= step;
        if (fabs(step) < 1e-9) break;
    }
    double chart[17], day[12];
    if (vv_chart_ex(t, lat, lon, mode, 0, chart)) return VV_INVALID;
    const int status = vv_hindu_day(t, lat, lon, mode, day);
    if (status) return status;
    const int by_day = t >= day[0] && t < day[1];
    const int lagna = sign_of(chart[0]);
    const int muntha = (sign_of(natal[0]) + age) % 12;
    for (int i = 0; i < 61; ++i) out[i] = 0;
    out[0] = t;
    out[1] = vv_wrap(chart[0]);
    out[2] = muntha + 1;
    out[3] = (muntha - lagna + 12) % 12 + 1;
    out[4] = sign_lord[muntha];
    out[5] = sign_lord[sign_of(natal[0])];
    out[6] = sign_lord[lagna];
    out[7] = tri_rashi[lagna][by_day ? 0 : 1];
    out[8] = by_day ? sign_lord[sign_of(chart[1])] : sign_lord[sign_of(chart[3])];
    out[9] = by_day;
    /* Ikkabala: all seven in kendras and panapharas; Induvara: all in
     * apoklimas. */
    int strong = 0, weak = 0;
    double L[7], v[7];
    for (int p = 0; p < 7; ++p) {
        L[p] = vv_wrap(chart[1 + 2 * chart_slot[p]]);
        v[p] = fabs(chart[2 + 2 * chart_slot[p]]);
        const int house = (sign_of(L[p]) - lagna + 12) % 12 + 1;
        if (house % 3 == 0) ++weak;
        else ++strong;
    }
    out[10] = strong == 7;
    out[11] = weak == 7;
    /* Ithasala (1, applying) and Isharaf (2, separating) between planets in
     * Tajika aspect by sign (1, 3, 4, 5, 7, 9, 10, 11 signs apart) within
     * half the sum of their deeptamshas, judged by degrees in the sign. */
    for (int a = 0; a < 7; ++a)
        for (int b = 0; b < 7; ++b)
            if (a != b) out[12 + 7 * a + b] = vv_tajik_relation(L, v, a, b);
    return VV_OK;
}

int vv_tajik_relation(const double L[7], const double v[7], int a, int b) {
    const int h = (sign_of(L[b]) - sign_of(L[a]) + 12) % 12 + 1;
    if (h == 2 || h == 6 || h == 8 || h == 12) return 0;
    const int fast = v[a] >= v[b] ? a : b, slow = fast == a ? b : a;
    const double df = fmod(L[fast], 30), ds = fmod(L[slow], 30);
    const double orb = 0.5 * (deeptamsha[a] + deeptamsha[b]);
    if (df < ds && ds - df <= orb) return 1;
    if (df >= ds && df - ds <= orb) return 2;
    return 0;
}

/* --- Prashna ------------------------------------------------------------- */

VV_EXPORT int vv_prashna(double jd, double lat, double lon, int mode, int house, double out[8]) {
    double chart[17];
    if (!out || house < 1 || house > 12 || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT ||
        vv_chart_ex(jd, lat, lon, mode, 0, chart))
        return VV_INVALID;
    double L[7], v[7];
    for (int p = 0; p < 7; ++p) {
        L[p] = vv_wrap(chart[1 + 2 * chart_slot[p]]);
        v[p] = fabs(chart[2 + 2 * chart_slot[p]]);
    }
    /* vv_body -> traditional index */
    static const int trad[7] = {0, 1, 3, 5, 2, 4, 6};
    const int lagna = sign_of(chart[0]);
    const int karya = (lagna + house - 1) % 12;
    const int lagnesh = sign_lord[lagna], karyesh = sign_lord[karya];
    const int a = trad[lagnesh], b = trad[karyesh];
    out[0] = lagna + 1;
    out[1] = lagnesh;
    out[2] = karya + 1;
    out[3] = karyesh;
    out[4] = a == b ? 3 : vv_tajik_relation(L, v, a, b);
    out[5] = karyesh == VV_MOON ? 3 : vv_tajik_relation(L, v, 1, b);
    out[6] = lagnesh == VV_MOON ? 3 : vv_tajik_relation(L, v, 1, a);
    out[7] = (sign_of(L[a]) - lagna + 12) % 12 + 1;
    return VV_OK;
}
