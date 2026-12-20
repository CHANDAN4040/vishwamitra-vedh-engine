/* vv_calc: one entry point for any body in any frame, like swe_calc.
 * Positions are computed as J2000 ecliptic vectors, then rotated to the
 * requested frame; speeds come from fitted rates or central differences. */
#include "internal.h"

#include <math.h>

#include "fictitious.h"

static const double light_day_au = 173.1446326742403;
static const double gauss = 0.01720209895;
static const double eps_j2000 = 84381.406 / 3600 * VV_RAD;

/* Invariable plane of the solar system in the J2000 ecliptic (Souami and
 * Souchay 2012): ascending node and inclination. */
static const double ssy_node = 107.582222 * VV_RAD, ssy_incl = 1.578694 * VV_RAD;

static void rotate_x(double v[3], double angle) {
    const double y = v[1] * cos(angle) - v[2] * sin(angle);
    const double z = v[1] * sin(angle) + v[2] * cos(angle);
    v[1] = y;
    v[2] = z;
}

static void rotate_z(double v[3], double angle) {
    const double x = v[0] * cos(angle) - v[1] * sin(angle);
    const double y = v[0] * sin(angle) + v[1] * cos(angle);
    v[0] = x;
    v[1] = y;
}

/* Mean equator and equinox of J2000 to ICRF: transpose of the IAU 2006
 * frame-bias matrix (ERFA pmat06 at JD 2451545.0 TT). */
static const double j2000_bias[3][3] = {
    {0.999999999999994116,  7.078368694637675e-8, -8.056214211620056e-8},
    {-7.078368960971557e-8, 0.999999999999996780, -3.305943168846477e-8},
    {8.056213977613186e-8,  3.305943733930155e-8,  0.999999999999996225}
};

static void j2000_to_icrf(double v[3]) {
    const double x = v[0], y = v[1], z = v[2];
    for (int i = 0; i < 3; ++i)
        v[i] = j2000_bias[i][0] * x + j2000_bias[i][1] * y + j2000_bias[i][2] * z;
}

void vv_icrf_to_j2000_ecliptic(double v[3]) {
    const double x = v[0], y = v[1], z = v[2];
    for (int i = 0; i < 3; ++i)
        v[i] = j2000_bias[0][i] * x + j2000_bias[1][i] * y + j2000_bias[2][i] * z;
    rotate_x(v, -eps_j2000);
}

void vv_j2000_ecliptic_to_icrf(double v[3]) {
    rotate_x(v, eps_j2000);
    j2000_to_icrf(v);
}

/* J2000 ecliptic to the mean ecliptic of date at tt, and back. */
static void to_date(double tt, double v[3]) {
    double m[3][3], r[3];
    vv_precession_matrix((tt - VV_J2000) / 36525, m);
    for (int i = 0; i < 3; ++i) r[i] = m[i][0] * v[0] + m[i][1] * v[1] + m[i][2] * v[2];
    for (int i = 0; i < 3; ++i) v[i] = r[i];
}

static void to_j2000(double tt, double v[3]) {
    double m[3][3], r[3];
    vv_precession_matrix((tt - VV_J2000) / 36525, m);
    for (int i = 0; i < 3; ++i) r[i] = m[0][i] * v[0] + m[1][i] * v[1] + m[2][i] * v[2];
    for (int i = 0; i < 3; ++i) v[i] = r[i];
}

static void from_spherical(double lon, double lat, double r, double v[3]) {
    v[0] = r * cos(lat * VV_RAD) * cos(lon * VV_RAD);
    v[1] = r * cos(lat * VV_RAD) * sin(lon * VV_RAD);
    v[2] = r * sin(lat * VV_RAD);
}

