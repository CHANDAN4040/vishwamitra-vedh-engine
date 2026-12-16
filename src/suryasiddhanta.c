/* Surya Siddhanta mode: true (sphuta) longitudes of the Sun, Moon and
 * planets by the rules of the Surya Siddhanta (Burgess's translation,
 * chapters 1 and 2), not from the modern ephemeris.
 *
 * Mean planets come from revolutions in a mahayuga of 1,577,917,828 civil
 * days, counted (ahargana) from the start of the Kali yuga at midnight on
 * the meridian of Lanka/Ujjain, when every mean planet stood at 0° Mesha,
 * the Moon's apogee at 90° and its node at 180°. Apogees move by their
 * revolutions in a kalpa from the creation, 1,955,880,000 years before the
 * Kali yuga. True places apply the manda (and for the star planets the
 * shighra) equations with epicycles that shrink between the ends of the
 * even and the odd quadrants. Longitudes are sidereal (nirayana) in the
 * Siddhanta's own frame. */
#include "internal.h"

#include <math.h>

#define SS_CIVIL_DAYS 1577917828.0           /* in a mahayuga */
#define SS_KALPA_DAYS 1577917828000.0
#define SS_KALI_EPOCH 588465.5               /* midnight, 17/18 Feb 3102 BCE */
#define SS_UJJAIN 75.7683                    /* east longitude of the prime meridian */

/* Revolutions in a mahayuga: Sun, Moon, Mars, Mercury's shighra, Jupiter,
 * Venus's shighra, Saturn, the Moon's apogee and node. */
enum { SUN, MOON, MARS, MERCURY_S, JUPITER, VENUS_S, SATURN, MOON_APOGEE, MOON_NODE, COUNT };
static const double mahayuga[COUNT] = {
    4320000, 57753336, 2296832, 17937060, 364220, 7022376, 146568, 488203, 232238
};

/* Apogees of the Sun, Mars, Mercury, Jupiter, Venus and Saturn: place at
 * the Kali epoch (from their kalpa revolutions since the creation) and
 * revolutions in a kalpa. */
static const double apogee0[6] = {77.13, 129.96, 220.32, 171.0, 79.65, 236.61};
static const double apogee_rev[6] = {387, 204, 368, 900, 535, 39};

/* Epicycle peripheries (degrees) at the ends of the even and odd quadrants:
 * manda for the Sun, Moon, Mars, Mercury, Jupiter, Venus, Saturn; shighra
 * for Mars, Mercury, Jupiter, Venus, Saturn. */
static const double manda_even[7] = {14, 32, 75, 30, 33, 12, 49};
static const double manda_odd[7] = {13 + 40.0 / 60, 31 + 40.0 / 60, 72, 28, 32, 11, 48};
static const double shighra_even[5] = {235, 133, 70, 262, 39};
static const double shighra_odd[5] = {232, 132, 72, 260, 40};

static double days_since_kali(double jd) {
    /* The moment as local time on the Ujjain meridian. */
    return jd + SS_UJJAIN / 360 - SS_KALI_EPOCH;
}

static double mean_of(int i, double days) {
    const double rev = mahayuga[i] * days / SS_CIVIL_DAYS;
    const double frac = rev - floor(rev);
    double base = 0;
    if (i == MOON_APOGEE) base = 90;
    if (i == MOON_NODE) return vv_wrap(180 - 360 * frac);  /* the node moves back */
    return vv_wrap(base + 360 * frac);
}

static double apogee_of(int k, double days) {
    return vv_wrap(apogee0[k] + 360 * apogee_rev[k] * days / SS_KALPA_DAYS);
}

/* Periphery interpolated by the sine of the anomaly: the even value at 0°
 * and 180°, the odd value at 90° and 270°. */
static double periphery(double even, double odd, double anomaly) {
    return even + (odd - even) * fabs(sin(anomaly * VV_RAD));
}

