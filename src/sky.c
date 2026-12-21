/* Observer-facing quantities built on the ephemeris: true-equinox equatorial
 * and horizontal coordinates, rise/set/transit and twilight for any body or
 * star, planetary stations, phase and visual magnitude, and the mean lunar
 * apogee. */
#include "internal.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static const double radius_km[] = {
    695700, 1737.4, 2439.7, 6051.8, 3389.5, 69911, 58232, 25362, 24622, 1188.3
};

typedef struct {
    int body;            /* -1 for a star */
    double ra, dec, pm_ra, pm_dec;
} target;

/* Geocentric apparent direction in the true equator and equinox of date. */
static int equatorial(double jd, const target *t, double *ra, double *dec, double *distance_au) {
    vv_position_result p;
    int status = t->body >= 0
        ? vv_position(jd, t->body, &p)
        : vv_star_position(jd, t->ra, t->dec, t->pm_ra, t->pm_dec, &p);
    if (status) return status;
    double dpsi, deps;
    const double tt = vv_terrestrial(jd);
    vv_nutation_deg(tt, &dpsi, &deps);
    const double eps = vv_obliquity(tt) + deps * VV_RAD;
    const double l = (p.longitude + dpsi) * VV_RAD, b = p.latitude * VV_RAD;
    const double x = cos(b) * cos(l);
    const double y = cos(b) * sin(l) * cos(eps) - sin(b) * sin(eps);
    const double z = cos(b) * sin(l) * sin(eps) + sin(b) * cos(eps);
    *ra = atan2(y, x);
    *dec = asin(fmax(-1, fmin(1, z)));
    *distance_au = p.distance_au;
    return VV_OK;
}

/* Topocentric hour angle and altitude (radians), with WGS84 parallax for
 * bodies at a known distance. */
static int horizontal(double jd, double lat, double lon, const target *t,
                      double *hour_angle, double *altitude, double *azimuth,
                      double *distance_au) {
    double ra, dec, dist;
    int status = equatorial(jd, t, &ra, &dec, &dist);
    if (status) return status;
    const double phi = lat * VV_RAD;
    const double theta = vv_apparent_sidereal_time(jd, lon);
    double h = theta - ra;
    if (dist > 0) {
        /* Geocentric observer vector in Earth radii (sea level). */
        const double f = 1 / 298.257223563;
        const double u = atan((1 - f) * tan(phi));
        const double rho_sin = (1 - f) * sin(u), rho_cos = cos(u);
        const double sin_pi = 6378.137 / (dist * VV_AU_KM);
        const double x = cos(dec) * cos(h) - rho_cos * sin_pi;
        const double y = cos(dec) * sin(h);
        const double z = sin(dec) - rho_sin * sin_pi;
        h = atan2(y, x);
        dec = atan2(z, hypot(x, y));
    }
    *hour_angle = h;
    *altitude = asin(fmax(-1, fmin(1, sin(phi) * sin(dec) + cos(phi) * cos(dec) * cos(h))));
    if (azimuth)
        *azimuth = atan2(sin(h), cos(h) * sin(phi) - tan(dec) * cos(phi)) + VV_PI;
    if (distance_au) *distance_au = dist;
    return VV_OK;
}

static int valid_site(double jd, double lat, double lon) {
    return isfinite(jd) && isfinite(lat) && isfinite(lon) && fabs(lat) < 90 && fabs(lon) <= 180;
}

VV_EXPORT int vv_equatorial(double jd, int body, double out[3]) {
    if (!out || !isfinite(jd) || body < 0 || body >= VV_BODY_COUNT) return VV_INVALID;
    const target t = {body, 0, 0, 0, 0};
    double ra, dec;
    const int status = equatorial(jd, &t, &ra, &dec, &out[2]);
    if (status) return status;
    out[0] = vv_wrap(ra / VV_RAD);
    out[1] = dec / VV_RAD;
    return VV_OK;
}

/* Standard refraction (Saemundsson) for a geometric altitude in degrees. */
static double refraction(double altitude) {
    if (altitude < -1.9) return 0;
    const double r = 1.02 / tan((altitude + 10.3 / (altitude + 5.11)) * VV_RAD);
    return r / 60;
}

VV_EXPORT int vv_horizontal(double jd, double lat, double lon, int body, int refract,
                            double out[2]) {
    if (!out || !valid_site(jd, lat, lon) || body < 0 || body >= VV_BODY_COUNT)
        return VV_INVALID;
    const target t = {body, 0, 0, 0, 0};
    double h, alt, az;
    const int status = horizontal(jd, lat, lon, &t, &h, &alt, &az, NULL);
    if (status) return status;
    out[0] = vv_wrap(az / VV_RAD);
    out[1] = alt / VV_RAD + (refract ? refraction(alt / VV_RAD) : 0);
    return VV_OK;
}

typedef struct {
    double lat, lon, horizon;
    int flags, event;
    target t;
} rise_query;

/* Signed distance of the chosen limb above the requested horizon (rad),
 * or the hour angle for transits. */
static double rise_measure(double jd, const rise_query *q) {
    double h, alt, dist;
    if (horizontal(jd, q->lat, q->lon, &q->t, &h, &alt, NULL, &dist)) return NAN;
    /* The hour angle rises through zero at upper transit and through 180°
     * at lower transit. */
    if (q->event == VV_UPPER_TRANSIT) return vv_signed_angle(h / VV_RAD) * VV_RAD;
    if (q->event == VV_LOWER_TRANSIT) return vv_signed_angle(h / VV_RAD - 180) * VV_RAD;
    double lift = 0;
    if (!(q->flags & VV_DISC_CENTER) && q->t.body >= 0)
        lift += asin(fmin(1, radius_km[q->t.body] / (dist * VV_AU_KM)));
    if (!(q->flags & VV_NO_REFRACTION)) lift += 34.0 / 60 * VV_RAD;
    return alt + lift - q->horizon * VV_RAD;
}

/* No altitude (or hour angle) changes faster than this, in radians a day:
 * Earth's rotation against the stars (6.30) plus the Moon's motion in
 * declination and right ascension, with margin. A measure m away from
 * zero cannot reach it in less than |m| / RISE_RATE days. */
#define RISE_RATE 7.0

/* The first crossing within 1.2 days of start. The scan keeps the former
 * ten-minute grid near the horizon, but where the body is far from it
 * steps as far as it provably cannot cross (a body 60 degrees down skips
 * three hours); the crossing found is then refined by the Illinois
 * method (regula falsi) to 1e-9 day, instead of bisection to 1e-8. */
