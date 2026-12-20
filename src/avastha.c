/* Avasthas (states) of the seven planets, BPHS ch. 45: Baladi (age),
 * Jagradadi (alertness), Deeptadi (vv. 7-9) and Lajjitadi (vv. 11-17). */
#include "internal.h"

#include <math.h>

enum { SU, MO, MA, ME, JU, VE, SA };  /* traditional order, as vv_natural_relation */

static const int chart_slot[7] = {0, 1, 4, 2, 5, 3, 6};  /* traditional -> vv_chart order */
static const int sign_lord[12] = {MA, VE, ME, MO, SU, ME, VE, MA, JU, SA, SA, JU};
static const int exalted_sign[7] = {0, 1, 9, 5, 3, 11, 6};
static const int mt_sign[7] = {4, 1, 0, 5, 8, 6, 10};
static const double mt_from[7] = {0, 3, 0, 15, 0, 0, 0};
static const double mt_to[7] = {20, 30, 12, 20, 10, 15, 20};

static int sign_of(double lon) { return (int)floor(vv_wrap(lon) / 30) % 12; }

/* Whether planet a, in sign from, casts a full aspect on sign to: the 7th
 * for all, also the 4th and 8th for Mars, the 5th and 9th for Jupiter and
 * the 3rd and 10th for Saturn. */
static int aspects(int a, int from, int to) {
    const int h = (to - from + 12) % 12 + 1;
    return h == 7 || (a == MA && (h == 4 || h == 8)) || (a == JU && (h == 5 || h == 9)) ||
           (a == SA && (h == 3 || h == 10));
}

VV_EXPORT int vv_avasthas(double jd, double lat, double lon, int mode, double out[28]) {
    const int mt_by_sign = (mode & VV_MOOLATRIKONA_BY_SIGN) != 0;
    mode &= ~VV_MOOLATRIKONA_BY_SIGN;
    if (!out || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT) return VV_INVALID;
    double chart[17];
    if (vv_chart_ex(jd, lat, lon, mode, 0, chart)) return VV_INVALID;
    double L[7];
    int rasi[7];
    for (int p = 0; p < 7; ++p) {
        L[p] = vv_wrap(chart[1 + 2 * chart_slot[p]]);
        rasi[p] = sign_of(L[p]);
    }
    const int lagna = sign_of(chart[0]);
    const int rahu = sign_of(chart[15]), ketu = (rahu + 6) % 12;
    const int waxing = vv_wrap(L[MO] - L[SU]) < 180;
    for (int p = 0; p < 7; ++p) {
        const int s = rasi[p], lord = sign_lord[s];
        const double deg = L[p] - 30 * s;
        double *o = out + 4 * p;

        /* Baladi: bala, kumara, yuva, vriddha, mrita over 6-degree spans,
         * forward in odd signs and backward in even ones. */
        const int span = (int)(deg / 6) > 4 ? 4 : (int)(deg / 6);
        o[0] = 1 + (s % 2 == 0 ? span : 4 - span);

        /* Jagradadi: jagrat in its own or exaltation sign, sushupti when
         * debilitated or in an enemy's sign, swapna otherwise. */
        const int own = lord == p, exalted = s == exalted_sign[p];
        const int debilitated = s == (exalted_sign[p] + 6) % 12;
        if (own || exalted) o[1] = 1;
        else if (debilitated || vv_natural_relation[p][lord] < 0) o[1] = 3;
        else o[1] = 2;

        /* Deeptadi (BPHS 45.8-9), every state that applies, as bits:
         * 1 deepta (exalted), 2 svastha (own sign), 4 mudita (great
         * friend's sign), 8 shanta (friend's), 16 deena (neutral's),
         * 32 duhkhita (enemy's), 64 vikala (with Mars, Saturn, Rahu or
         * Ketu), 128 khala (great enemy's sign), 256 kopi (with the Sun).
         * Friendship is compound: natural plus temporary. */
        int deepta = 0;
        if (exalted) deepta |= 1;
        if (own) {
            deepta |= 2;
        } else {
            const int house = (rasi[lord] - s + 12) % 12 + 1;
            const int temporary = (house == 2 || house == 3 || house == 4 || house == 10 ||
                                   house == 11 || house == 12) ? 1 : -1;
            static const int bit[5] = {128, 32, 16, 8, 4};  /* -2 .. 2 */
            deepta |= bit[vv_natural_relation[p][lord] + temporary + 2];
        }
        if ((p != MA && rasi[MA] == s) || (p != SA && rasi[SA] == s) || rahu == s || ketu == s)
            deepta |= 64;
        if (p != SU && rasi[SU] == s) deepta |= 256;
        o[2] = deepta;

        /* Lajjitadi (BPHS 45.12-17), as bits, natural friendship: 1 lajjita
         * (5th from the lagna, or with Rahu, Ketu, the Sun, Saturn or
         * Mars), 2 garvita (exalted or in moolatrikona), 4 kshudhita (in an
         * enemy's sign, with or aspected by an enemy, or with Saturn),
         * 8 trishita (in a watery sign, aspected by an enemy and by no
         * benefic), 16 mudita (in a friend's sign, with or aspected by a
         * friend, or with Jupiter), 32 kshobhita (with the Sun and aspected
         * by a malefic or an enemy). Benefics: Jupiter, Venus, Mercury and
         * the waxing Moon; malefics: the Sun, Mars, Saturn and the waning
         * Moon. */
        int with_enemy = 0, with_friend = 0, seen_enemy = 0, seen_friend = 0;
        int seen_benefic = 0, seen_malefic = 0;
        for (int q = 0; q < 7; ++q) {
            if (q == p) continue;
            const int rel = vv_natural_relation[p][q];
            if (rasi[q] == s) {
                if (rel < 0) with_enemy = 1;
                if (rel > 0) with_friend = 1;
            }
            if (aspects(q, rasi[q], s)) {
                if (rel < 0) seen_enemy = 1;
                if (rel > 0) seen_friend = 1;
                const int benefic = q == JU || q == VE || q == ME || (q == MO && waxing);
                if (benefic) seen_benefic = 1;
                else seen_malefic = 1;
            }
        }
        const int with_sun = p != SU && rasi[SU] == s;
        int lajja = 0;
        if ((s - lagna + 12) % 12 == 4 || rahu == s || ketu == s || with_sun ||
            (p != SA && rasi[SA] == s) || (p != MA && rasi[MA] == s))
            lajja |= 1;
        const int in_mt = s == mt_sign[p] && (mt_by_sign || (deg >= mt_from[p] && deg < mt_to[p]));
        if (exalted || in_mt) lajja |= 2;
        if ((!own && vv_natural_relation[p][lord] < 0) || with_enemy || seen_enemy ||
            (p != SA && rasi[SA] == s))
            lajja |= 4;
        if ((s == 3 || s == 7 || s == 11) && seen_enemy && !seen_benefic) lajja |= 8;
        if ((!own && vv_natural_relation[p][lord] > 0) || with_friend || seen_friend ||
            (p != JU && rasi[JU] == s))
            lajja |= 16;
        if (with_sun && (seen_malefic || seen_enemy)) lajja |= 32;
        o[3] = lajja;
    }
    return VV_OK;
}

