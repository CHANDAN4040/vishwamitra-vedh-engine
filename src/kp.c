/* Krishnamurti Paddhati: sign, star, sub and sub-sub lords, the cusps and
 * planets with their lords, the four levels of significators, ruling
 * planets, and the 249 horary numbers.
 *
 * Each nakshatra of 13 deg 20 min is divided among the nine Vimshottari
 * lords in proportion to their years, starting from the nakshatra's own
 * lord; each sub is divided the same way for the sub-sub lord. */
#include "internal.h"

#include <math.h>

/* Planet indices used here: 0 Sun, 1 Moon, 2 Mars, 3 Mercury, 4 Jupiter,
 * 5 Venus, 6 Saturn, 7 Rahu, 8 Ketu. */
enum { SU, MO, MA, ME, JU, VE, SA, RA, KE, NP = 9 };
static const int body_of[NP] = {VV_SUN, VV_MOON, VV_MARS, VV_MERCURY, VV_JUPITER, VV_VENUS,
                                VV_SATURN, VV_RAHU, VV_KETU};
/* Vimshottari order from Ketu and years. */
static const int dasha_order[9] = {KE, VE, SU, MO, MA, RA, JU, SA, ME};
static const double years[9] = {7, 20, 6, 10, 7, 18, 16, 19, 17};
static const int sign_lord[12] = {MA, VE, ME, MO, SU, ME, VE, MA, JU, SA, SA, JU};
static const double NAK = 40.0 / 3;

/* Lords of a sidereal longitude as indices: sign, star, sub, sub-sub. */
static void lords(double lon, int out[4], double *sub_start) {
    lon = vv_wrap(lon);
    out[0] = sign_lord[(int)floor(lon / 30) % 12];
    const int nak = (int)floor(lon / NAK) % 27;
    const int first = nak % 9;
    out[1] = dasha_order[first];
    double t = nak * NAK, within = lon - t;
    int k = first;
    for (int i = 0; i < 9; ++i, k = (k + 1) % 9) {
        const double len = NAK * years[k] / 120;
        if (within < len || i == 8) {
            out[2] = dasha_order[k];
            if (sub_start) *sub_start = t;
            /* sub-sub: the sub divided from its own lord */
            double s = 0;
            int j = k;
            for (int m = 0; m < 9; ++m, j = (j + 1) % 9) {
                const double l2 = len * years[j] / 120;
                if (within < s + l2 || m == 8) {
                    out[3] = dasha_order[j];
                    break;
                }
                s += l2;
            }
            return;
        }
        within -= len;
        t += len;
    }
}

VV_EXPORT int vv_kp_lords(double lon, double out[4]) {
    if (!out || !isfinite(lon)) return VV_INVALID;
    int l[4];
    lords(lon, l, NULL);
    for (int i = 0; i < 4; ++i) out[i] = body_of[l[i]];
    return VV_OK;
}

typedef struct {
    double cusp[12];
    double lon[NP];
    int house[NP];
    int lord[NP][4];
} kp_chart;

static int load(double jd, double lat, double lon, int mode, kp_chart *k) {
    double pos[36];
    if (mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT) return VV_INVALID;
    const int status = vv_houses(jd, lat, lon, VV_PLACIDUS, mode, k->cusp);
    if (status) return status;
    if (vv_positions(jd, mode, 1, pos)) return VV_INVALID; /* true nodes, as KP uses */
    static const int slot[7] = {VV_SUN, VV_MOON, VV_MARS, VV_MERCURY, VV_JUPITER, VV_VENUS,
                                VV_SATURN};
    for (int p = 0; p < 7; ++p) k->lon[p] = vv_wrap(pos[3 * slot[p]]);
    k->lon[RA] = vv_wrap(pos[30]);
    k->lon[KE] = vv_wrap(pos[33]);
    for (int p = 0; p < NP; ++p) {
        lords(k->lon[p], k->lord[p], NULL);
        k->house[p] = 12;
        for (int h = 0; h < 12; ++h) {
            const double span = vv_wrap(k->cusp[(h + 1) % 12] - k->cusp[h]);
            if (vv_wrap(k->lon[p] - k->cusp[h]) < span) {
                k->house[p] = h + 1;
                break;
            }
        }
    }
    return VV_OK;
}