static int rise_event(const rise_query *q, double start, double *event) {
    const double limit = 1.2;
    const int intervals = (int)ceil(limit * 144);
    const double grid = limit / intervals;
    const int sign = q->event == VV_SET ? -1 : 1;
    const int transit = q->event == VV_UPPER_TRANSIT || q->event == VV_LOWER_TRANSIT;
    double left = start, low = rise_measure(left, q);
    if (!isfinite(low)) return VV_INVALID;
    /* Grid points stay on start + limit * k / intervals, as before. */
    for (int k = 0; k < intervals;) {
        const double skip = fabs(low) / RISE_RATE;
        int next = k + 1;
        if (skip > grid) next = k + (int)fmin(intervals, floor(skip / grid));
        if (next > intervals) next = intervals;
        const double right = start + limit * next / intervals;
        const double high = rise_measure(right, q);
        if (!isfinite(high)) return VV_INVALID;
        const int crossing = transit ? low < 0 && high >= 0 && high - low < VV_PI
                                     : sign * low < 0 && sign * high >= 0;
        if (crossing) {
            /* Illinois: keep a bracket [a, b] with f(a) < 0 <= f(b) in the
             * crossing's direction. */
            double a = left, b = right, fa = sign * low, fb = sign * high;
            if (transit) { fa = low; fb = high; }
            double c = b;
            int side = 0;
            for (int k = 0; k < 60; ++k) {
                const double next = fb - fa > 0 ? b - fb * (b - a) / (fb - fa) : (a + b) / 2;
                const double previous = c;
                c = next;
                if (fabs(c - previous) < 1e-9 || b - a < 1e-9) break;
                const double fc = rise_measure(c, q);
                if (!isfinite(fc)) return VV_INVALID;
                const double v = transit ? fc : sign * fc;
                if (v < 0) {
                    a = c; fa = v;
                    if (side == -1) fb /= 2;
                    side = -1;
                } else {
                    b = c; fb = v;
                    if (side == 1) fa /= 2;
                    side = 1;
                }
            }
            *event = c;
            return VV_OK;
        }
        left = right;
        low = high;
        k = next;
    }
    return VV_NO_EVENT;
}

VV_EXPORT int vv_rise_transit(double jd, double lat, double lon, int body, int event,
                              double horizon, int flags, double *out) {
    if (!out || !valid_site(jd, lat, lon) || body < 0 || body >= VV_BODY_COUNT ||
        event < VV_RISE || event > VV_LOWER_TRANSIT || !isfinite(horizon))
        return VV_INVALID;
    const rise_query q = {lat, lon, horizon, flags, event, {body, 0, 0, 0, 0}};
    return rise_event(&q, jd, out);
}

VV_EXPORT int vv_star_rise_transit(double jd, double lat, double lon, double ra, double dec,
                                   double pm_ra, double pm_dec, int event, double horizon,
                                   int flags, double *out) {
    if (!out || !valid_site(jd, lat, lon) || event < VV_RISE || event > VV_LOWER_TRANSIT ||
        !isfinite(horizon) || !isfinite(ra) || !isfinite(dec))
        return VV_INVALID;
    const rise_query q = {lat, lon, horizon, flags | VV_DISC_CENTER, event,
                          {-1, ra, dec, pm_ra, pm_dec}};
    return rise_event(&q, jd, out);
}

VV_EXPORT int vv_twilight(double jd, double lat, double lon, int depth, int dusk, double *out) {
    if (depth < 1 || depth > 3) return VV_INVALID;
    return vv_rise_transit(jd, lat, lon, VV_SUN, dusk ? VV_SET : VV_RISE, -6.0 * depth,
                           VV_DISC_CENTER | VV_NO_REFRACTION, out);
}

/* Apparent longitudinal speed in degrees per day (central difference). */
static double speed(double jd, int body) {
    vv_position_result a, b;
    if (vv_position(jd - 0.02, body, &a) || vv_position(jd + 0.02, body, &b)) return NAN;
    return vv_signed_angle(b.longitude - a.longitude) / 0.04;
}

VV_EXPORT int vv_next_station(int body, double start, double end, double *event, int *kind) {
    if (!event || !kind || body < VV_MERCURY || body >= VV_BODY_COUNT ||
        !isfinite(start) || !isfinite(end) || start > end)
        return VV_INVALID;
    const double step = body <= VV_MARS ? 0.5 : 2.0;
    double a = start, left = speed(a, body);
    if (!isfinite(left)) return VV_INVALID;
    while (a < end) {
        const double b = fmin(a + step, end);
        const double right = speed(b, body);
        if (!isfinite(right)) return VV_INVALID;
        if (signbit(left) != signbit(right)) {
            double lo = a, hi = b;
            for (int k = 0; k < 60 && hi - lo > 1e-7; ++k) {
                const double mid = (lo + hi) / 2;
                const double v = speed(mid, body);
                if (!isfinite(v)) return VV_INVALID;
                if (signbit(v) == signbit(left)) lo = mid;
                else hi = mid;
            }
            *event = (lo + hi) / 2;
            *kind = left > 0 ? VV_STATION_RETROGRADE : VV_STATION_DIRECT;
            return VV_OK;
        }
        a = b;
        left = right;
    }
    return VV_NO_EVENT;
}

static void vector(const vv_position_result *p, double v[3]) {
    const double l = p->longitude * VV_RAD, b = p->latitude * VV_RAD;
    v[0] = p->distance_au * cos(b) * cos(l);
    v[1] = p->distance_au * cos(b) * sin(l);
    v[2] = p->distance_au * sin(b);
}

/* Visual magnitudes: planets after Mallama and Hilton (2018), Saturn's
 * ring tilt from Meeus 45; the Sun, Moon and Pluto as Astronomy Engine. */