/* Shayanadi avasthas (BPHS 45): for each graha, (its nakshatra x its
 * number x its navamsha in the sign) + the janma nakshatra + the running
 * ghati of birth from sunrise + the lagna sign, mod 12 (0 read as 12);
 * the sub-state from (avastha^2 + the name syllable's value) mod 12 plus
 * the graha's dhruvanka, mod 3. */
VV_EXPORT int vv_shayanadi(double jd, double lat, double lon, int mode, int name_value,
                           double out[18]) {
    static const int dhruva[9] = {5, 2, 2, 3, 5, 3, 3, 4, 4};
    static const int slot[7] = {0, 1, 4, 2, 5, 3, 6};
    double c[17], day[12], L[9];
    if (!out || name_value < 0 || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT ||
        vv_chart_ex(jd, lat, lon, mode, 0, c))
        return VV_INVALID;
    const int status = vv_hindu_day(jd, lat, lon, mode, day);
    if (status) return status;
    for (int p = 0; p < 7; ++p) L[p] = vv_wrap(c[1 + 2 * slot[p]]);
    L[7] = vv_wrap(c[15]);
    L[8] = vv_wrap(c[15] + 180);
    const double span = 360.0 / 27;
    const int janma = (int)floor(L[1] / span) + 1;
    const int ghati = (int)floor((jd - day[0]) * 60) + 1;
    const int lagna = (int)floor(vv_wrap(c[0]) / 30) + 1;
    for (int g = 0; g < 9; ++g) {
        const int nak = (int)floor(L[g] / span) + 1;
        const int amsa = (int)floor(fmod(L[g], 30) / (30.0 / 9)) + 1;
        int a = (nak * (g + 1) * amsa + janma + ghati + lagna) % 12;
        if (a == 0) a = 12;
        int sub = ((a * a + name_value) % 12 + dhruva[g]) % 3;
        out[2 * g] = a;
        out[2 * g + 1] = sub == 0 ? 3 : sub;
    }
    return VV_OK;
}