VV_EXPORT int vv_kp_chart(double jd, double lat, double lon, int mode, double out[105]) {
    kp_chart k;
    if (!out) return VV_INVALID;
    const int status = load(jd, lat, lon, mode, &k);
    if (status) return status;
    for (int h = 0; h < 12; ++h) {
        int l[4];
        lords(k.cusp[h], l, NULL);
        out[5 * h] = k.cusp[h];
        for (int i = 0; i < 4; ++i) out[5 * h + 1 + i] = body_of[l[i]];
    }
    for (int p = 0; p < NP; ++p) {
        double *o = out + 60 + 5 * p;
        o[0] = k.lon[p];
        for (int i = 0; i < 4; ++i) o[1 + i] = body_of[k.lord[p][i]];
    }
    return VV_OK;
}

VV_EXPORT int vv_kp_significators(double jd, double lat, double lon, int mode,
                                  double out[48]) {
    kp_chart k;
    if (!out) return VV_INVALID;
    const int status = load(jd, lat, lon, mode, &k);
    if (status) return status;
    for (int h = 1; h <= 12; ++h) {
        unsigned occupants = 0, owner = 0, in_star_of_occ = 0, in_star_of_owner = 0;
        for (int p = 0; p < NP; ++p)
            if (k.house[p] == h) occupants |= 1u << p;
        int ol[4];
        lords(k.cusp[h - 1], ol, NULL);
        owner = 1u << ol[0];
        for (int p = 0; p < NP; ++p) {
            const int star = k.lord[p][1];
            if (occupants & (1u << star)) in_star_of_occ |= 1u << p;
            if (owner & (1u << star)) in_star_of_owner |= 1u << p;
        }
        double *o = out + 4 * (h - 1);
        o[0] = in_star_of_occ;
        o[1] = occupants;
        o[2] = in_star_of_owner;
        o[3] = owner;
    }
    return VV_OK;
}

VV_EXPORT int vv_kp_ruling_planets(double jd, double lat, double lon, int mode, double out[7]) {
    double day[12], c[17];
    if (!out || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT) return VV_INVALID;
    int status = vv_hindu_day(jd, lat, lon, mode, day);
    if (status) return status;
    if ((status = vv_chart_ex(jd, lat, lon, mode, 1, c))) return status;
    static const int vara_lord[7] = {SU, MO, MA, ME, JU, VE, SA};
    int m[4], a[4];
    lords(c[3], m, NULL);
    lords(c[0], a, NULL);
    const int values[7] = {vara_lord[(int)day[3] - 1], m[0], m[1], m[2], a[0], a[1], a[2]};
    for (int i = 0; i < 7; ++i) out[i] = body_of[values[i]];
    return VV_OK;
}

/* Start of horary number n (1-249): the subs of the zodiac from 0 Aries,
 * a sub that crosses a sign boundary counting as two. */
static double horary_start(int n) {
    int count = 0;
    double t = 0;
    for (int nak = 0; nak < 27; ++nak) {
        int k = nak % 9;
        for (int i = 0; i < 9; ++i, k = (k + 1) % 9) {
            const double len = NAK * years[k] / 120;
            const double end = t + len;
            const double boundary = 30 * floor(t / 30 + 1e-12) + 30;
            if (++count == n) return t;
            if (end > boundary + 1e-9 && boundary < 360) {
                if (++count == n) return boundary;
            }
            t = end;
        }
    }
    return NAN;
}

VV_EXPORT int vv_kp_horary(int number, double jd, double lat, double lon, int mode,
                           double out[13]) {
    if (!out || number < 1 || number > 249 || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT)
        return VV_INVALID;
    const double target = horary_start(number);
    /* The moment within the sidereal day around jd when that degree rises:
     * cusps for it at the site, as KP horary charts are cast. */
    double cusp[12];
    int status = vv_houses(jd, lat, lon, VV_PLACIDUS, mode, cusp);
    if (status) return status;
    double t = jd + vv_signed_angle(target - cusp[0]) / 360.98565;
    for (int i = 0; i < 30; ++i) {
        if ((status = vv_houses(t, lat, lon, VV_PLACIDUS, mode, cusp))) return status;
        const double err = vv_signed_angle(target - cusp[0]);
        if (fabs(err) < 1e-9) break;
        double ahead[12];
        const double dt = 1.0 / 1440;
        if ((status = vv_houses(t + dt, lat, lon, VV_PLACIDUS, mode, ahead))) return status;
        const double rate = vv_signed_angle(ahead[0] - cusp[0]) / dt;
        if (!(rate > 0)) return VV_INVALID;
        t += err / rate;
    }
    out[0] = target;
    for (int h = 0; h < 12; ++h) out[1 + h] = cusp[h];
    out[1] = target;
    return VV_OK;
}

VV_EXPORT int vv_kp_horary_start(int number, double out[1]) {
    if (!out || number < 1 || number > 249) return VV_INVALID;
    out[0] = horary_start(number);
    return VV_OK;
}