static double magnitude(int body, double phase_deg, double r, double delta,
                        const vv_position_result *geo, const vv_position_result *helio,
                        double tt) {
    if (body == VV_SUN) return -26.832 + 5 * log10(delta);
    if (body == VV_MOON) {
        const double p = phase_deg * VV_RAD;
        const double moon_mean = 385000.6 / VV_AU_KM;
        return -12.717 + 1.49 * fabs(p) + 0.0431 * pow(p, 4) +
               5 * log10(delta / moon_mean * r);
    }
    /* Mallama and Hilton (2018), the Astronomical Almanac's model, which
     * Swiss Ephemeris also uses. */
    const double a = phase_deg, d = 5 * log10(r * delta);
    switch (body) {
    case VV_MERCURY:
        return -0.613 + a * (6.3280e-02 + a * (-1.6336e-03 + a * (3.3644e-05 + a * (-3.4265e-07 +
               a * (1.6893e-09 - 3.0334e-12 * a))))) + d;
    case VV_VENUS:
        if (a <= 163.7)
            return -4.384 + a * (-1.044e-03 + a * (3.687e-04 + a * (-2.814e-06 + 8.938e-09 * a))) + d;
        return 236.05828 + a * (-2.81914 + 8.39034e-03 * a) + d;
    case VV_MARS:
        if (a <= 50) return -1.601 + a * (2.267e-02 - 1.302e-04 * a) + d;
        return -0.367 + a * (-0.02573 + 3.445e-04 * a) + d;
    case VV_JUPITER:
        if (a <= 12) return -9.395 + a * (-3.7e-04 + 6.16e-04 * a) + d;
        {
            const double x = a / 180;
            return -9.428 - 2.5 * log10(1 - 1.507 * x - 0.363 * x * x - 0.062 * x * x * x +
                                        2.809 * pow(x, 4) - 1.876 * pow(x, 5)) + d;
        }
    default: break;
    }
    const double x = phase_deg / 100;
    double c0, c1 = 0, c2 = 0, c3 = 0;
    switch (body) {
    case VV_URANUS:
        /* Mallama and Hilton (2018) with the sub-latitude term taken at a
         * constant, as Swiss Ephemeris does (V(1,0) -7.16). */
        return -7.160 + phase_deg * (6.587e-3 + 1.045e-4 * phase_deg) + 5 * log10(r * delta);
    case VV_NEPTUNE: {  /* Mallama and Hilton (2018): brightened 1980-2000 */
        const double year = 2000 + (tt - VV_J2000) / 365.25;
        const double v0 = year < 1980 ? -6.89 : year < 2000 ? -6.89 - 0.0055 * (year - 1980) : -7.00;
        /* The phase curve is for angles beyond Earth's reach (Mallama and
         * Hilton fit it to spacecraft views; from Earth, under 2 degrees). */
        const double curve = phase_deg > 2.0 ? phase_deg * (7.944e-3 + 9.617e-5 * phase_deg) : 0;
        return v0 + curve + 5 * log10(r * delta);
    }
    case VV_PLUTO: c0 = -1.00; c1 = 4.00; break;
    case VV_SATURN: {
        const double t = (tt - VV_J2000) / 36525;
        const double incl = VV_RAD * (28.075216 - 0.012998 * t + 0.000004 * t * t);
        const double node = VV_RAD * (169.508470 + 1.394681 * t + 0.000412 * t * t);
        double sum = 0;  /* sines of the ring tilt to Earth and to the Sun */
        for (int k = 0; k < 2; ++k) {
            const vv_position_result *from = k ? helio : geo;
            const double l = from->longitude * VV_RAD, b = from->latitude * VV_RAD;
            sum += fmax(-1, fmin(1, sin(incl) * cos(b) * sin(l - node) - cos(incl) * sin(b)));
        }
        /* Mallama and Hilton (2018), globe and rings, with the ring tilt
         * as the mean of the tilts to Earth and to the Sun: near zero when
         * the two see opposite faces (the dark side), as Swiss Ephemeris
         * has it. */
        const double s = fabs(sum) / 2;
        return -8.914 - 1.825 * s + 0.026 * phase_deg - 0.378 * s * exp(-2.25 * phase_deg) +
               5 * log10(r * delta);
    }
    default: return NAN;
    }
    return c0 + x * (c1 + x * (c2 + x * c3)) + 5 * log10(r * delta);
}

VV_EXPORT int vv_phenomena(double jd, int body, double out[5]) {
    if (!out || !isfinite(jd) || body < 0 || body >= VV_BODY_COUNT) return VV_INVALID;
    vv_position_result sun, p;
    if (vv_position(jd, VV_SUN, &sun) || vv_position(jd, body, &p)) return VV_INVALID;
    double s[3], g[3];
    vector(&sun, s);
    vector(&p, g);
    const double delta = p.distance_au;
    double phase = 0, r = sun.distance_au, elongation = 0;
    if (body != VV_SUN) {
        const double h[3] = {g[0] - s[0], g[1] - s[1], g[2] - s[2]};
        r = sqrt(h[0] * h[0] + h[1] * h[1] + h[2] * h[2]);
        /* Angle at the body between the directions to the Sun (-h) and Earth (-g). */
        const double cos_phase = (h[0] * g[0] + h[1] * g[1] + h[2] * g[2]) / (r * delta);
        phase = acos(fmax(-1, fmin(1, cos_phase))) / VV_RAD;
        const double cos_el = (s[0] * g[0] + s[1] * g[1] + s[2] * g[2]) / (sun.distance_au * delta);
        elongation = acos(fmax(-1, fmin(1, cos_el))) / VV_RAD;
    }
    out[0] = phase;
    out[1] = (1 + cos(phase * VV_RAD)) / 2;
    out[2] = elongation;
    out[3] = 2 * asin(fmin(1, radius_km[body] / (delta * VV_AU_KM))) / VV_RAD * 3600;
    vv_position_result helio = p;
    if (body != VV_SUN) {
        const double h[3] = {g[0] - s[0], g[1] - s[1], g[2] - s[2]};
        helio.longitude = vv_wrap(atan2(h[1], h[0]) / VV_RAD);
        helio.latitude = asin(fmax(-1, fmin(1, h[2] / r))) / VV_RAD;
        helio.distance_au = r;
    }
    out[4] = magnitude(body, phase, r, delta, &p, &helio, vv_terrestrial(jd));
    return VV_OK;
}

static void observer_offset(double jd, double lat, double lon, double height,
                            double offset[3], double up[3]) {
    /* Observer in the mean ecliptic of date, from the true sidereal time
     * brought back to the mean equinox. */
    const double tt = vv_terrestrial(jd);
    double dpsi, deps;
    vv_nutation_deg(tt, &dpsi, &deps);
    const double eps = vv_obliquity(tt);
    const double theta = vv_apparent_sidereal_time(jd, lon) - dpsi * VV_RAD * cos(eps);
    const double f = 1 / 298.257223563, phi = lat * VV_RAD;
    const double u = atan((1 - f) * tan(phi));
    const double re = 6378.137 / VV_AU_KM;
    const double c = cos(eps), s = sin(eps);
    const double ux = cos(phi) * cos(theta), uy = cos(phi) * sin(theta), uz = sin(phi);
    const double ox = re * cos(u) * cos(theta);
    const double oy = re * cos(u) * sin(theta);
    const double oz = re * (1 - f) * sin(u);
    const double altitude = height / (1000 * VV_AU_KM);
    up[0] = ux;
    up[1] = uy * c + uz * s;
    up[2] = -uy * s + uz * c;
    offset[0] = ox + altitude * up[0];
    offset[1] = oy * c + oz * s + altitude * up[1];
    offset[2] = -oy * s + oz * c + altitude * up[2];
}

VV_EXPORT int vv_topocentric_position(double jd, double lat, double lon, int body,
                                      vv_position_result *out) {
    if (!out || !valid_site(jd, lat, lon) || body < 0 || body >= VV_BODY_COUNT)
        return VV_INVALID;
    vv_position_result p;
    if (vv_position(jd, body, &p)) return VV_INVALID;
    double g[3], offset[3], up[3];
    vector(&p, g);
    observer_offset(jd, lat, lon, 0, offset, up);
    const double x = g[0] - offset[0], y = g[1] - offset[1], z = g[2] - offset[2];
    const double d = sqrt(x * x + y * y + z * z);
    *out = (vv_position_result){vv_wrap(atan2(y, x) / VV_RAD), asin(z / d) / VV_RAD, d};
    return VV_OK;
}

VV_EXPORT int vv_lunar_apogee(double jd, double *mean_apogee) {
    if (!mean_apogee || !isfinite(jd)) return VV_INVALID;
    const double t = (vv_terrestrial(jd) - VV_J2000) / 36525;
    /* Mean lunar perigee (Chapront ELP 2000-82B via Meeus 47.7) plus 180°. */
    const double apogee = 83.3532465 + t * (4069.0137287 + t * (-0.0103200 +
                          t * (-1.0 / 80053 + t / 18999000))) + 180;
    /* The apogee lies in the Moon's mean orbit; project it onto the ecliptic
     * through the mean ascending node (inclination 5.145 396°). */
    const double node = 125.0445479 + t * (-1934.1362891 + t *
                        (0.0020754 + t * (1.0 / 467441 - t / 60616000)));
    const double inclination = 5.1453964 * VV_RAD, u = (apogee - node) * VV_RAD;
    *mean_apogee = vv_wrap(node + atan2(cos(inclination) * sin(u), cos(u)) / VV_RAD);
    return VV_OK;
}

