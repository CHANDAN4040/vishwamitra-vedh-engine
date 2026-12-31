/* Heliocentric and barycentric positions, osculating orbital elements and
 * the nodes and apsides of the planets. Positions are in the mean ecliptic
 * and equinox of date, like vv_position. */
#include "internal.h"

#include <math.h>

#include "mean_apsides.h"

/* Row 0 is Earth, rows 1 to 8 Mercury to Pluto. */
static const int helio[9][3] = {
    {CH_helio_earth, CH_helio_earth_latitude, CH_helio_earth_distance},
    {CH_helio_mercury, CH_helio_mercury_latitude, CH_helio_mercury_distance},
    {CH_helio_venus, CH_helio_venus_latitude, CH_helio_venus_distance},
    {CH_helio_mars, CH_helio_mars_latitude, CH_helio_mars_distance},
    {CH_helio_jupiter, CH_helio_jupiter_latitude, CH_helio_jupiter_distance},
    {CH_helio_saturn, CH_helio_saturn_latitude, CH_helio_saturn_distance},
    {CH_helio_uranus, CH_helio_uranus_latitude, CH_helio_uranus_distance},
    {CH_helio_neptune, CH_helio_neptune_latitude, CH_helio_neptune_distance},
    {CH_helio_pluto, CH_helio_pluto_latitude, CH_helio_pluto_distance},
};

/* Sun / planet mass ratios (DE440); Earth's row is the Earth-Moon system,
 * whose barycentre the elements of VV_EARTH describe. */
static const double mass_ratio[9] = {
    328900.5596, 6023657.33, 408523.7187, 3098703.59, 1047.348625,
    3497.901768, 22902.9517, 19412.2600, 136045556.0
};

static const double light_day_au = 173.1446326742403;   /* c in AU per day */
static const double gauss = 0.01720209895;

/* Table row: Earth 0, Mercury 1 ... Pluto 8. */
static int row(int body) {
    if (body == VV_EARTH) return 0;
    if (body >= VV_MERCURY && body <= VV_PLUTO) return body - 1;
    return -1;
}

typedef struct { double x, y, z; } vec;

/* Optional Cartesian XYZ in the same mean ecliptic of date as
 * the spherical channels. The data loader validates each set.
 * Row 9 is the geocentric Moon. */
static int planet_xyz(int r, double tt, vec *p, vec *v) {
    if (r < 0 || r > 9) return 0;
    const int base = CH_prec_earth_x + 6 * r;
    if (vv_channel_loaded(base)) {
        const int coarse[3] = {base, base + 1, base + 2};
        const int fine[3] = {base + 3, base + 4, base + 5};
        static const double high[3] = {1e7, 1e7, 1e7};
        static const double low[3] = {1e14, 1e14, 1e14};
        double a[3], b[3], da[3], db[3];
        vv_curve3_with_rate(coarse, tt, high, a, v ? da : NULL);
        if (isfinite(a[0])) {
            vv_curve3_with_rate(fine, tt, low, b, v ? db : NULL);
            *p = (vec){a[0] + b[0], a[1] + b[1], a[2] + b[2]};
            if (v) *v = (vec){da[0] + db[0], da[1] + db[1], da[2] + db[2]};
            return 1;
        }
    }
    if (r > 3) return 0;
    const int first = CH_inner_earth_x + 3 * r;
    if (!vv_channel_loaded(first)) return 0;
    const int channels[3] = {first, first + 1, first + 2};
    static const double scale[3] = {1e9, 1e9, 1e9};
    double x[3], dx[3];
    vv_curve3_with_rate(channels, tt, scale, x, v ? dx : NULL);
    if (!isfinite(x[0]) || !isfinite(x[1]) || !isfinite(x[2])) return 0;
    *p = (vec){x[0], x[1], x[2]};
    if (v) *v = (vec){dx[0], dx[1], dx[2]};
    return 1;
}

static int geometric(int r, double tt, vec *out) {
    static const double scale[3] = {1e6, 1e6, 1e7};
    double c[3];
    if (planet_xyz(r, tt, out, NULL)) return VV_OK;
    vv_curve3(helio[r], tt, scale, c);
    const double l = c[0] * VV_RAD, b = c[1] * VV_RAD, d = c[2];
    if (!isfinite(l) || !isfinite(b) || !isfinite(d)) return VV_INVALID;
    *out = (vec){d * cos(b) * cos(l), d * cos(b) * sin(l), d * sin(b)};
    return VV_OK;
}

/* Between the mean ecliptic of date and the J2000 ecliptic. */
static vec to_j2000(double tt, vec v) {
    double m[3][3];
    vv_precession_matrix((tt - VV_J2000) / 36525, m);
    return (vec){m[0][0] * v.x + m[1][0] * v.y + m[2][0] * v.z,
                 m[0][1] * v.x + m[1][1] * v.y + m[2][1] * v.z,
                 m[0][2] * v.x + m[1][2] * v.y + m[2][2] * v.z};
}

static vec to_date(double tt, vec v) {
    double m[3][3];
    vv_precession_matrix((tt - VV_J2000) / 36525, m);
    return (vec){m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z,
                 m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
                 m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z};
}

/* Differentiate a vector in the mean ecliptic of date, including the
 * rotation of that frame. Only the smooth precession matrix is sampled;
 * the ephemeris rate comes from the active Chebyshev record itself. */