/* Manda equation: subtracted while the anomaly (planet less apogee) is in
 * its first half. */
static double manda(double planet, double apogee, double even, double odd) {
    const double k = vv_wrap(planet - apogee);
    const double p = periphery(even, odd, k);
    return -asin(p / 360 * sin(k * VV_RAD)) / VV_RAD;
}

/* Shighra equation: the arc whose sine is the base sine over the
 * hypotenuse, added while the anomaly (shighrochcha less planet) is in its
 * first half. */
static double shighra(double planet, double conjunction, double even, double odd) {
    const double k = vv_wrap(conjunction - planet);
    const double p = periphery(even, odd, k) / 360;
    const double base = p * sin(k * VV_RAD), perp = p * cos(k * VV_RAD);
    const double hyp = sqrt((1 + perp) * (1 + perp) + base * base);
    return asin(base / hyp) / VV_RAD;
}

VV_EXPORT int vv_surya_siddhanta(double jd, double out[11]) {
    if (!out || !isfinite(jd)) return VV_INVALID;
    const double days = days_since_kali(jd);
    if (days < 0) return VV_INVALID;
    const double sun = mean_of(SUN, days);
    double tru[7];
    /* Sun and Moon: the manda equation only. */
    tru[0] = vv_wrap(sun + manda(sun, apogee_of(0, days), manda_even[0], manda_odd[0]));
    const double moon = mean_of(MOON, days);
    tru[1] = vv_wrap(moon + manda(moon, mean_of(MOON_APOGEE, days), manda_even[1], manda_odd[1]));
    /* Star planets in four steps: half shighra, half manda, whole manda
     * on the mean planet, whole shighra (Surya Siddhanta 2.43-45).
     * Mars, Jupiter and Saturn move on their own mean with the mean Sun as
     * shighrochcha; Mercury and Venus have the mean Sun as mean planet. */
    static const int which[5] = {MARS, MERCURY_S, JUPITER, VENUS_S, SATURN};
    static const int slot[5] = {2, 3, 4, 5, 6};          /* index in tru: Ma Me Ju Ve Sa */
    for (int i = 0; i < 5; ++i) {
        const int inner = which[i] == MERCURY_S || which[i] == VENUS_S;
        const double own = mean_of(which[i], days);
        const double mean = inner ? sun : own, conj = inner ? own : sun;
        const int m = slot[i];
        const double ap = apogee_of(m - 1, days);
        const double p1 = vv_wrap(mean + shighra(mean, conj, shighra_even[i], shighra_odd[i]) / 2);
        const double p2 = vv_wrap(p1 + manda(p1, ap, manda_even[m], manda_odd[m]) / 2);
        const double p3 = vv_wrap(mean + manda(p2, ap, manda_even[m], manda_odd[m]));
        tru[m] = vv_wrap(p3 + shighra(p3, conj, shighra_even[i], shighra_odd[i]));
    }
    /* Output in enum vv_body order: Sun, Moon, Mercury, Venus, Mars,
     * Jupiter, Saturn; then Rahu, Ketu, the Siddhanta's ayanamsa and the
     * ahargana. */
    out[0] = tru[0];
    out[1] = tru[1];
    out[2] = tru[3];
    out[3] = tru[5];
    out[4] = tru[2];
    out[5] = tru[4];
    out[6] = tru[6];
    out[7] = mean_of(MOON_NODE, days);
    out[8] = vv_wrap(out[7] + 180);
    /* Libration of the equinox: 600 revolutions a mahayuga of a point
     * whose bhuja, three tenths of it, is the ayanamsa (zero in 499 CE). */
    const double theta = vv_signed_angle(360 * 600 * days / SS_CIVIL_DAYS - 180);
    const double bhuja = fabs(theta) <= 90 ? theta : (theta > 0 ? 180 - theta : -180 - theta);
    out[9] = 0.3 * bhuja;
    out[10] = days;
    return VV_OK;
}