/* Osculating lunar apogee ("true" Lilith): the far end of the Keplerian
 * orbit fitted to the Moon's geocentric position and velocity. */
VV_EXPORT int vv_osculating_apogee(double jd, vv_position_result *out) {
    if (!out || !isfinite(jd)) return VV_INVALID;
    /* Velocity from a five-point central difference: the error of the
     * derivative falls as h^4, so a wider step can be used, which keeps the
     * interpolation noise of the lunar coefficients small. */
    const double h = 0.1;
    const double offsets[5] = {-2 * h, -h, 0, h, 2 * h};
    double pos[5][3];
    for (int k = 0; k < 5; ++k) {
        const double when = jd + offsets[k];
        vv_position_result m, sun;
        if (vv_position(when, VV_MOON, &m) || vv_position(when, VV_SUN, &sun))
            return VV_INVALID;
        double *x = pos[k];
        vector(&m, x);
        /* The distance channel is the light-time (apparent) distance, which
         * differs from the geometric one by d (u . v_earth / c), about ±34 km.
         * That error would turn the fitted apogee by several arcminutes, so the
         * orbit is fitted to geometric distances. */
        const double t = (vv_terrestrial(when) - VV_J2000) / 36525;
        const double kappa = 20.49552 / 3600 * VV_RAD;
        const double ecc = 0.016708634 - t * (0.000042037 + 0.0000001267 * t);
        const double peri = VV_RAD * (102.93735 + t * (1.71946 + 0.00046 * t));
        const double sl = sun.longitude * VV_RAD;
        const double w[2] = {kappa * (sin(sl) - ecc * sin(peri)),
                             kappa * (-cos(sl) + ecc * cos(peri))};
        const double n = sqrt(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
        const double scale = 1 + (x[0] * w[0] + x[1] * w[1]) / n;
        for (int i = 0; i < 3; ++i) x[i] *= scale;
        /* The channels are referred to the mean ecliptic and equinox of each
         * date, a frame that turns by the general precession (about 50" a
         * year). Osculating elements need an inertial frame, so bring every
         * sample back to the frame of jd; otherwise the frame's rotation is
         * read as velocity and turns the apogee by some 15". */
        const double rate = (5028.796195 + 2 * 1.1054348 * t) / 3600 / 36525 * VV_RAD;
        const double turn = -rate * offsets[k];
        const double c = cos(turn), s = sin(turn), x0 = x[0];
        x[0] = c * x0 - s * x[1];
        x[1] = s * x0 + c * x[1];
    }
    double rb[3], v[3];
    for (int i = 0; i < 3; ++i) {
        rb[i] = pos[2][i];
        v[i] = (pos[0][i] - 8 * pos[1][i] + 8 * pos[3][i] - pos[4][i]) / (12 * h);
    }
    /* G (M_earth + M_moon) in AU^3 per day^2. */
    const double mu = 403503.2355 * 86400.0 * 86400.0 / (VV_AU_KM * VV_AU_KM * VV_AU_KM);
    const double r = sqrt(rb[0] * rb[0] + rb[1] * rb[1] + rb[2] * rb[2]);
    const double v2 = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
    const double rv = rb[0] * v[0] + rb[1] * v[1] + rb[2] * v[2];
    double e[3];
    for (int i = 0; i < 3; ++i) e[i] = ((v2 - mu / r) * rb[i] - rv * v[i]) / mu;
    const double ecc = sqrt(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]);
    const double energy = v2 / 2 - mu / r;
    if (!(ecc > 0) || !(energy < 0)) return VV_INVALID;
    const double axis = -mu / (2 * energy);
    *out = (vv_position_result){
        vv_wrap(atan2(-e[1], -e[0]) / VV_RAD),
        asin(-e[2] / ecc) / VV_RAD,
        axis * (1 + ecc),
    };
    return VV_OK;
}

/* Geocentric angular separation (degrees) of the Moon and a target. */
static double moon_separation(double jd, const target *t, double *limit) {
    vv_position_result m, p;
    if (vv_position(jd, VV_MOON, &m)) return NAN;
    int status = t->body >= 0
        ? vv_position(jd, t->body, &p)
        : vv_star_position(jd, t->ra, t->dec, t->pm_ra, t->pm_dec, &p);
    if (status) return NAN;
    double a[3], b[3];
    const double l1 = m.longitude * VV_RAD, b1 = m.latitude * VV_RAD;
    const double l2 = p.longitude * VV_RAD, b2 = p.latitude * VV_RAD;
    a[0] = cos(b1) * cos(l1); a[1] = cos(b1) * sin(l1); a[2] = sin(b1);
    b[0] = cos(b2) * cos(l2); b[1] = cos(b2) * sin(l2); b[2] = sin(b2);
    const double cross = sqrt(pow(a[1] * b[2] - a[2] * b[1], 2) +
                              pow(a[2] * b[0] - a[0] * b[2], 2) +
                              pow(a[0] * b[1] - a[1] * b[0], 2));
    const double dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    if (limit) {
        const double moon_km = m.distance_au * VV_AU_KM;
        /* Visible from some place on Earth: within the Moon's semidiameter
         * plus its horizontal parallax and the target's semidiameter. */
        *limit = (asin(1737.4 / moon_km) + asin(6378.137 / moon_km)) / VV_RAD;
        if (t->body >= 0)
            *limit += asin(fmin(1, radius_km[t->body] / (p.distance_au * VV_AU_KM))) / VV_RAD;
    }
    return atan2(cross, dot) / VV_RAD;
}

static int next_occultation(const target *t, double start, double end, double out[2]) {
    const double step = 0.25;
    for (double jd = start; jd < end; jd += step) {
        const double s = moon_separation(jd, t, NULL);
        if (!isfinite(s)) return VV_INVALID;
        if (s > 4.5) {
            /* The Moon moves about 13° a day; skip ahead safely. */
            const double skip = (s - 4.5) / 15.5;
            if (skip > step) jd += skip - step;
            continue;
        }
        /* Golden-section search for the closest approach within a day. */
        double a = jd - 0.6, b = jd + 0.6;
        const double g = 0.381966011250105;
        double c = a + g * (b - a), d = b - g * (b - a);
        double fc = moon_separation(c, t, NULL), fd = moon_separation(d, t, NULL);
        for (int i = 0; i < 80 && b - a > 1e-7; ++i) {
            if (fc < fd) { b = d; d = c; fd = fc; c = a + g * (b - a); fc = moon_separation(c, t, NULL); }
            else { a = c; c = d; fc = fd; d = b - g * (b - a); fd = moon_separation(d, t, NULL); }
        }
        const double peak = (a + b) / 2;
        double limit;
        const double closest = moon_separation(peak, t, &limit);
        if (!isfinite(closest)) return VV_INVALID;
        if (peak >= start && peak < end && closest < limit) {
            out[0] = peak;
            out[1] = closest;
            return VV_OK;
        }
        jd = fmax(jd, peak + 1.0) - step;
    }
    return VV_NO_EVENT;
}