static double norm3(const double v[3]) {
    return sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

/* Heliocentric J2000 ecliptic position of a hypothetical body. */
static void fictitious_helio(int index, double tt, double v[3]) {
    const double *k = fictitious_elements[index];
    const double a = k[0], e = k[1];
    const double mean = k[5] + gauss / sqrt(a * a * a) * (tt - VV_J2000);
    double ecc = mean + e * sin(mean);
    for (int i = 0; i < 60; ++i) {
        const double step = (ecc - e * sin(ecc) - mean) / (1 - e * cos(ecc));
        ecc -= step;
        if (fabs(step) < 1e-15) break;
    }
    const double x = a * (cos(ecc) - e), y = a * sqrt(1 - e * e) * sin(ecc);
    const double co = cos(k[3]), so = sin(k[3]), ci = cos(k[2]), si = sin(k[2]);
    const double cw = cos(k[4]), sw = sin(k[4]);
    v[0] = (co * cw - so * sw * ci) * x + (-co * sw - so * cw * ci) * y;
    v[1] = (so * cw + co * sw * ci) * x + (-so * sw + co * cw * ci) * y;
    v[2] = sw * si * x + cw * si * y;
}

/* Heliocentric J2000 position of a hypothetical or minor body. */
static int helio_of(int body, double tt, double v[3]) {
    if (body >= VV_CUPIDO && body <= VV_PLUTO_PICKERING) {
        fictitious_helio(body - VV_CUPIDO, tt, v);
        return VV_OK;
    }
    return vv_minor_helio_j2000(tt, body, v, NULL);
}

/* Earth's heliocentric and barycentric J2000 position and its barycentric
 * velocity over c. */
static int earth_state(double tt, double helio[3], double bary[3], double beta[3]) {
    const double h = 0.01;
    double before[3], after[3];
    if (vv_centred_j2000(tt, VV_EARTH, 0, 0, helio) || vv_centred_j2000(tt, VV_EARTH, 1, 0, bary) ||
        vv_centred_j2000(tt - h, VV_EARTH, 1, 0, before) ||
        vv_centred_j2000(tt + h, VV_EARTH, 1, 0, after))
        return VV_INVALID;
    for (int i = 0; i < 3; ++i) beta[i] = (after[i] - before[i]) / (2 * h) / light_day_au;
    return VV_OK;
}

static void aberrate(double v[3], const double beta[3]) {
    const double r = norm3(v);
    double u[3] = {v[0] / r, v[1] / r, v[2] / r};
    const double k = u[0] * beta[0] + u[1] * beta[1] + u[2] * beta[2];
    for (int i = 0; i < 3; ++i) u[i] += beta[i] - u[i] * k;
    const double n = norm3(u);
    for (int i = 0; i < 3; ++i) v[i] = r * u[i] / n;
}

/* Mean distances used for the lunar points, as Swiss Ephemeris reports. */
static const double node_distance = 0.002569555, apogee_distance = 0.002710625;

/* The body's J2000 ecliptic vector in the requested centre and mode. */
static int body_vector(double tt, int body, int flags, double v[3]) {
    const int helio = flags & VV_FLG_HELIOCENTRIC, bary = flags & VV_FLG_BARYCENTRIC;
    const int light = !(flags & VV_FLG_TRUEPOS), aberration = !(flags & (VV_FLG_NOABERR | VV_FLG_TRUEPOS));
    if (body >= VV_MEAN_NODE && body <= VV_OSCU_APOGEE) {
        if (helio || bary) return VV_INVALID;
        double seconds;
        vv_delta_t(tt, &seconds);
        const double jd = tt - seconds / 86400;
        if (body == VV_OSCU_APOGEE) {
            vv_position_result p;
            if (vv_osculating_apogee(jd, &p)) return VV_INVALID;
            from_spherical(p.longitude, p.latitude, p.distance_au, v);
        } else if (body == VV_MEAN_APOGEE) {
            double lon;
            if (vv_lunar_apogee(jd, &lon)) return VV_INVALID;
            /* The mean apogee lies on the mean lunar orbit, 5.145° from the
             * ecliptic at most. */
            double mean_node, true_node;
            if (vv_lunar_nodes(jd, &mean_node, &true_node)) return VV_INVALID;
            const double lat = asin(sin(5.145396 * VV_RAD) * sin((lon - mean_node) * VV_RAD)) / VV_RAD;
            from_spherical(lon, lat, apogee_distance, v);
        } else {
            double mean_node, true_node;
            if (vv_lunar_nodes(jd, &mean_node, &true_node)) return VV_INVALID;
            from_spherical(body == VV_MEAN_NODE ? mean_node : true_node, 0, node_distance, v);
        }
        to_j2000(tt, v);
        return VV_OK;
    }
    if (body >= VV_PLANET_MOON_BODY && body < VV_PLANET_MOON_BODY + 4 + VV_PLANET_MOON_COUNT) {
        /* The planet as requested, plus the moon's planet-centred offset at
         * the light-time-corrected moment. */
        const int index = body - VV_PLANET_MOON_BODY;
        const int parent = index < 4 ? VV_JUPITER : vv_planet_moon_parent(index - 4);
        if (body_vector(tt, parent, flags, v)) return VV_INVALID;
        const double tau = light ? norm3(v) / light_day_au : 0;
        double seconds, offset[3];
        vv_delta_t(tt, &seconds);
        const double jd = tt - tau - seconds / 86400;
        const int status = index < 4 ? vv_jovian_moon_position(jd, index, offset)
                                     : vv_planet_moon_position(jd, index - 4, offset);
        if (status) return VV_INVALID;
        rotate_x(offset, -eps_j2000);           /* ICRF equator to J2000 ecliptic */
        for (int i = 0; i < 3; ++i) v[i] += offset[i] / VV_AU_KM;
        return VV_OK;
    }
    const int fictitious = body >= VV_CUPIDO && body <= VV_PLUTO_PICKERING;
    if (body == VV_MOON) {
        double moon[3];
        const int mode = helio || bary || !light ? 2 : aberration ? 0 : 1;
        if (vv_moon_j2000(tt, mode, moon)) return VV_INVALID;
        if (!helio && !bary) {
            for (int i = 0; i < 3; ++i) v[i] = moon[i];
            return VV_OK;
        }
        double earth[3];
        if (vv_centred_j2000(tt, VV_EARTH, bary ? 1 : 0, 0, earth)) return VV_INVALID;
        for (int i = 0; i < 3; ++i) v[i] = earth[i] + moon[i];
        return VV_OK;
    }
    const int minor = body >= VV_AST_OFFSET ||
                      (body >= VV_USER_ORBIT && body < VV_USER_ORBIT + VV_USER_ORBIT_COUNT);
    if (fictitious || minor) {
        if (helio_of(body, tt, v)) return VV_INVALID;
        if (helio || bary) {
            /* Light time from the body to the centre, as for the planets. */
            double sun[3] = {0, 0, 0};
            if (bary && vv_centred_j2000(tt, VV_SUN, 1, 0, sun)) return VV_INVALID;
            for (int i = 0; i < 3; ++i) v[i] += sun[i];
            for (int k = 0; k < 2 && light; ++k) {
                const double back = tt - norm3(v) / light_day_au;
                if (helio_of(body, back, v)) return VV_INVALID;
                if (bary && vv_centred_j2000(back, VV_SUN, 1, 0, sun)) return VV_INVALID;
                for (int i = 0; i < 3; ++i) v[i] += sun[i];
            }
            return VV_OK;
        }
        double earth[3], earth_bary[3], beta[3];
        if (earth_state(tt, earth, earth_bary, beta)) return VV_INVALID;
        double ray[3] = {v[0] - earth[0], v[1] - earth[1], v[2] - earth[2]};
        for (int i = 0; i < 2 && light; ++i) {
            if (helio_of(body, tt - norm3(ray) / light_day_au, v)) return VV_INVALID;
            for (int j = 0; j < 3; ++j) ray[j] = v[j] - earth[j];
        }
        if (aberration) {
            /* The Sun's light deflection: v is heliocentric at emission,
             * earth heliocentric at observation. */
            const double em = norm3(earth), qm = norm3(v), rm = norm3(ray);
            double p[3] = {ray[0] / rm, ray[1] / rm, ray[2] / rm};
            const double q[3] = {v[0] / qm, v[1] / qm, v[2] / qm};
            const double e[3] = {earth[0] / em, earth[1] / em, earth[2] / em};
            vv_deflect(p, q, e, em);
            for (int i = 0; i < 3; ++i) ray[i] = rm * p[i];
            aberrate(ray, beta);
        }
        for (int i = 0; i < 3; ++i) v[i] = ray[i];
        return VV_OK;
    }
    if (body == VV_EARTH && !helio && !bary) return VV_INVALID;
    if (body < VV_SUN || (body > VV_PLUTO && body != VV_EARTH)) return VV_INVALID;
    if (helio || bary) {
        if (helio && body == VV_SUN) { v[0] = v[1] = v[2] = 0; return VV_OK; }
        return vv_centred_j2000(tt, body, bary ? 1 : 0, light, v);
    }
    return vv_geocentric_j2000(tt, body, (light ? VV_GEO_LIGHT_TIME : 0) |
                                         (aberration ? VV_GEO_ABERRATION : 0), v);
}

/* Final angles (or x, y, z) in the requested frame. */
static int frame(double tt, double jd, const double in[3], int flags, int mode, double out[3]) {
    double v[3] = {in[0], in[1], in[2]};
    const int sidereal = flags & (VV_FLG_SIDEREAL | VV_FLG_SIDEREAL_ECL_T0 | VV_FLG_SIDEREAL_SSY);
    const int icrf = flags & VV_FLG_ICRF;
    if (sidereal && (flags & (VV_FLG_EQUATORIAL | VV_FLG_J2000 | VV_FLG_ICRF))) return VV_INVALID;
    if (icrf && (flags & VV_FLG_NUTATION)) return VV_INVALID;
    if (flags & (VV_FLG_SIDEREAL_ECL_T0 | VV_FLG_SIDEREAL_SSY)) {
        /* The zero point: the tropical longitude equal to the ayanamsa at
         * t0, on the ecliptic of t0 (J2000 for the built-in modes). */
        double t0 = VV_J2000, value;
        if (mode == VV_USER_AYANAMSA) {
            vv_user_ayanamsa_epoch(&t0, &value);
        } else {
            double seconds;
            vv_delta_t(VV_J2000, &seconds);
            if (vv_get_ayanamsa(VV_J2000 - seconds / 86400, mode, &value)) return VV_INVALID;
        }
        if (flags & VV_FLG_SIDEREAL_ECL_T0) {
            to_date(t0, v);
            out[0] = vv_wrap(atan2(v[1], v[0]) / VV_RAD - value);
            out[1] = atan2(v[2], hypot(v[0], v[1])) / VV_RAD;
            out[2] = norm3(v);
            return VV_OK;
        }
        /* The ecliptic longitude (latitude dropped, as Swiss Ephemeris
         * does) carried onto the invariable plane, counted from the plane's
         * node on the J2000 ecliptic plus the node's longitude. */
        const double lat = atan2(v[2], hypot(v[0], v[1])) / VV_RAD, distance = norm3(v);
        double p[3] = {cos(atan2(v[1], v[0])), sin(atan2(v[1], v[0])), 0};
        rotate_z(p, -ssy_node);
        rotate_x(p, -ssy_incl);
        out[0] = vv_wrap((atan2(p[1], p[0]) + ssy_node) / VV_RAD - value);
        out[1] = lat;
        out[2] = distance;
        return VV_OK;
    }
    double dpsi = 0, deps = 0;
    if (!(flags & (VV_FLG_J2000 | VV_FLG_ICRF))) {
        to_date(tt, v);
        if (flags & VV_FLG_NUTATION) {
            if (flags & VV_FLG_IAU2000A) vv_nutation_2006a_deg(tt, &dpsi, &deps);
            else vv_nutation_deg(tt, &dpsi, &deps);
            rotate_z(v, dpsi * VV_RAD);
        }
    }
    if (icrf) {
        rotate_x(v, eps_j2000);
        j2000_to_icrf(v);
    } else if (flags & VV_FLG_EQUATORIAL) {
        const double eps = flags & VV_FLG_J2000 ? eps_j2000
            : vv_obliquity(tt) + ((flags & VV_FLG_NUTATION) ? deps * VV_RAD : 0);
        rotate_x(v, eps);
    }
    if (flags & VV_FLG_XYZ) {
        for (int i = 0; i < 3; ++i) out[i] = v[i];
        return VV_OK;
    }
    out[0] = vv_wrap(atan2(v[1], v[0]) / VV_RAD);
    out[1] = atan2(v[2], hypot(v[0], v[1])) / VV_RAD;
    out[2] = norm3(v);
    if (sidereal) {
        double ayan;
        if (vv_get_ayanamsa(jd, mode, &ayan)) return VV_INVALID;
        out[0] = vv_wrap(out[0] - ayan - dpsi);
    }
    return VV_OK;
}

static int position_at(double jd, int body, int flags, int mode, double out[3]) {
    const double tt = vv_terrestrial(jd);
    double v[3];
    if (body_vector(tt, body, flags, v)) return VV_INVALID;
    return frame(tt, jd, v, flags, mode, out);
}

static int calc(double jd, int body, int flags, int mode, double out[6]);

VV_EXPORT int vv_calc_ex(double jd, int body, int flags, int mode, double out[6], int *models) {
    int saved_strict, saved_used;
    vv_model_begin(flags & VV_FLG_STRICT, &saved_strict, &saved_used);
    const int status = calc(jd, body, flags, mode, out);
    const int fallback = vv_model_end(saved_strict, saved_used);
    if (models) {
        int m = fallback ? VV_MODEL_FALLBACK : 0;
        if (status == VV_OK) {
            const int source = vv_delta_t_source(jd);
            if (source == 1) m |= VV_MODEL_DELTA_T;
            if (source == 2) m |= VV_MODEL_DELTA_T_SET;
            const double tt = vv_terrestrial(jd);
            if ((flags & VV_FLG_NUTATION) && !(flags & (VV_FLG_IAU2000A | VV_FLG_J2000)))
                m |= VV_MODEL_NUTATION_2000B;
            if (!(flags & (VV_FLG_J2000 | VV_FLG_ICRF)) && vv_longterm_weight((tt - 2451545.0) / 36525) != 0)
                m |= VV_MODEL_LONG_TERM;
        }
        *models = m;
    }
    return status;
}

VV_EXPORT int vv_calc(double jd, int body, int flags, int mode, double out[6]) {
    return vv_calc_ex(jd, body, flags, mode, out, NULL);
}

static int calc(double jd, int body, int flags, int mode, double out[6]) {
    if (!out || !isfinite(jd) || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT ||
        ((flags & VV_FLG_HELIOCENTRIC) && (flags & VV_FLG_BARYCENTRIC)))
        return VV_INVALID;
    if (position_at(jd, body, flags, mode, out)) return VV_INVALID;
    out[3] = out[4] = out[5] = 0;
    if (!(flags & VV_FLG_SPEED)) return VV_OK;
    /* Geometric Cartesian velocities in an inertial frame can use the
     * fit directly, without introducing a jump from adjacent records. */
    if ((flags & (VV_FLG_TRUEPOS | VV_FLG_XYZ)) == (VV_FLG_TRUEPOS | VV_FLG_XYZ) &&
        (flags & (VV_FLG_ICRF | VV_FLG_J2000))) {
        const double tt = vv_terrestrial(jd);
        double rate[3];
        if (!vv_geometric_rate_j2000(tt, body, flags, rate))
            return frame(tt, jd, rate, flags, mode, out + 3);
    }
    /* Central difference; 0.01 day keeps the Moon's curvature error under
     * 1e-6 of its speed. */
    const double h = body == VV_MOON || body == VV_TRUE_NODE || body == VV_OSCU_APOGEE ? 0.01 : 0.05;
    double before[3], after[3];
    if (position_at(jd - h, body, flags, mode, before) ||
        position_at(jd + h, body, flags, mode, after))
        return VV_INVALID;
    for (int i = 0; i < 3; ++i) {
        double d = after[i] - before[i];
        if (i == 0 && !(flags & VV_FLG_XYZ)) d = vv_signed_angle(d);
        out[3 + i] = d / (2 * h);
    }
    return VV_OK;
}