static vec rate_to_j2000(double tt, vec p, vec rate) {
    const double h = 0.5;
    const vec before = to_j2000(tt - h, p), after = to_j2000(tt + h, p);
    const vec rotated = to_j2000(tt, rate);
    return (vec){rotated.x + (after.x - before.x) / (2 * h),
                 rotated.y + (after.y - before.y) / (2 * h),
                 rotated.z + (after.z - before.z) / (2 * h)};
}

static int heliocentric_state(int r, double tt, vec *position, vec *rate) {
    static const double scale[3] = {1e6, 1e6, 1e7};
    vec point, velocity;
    if (planet_xyz(r, tt, &point, &velocity)) {
        if (position) *position = to_j2000(tt, point);
        *rate = rate_to_j2000(tt, point, velocity);
        return VV_OK;
    }
    double xyz[3], derivative[3];
    vv_curve3_with_rate(helio[r], tt, scale, xyz, derivative);
    const double l = xyz[0] * VV_RAD, b = xyz[1] * VV_RAD, d = xyz[2];
    if (!isfinite(l) || !isfinite(b) || !isfinite(d)) return VV_INVALID;
    const double cl = cos(l), sl = sin(l), cb = cos(b), sb = sin(b);
    const double planar = d * cb;
    const double dl = derivative[0] * VV_RAD, db = derivative[1] * VV_RAD, dd = derivative[2];
    const double planar_rate = dd * cb - d * sb * db;
    const vec p = {planar * cl, planar * sl, d * sb};
    const vec v = {planar_rate * cl - planar * sl * dl,
                   planar_rate * sl + planar * cl * dl, dd * sb + planar * db};
    if (position) *position = to_j2000(tt, p);
    *rate = rate_to_j2000(tt, p, v);
    return VV_OK;
}

int vv_sun_barycentric_rate_j2000(double tt, double out[3]) {
    vec v = {0, 0, 0};
    const double x = vv_curve_with_rate(CH_sun_barycentre_x, tt, 1e10, &v.x);
    const double y = vv_curve_with_rate(CH_sun_barycentre_y, tt, 1e10, &v.y);
    const double z = vv_curve_with_rate(CH_sun_barycentre_z, tt, 1e10, &v.z);
    if (!isfinite(x) || !isfinite(y) || !isfinite(z)) return VV_INVALID;
    const vec rate = rate_to_j2000(tt, (vec){x, y, z}, v);
    out[0] = rate.x;
    out[1] = rate.y;
    out[2] = rate.z;
    return VV_OK;
}

/* Use fitted planetary rates and the integrated or Keplerian state of
 * minor bodies. The Moon's geometric reconstruction is differentiated by
 * the caller. */
int vv_geometric_rate_j2000(double tt, int body, int flags, double out[3]) {
    const int r = row(body);
    vec target = {0, 0, 0}, correction = {0, 0, 0};
    if (body == VV_MOON) {
        vec point, speed;
        if ((flags & (VV_FLG_HELIOCENTRIC | VV_FLG_BARYCENTRIC)) ||
            !planet_xyz(9, tt, &point, &speed)) return VV_INVALID;
        const vec rate = rate_to_j2000(tt, point, speed);
        out[0] = rate.x;
        out[1] = rate.y;
        out[2] = rate.z;
        return VV_OK;
    }
    if (r >= 0) {
        if (heliocentric_state(r, tt, NULL, &target)) return VV_INVALID;
    } else if (body != VV_SUN) {
        double minor[3];
        if (vv_minor_helio_j2000(tt, body, NULL, minor)) return VV_INVALID;
        target = (vec){minor[0], minor[1], minor[2]};
    }
    if (flags & VV_FLG_BARYCENTRIC) {
        double sun[3];
        if (vv_sun_barycentric_rate_j2000(tt, sun)) return VV_INVALID;
        correction = (vec){sun[0], sun[1], sun[2]};
    } else if (!(flags & VV_FLG_HELIOCENTRIC)) {
        vec earth;
        if (heliocentric_state(0, tt, NULL, &earth)) return VV_INVALID;
        correction = (vec){-earth.x, -earth.y, -earth.z};
    }
    out[0] = target.x + correction.x;
    out[1] = target.y + correction.y;
    out[2] = target.z + correction.z;
    return VV_OK;
}

/* Earth-Moon barycentre for row 0, the planet itself otherwise. The Moon's
 * apparent geocentric place is close enough here (under 1e-8 AU). */
static int orbiting(int r, double tt, vec *out) {
    int status = geometric(r, tt, out);
    if (status || r != 0) return status;
    double seconds;
    vv_delta_t(tt, &seconds);
    vv_position_result moon;
    if (vv_position(tt - seconds / 86400, VV_MOON, &moon)) return VV_INVALID;
    const double share = 1 / (1 + 81.3005682214972);
    const double l = moon.longitude * VV_RAD, b = moon.latitude * VV_RAD;
    out->x += share * moon.distance_au * cos(b) * cos(l);
    out->y += share * moon.distance_au * cos(b) * sin(l);
    out->z += share * moon.distance_au * sin(b);
    return VV_OK;
}