VV_EXPORT int vv_next_occultation(int body, double start, double end, double out[2]) {
    if (!out || body < VV_SUN || body >= VV_BODY_COUNT || body == VV_MOON ||
        !isfinite(start) || !isfinite(end) || start > end)
        return VV_INVALID;
    const target t = {body, 0, 0, 0, 0};
    return next_occultation(&t, start, end, out);
}

VV_EXPORT int vv_next_star_occultation(double ra, double dec, double pm_ra, double pm_dec,
                                       double start, double end, double out[2]) {
    if (!out || !isfinite(ra) || !isfinite(dec) || !isfinite(start) || !isfinite(end) ||
        start > end)
        return VV_INVALID;
    const target t = {-1, ra, dec, pm_ra, pm_dec};
    return next_occultation(&t, start, end, out);
}

typedef struct {
    target object;
    double lat, lon, height, horizon;
} local_occultation;

typedef struct {
    double separation, outer, inner, altitude;
} local_circumstances;

static int local_geometry(const local_occultation *query, double jd, local_circumstances *g) {
    vv_position_result moon, object;
    const target *t = &query->object;
    if (vv_position(jd, VV_MOON, &moon)) return VV_INVALID;
    if (t->body >= 0 ? vv_position(jd, t->body, &object) :
        vv_star_position(jd, t->ra, t->dec, t->pm_ra, t->pm_dec, &object))
        return VV_INVALID;

    double a[3], b[3], offset[3], up[3];
    vector(&moon, a);
    /* A star has a direction only, so use unit distance and skip parallax. */
    if (t->body < 0) object.distance_au = 1;
    vector(&object, b);
    observer_offset(jd, query->lat, query->lon, query->height, offset, up);
    for (int i = 0; i < 3; ++i) {
        a[i] -= offset[i];
        if (t->body >= 0) b[i] -= offset[i];
    }
    const double da = hypot(hypot(a[0], a[1]), a[2]), db = hypot(hypot(b[0], b[1]), b[2]);
    const double moon_ratio = radius_km[VV_MOON] / (da * VV_AU_KM);
    const double body_ratio = t->body >= 0 ? radius_km[t->body] / (db * VV_AU_KM) : 0;
    if (!(moon_ratio < 1) || !(body_ratio < 1)) return VV_INVALID;
    const double cross = hypot(hypot(a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2]),
                               a[0] * b[1] - a[1] * b[0]);
    const double dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    const double lunar = asin(moon_ratio), target_radius = asin(body_ratio);
    g->separation = atan2(cross, dot);
    g->outer = g->separation - lunar - target_radius;
    g->inner = g->separation - fabs(lunar - target_radius);
    const double sine = (b[0] * up[0] + b[1] * up[1] + b[2] * up[2]) / db;
    g->altitude = asin(fmax(-1, fmin(1, sine))) / VV_RAD;
    return VV_OK;
}

static double local_gap(const local_occultation *q, double jd, int inner) {
    local_circumstances g;
    if (local_geometry(q, jd, &g)) return NAN;
    return inner ? g.inner : g.outer;
}

static double local_maximum(const local_occultation *q, double a, double b) {
    /* Bracketed local minimum in signed limb clearance. */
    while (b - a > 1e-7) {
        const double x = a + (b - a) / 3, y = b - (b - a) / 3;
        const double left = local_gap(q, x, 0), right = local_gap(q, y, 0);
        if (!isfinite(left) || !isfinite(right)) return NAN;
        if (left < right) b = y;
        else a = x;
    }
    return (a + b) / 2;
}

static int local_contact(const local_occultation *q, double peak, int direction, int inner,
                         double *contact) {
    double within = peak;
    for (int i = 1; i <= 72; ++i) {
        double outside = peak + direction * i / 72.0;
        double value = local_gap(q, outside, inner);
        if (!isfinite(value)) return VV_INVALID;
        if (value >= 0) {
            while (fabs(outside - within) > 1e-7) {
                const double middle = (outside + within) / 2;
                value = local_gap(q, middle, inner);
                if (!isfinite(value)) return VV_INVALID;
                if (value < 0) within = middle;
                else outside = middle;
            }
            *contact = (within + outside) / 2;
            return VV_OK;
        }
        within = outside;
    }
    return VV_INVALID;
}

static int local_result(const local_occultation *q, double peak, const local_circumstances *g,
                        double out[10]) {
    double result[10] = {NAN, NAN, peak, NAN, NAN, g->separation / VV_RAD, NAN, g->altitude, NAN, 0};
    if (local_contact(q, peak, -1, 0, &result[0]) ||
        local_contact(q, peak, 1, 0, &result[4])) return VV_INVALID;
    if (q->object.body >= 0 && g->inner < 0 &&
        (local_contact(q, peak, -1, 1, &result[1]) ||
         local_contact(q, peak, 1, 1, &result[3]))) return VV_INVALID;
    local_circumstances first, last;
    if (local_geometry(q, result[0], &first) || local_geometry(q, result[4], &last))
        return VV_INVALID;
    result[6] = first.altitude;
    result[8] = last.altitude;
    result[9] = (first.altitude >= q->horizon) + 2 * (g->altitude >= q->horizon)
                + 4 * (last.altitude >= q->horizon);
    memcpy(out, result, sizeof result);
    return VV_OK;
}

static int next_local_occultation(const local_occultation *q, double start, double end,
                                  double out[10]) {
    const double step = 1.0 / 72;
    if (!out || !valid_site(start, q->lat, q->lon) || !isfinite(end) || end < start ||
        !isfinite(q->height) || !isfinite(q->horizon) || fabs(q->horizon) > 90) return VV_INVALID;
    double a = start - step, b = start;
    double fa = local_gap(q, a, 0), fb = local_gap(q, b, 0);
    if (!isfinite(fb) || !isfinite(local_gap(q, end, 0))) return VV_INVALID;
    if (!isfinite(fa)) {
        a = start;
        fa = fb;
    }
    /* Try a sample past the requested endpoint so a maximum at the
     * boundary can be bracketed. Stay inside the loaded data if needed. */
    double limit = end + step;
    if (!isfinite(local_gap(q, limit, 0))) limit = end;
    while (b < limit) {
        /* Far outside the lunar disc the Moon cannot cross the target in
         * six hours. Use fine samples wherever a grazing minimum is possible. */
        const double span = fb > 8 * VV_RAD ? 0.25 : step;
        const double c = fmin(b + span, limit);
        if (c <= b) return VV_INVALID;
        const double fc = local_gap(q, c, 0);
        if (!isfinite(fc)) return VV_INVALID;
        if (fb <= fa && fb < fc && fb < VV_RAD) {
            const double peak = local_maximum(q, a, c);
            if (!isfinite(peak)) return VV_INVALID;
            if (peak >= start && peak <= end) {
                local_circumstances g;
                if (local_geometry(q, peak, &g)) return VV_INVALID;
                if (g.outer <= 0) return local_result(q, peak, &g, out);
            }
        }
        a = b;
        fa = fb;
        b = c;
        fb = fc;
    }
    return VV_NO_EVENT;
}

