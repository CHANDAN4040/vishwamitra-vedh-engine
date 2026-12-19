/* Batch calls: many results from one call, for bindings where each call
 * costs more than the calculation (JavaScript, Dart, Java), and the
 * uncertainty of a result. */
#include "internal.h"

#include <math.h>

/* Longitude, latitude and daily motion of a body, sidereal with mode. */
static int body_state(double jd, int body, int true_node, double ayan, double out[3]) {
    const double h = 0.005;
    if (body == VV_RAHU || body == VV_KETU) {
        double m0, t0, m1, t1, m2, t2;
        if (vv_lunar_nodes(jd, &m0, &t0) || vv_lunar_nodes(jd - h, &m1, &t1) ||
            vv_lunar_nodes(jd + h, &m2, &t2))
            return VV_INVALID;
        const double now = true_node ? t0 : m0, before = true_node ? t1 : m1;
        const double after = true_node ? t2 : m2;
        const double shift = body == VV_KETU ? 180 : 0;
        out[0] = vv_wrap(now + shift - ayan);
        out[1] = 0;
        out[2] = vv_signed_angle(after - before) / (2 * h);
        return VV_OK;
    }
    vv_position_result p, a, b;
    if (vv_position(jd, body, &p) || vv_position(jd - h, body, &a) || vv_position(jd + h, body, &b))
        return VV_INVALID;
    out[0] = vv_wrap(p.longitude - ayan);
    out[1] = p.latitude;
    out[2] = vv_signed_angle(b.longitude - a.longitude) / (2 * h);
    return VV_OK;
}

static int valid_mode(int mode) { return mode >= VV_TROPICAL && mode < VV_AYANAMSA_COUNT; }

VV_EXPORT int vv_positions(double jd, int mode, int true_node, double out[36]) {
    double ayan;
    if (!out || !isfinite(jd) || !valid_mode(mode) || vv_get_ayanamsa(jd, mode, &ayan))
        return VV_INVALID;
    for (int b = 0; b < 12; ++b) {
        const int body = b < 10 ? b : b == 10 ? VV_RAHU : VV_KETU;
        if (body_state(jd, body, true_node, ayan, out + 3 * b)) return VV_INVALID;
    }
    return VV_OK;
}

VV_EXPORT int vv_longitude_series(int body, int mode, double start, double step, int count,
                                  double out[400]) {
    if (!out || count < 1 || count > 400 || !isfinite(start) || !isfinite(step) ||
        !valid_mode(mode) || !((body >= VV_SUN && body <= VV_PLUTO) || body == VV_RAHU ||
                               body == VV_KETU))
        return VV_INVALID;
    for (int i = 0; i < count; ++i) {
        const double jd = start + i * step;
        double ayan, longitude;
        if (vv_get_ayanamsa(jd, mode, &ayan)) return VV_INVALID;
        if (body == VV_RAHU || body == VV_KETU) {
            double true_node;
            if (vv_lunar_nodes(jd, &longitude, &true_node)) return VV_INVALID;
            if (body == VV_KETU) longitude += 180;
        } else {
            vv_position_result position;
            if (vv_position(jd, body, &position)) return VV_INVALID;
            longitude = position.longitude;
        }
        out[i] = vv_wrap(longitude - ayan);
    }
    return VV_OK;
}

VV_EXPORT int vv_hindu_days(double start, double lat, double lon, int mode, int count,
                            double out[372]) {
    if (!out || count < 1 || count > 31) return VV_INVALID;
    double t = start;
    for (int i = 0; i < count; ++i) {
        const int status = vv_hindu_day(t, lat, lon, mode, out + 12 * i);
        if (status) return status;
        t = out[12 * i + 2] + 1e-4;   /* just after the next sunrise */
    }
    return VV_OK;
}

/* --- Uncertainty ------------------------------------------------------ */

/* One-sigma Delta T uncertainty (seconds): from an IERS table where loaded;
 * before 1955 the Morrison-Stephenson estimate 0.8 t^2 (t in centuries from
 * 1825, at least 0.5 s); 1955-2026, the model's misfit to observed Earth
 * rotation (about 1.5 s for Espenak-Meeus, 0.1 s for the 2016 splines to
 * 2019); after 2026, a prediction growing with the square of the years. */
static double delta_t_sigma(double jd) {
    double e[4];
    if (!vv_eop(jd, e)) return 0.0001;
    const double year = 2000 + (jd - VV_J2000) / 365.25;
    if (year < 1955) {
        const double t = (year - 1825) / 100;
        return fmax(0.5, 0.8 * t * t);
    }
    const double now = vv_thread_delta_t_model() == VV_DELTA_T_SMH2016 && year < 2019 ? 0.1 : 1.5;
    if (year <= 2026) return now;
    const double y = year - 2026;
    return now + 0.02 * y * y;
}

/* Fitted-ephemeris error (arcsec) inside the data, as measured against
 * JPL DE440 (README): under 0.1" for the Sun to Pluto and the Moon. */
VV_EXPORT int vv_uncertainty(double jd, int body, double out[4]) {
    if (!out || !isfinite(jd) || body < VV_SUN || body > VV_PLUTO) return VV_INVALID;
    vv_position_result a, b;
    if (vv_position(jd - 0.005, body, &a) || vv_position(jd + 0.005, body, &b)) return VV_INVALID;
    const double rate = fabs(vv_signed_angle(b.longitude - a.longitude)) / 0.01 * 3600; /* "/day */
    const double sigma = delta_t_sigma(jd);
    /* Without data the fallback ephemeris serves: its largest errors over
     * 1800-2100 against the fitted ephemeris with a margin, Sun to Pluto
     * (arcsec). */
    static const double fallback[10] = {48, 480, 120, 150, 240, 150, 240, 210, 180, 120};
    out[0] = vv_channel_data(CH_moon, vv_terrestrial(jd)) ? 0.1 : fallback[body];
    out[1] = sigma;
    out[2] = sigma / 86400 * rate;
    out[3] = sqrt(out[0] * out[0] + out[2] * out[2]);
    return VV_OK;
}