/* Heliocentric state in the inertial J2000 ecliptic (AU, AU/day). */
static int state(int r, double tt, vec *position, vec *velocity) {
    const double h = 0.05;
    vec now, before, after;
    int status = orbiting(r, tt, &now);
    if (!status) status = orbiting(r, tt - h, &before);
    if (!status) status = orbiting(r, tt + h, &after);
    if (status) return status;
    before = to_j2000(tt - h, before);
    after = to_j2000(tt + h, after);
    *position = to_j2000(tt, now);
    *velocity = (vec){(after.x - before.x) / (2 * h), (after.y - before.y) / (2 * h),
                      (after.z - before.z) / (2 * h)};
    return VV_OK;
}

static void to_result(vec v, vv_position_result *out) {
    out->longitude = vv_wrap(atan2(v.y, v.x) / VV_RAD);
    out->latitude = atan2(v.z, hypot(v.x, v.y)) / VV_RAD;
    out->distance_au = sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
}

VV_EXPORT int vv_heliocentric_position(double jd, int body, int geometric_only,
                                       vv_position_result *out) {
    const int r = row(body);
    if (!out || r < 0 || !isfinite(jd)) return VV_INVALID;
    const double tt = vv_terrestrial(jd);
    vec p;
    int status = geometric(r, tt, &p);
    /* Light time from the planet to the Sun: the direction seen from the
     * Sun. The Sun's own motion over that time is under 0.01". */
    for (int i = 0; i < 2 && !status && !geometric_only; ++i) {
        const double distance = sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
        status = geometric(r, tt - distance / light_day_au, &p);
    }
    if (status) return status;
    to_result(p, out);
    return VV_OK;
}

static int sun_offset(double tt, vec *out) {
    static const int channel[3] = {CH_sun_barycentre_x, CH_sun_barycentre_y,
                                   CH_sun_barycentre_z};
    static const double scale[3] = {1e10, 1e10, 1e10};
    double c[3];
    vv_curve3(channel, tt, scale, c);
    out->x = c[0];
    out->y = c[1];
    out->z = c[2];
    return isfinite(out->x) && isfinite(out->y) && isfinite(out->z) ? VV_OK : VV_INVALID;
}

VV_EXPORT int vv_barycentric_position(double jd, int body, vv_position_result *out) {
    if (!out || !isfinite(jd)) return VV_INVALID;
    const double tt = vv_terrestrial(jd);
    vec sun, p = {0, 0, 0};
    if (sun_offset(tt, &sun)) return VV_INVALID;
    if (body != VV_SUN) {
        const int r = row(body);
        if (r < 0 || geometric(r, tt, &p)) return VV_INVALID;
    }
    to_result((vec){p.x + sun.x, p.y + sun.y, p.z + sun.z}, out);
    return VV_OK;
}