VV_EXPORT int vv_next_local_occultation_at_horizon(int body, double lat, double lon, double height,
                                                  double horizon, double start, double end,
                                                  double out[10]) {
    if (body < VV_SUN || body >= VV_BODY_COUNT || body == VV_MOON) return VV_INVALID;
    const local_occultation query = {{body, 0, 0, 0, 0}, lat, lon, height, horizon};
    return next_local_occultation(&query, start, end, out);
}

VV_EXPORT int vv_next_local_occultation(int body, double lat, double lon, double height,
                                       double start, double end, double out[10]) {
    return vv_next_local_occultation_at_horizon(body, lat, lon, height, 0, start, end, out);
}

VV_EXPORT int vv_next_local_star_occultation_at_horizon(double ra, double dec, double pm_ra,
                                                       double pm_dec, double lat, double lon,
                                                       double height, double horizon,
                                                       double start, double end, double out[10]) {
    if (!isfinite(ra) || !isfinite(dec) || fabs(dec) > 90 ||
        !isfinite(pm_ra) || !isfinite(pm_dec)) return VV_INVALID;
    const local_occultation query = {{-1, ra, dec, pm_ra, pm_dec}, lat, lon, height, horizon};
    return next_local_occultation(&query, start, end, out);
}

VV_EXPORT int vv_next_local_star_occultation(double ra, double dec, double pm_ra, double pm_dec,
                                            double lat, double lon, double height,
                                            double start, double end, double out[10]) {
    return vv_next_local_star_occultation_at_horizon(ra, dec, pm_ra, pm_dec, lat, lon,
                                                    height, 0, start, end, out);
}

/* Naked-eye limiting magnitude (Schaefer 1993, Vistas in Astronomy 36,
 * 311; his 1998 V-band program): extinction from Rayleigh, aerosol, ozone
 * and water vapour; sky brightness from the night sky, twilight or
 * daylight and moonlight; Hecht's threshold. Five constants (overall
 * offset, twilight and daylight scale, night-sky level and moonlight
 * scale) are fitted to Swiss Ephemeris's swe_vis_limit_mag for a 36-year-
 * old observer with normal sight (2,500 cases: median 0.03 mag with the
 * Sun 0-12° down, where heliacal events happen). Angles in degrees. */
typedef struct {
    double height, temperature, humidity;
} atmosphere;

static double airmass_gas(double z) {
    const double c = cos(fmin(z, 89.9) * VV_RAD);
    return 1 / (c + 0.0286 * exp(-10.5 * c));
}

static double limiting_magnitude(const atmosphere *a, double lat, double month, double year,
                                 double obj_alt, double sun_alt, double moon_alt,
                                 double sun_dist, double moon_dist, double moon_phase) {
    static const double offset = -0.19565, twilight = 32.42335, night = -0.87916,
                        moonlight = 43.96964, daylight = 43.15893;
    static const double mo = -11.05, ms = -26.74;
    const double ra = (month - 3) * 30 * VV_RAD, sl = lat >= 0 ? 1 : -1, rh = a->humidity;
    const double kr = 0.1066 * exp(-a->height / 8200);
    const double ka = 0.1 * exp(-a->height / 1500) * pow(1 - 0.32 / log(rh / 100), 1.33) *
                      (1 + 0.33 * sl * sin(ra));
    const double ko = 0.031 * (3 + 0.4 * (lat * VV_RAD * cos(ra) - cos(3 * lat * VV_RAD))) / 3;
    const double kw = 0.031 * 0.94 * (rh / 100) * exp(a->temperature / 15) * exp(-a->height / 8200);
    const double k = kr + ka + ko + kw;
    const double z = 90 - obj_alt, cz = cos(fmin(z, 89.9) * VV_RAD);
    const double xg = airmass_gas(z), xa = 1 / (cz + 0.0123 * exp(-24.5 * cz));
    const double sz = sin(fmin(z, 89.9) * VV_RAD) / (1 + 20 / 6378.0);
    const double xo = 1 / sqrt(1 - sz * sz);
    const double dm = kr * xg + ka * xa + ko * xo + kw * xg;
    const double through = 1 - pow(10, -0.4 * k * xg);
    double b = 1e-13 * pow(10, night) * (1 + 0.3 * cos(6.283 * (year - 1992) / 11)) *
               (0.4 + 0.6 / sqrt(1 - 0.96 * sin(z * VV_RAD) * sin(z * VV_RAD))) *
               pow(10, -0.4 * k * xg);
    const double rs = fmax(sun_dist, 1);
    const double bt = pow(10, -0.4 * (ms - mo + twilight - sun_alt - z / (360 * k))) *
                      (100 / rs) * through;
    const double c4 = pow(10, -0.4 * k * airmass_gas(90 - sun_alt));
    const double fs = 6.2e7 / (rs * rs) + pow(10, 6.15 - rs / 40) +
                      pow(10, 5.36) * (1.06 + cos(rs * VV_RAD) * cos(rs * VV_RAD));
    const double bd = pow(10, -0.4 * (ms - mo + daylight)) * through *
                      (fs * c4 + 440000 * (1 - c4));
    b += fmin(bd, bt);
    if (moon_alt > 0) {
        const double rm = fmax(moon_dist, 1), ph = moon_phase;
        const double mm = -12.73 + 0.026 * ph + 4e-9 * ph * ph * ph * ph;
        const double c3 = pow(10, -0.4 * k * airmass_gas(90 - moon_alt));
        const double fm = 6.2e7 / (rm * rm) + pow(10, 6.15 - rm / 40) +
                          pow(10, 5.36) * (1.06 + cos(rm * VV_RAD) * cos(rm * VV_RAD));
        b += pow(10, -0.4 * (mm - mo + moonlight)) * through * (fm * c3 + 440000 * (1 - c3));
    }
    b /= 1.11e-15;      /* nanolamberts */
    const double c1 = b < 1500 ? pow(10, -9.8) : pow(10, -8.35);
    const double c2 = b < 1500 ? pow(10, -1.9) : pow(10, -5.9);
    const double th = c1 * (1 + sqrt(c2 * b)) * (1 + sqrt(c2 * b));
    return -16.57 - 2.5 * log10(th) - dm + offset;
}

static double separation(double az1, double alt1, double az2, double alt2) {
    const double c = sin(alt1 * VV_RAD) * sin(alt2 * VV_RAD) +
                     cos(alt1 * VV_RAD) * cos(alt2 * VV_RAD) * cos((az1 - az2) * VV_RAD);
    return acos(fmax(-1, fmin(1, c))) / VV_RAD;
}

/* Limiting magnitude minus the object's magnitude at jd (positive: seen);
 * the object's apparent altitude in *altitude. */
