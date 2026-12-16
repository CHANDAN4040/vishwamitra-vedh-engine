/* Vimshopaka bala (BPHS ch. 7): a planet's strength out of 20 from its
 * dignity in the divisional charts of the Shadvarga, Saptavarga,
 * Dashavarga and Shodashavarga schemes, and its Dashavarga amsha
 * (Parijata ... Sridhama) from the number of those vargas where it is in
 * its own or exaltation sign. */
#include "internal.h"

#include <math.h>

enum { SU, MO, MA, ME, JU, VE, SA };
static const int lord_of[12] = {MA, VE, ME, MO, SU, ME, VE, MA, JU, SA, SA, JU};
static const int exalted_in[7] = {0, 1, 9, 5, 3, 11, 6};

typedef struct {
    int count;
    int division[16];
    double weight[16];
} scheme_t;

static const scheme_t schemes[4] = {
    {6, {1, 2, 3, 9, 12, 30}, {6, 2, 4, 5, 2, 1}},
    {7, {1, 2, 3, 7, 9, 12, 30}, {5, 2, 3, 2.5, 4.5, 2, 1}},
    {10, {1, 2, 3, 7, 9, 10, 12, 16, 30, 60}, {3, 1.5, 1.5, 1.5, 1.5, 1.5, 1.5, 1.5, 1.5, 5}},
    {16, {1, 2, 3, 4, 7, 9, 10, 12, 16, 20, 24, 27, 30, 40, 45, 60},
     {3.5, 1, 1, 0.5, 0.5, 3, 0.5, 0.5, 2, 0.5, 0.5, 0.5, 1, 0.5, 0.5, 4}},
};

/* Points of a planet in a varga sign: 20 own or exaltation sign, then by
 * the compound (panchadha) relation with the sign's lord: great friend 18,
 * friend 15, neutral 10, enemy 7, great enemy 5. */
static double points(int p, int s, const int rasi[7]) {
    const int lord = lord_of[s];
    if (lord == p || exalted_in[p] == s) return 20;
    const int house = (rasi[lord] - rasi[p] + 12) % 12 + 1;
    const int temporal = (house == 2 || house == 3 || house == 4 || house == 10 ||
                          house == 11 || house == 12) ? 1 : -1;
    switch (vv_natural_relation[p][lord] + temporal) {
    case 2: return 18;
    case 1: return 15;
    case 0: return 10;
    case -1: return 7;
    default: return 5;
    }
}

VV_EXPORT int vv_vimshopaka(double jd, int mode, double out[42]) {
    double pos[36];
    if (!out || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT || vv_positions(jd, mode, 0, pos))
        return VV_INVALID;
    static const int body[7] = {VV_SUN, VV_MOON, VV_MARS, VV_MERCURY, VV_JUPITER, VV_VENUS,
                                VV_SATURN};
    double L[7];
    int rasi[7];
    for (int p = 0; p < 7; ++p) {
        L[p] = vv_wrap(pos[3 * body[p]]);
        rasi[p] = (int)floor(L[p] / 30) % 12;
    }
    for (int p = 0; p < 7; ++p) {
        double *o = out + 6 * p;
        for (int k = 0; k < 4; ++k) {
            const scheme_t *sc = &schemes[k];
            double total = 0;
            for (int v = 0; v < sc->count; ++v) {
                double vs[2];
                if (vv_varga(L[p], sc->division[v], vs)) return VV_INVALID;
                total += sc->weight[v] * points(p, (int)vs[0] - 1, rasi) / 20;
            }
            o[k] = total;
        }
        /* Dashavarga amsha: vargas in own or exaltation sign. */
        int good = 0;
        for (int v = 0; v < schemes[2].count; ++v) {
            double vs[2];
            vv_varga(L[p], schemes[2].division[v], vs);
            const int s = (int)vs[0] - 1;
            if (lord_of[s] == p || exalted_in[p] == s) ++good;
        }
        o[4] = good;
        o[5] = good >= 2 ? good : 0; /* 2 Parijata ... 10 Sridhama */
    }
    return VV_OK;
}