static vec cross(vec a, vec b) {
    return (vec){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
static double dot(vec a, vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static double norm(vec a) { return sqrt(dot(a, a)); }

typedef struct {
    double a, e, i, node, peri, M, nu, E, mu;
} elements;

static elements from_state(vec r, vec v, double mu) {
    elements k;
    const double rn = norm(r), v2 = dot(v, v);
    const vec h = cross(r, v);
    const double hn = norm(h);
    k.mu = mu;
    k.a = 1 / (2 / rn - v2 / mu);
    const vec ev = {(v.y * h.z - v.z * h.y) / mu - r.x / rn,
                    (v.z * h.x - v.x * h.z) / mu - r.y / rn,
                    (v.x * h.y - v.y * h.x) / mu - r.z / rn};
    k.e = norm(ev);
    k.i = acos(fmax(-1, fmin(1, h.z / hn)));
    k.node = atan2(h.x, -h.y);
    const vec n = {cos(k.node), sin(k.node), 0};
    const vec m = cross((vec){h.x / hn, h.y / hn, h.z / hn}, n);
    k.peri = atan2(dot(ev, m), dot(ev, n));
    k.nu = atan2(dot(r, m), dot(r, n)) - k.peri;
    k.nu = remainder(k.nu, 2 * VV_PI);
    if (k.e < 1) {
        k.E = 2 * atan(sqrt((1 - k.e) / (1 + k.e)) * tan(k.nu / 2));
        k.M = k.E - k.e * sin(k.E);
    } else {
        k.E = k.M = NAN;
    }
    return k;
}

/* Osculating elements in the J2000 ecliptic, or in the ecliptic and
 * equinox of date (the instantaneous state rotated, not differentiated in
 * the rotating frame). */
static int osculating(double tt, int body, int of_date, elements *k, vec *position) {
    const int r = row(body);
    if (r < 0) return VV_INVALID;
    vec p, v;
    if (state(r, tt, &p, &v)) return VV_INVALID;
    if (of_date) {
        p = to_date(tt, p);
        v = to_date(tt, v);
    }
    const double mu = gauss * gauss * (1 + 1 / mass_ratio[r]);
    *k = from_state(p, v, mu);
    if (position) *position = p;
    return isfinite(k->a) && isfinite(k->e) ? VV_OK : VV_INVALID;
}

VV_EXPORT int vv_orbital_elements(double jd, int body, double out[17]) {
    if (!out || !isfinite(jd)) return VV_INVALID;
    const double tt = vv_terrestrial(jd);
    elements k;
    if (osculating(tt, body, 0, &k, 0)) return VV_INVALID;
    const double motion = sqrt(k.mu / fabs(k.a * k.a * k.a));      /* rad/day */
    const double node = vv_wrap(k.node / VV_RAD), peri = vv_wrap(k.peri / VV_RAD);
    const double mean_anomaly = vv_wrap(k.M / VV_RAD);
    out[0] = k.a;
    out[1] = k.e;
    out[2] = k.i / VV_RAD;
    out[3] = node;
    out[4] = peri;
    out[5] = vv_wrap(node + peri);
    out[6] = mean_anomaly;
    out[7] = vv_wrap(k.nu / VV_RAD);
    out[8] = vv_wrap(k.E / VV_RAD);
    out[9] = vv_wrap(node + peri + mean_anomaly);
    out[10] = 2 * VV_PI / motion / 365.25;                         /* sidereal period, years */
    out[11] = motion / VV_RAD;                                     /* mean daily motion */
    /* Tropical period: relative to the precessing equinox. */
    const double precession = 5028.796195 / 3600 / 36525;          /* deg per day */
    out[12] = 360 / (out[11] + precession) / 365.25;
    /* Synodic period relative to Earth (days); undefined for Earth. */
    elements earth;
    if (body != VV_EARTH && !osculating(tt, VV_EARTH, 0, &earth, 0)) {
        const double earth_motion = sqrt(earth.mu / (earth.a * earth.a * earth.a)) / VV_RAD;
        out[13] = 360 / fabs(earth_motion - out[11]);
    } else {
        out[13] = 0;
    }
    /* Time of perihelion passage (TT converted back to UT) nearest to jd. */
    double since = k.M / motion;
    if (since > VV_PI / motion) since -= 2 * VV_PI / motion;
    out[14] = jd - since;
    out[15] = k.a * (1 - k.e);
    out[16] = k.a * (1 + k.e);
    return VV_OK;
}

/* Heliocentric vector of the orbit point at true anomaly nu. */
static vec orbit_point(const elements *k, double nu) {
    const double p = k->a * (1 - k->e * k->e);
    const double r = p / (1 + k->e * cos(nu));
    const double u = k->peri + nu;
    const double cn = cos(k->node), sn = sin(k->node), ci = cos(k->i), si = sin(k->i);
    return (vec){r * (cn * cos(u) - sn * sin(u) * ci),
                 r * (sn * cos(u) + cn * sin(u) * ci),
                 r * sin(u) * si};
}

VV_EXPORT int vv_planet_nodes_apsides(double jd, int body, int method, int heliocentric,
                                      double out[12]) {
    if (!out || !isfinite(jd) || body < VV_MERCURY || body > VV_PLUTO ||
        (method != VV_MEAN_ELEMENTS && method != VV_OSCULATING_ELEMENTS))
        return VV_INVALID;
    const double tt = vv_terrestrial(jd);
    vec earth = {0, 0, 0};
    if (!heliocentric && geometric(0, tt, &earth)) return VV_INVALID;
    vec point[4];
    if (method == VV_MEAN_ELEMENTS && body != VV_PLUTO) {
        /* Mean elements of Simon et al. (1994); Pluto has none and uses the
         * osculating orbit. */
        if (!isfinite(vv_curve(helio[0][0], tt, 1e6))) return VV_INVALID;
        const double t = (tt - VV_J2000) / 36525;
        const double (*c)[4] = mean_elements[body - VV_MERCURY];
        double v[6];
        for (int i = 0; i < 6; ++i) v[i] = c[i][0] + t * (c[i][1] + t * (c[i][2] + t * c[i][3]));
        elements k = {0};
        k.a = v[1];
        k.e = v[2];
        k.i = v[3] * VV_RAD;
        k.node = v[4] * VV_RAD;
        k.peri = (v[5] - v[4]) * VV_RAD;
        const double anomaly[4] = {-k.peri, VV_PI - k.peri, 0, VV_PI};
        for (int i = 0; i < 4; ++i) point[i] = orbit_point(&k, anomaly[i]);
    } else {
        elements k;
        if (osculating(tt, body, 1, &k, 0)) return VV_INVALID;
        /* Ascending node, descending node, perihelion, aphelion. */
        const double anomaly[4] = {-k.peri, VV_PI - k.peri, 0, VV_PI};
        for (int i = 0; i < 4; ++i) point[i] = orbit_point(&k, anomaly[i]);
    }
    for (int i = 0; i < 4; ++i) {
        vv_position_result where;
        to_result((vec){point[i].x - earth.x, point[i].y - earth.y, point[i].z - earth.z},
                  &where);
        out[3 * i] = where.longitude;
        out[3 * i + 1] = where.latitude;
        out[3 * i + 2] = where.distance_au;
    }
    return VV_OK;
}

/* Geocentric state of the Moon in the J2000 ecliptic (AU, AU/day). */
static int moon_state(double tt, vec *position, vec *velocity) {
    double seconds;
    vv_delta_t(tt, &seconds);
    const double jd = tt - seconds / 86400, h = 0.01;
    vec at[3];
    for (int i = 0; i < 3; ++i) {
        vv_position_result p;
        if (vv_position(jd + (i - 1) * h, VV_MOON, &p)) return VV_INVALID;
        const double l = p.longitude * VV_RAD, b = p.latitude * VV_RAD;
        at[i] = to_j2000(tt + (i - 1) * h,
                         (vec){p.distance_au * cos(b) * cos(l), p.distance_au * cos(b) * sin(l),
                               p.distance_au * sin(b)});
    }
    *position = at[1];
    *velocity = (vec){(at[2].x - at[0].x) / (2 * h), (at[2].y - at[0].y) / (2 * h),
                      (at[2].z - at[0].z) / (2 * h)};
    return VV_OK;
}

VV_EXPORT int vv_lagrange_point(double jd, int major, int minor, int point, double out[6]) {
    if (!out || !isfinite(jd) || point < 1 || point > 5) return VV_INVALID;
    const double tt = vv_terrestrial(jd);
    vec r, v;
    double m1, m2;        /* GM in units of the Sun's */
    if (major == VV_SUN && (minor == VV_EARTH || (minor >= VV_MERCURY && minor <= VV_PLUTO))) {
        const int index = row(minor);
        if (state(index, tt, &r, &v)) return VV_INVALID;
        m1 = 1;
        m2 = 1 / mass_ratio[index];
    } else if (major == VV_EARTH && minor == VV_MOON) {
        if (moon_state(tt, &r, &v)) return VV_INVALID;
        m2 = 1 / mass_ratio[0] / (1 + 81.3005682214972);
        m1 = m2 * 81.3005682214972;
    } else {
        return VV_INVALID;
    }
    const double distance = norm(r);
    const vec u = {r.x / distance, r.y / distance, r.z / distance};
    vec p, pv;
    if (point >= 4) {
        /* Equilateral points 60° ahead (L4) of or behind (L5) the minor body
         * in its orbital plane, moving with the same angular velocity. */
        const vec n = cross(r, v);
        vec t = cross(n, r);
        const double tn = norm(t);
        t = (vec){t.x / tn, t.y / tn, t.z / tn};
        const double s = point == 4 ? sqrt(3) / 2 : -sqrt(3) / 2;
        const vec dir = {0.5 * u.x + s * t.x, 0.5 * u.y + s * t.y, 0.5 * u.z + s * t.z};
        const vec up = {0.5 * t.x - s * u.x, 0.5 * t.y - s * u.y, 0.5 * t.z - s * u.z};
        const double radial = dot(v, u), tangential = dot(v, t);
        p = (vec){distance * dir.x, distance * dir.y, distance * dir.z};
        pv = (vec){radial * dir.x + tangential * up.x, radial * dir.y + tangential * up.y,
                   radial * dir.z + tangential * up.z};
    } else {
        /* Collinear points: balance gravity and the centrifugal term in the
         * frame rotating with the pair, by Newton's method on the distance
         * x from the major body along the line through both. */
        const double total = m1 + m2;
        const double omega2 = gauss * gauss * total / (distance * distance * distance);
        const double bary = distance * m2 / total;      /* from the major body */
        const double hill = distance * cbrt(m2 / (3 * m1));
        double x = point == 1 ? distance - hill : point == 2 ? distance + hill
                 : -distance * (1 - 7 * m2 / (12 * m1));
        for (int i = 0; i < 100; ++i) {
            const double a = x, b = x - distance;
            const double f = omega2 * (x - bary) - gauss * gauss * (m1 * a / pow(fabs(a), 3) +
                                                                    m2 * b / pow(fabs(b), 3));
            const double df = omega2 + 2 * gauss * gauss * (m1 / pow(fabs(a), 3) + m2 / pow(fabs(b), 3));
            const double step = f / df;
            x -= step;
            if (fabs(step) < 1e-15 * distance) break;
        }
        const double scale = x / distance;
        p = (vec){r.x * scale, r.y * scale, r.z * scale};
        /* The point co-rotates: velocity relative to the barycentre scales
         * with its distance from it. */
        const double vs = (x - bary) / (distance - bary);
        const vec vb = {v.x * m1 / total, v.y * m1 / total, v.z * m1 / total};
        pv = (vec){vb.x * vs + v.x * m2 / total, vb.y * vs + v.y * m2 / total,
                   vb.z * vs + v.z * m2 / total};
    }
    p = to_date(tt, p);
    pv = to_date(tt, pv);
    out[0] = p.x; out[1] = p.y; out[2] = p.z;
    out[3] = pv.x; out[4] = pv.y; out[5] = pv.z;
    return VV_OK;
}

/* Barycentric geometric position in the J2000 ecliptic: the Sun (r < 0),
 * Earth (row 0) or a planet. */
static int barycentric_j2000(int r, double tt, vec *out) {
    vec sun, p = {0, 0, 0};
    if (sun_offset(tt, &sun)) return VV_INVALID;
    if (r >= 0 && geometric(r, tt, &p)) return VV_INVALID;
    *out = to_j2000(tt, (vec){p.x + sun.x, p.y + sun.y, p.z + sun.z});
    return VV_OK;
}

/* Geometric heliocentric state for orbit work. Differentiate the active
 * planetary coefficients in their own frame. The legacy Moon reconstruction
 * yields a position, so centre its small relative velocity difference. */
int vv_encounter_state_j2000(double tt, int target, double out[3], double rate[3]) {
    if (target == VV_SUN) {
        for (int i = 0; i < 3; ++i) out[i] = rate[i] = 0;
        return VV_OK;
    }
    const int r = row(target == VV_MOON ? VV_EARTH : target);
    if (r < 0) return VV_INVALID;
    if (r != 0 || vv_precise_earth_j2000(tt, out, rate) == VV_NO_EVENT) {
        vec position, velocity;
        if (heliocentric_state(r, tt, &position, &velocity)) return VV_INVALID;
        out[0] = position.x;
        out[1] = position.y;
        out[2] = position.z;
        rate[0] = velocity.x;
        rate[1] = velocity.y;
        rate[2] = velocity.z;
    }
    if (target == VV_MOON) {
        double moon[3], before[3], after[3];
        const double lo = tt - 0.001, hi = tt + 0.001;
        if (vv_moon_j2000(tt, 2, moon) || vv_moon_j2000(lo, 2, before) ||
            vv_moon_j2000(hi, 2, after)) return VV_INVALID;
        for (int i = 0; i < 3; ++i) {
            out[i] += moon[i];
            rate[i] += (after[i] - before[i]) / (hi - lo);
        }
    }
    return VV_OK;
}

/* The Sun, Earth, Mercury to Pluto and the Moon relative to the
 * solar-system barycentre in the J2000 ecliptic (AU), with their GM in
 * AU^3/day^2: the perturbers for numerical integration. */
int vv_perturbers_j2000(double tt, double pos[VV_PERTURBERS][3], double gm[VV_PERTURBERS]) {
    static const double earth_moon_ratio = 81.3005682214972;
    vec sun;
    if (sun_offset(tt, &sun)) return VV_INVALID;
    double m[3][3], moon[3];
    vv_precession_matrix((tt - VV_J2000) / 36525, m);
    for (int k = 0; k < VV_PERTURBERS - 1; ++k) {
        vec p = {0, 0, 0};
        if (k > 0 && geometric(k - 1, tt, &p)) return VV_INVALID;
        const vec v = {p.x + sun.x, p.y + sun.y, p.z + sun.z};
        pos[k][0] = m[0][0] * v.x + m[1][0] * v.y + m[2][0] * v.z;
        pos[k][1] = m[0][1] * v.x + m[1][1] * v.y + m[2][1] * v.z;
        pos[k][2] = m[0][2] * v.x + m[1][2] * v.y + m[2][2] * v.z;
        if (gm) gm[k] = gauss * gauss * (k == 0 ? 1 : 1 / mass_ratio[k - 1]);
    }
    double earth[3];
    if (vv_precise_earth_j2000(tt, earth, NULL) == VV_OK)
        for (int i = 0; i < 3; ++i) pos[1][i] = pos[0][i] + earth[i];
    if (vv_moon_j2000(tt, 2, moon)) return VV_INVALID;
    for (int i = 0; i < 3; ++i) pos[VV_PERTURBERS - 1][i] = pos[1][i] + moon[i];
    if (gm) {
        /* mass_ratio[0] is for the Earth-Moon system. */
        const double system = gm[1];
        gm[1] = system * earth_moon_ratio / (1 + earth_moon_ratio);
        gm[VV_PERTURBERS - 1] = system / (1 + earth_moon_ratio);
    }
    return VV_OK;
}

/* Gravitational deflection of light by the Sun (IERS Conventions, as SOFA
 * ld): p the unit vector from the observer to the body, q from the Sun to
 * the body (at emission) and e from the Sun to the observer, both unit
 * vectors, em the Sun-observer distance in AU. Up to 1.75" at the solar
 * limb, 4 mas at 90 degrees from the Sun. Changes p in place. */
void vv_deflect(double p[3], const double q[3], const double e[3], double em) {
    static const double srs = 1.97412574336e-8;   /* Sun's Schwarzschild radius, AU */
    const double qpe = q[0] * (q[0] + e[0]) + q[1] * (q[1] + e[1]) + q[2] * (q[2] + e[2]);
    const double w = srs / em / (qpe > 1e-9 ? qpe : 1e-9);
    const double eq[3] = {e[1] * q[2] - e[2] * q[1], e[2] * q[0] - e[0] * q[2],
                          e[0] * q[1] - e[1] * q[0]};
    const double peq[3] = {p[1] * eq[2] - p[2] * eq[1], p[2] * eq[0] - p[0] * eq[2],
                           p[0] * eq[1] - p[1] * eq[0]};
    for (int i = 0; i < 3; ++i) p[i] += w * peq[i];
}

/* Geocentric position of the Sun or Mercury to Pluto in the J2000
 * ecliptic (AU): with light time (three iterations) and, for apparent
 * positions, the Sun's light deflection and first-order annual
 * aberration as options. */
int vv_geocentric_j2000(double tt, int body, int options, double out[3]) {
    const int r = body == VV_SUN ? -1 : row(body);
    if (body != VV_SUN && r < 1) return VV_INVALID;
    const double h = 0.01;
    vec earth, before, after;
    if (barycentric_j2000(0, tt, &earth)) return VV_INVALID;
    vec target, ray;
    if (barycentric_j2000(r, tt, &target)) return VV_INVALID;
    ray = (vec){target.x - earth.x, target.y - earth.y, target.z - earth.z};
    for (int i = 0; i < 3 && (options & VV_GEO_LIGHT_TIME); ++i) {
        if (barycentric_j2000(r, tt - norm(ray) / light_day_au, &target)) return VV_INVALID;
        ray = (vec){target.x - earth.x, target.y - earth.y, target.z - earth.z};
    }
    const double distance = norm(ray);
    vec u = {ray.x / distance, ray.y / distance, ray.z / distance};
    if ((options & VV_GEO_ABERRATION) && body != VV_SUN) {
        /* The Sun at observation (for the observer) and at emission. */
        vec sun_now, sun_then;
        if (barycentric_j2000(-1, tt, &sun_now) ||
            barycentric_j2000(-1, tt - distance / light_day_au, &sun_then))
            return VV_INVALID;
        const vec e = {earth.x - sun_now.x, earth.y - sun_now.y, earth.z - sun_now.z};
        const vec q = {target.x - sun_then.x, target.y - sun_then.y, target.z - sun_then.z};
        const double em = norm(e), qm = norm(q);
        double pv[3] = {u.x, u.y, u.z};
        const double qv[3] = {q.x / qm, q.y / qm, q.z / qm}, ev[3] = {e.x / em, e.y / em, e.z / em};
        vv_deflect(pv, qv, ev, em);
        u = (vec){pv[0], pv[1], pv[2]};
    }
    if (options & VV_GEO_ABERRATION) {
        if (barycentric_j2000(0, tt - h, &before) || barycentric_j2000(0, tt + h, &after))
            return VV_INVALID;
        const vec beta = {(after.x - before.x) / (2 * h) / light_day_au,
                          (after.y - before.y) / (2 * h) / light_day_au,
                          (after.z - before.z) / (2 * h) / light_day_au};
        const double k = dot(u, beta);
        u = (vec){u.x + beta.x - u.x * k, u.y + beta.y - u.y * k, u.z + beta.z - u.z * k};
        const double n = norm(u);
        u = (vec){u.x / n, u.y / n, u.z / n};
    }
    out[0] = distance * u.x;
    out[1] = distance * u.y;
    out[2] = distance * u.z;
    return VV_OK;
}

/* Apparent geocentric position in the mean ecliptic of date. */
int vv_apparent_geocentric(double tt, int body, double *lon, double *lat, double *dist) {
    double v[3];
    if (body == VV_MOON) {
        if (vv_moon_j2000(tt, 0, v)) return VV_INVALID;
    } else if (vv_geocentric_j2000(tt, body, VV_GEO_LIGHT_TIME | VV_GEO_ABERRATION, v))
        return vv_fallback_enabled() ? vv_fallback_geocentric(tt, body, lon, lat, dist)
                                     : VV_INVALID;
    const vec u = to_date(tt, (vec){v[0], v[1], v[2]});
    *lon = vv_wrap(atan2(u.y, u.x) / VV_RAD);
    *lat = atan2(u.z, hypot(u.x, u.y)) / VV_RAD;
    *dist = norm(u);
    return VV_OK;
}

/* Heliocentric (from the Sun, Earth's row included) or barycentric
 * position in the J2000 ecliptic, geometric or with light time. */
int vv_centred_j2000(double tt, int body, int barycentric, int light_time, double out[3]) {
    const int r = body == VV_SUN ? -1 : row(body);
    if (r < 0 && (body != VV_SUN || !barycentric)) return VV_INVALID;
    vec p, origin = {0, 0, 0};
    if (barycentric) {
        if (barycentric_j2000(r, tt, &p)) return VV_INVALID;
        for (int i = 0; i < 2 && light_time; ++i)
            if (barycentric_j2000(r, tt - norm(p) / light_day_au, &p)) return VV_INVALID;
    } else {
        vec sun;
        if (barycentric_j2000(r, tt, &p) || barycentric_j2000(-1, tt, &sun)) return VV_INVALID;
        origin = sun;
        for (int i = 0; i < 2 && light_time; ++i) {
            const vec d = {p.x - sun.x, p.y - sun.y, p.z - sun.z};
            if (barycentric_j2000(r, tt - norm(d) / light_day_au, &p)) return VV_INVALID;
        }
    }
    out[0] = p.x - origin.x;
    out[1] = p.y - origin.y;
    out[2] = p.z - origin.z;
    return VV_OK;
}

/* Invert the normalized first-order aberration used to fit the Moon data.
 * The length of the forward vector before normalization is
 * sqrt(1 + |beta|^2 - (direction . beta)^2). */
static vec moon_without_aberration(vec apparent, vec beta) {
    vec direction = apparent;
    const double beta2 = dot(beta, beta);
    for (int i = 0; i < 2; ++i) {
        const double projection = dot(direction, beta);
        const double length = sqrt(1 + beta2 - projection * projection);
        const vec corrected = {length * apparent.x - beta.x, length * apparent.y - beta.y,
                               length * apparent.z - beta.z};
        const double n = norm(corrected);
        direction = (vec){corrected.x / n, corrected.y / n, corrected.z / n};
    }
    return direction;
}

/* Use the Moon at emission and the Earth at reception. Integrating
 * Earth's velocity over the short flight avoids cancellation when two
 * large barycentric coordinates are subtracted at rounded Julian dates. */
static int lunar_ray(double tt, int mode, double out[3]) {
    vec moon, earth;
    if (!planet_xyz(9, tt, &moon, NULL) || !planet_xyz(0, tt, &earth, NULL))
        return VV_INVALID;
    double speed[3];
    if (vv_geometric_rate_j2000(tt, VV_EARTH, VV_FLG_BARYCENTRIC, speed))
        return VV_INVALID;
    double distance = norm(moon);
    vec ray = {0, 0, 0};
    for (int i = 0; i < 3; ++i) {
        const double tau = distance / light_day_au;
        if (!planet_xyz(9, tt - tau, &moon, NULL)) return VV_INVALID;
        moon = to_j2000(tt - tau, moon);
        ray = (vec){moon.x - tau * speed[0], moon.y - tau * speed[1],
                    moon.z - tau * speed[2]};
        distance = norm(ray);
    }
    if (!(distance > 0)) return VV_INVALID;
    if (mode == 0) {
        const vec beta = {speed[0] / light_day_au, speed[1] / light_day_au,
                          speed[2] / light_day_au};
        const vec u = {ray.x / distance, ray.y / distance, ray.z / distance};
        const double bm = sqrt(1 - dot(beta, beta));
        const double w = 1 + dot(u, beta) / (1 + bm);
        ray = (vec){bm * u.x + w * beta.x, bm * u.y + w * beta.y,
                    bm * u.z + w * beta.z};
        const double k = distance / norm(ray);
        ray = (vec){k * ray.x, k * ray.y, k * ray.z};
    }
    out[0] = ray.x;
    out[1] = ray.y;
    out[2] = ray.z;
    return VV_OK;
}

/* The Moon's geocentric J2000 ecliptic vector: apparent as fitted (mode 0),
 * without annual aberration (1), or geometric at the requested epoch (2).
 * In geometric mode find the reception epoch for the requested emission
 * time, undo aberration and shift the origin back to Earth at emission. */
int vv_moon_j2000(double tt, int mode, double out[3]) {
    vec point;
    if (mode != 2 && !lunar_ray(tt, mode, out)) return VV_OK;
    if (mode == 2 && planet_xyz(9, tt, &point, NULL)) {
        const vec position = to_j2000(tt, point);
        out[0] = position.x;
        out[1] = position.y;
        out[2] = position.z;
        return VV_OK;
    }
    const double emission = tt;
    if (mode == 2) {
        for (int i = 0; i < 2; ++i) {
            const double distance = vv_curve(CH_moon_distance, tt, 1e10);
            if (!isfinite(distance)) return VV_INVALID;
            tt = emission + distance / light_day_au;
        }
    }
    const double l = vv_curve(CH_moon, tt, 1e6) * VV_RAD;
    const double b = vv_curve(CH_moon_latitude, tt, 1e6) * VV_RAD;
    const double d = vv_curve(CH_moon_distance, tt, 1e10);
    if (!isfinite(l) || !isfinite(b) || !isfinite(d)) return VV_INVALID;
    vec u = to_j2000(tt, (vec){cos(b) * cos(l), cos(b) * sin(l), sin(b)});
    vec shift = {0, 0, 0};
    if (mode != 0) {
        const double h = 0.01;
        vec before, after, earth, old_earth;
        if (!barycentric_j2000(0, tt - h, &before) && !barycentric_j2000(0, tt + h, &after) &&
            (mode != 2 || (!barycentric_j2000(0, tt, &earth) &&
                           !barycentric_j2000(0, emission, &old_earth)))) {
            const vec beta = {(after.x - before.x) / (2 * h) / light_day_au,
                              (after.y - before.y) / (2 * h) / light_day_au,
                              (after.z - before.z) / (2 * h) / light_day_au};
            u = moon_without_aberration(u, beta);
            if (mode == 2)
                shift = (vec){earth.x - old_earth.x, earth.y - old_earth.y, earth.z - old_earth.z};
        } else if (mode == 1) {
            return VV_INVALID;
        }
        /* Moon-only data and pack edges retain the light-time approximation
         * in geometric mode when the required Earth samples are unavailable. */
    }
    out[0] = d * u.x + shift.x;
    out[1] = d * u.y + shift.y;
    out[2] = d * u.z + shift.z;
    return VV_OK;
}

/* Geocentric Moon in the J2000 ecliptic from the apparent channels. The
 * aberration shift is nearly constant over the few hours used here, so it
 * leaves the orbital plane unchanged and is not removed. */
static int moon_vector(double tt, vec *out) {
    const double l = vv_curve(CH_moon, tt, 1e6) * VV_RAD;
    const double b = vv_curve(CH_moon_latitude, tt, 1e6) * VV_RAD;
    const double d = vv_curve(CH_moon_distance, tt, 1e10);
    if (!isfinite(l) || !isfinite(b) || !isfinite(d)) return VV_INVALID;
    *out = to_j2000(tt, (vec){d * cos(b) * cos(l), d * cos(b) * sin(l), d * sin(b)});
    return VV_OK;
}

/* Osculating ("true") ascending node of the lunar orbit on the mean
 * ecliptic of date, from the Moon's geocentric state (five-point
 * derivative). NaN outside the data range. */
double vv_true_node_at(double tt) {
    const double h = 0.8;
    vec p[5];
    for (int i = 0; i < 5; ++i)
        if (moon_vector(tt + (i - 2) * h, &p[i])) return NAN;
    const vec v = {(p[0].x - 8 * p[1].x + 8 * p[3].x - p[4].x) / (12 * h),
                   (p[0].y - 8 * p[1].y + 8 * p[3].y - p[4].y) / (12 * h),
                   (p[0].z - 8 * p[1].z + 8 * p[3].z - p[4].z) / (12 * h)};
    const vec momentum = to_date(tt, cross(p[2], v));
    return vv_wrap(atan2(momentum.x, -momentum.y) / VV_RAD);
}
