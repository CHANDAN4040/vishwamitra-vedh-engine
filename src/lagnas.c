/* Special lagnas and sphutas (BPHS ch. 4 and 3; P. V. R. Narasimha Rao,
 * "Vedic Astrology: An Integrated Approach", ch. 5) and the avasthas of
 * the planets (BPHS ch. 45). */
#include "internal.h"

#include <math.h>
#include <stdlib.h>

enum { SU = VV_SUN, MO = VV_MOON, ME = VV_MERCURY, VE = VV_VENUS, MA = VV_MARS,
       JU = VV_JUPITER, SA = VV_SATURN };

static const int sign_lord[12] = {MA, VE, ME, MO, SU, ME, VE, MA, JU, SA, SA, JU};
static const int nakshatra_lord[9] = {VV_KETU, VE, SU, MO, MA, VV_RAHU, JU, SA, ME};

static int sign_of(double lon) { return (int)floor(vv_wrap(lon) / 30) % 12; }

static int nakshatra_lord_of(double lon) {
    return nakshatra_lord[(int)floor(vv_wrap(lon) / (40.0 / 3)) % 27 % 9];
}

double vv_sree_lagna(double asc, double moon) {
    return vv_wrap(asc + fmod(vv_wrap(moon), 40.0 / 3) * 27);
}

/* The Hindu sunrise (disc centre on the true horizon, no refraction) that
 * starts the day holding jd. */
static int hindu_sunrise(double jd, double lat, double lon, double *out) {
    double r;
    for (double back = 1.0; back <= 2.0; back += 1.0) {
        if (vv_rise_transit(jd - back, lat, lon, VV_SUN, VV_RISE, 0,
                            VV_DISC_CENTER | VV_NO_REFRACTION, &r))
            return VV_NO_EVENT;
        if (r <= jd) {
            double next;
            /* Take the latest sunrise not after jd. */
            while (!vv_rise_transit(r + 0.5, lat, lon, VV_SUN, VV_RISE, 0,
                                    VV_DISC_CENTER | VV_NO_REFRACTION, &next) && next <= jd)
                r = next;
            *out = r;
            return VV_OK;
        }
    }
    return VV_NO_EVENT;
}

VV_EXPORT int vv_sphutas(double jd, double lat, double lon, int mode, int convention,
                         int true_node, double out[6]) {
    if (!out || convention < VV_SPHUTA_KERALA || convention > VV_SPHUTA_GULIKA_END ||
        (true_node != 0 && true_node != 1))
        return VV_INVALID;
    double chart[17], upagrahas[13];
    if (vv_chart_ex(jd, lat, lon, mode, true_node, chart)) return VV_INVALID;
    const int status = vv_upagrahas(jd, lat, lon, mode, upagrahas);
    if (status != VV_OK) return status;
    const double lagna = chart[0], sun = chart[1], moon = chart[3], rahu = chart[15];
    const double gulika = upagrahas[convention == VV_SPHUTA_KERALA ? 3 : convention - 1];
    const double tri = lagna + moon + gulika;
    const double chatur = tri + sun;
    const double values[6] = {tri, chatur, chatur + rahu,
                              5 * lagna + gulika, 8 * moon + gulika, 7 * gulika + sun};
    for (int i = 0; i < 6; ++i) out[i] = vv_wrap(values[i]);
    return VV_OK;
}