static int visibility_margin(double jd, double lat, double lon, const atmosphere *a,
                             const target *t, double magnitude, double *margin,
                             double *altitude) {
    double ha, alt, az, sun[2], moon[2];
    if (horizontal(jd, lat, lon, t, &ha, &alt, &az, NULL)) return VV_INVALID;
    alt = alt / VV_RAD + refraction(alt / VV_RAD);
    az = vv_wrap(az / VV_RAD);
    *altitude = alt;
    if (alt <= 0) { *margin = -99; return VV_OK; }
    if (vv_horizontal(jd, lat, lon, VV_SUN, 1, sun) || vv_horizontal(jd, lat, lon, VV_MOON, 1, moon))
        return VV_INVALID;
    vv_position_result sp, mp;
    if (vv_position(jd, VV_SUN, &sp) || vv_position(jd, VV_MOON, &mp)) return VV_INVALID;
    const double phase = 180 - fabs(remainder(mp.longitude - sp.longitude, 360.0));
    int year, month, day;
    double hour;
    vv_revjul(jd, VV_GREGORIAN_CALENDAR, &year, &month, &day, &hour);
    *margin = limiting_magnitude(a, lat, month, year + (month - 0.5) / 12, alt, sun[1], moon[1],
                                 separation(az, alt, sun[0], sun[1]),
                                 separation(az, alt, moon[0], moon[1]), phase) - magnitude;
    return VV_OK;
}

/* Whether the object is seen in the morning (or evening) twilight of the
 * day after jd: the best margin over the hours around sunrise (sunset),
 * and the first moment it is positive. */
static int seen_in_twilight(double day, double lat, double lon, const atmosphere *a,
                            const target *t, double magnitude, int evening, int *visible,
                            double *when) {
    double sun_event;
    const int status = vv_rise_transit(day, lat, lon, VV_SUN, evening ? VV_SET : VV_RISE, 0.0, 0,
                                       &sun_event);
    *visible = 0;
    if (status == VV_NO_EVENT) return VV_OK;
    if (status) return status;
    const double from = evening ? sun_event - 0.01 : sun_event - 0.15;
    const double to = evening ? sun_event + 0.15 : sun_event + 0.01;
    double mag = magnitude;
    if (t->body >= 0) {
        double light[5];
        if (vv_phenomena(sun_event, t->body, light)) return VV_INVALID;
        mag = light[4];
    }
    for (double x = from; x <= to; x += 0.003) {
        double margin, alt;
        if (visibility_margin(x, lat, lon, a, t, mag, &margin, &alt)) return VV_INVALID;
        if (margin > 0) {
            *visible = 1;
            *when = x;
            return VV_OK;
        }
    }
    return VV_OK;
}

/* First morning seen after a run of mornings unseen (rising), or the last
 * evening seen before the first evening unseen (setting). */
static int heliacal_search(const target *t, double magnitude, double lat, double lon,
                           const atmosphere *a, double start, double end, int setting,
                           double *event) {
    int before, now;
    double when = 0, previous = 0;
    if (seen_in_twilight(start, lat, lon, a, t, magnitude, setting, &before, &previous))
        return VV_INVALID;
    for (double day = start + 1; day < end; day += 1) {
        if (seen_in_twilight(day, lat, lon, a, t, magnitude, setting, &now, &when))
            return VV_INVALID;
        if (!setting && now && !before) { *event = when; return VV_OK; }
        if (setting && !now && before) { *event = previous; return VV_OK; }
        before = now;
        previous = when;
    }
    return VV_NO_EVENT;
}

/* Geocentric elongation in longitude of a planet from the Sun, in
 * (-180, 180], and whether the planet is nearer than the Sun. */
static int elongation_at(int body, double jd, double *d, int *nearer) {
    vv_position_result p, sun;
    if (vv_position(jd, body, &p) || vv_position(jd, VV_SUN, &sun)) return VV_INVALID;
    *d = remainder(p.longitude - sun.longitude, 360.0);
    *nearer = p.distance_au < sun.distance_au;
    return VV_OK;
}

/* The conjunction with the Sun nearest after (dir 1) or before (dir -1)
 * jd: for Mercury and Venus the inferior one, for the others the only
 * one. Searched day by day over at most 1,200 days, then bisected. */
static int conjunction(int body, double jd, int dir, double *out) {
    const int inner = body == VV_MERCURY || body == VV_VENUS;
    double a = jd, da;
    int na;
    if (elongation_at(body, a, &da, &na)) return VV_INVALID;
    for (int i = 0; i < 1200; ++i) {
        const double b = a + dir;
        double db;
        int nb;
        if (elongation_at(body, b, &db, &nb)) return VV_INVALID;
        if (fabs(da) < 90 && fabs(db) < 90 && (da <= 0) != (db <= 0) && (!inner || nb)) {
            double lo = fmin(a, b), hi = fmax(a, b), dlo = dir > 0 ? da : db;
            for (int k = 0; k < 40; ++k) {
                const double mid = (lo + hi) / 2;
                double dm;
                int nm;
                if (elongation_at(body, mid, &dm, &nm)) return VV_INVALID;
                if ((dm <= 0) == (dlo <= 0)) { lo = mid; dlo = dm; } else hi = mid;
            }
            *out = (lo + hi) / 2;
            return VV_OK;
        }
        a = b;
        da = db;
    }
    return VV_NO_EVENT;
}

/* Heliacal rising and setting of a planet, tied to its conjunction with
 * the Sun (the inferior one for Mercury and Venus): the first morning seen
 * after the conjunction, or the last evening seen before it. Tying the
 * search to the conjunction keeps a gap in visibility that has nothing to
 * do with the Sun's glare (light summer nights at high latitudes, a
 * planet too low in the sky for a few weeks) from being read as a
 * heliacal event, as Swiss Ephemeris does. */
static int planet_heliacal(const target *t, double lat, double lon, const atmosphere *a,
                           double start, double end, int setting, double *event) {
    double c;
    if (conjunction(t->body, start, setting ? 1 : -1, &c)) return VV_NO_EVENT;
    for (int cycle = 0; cycle < 8 && c - (setting ? 1200 : 0) < end; ++cycle) {
        double next = c; /* Used only when the next conjunction is found. */
        const int more = conjunction(t->body, c + 1, 1, &next);
        double previous = c - 1200;
        if (setting) {
            double before;
            if (!conjunction(t->body, c - 1, -1, &before)) previous = before;
        }
        int found = 0;
        double when = 0;
        if (!setting) {
            /* Search up to the next conjunction when it is known. */
            const double stop = more ? end : fmin(fmin(end, c + 1200), next);
            for (double day = floor(c - 0.5) + 0.5; day < stop; day += 1) {
                int visible;
                double w;
                if (seen_in_twilight(day, lat, lon, a, t, 0, 0, &visible, &w)) return VV_INVALID;
                if (visible) { found = 1; when = w; break; }
            }
            if (found && when >= start && when <= end) { *event = when; return VV_OK; }
        } else {
            for (double day = floor(c - 0.5) - 0.5; day > previous; day -= 1) {
                int visible;
                double w;
                if (seen_in_twilight(day, lat, lon, a, t, 0, 1, &visible, &w)) return VV_INVALID;
                if (visible) { found = 1; when = w; break; }
            }
            if (found && when > end) return VV_NO_EVENT;
            if (found && when >= start) { *event = when; return VV_OK; }
        }
        if (more) return VV_NO_EVENT;
        c = next;
        if (!setting && c > end) break;
    }
    return VV_NO_EVENT;
}

static int valid_atmosphere(const atmosphere *a) {
    return isfinite(a->height) && a->height > -500 && a->height < 9000 &&
           isfinite(a->temperature) && a->temperature > -60 && a->temperature < 60 &&
           isfinite(a->humidity) && a->humidity > 0 && a->humidity < 100;
}