/* --- Combustion (asta) -------------------------------------------------- */

/* Moon, Mars, Mercury, Jupiter, Venus, Saturn: elongation from the Sun
 * (degrees, 0-180), the orb that applies (the retrograde one when the
 * planet is retrograde) and 1 if within it. The default orbs are those
 * attributed to the Surya Siddhanta: Moon 12, Mars 17, Mercury 14 (12
 * retrograde), Jupiter 11, Venus 10 (8 retrograde), Saturn 15. */
static int combustion(double jd, const double orb[6], const double retro_orb[6], double out[18]) {
    double chart[17];
    if (!out || vv_chart_ex(jd, 0, 0, VV_TROPICAL, 0, chart)) return VV_INVALID;
    static const int slot[6] = {1, 4, 2, 5, 3, 6};   /* Mo Ma Me Ju Ve Sa in vv_chart order */
    const double sun = chart[1];
    for (int i = 0; i < 6; ++i) {
        const double lon = chart[1 + 2 * slot[i]], speed = chart[2 + 2 * slot[i]];
        double d = fabs(vv_wrap(lon - sun));
        if (d > 180) d = 360 - d;
        const double use = speed < 0 ? retro_orb[i] : orb[i];
        out[3 * i] = d;
        out[3 * i + 1] = use;
        out[3 * i + 2] = d < use;
    }
    return VV_OK;
}

VV_EXPORT int vv_combustion(double jd, double out[18]) {
    static const double orb[6] = {12, 17, 14, 11, 10, 15}, retro[6] = {12, 17, 12, 11, 8, 15};
    return combustion(jd, orb, retro, out);
}

VV_EXPORT int vv_combustion_orbs(double jd, double moon, double mars, double mars_retro,
                                 double mercury, double mercury_retro, double jupiter,
                                 double venus, double venus_retro, double saturn,
                                 double out[18]) {
    const double orb[6] = {moon, mars, mercury, jupiter, venus, saturn};
    const double retro[6] = {moon, mars_retro, mercury_retro, jupiter, venus_retro, saturn};
    for (int i = 0; i < 6; ++i)
        if (!(orb[i] >= 0 && orb[i] <= 180) || !(retro[i] >= 0 && retro[i] <= 180))
            return VV_INVALID;
    return combustion(jd, orb, retro, out);
}

/* --- Graha drishti ------------------------------------------------------ */

/* Sign aspects of Sun, Moon, Mars, Mercury, Jupiter, Venus, Saturn, Rahu
 * and Ketu on the twelve signs (BPHS ch. 26): the 7th fully for all, and
 * fully the 4th and 8th for Mars, the 5th and 9th for Jupiter, the 3rd and
 * 10th for Saturn. VV_DRISHTI_PARTIAL adds the partial aspects of BPHS
 * 26.3-4 (3rd and 10th a quarter, 5th and 9th a half, 4th and 8th three
 * quarters); VV_DRISHTI_NODES gives Rahu and Ketu Jupiter's aspects (the
 * 5th, 7th and 9th), as many follow; without it the nodes cast none. */
VV_EXPORT int vv_graha_drishti(double jd, double lat, double lon, int mode, int flags,
                               double out[108]) {
    double chart[17];
    if (!out || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT ||
        (flags & ~(VV_DRISHTI_PARTIAL | VV_DRISHTI_NODES)) ||
        vv_chart_ex(jd, lat, lon, mode, 0, chart))
        return VV_INVALID;
    int sign[9];
    for (int p = 0; p < 7; ++p) sign[p] = sign_of(chart[1 + 2 * chart_slot[p]]);
    sign[7] = sign_of(chart[15]);
    sign[8] = sign_of(chart[15] + 180);
    for (int p = 0; p < 9; ++p)
        for (int s = 0; s < 12; ++s) {
            const int h = (s - sign[p] + 12) % 12 + 1;
            double v = 0;
            if (p < 7) {
                if (aspects(p, sign[p], s)) v = 1;
                else if (flags & VV_DRISHTI_PARTIAL)
                    v = (h == 3 || h == 10) ? 0.25 : (h == 5 || h == 9) ? 0.5
                      : (h == 4 || h == 8) ? 0.75 : 0;
            } else if (flags & VV_DRISHTI_NODES) {
                v = (h == 5 || h == 7 || h == 9) ? 1 : 0;
            }
            out[12 * p + s] = v;
        }
    return VV_OK;
}
