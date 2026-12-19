/* Error budget of a geocentric position: what the engine's own checks
 * measured, and the published standard error of Delta T. No bound here is
 * invented: each term is either a measured maximum (with the test that
 * measures it) or a published 1-sigma figure, and a term that has neither
 * is NaN and flagged. */
#include "internal.h"

#include <math.h>

/* Measured maxima, arcseconds, Sun to Pluto (engine body order).
 * Fit: geometric geocentric angle against DE440 itself, worst of the
 * modern (720) and extended (361) samples of tools/check_de440_precision.py
 * (DE440 read at TDB). Reduction: apparent place against the SOFA-built
 * place from JPL Horizons, tests/check_horizons.py, 1600-2600 (the Moon
 * within 1850-2150, where DE441 and DE440 agree). Update both tables when
 * the pack or the reductions change. */
const double vv_fit_max[10] = {0.0145, 0.0090, 0.0484, 0.0771, 0.0653,
                                   0.0098, 0.0071, 0.0055, 0.0061, 0.0060};
static const double reduction_max[10] = {0.0208, 0.0093, 0.0258, 0.0456, 0.0292,
                                         0.0196, 0.0214, 0.0206, 0.0175, 0.0175};

/* Standard error of Delta T (s), 1 sigma. To 1950: Morrison and Stephenson
 * (2004) as tabulated in Espenak and Meeus, Five Millennium Canon (about 20 s
 * from 1300 to 1600, 5 s at 1700, 2 s at 1750, 1 s at 1800, under 1 s at
 * 1850 and 1900, under 0.1 s at 1950; the "under" values are used as given
 * and joined linearly). From 2005, the prediction error of Huber as given
 * there: 365.25 N sqrt(N Q / 3 (1 + N / M)) / 1000 s with N years after
 * 2005, M = 2500 and Q = 0.058 ms^2/yr. 0.1 s between. */
double vv_delta_t_sigma(double year) {
    static const double table[][2] = {
        {1600, 20}, {1700, 5}, {1750, 2}, {1800, 1}, {1850, 1}, {1900, 0.1}, {1950, 0.1}};
    if (year < 1600) return 20;
    if (year >= 2005) {
        const double n = year - 2005, q = 0.058, m = 2500;
        const double huber = 365.25 * n * sqrt(n * q / 3 * (1 + n / m)) / 1000;
        return huber > 0.1 ? huber : 0.1;
    }
    if (year >= 1950) return 0.1;
    int i = 0;
    while (table[i + 1][0] <= year) ++i;
    const double f = (year - table[i][0]) / (table[i + 1][0] - table[i][0]);
    return table[i][1] + f * (table[i + 1][1] - table[i][1]);
}

VV_EXPORT int vv_uncertainty_ex(double jd, int body, double out[6], int *flags) {
    if (!out || !isfinite(jd)) return VV_INVALID;
    int f = 0;
    for (int i = 0; i < 6; ++i) out[i] = NAN;
    /* Delta T: observed (an IERS table covers the date), fixed by the
     * caller (unknown to the engine), or the model's published sigma. */
    double observed;
    const double year = 2000 + (jd - VV_J2000) / 365.25;
    if (vv_delta_t_overridden()) {
        f |= VV_UNC_DELTA_T_FIXED;
    } else if (vv_eop_delta_t(jd, &observed) == VV_OK) {
        out[2] = 0;   /* below a millisecond: observed UT1 */
        f |= VV_UNC_DELTA_T_OBSERVED;
    } else {
        out[2] = vv_delta_t_sigma(year);
        if (year >= 2005) f |= VV_UNC_DELTA_T_PREDICTED;
    }
    /* Earth rotation: the angle by which the sky (houses, ascendant, rise
     * and set) is uncertain for a UT moment, 15.04 arcsec per second. */
    out[4] = out[2] * 15.041067;
    if (body < VV_SUN || body > VV_PLUTO) {
        f |= VV_UNC_NOT_CHARACTERISED;
    } else {
        double pos[6];
        if (vv_calc(jd, body, VV_FLG_SPEED, 0, pos) != VV_OK) return VV_INVALID;
        if (!vv_channel_data(body == VV_MOON ? CH_moon : CH_helio_earth, vv_terrestrial(jd))) {
            f |= VV_UNC_NO_DATA;   /* fallback theories: not characterised */
        } else {
            out[0] = vv_fit_max[body];
            out[1] = reduction_max[body];
        }
        /* The body's apparent motion over sigma(Delta T): its position for a
         * UT moment, arcseconds. */
        const double c = cos(pos[1] * VV_RAD);
        const double speed = sqrt(pos[3] * c * pos[3] * c + pos[4] * pos[4]);   /* deg/day */
        out[3] = out[2] * speed / 86400 * 3600;
        const double model = out[0] > out[1] ? out[0] : out[1];
        out[5] = model + out[3];
    }
    if (flags) *flags = f;
    return VV_OK;
}