VV_EXPORT int vv_limiting_magnitude(double jd, double lat, double lon, double height,
                                    double temperature, double humidity, double azimuth,
                                    double altitude, double *magnitude) {
    const atmosphere a = {height, temperature, humidity};
    if (!magnitude || !valid_site(jd, lat, lon) || !valid_atmosphere(&a) || !isfinite(azimuth) ||
        !isfinite(altitude) || altitude <= 0 || altitude > 90)
        return VV_INVALID;
    double sun[2], moon[2];
    if (vv_horizontal(jd, lat, lon, VV_SUN, 1, sun) || vv_horizontal(jd, lat, lon, VV_MOON, 1, moon))
        return VV_INVALID;
    vv_position_result sp, mp;
    if (vv_position(jd, VV_SUN, &sp) || vv_position(jd, VV_MOON, &mp)) return VV_INVALID;
    const double phase = 180 - fabs(remainder(mp.longitude - sp.longitude, 360.0));
    int year, month, day;
    double hour;
    vv_revjul(jd, VV_GREGORIAN_CALENDAR, &year, &month, &day, &hour);
    *magnitude = limiting_magnitude(&a, lat, month, year + (month - 0.5) / 12, altitude, sun[1],
                                    moon[1], separation(azimuth, altitude, sun[0], sun[1]),
                                    separation(azimuth, altitude, moon[0], moon[1]), phase);
    return VV_OK;
}

VV_EXPORT int vv_heliacal_event(int body, double lat, double lon, double height,
                                double temperature, double humidity, double start, double end,
                                int setting, double *event) {
    const atmosphere a = {height, temperature, humidity};
    if (!event || body < VV_MERCURY || body > VV_PLUTO || !valid_site(start, lat, lon) ||
        !valid_atmosphere(&a) || !isfinite(end) || start > end)
        return VV_INVALID;
    const target t = {body, 0, 0, 0, 0};
    return planet_heliacal(&t, lat, lon, &a, start, end, setting, event);
}

VV_EXPORT int vv_star_heliacal_event(double ra, double dec, double pm_ra, double pm_dec,
                                     double magnitude, double lat, double lon, double height,
                                     double temperature, double humidity, double start,
                                     double end, int setting, double *event) {
    const atmosphere a = {height, temperature, humidity};
    if (!event || !isfinite(magnitude) || !valid_site(start, lat, lon) || !valid_atmosphere(&a) ||
        !isfinite(end) || start > end || !isfinite(ra) || !isfinite(dec) || fabs(dec) > 90)
        return VV_INVALID;
    const target t = {-1, ra, dec, pm_ra, pm_dec};
    return heliacal_search(&t, magnitude, lat, lon, &a, start, end, setting, event);
}

/* The original entry points: sea level, 15 °C, 40% humidity. */
VV_EXPORT int vv_next_heliacal(int body, double lat, double lon, double start, double end,
                               int setting, double *event) {
    if (body > VV_SATURN) return VV_INVALID;
    return vv_heliacal_event(body, lat, lon, 0, 15, 40, start, end, setting, event);
}

VV_EXPORT int vv_next_star_heliacal(double ra, double dec, double pm_ra, double pm_dec,
                                    double magnitude, double lat, double lon, double start,
                                    double end, int setting, double *event) {
    return vv_star_heliacal_event(ra, dec, pm_ra, pm_dec, magnitude, lat, lon, 0, 15, 40, start,
                                  end, setting, event);
}

/* Geocentric airless altitude and azimuth (degrees) of a body. */
static int geocentric_altaz(double jd, double lat, double lon, int body, double *alt, double *az) {
    double eq[3];
    if (vv_equatorial(jd, body, eq)) return VV_INVALID;
    const double h = vv_apparent_sidereal_time(jd, lon) - eq[0] * VV_RAD;
    const double d = eq[1] * VV_RAD, phi = lat * VV_RAD;
    *alt = asin(sin(phi) * sin(d) + cos(phi) * cos(d) * cos(h)) / VV_RAD;
    *az = vv_wrap(atan2(sin(h), cos(h) * sin(phi) - tan(d) * cos(phi)) / VV_RAD + 180);
    return VV_OK;
}

/* Yallop (1997) crescent visibility parameter q at the best time. */
static int yallop(double jd, double lat, double lon, double *q) {
    double sun_alt, sun_az, moon_alt, moon_az, ph[5];
    vv_position_result topo;
    if (geocentric_altaz(jd, lat, lon, VV_SUN, &sun_alt, &sun_az) ||
        geocentric_altaz(jd, lat, lon, VV_MOON, &moon_alt, &moon_az) ||
        vv_phenomena(jd, VV_MOON, ph) || vv_topocentric_position(jd, lat, lon, VV_MOON, &topo))
        return VV_INVALID;
    const double arcv = moon_alt - sun_alt;
    /* Topocentric semi-diameter (arcmin) and crescent width W'. */
    const double sd = atan(1737.4 / (topo.distance_au * VV_AU_KM)) / VV_RAD * 60;
    const double arcl = ph[2] * VV_RAD;
    const double w = sd * (1 - cos(arcl));
    *q = (arcv - (11.8371 - 6.3226 * w + 0.7319 * w * w - 0.1018 * w * w * w)) / 10;
    return VV_OK;
}

VV_EXPORT int vv_next_moon_crescent(double lat, double lon, double start, double end,
                                    int morning, double threshold, double out[2]) {
    if (!out || !valid_site(start, lat, lon) || !isfinite(end) || start > end ||
        !isfinite(threshold))
        return VV_INVALID;
    for (double from = start; from < end;) {
        double conjunction;
        int status = vv_next_alignment(VV_MOON, VV_SUN, 0, from, fmin(end + 3, from + 32),
                                       &conjunction);
        if (status) return status;
        /* Evening first: up to four evenings after the conjunction. Morning
         * last: the mornings before it, nearest first. */
        double best = NAN, best_q = -INFINITY;
        for (int k = 0; k < 4; ++k) {
            const double day = morning ? conjunction - 1.2 - k : conjunction + k;
            double sun_event, moon_event;
            if (vv_rise_transit(day, lat, lon, VV_SUN, morning ? VV_RISE : VV_SET, 0.0, 0,
                                &sun_event) ||
                vv_rise_transit(sun_event - (morning ? 0.6 : 0), lat, lon, VV_MOON,
                                morning ? VV_RISE : VV_SET, 0.0, 0, &moon_event))
                continue;
            const double lag = morning ? sun_event - moon_event : moon_event - sun_event;
            if (!(lag > 0 && lag < 0.5)) continue;
            const double tb = morning ? sun_event - lag * 4 / 9 : sun_event + lag * 4 / 9;
            double q;
            if (yallop(tb, lat, lon, &q)) return VV_INVALID;
            if (q > threshold && tb >= start && tb < end) {
                if (!morning) { out[0] = tb; out[1] = q; return VV_OK; }
                best = tb;
                best_q = q;
                break;
            }
        }
        if (morning && isfinite(best)) { out[0] = best; out[1] = best_q; return VV_OK; }
        from = conjunction + 1;
    }
    return VV_NO_EVENT;
}