VV_EXPORT int vv_special_lagnas(double jd, double lat, double lon, int mode, double out[15]) {
    const int sun_at_birth = (mode & VV_SUN_AT_BIRTH) != 0;
    mode &= ~VV_SUN_AT_BIRTH;
    if (!out || !isfinite(jd) || !isfinite(lat) || !isfinite(lon) || mode < VV_TROPICAL ||
        mode >= VV_AYANAMSA_COUNT)
        return VV_INVALID;
    double sunrise, pos[36], at_sunrise[36], chart[17];
    int status = hindu_sunrise(jd, lat, lon, &sunrise);
    if (status) return status;
    if (vv_positions(jd, mode, 0, pos) || vv_positions(sunrise, mode, 0, at_sunrise) ||
        vv_chart_ex(jd, lat, lon, mode, 0, chart))
        return VV_INVALID;
    const double sun = pos[0], moon = pos[3], rahu = pos[30], asc = chart[0];
    const double base = sun_at_birth ? sun : at_sunrise[0];
    const double minutes = (jd - sunrise) * 1440;

    /* Bhava, hora, ghati and vighati lagnas: a sign every 5 ghatis, every
     * 2.5 ghatis (an hour), every ghati and every 6 vighatis, from the Sun. */
    out[0] = vv_wrap(base + minutes / 4);
    out[1] = vv_wrap(base + minutes / 2);
    out[2] = vv_wrap(base + minutes * 1.25);
    out[3] = vv_wrap(base + minutes * 5);
    /* Pranapada: the vighatis since sunrise over 15 as signs (2 degrees a
     * vighati) from the Sun in a movable sign, the 9th from it in a fixed
     * sign and the 5th in a dual one (BPHS 3). */
    static const double offset[3] = {0, 240, 120};
    out[4] = vv_wrap(base + minutes * 5 + offset[sign_of(sun) % 3]);
    /* Sree lagna: the lagna advanced by the Moon's progress through its
     * nakshatra, a whole circle for a whole nakshatra. */
    out[5] = vv_sree_lagna(asc, moon);
    /* Indu lagna: the kalas of the 9th lords from the lagna and the Moon
     * (Sun 30, Moon 16, Mars 6, Mercury 8, Jupiter 10, Venus 12, Saturn 1),
     * their sum's remainder by 12 counted from the Moon's sign; the Moon's
     * degree in that sign. */
    static const int kala[7] = {30, 16, 8, 12, 6, 10, 1};  /* enum vv_body order */
    const int lagna_sign = sign_of(asc), moon_sign = sign_of(moon);
    int count = (kala[sign_lord[(lagna_sign + 8) % 12]] + kala[sign_lord[(moon_sign + 8) % 12]]) % 12;
    if (count == 0) count = 12;
    out[6] = ((moon_sign + count - 1) % 12) * 30 + fmod(vv_wrap(moon), 30);
    /* Varnada lagna (B. V. Raman): count the lagna's and the hora lagna's
     * signs from Aries if odd, back from Pisces if even; add the counts when
     * both are odd or both even, else take the difference; count the result
     * from Aries (odd lagna) or back from Pisces (even lagna); the lagna's
     * degree. */
    const int hora_sign = sign_of(out[1]);
    const int c1 = lagna_sign % 2 == 0 ? lagna_sign + 1 : 12 - lagna_sign;
    const int c2 = hora_sign % 2 == 0 ? hora_sign + 1 : 12 - hora_sign;
    const int c = (lagna_sign % 2 == hora_sign % 2) ? (c1 + c2) % 12 : abs(c1 - c2) % 12;
    const int varnada_sign = lagna_sign % 2 == 0 ? (c + 11) % 12 : (12 - c) % 12;
    out[7] = varnada_sign * 30 + fmod(vv_wrap(asc), 30);
    /* Bhrigu bindu: midway from Rahu (mean node) forward to the Moon. */
    out[8] = vv_wrap(rahu + vv_wrap(moon - rahu) / 2);
    /* Yogi point: Sun + Moon + 93°20'; avayogi point 186°40' beyond. Yogi
     * and avayogi planets are the lords of their nakshatras; the duplicate
     * yogi is the lord of the yogi point's sign. */
    out[9] = vv_wrap(sun + moon + 93 + 1.0 / 3);
    out[10] = vv_wrap(out[9] + 186 + 2.0 / 3);
    out[11] = nakshatra_lord_of(out[9]);
    out[12] = sign_lord[sign_of(out[9])];
    out[13] = nakshatra_lord_of(out[10]);
    out[14] = sunrise;
    return VV_OK;
}
