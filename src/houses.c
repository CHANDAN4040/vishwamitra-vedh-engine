/* House systems beyond the classical set, Gauquelin sectors and the extra
 * chart angles (Vertex, equatorial ascendant, co-ascendants, polar
 * ascendant). Angles are computed in the true equator and equinox of date
 * and returned in the mean ecliptic of date minus the ayanamsa, like
 * vv_houses. */
#include "internal.h"

#include <math.h>

typedef struct { double x, y, z; } vec;

static vec v(double x, double y, double z) { vec r = {x, y, z}; return r; }
static double dotp(vec a, vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static vec crossp(vec a, vec b) {
    return v(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

/* Ecliptic longitude (degrees) of an equatorial direction. */
static double longitude_of(vec d, double eps) {
    return vv_wrap(atan2(d.y * cos(eps) + d.z * sin(eps), d.x) / VV_RAD);
}

/* The ecliptic point on a great circle with normal n, on the side of near. */
static double ecliptic_crossing(vec n, double eps, vec near) {
    const vec pole = v(0, -sin(eps), cos(eps));
    vec d = crossp(pole, n);
    if (dotp(d, near) < 0) d = v(-d.x, -d.y, -d.z);
    return longitude_of(d, eps);
}

/* Ecliptic longitude with a given right ascension (radians). */
static double from_ra(double ra, double eps) {
    return vv_wrap(atan2(sin(ra), cos(ra) * cos(eps)) / VV_RAD);
}

static double ra_of(double lambda, double eps) {
    return atan2(sin(lambda * VV_RAD) * cos(eps), cos(lambda * VV_RAD));
}

static vec on_parallel(double ra, double dec) {
    return v(cos(dec) * cos(ra), cos(dec) * sin(ra), sin(dec));
}

/* Ascendant for a sidereal angle theta and pole height f (radians) by the
 * quadrant rule: the result moves continuously with theta even where the
 * ecliptic is circumpolar for that pole. */
static double asc_quadrant(double x, double f, double eps) {
    double a = -tan(f) * sin(eps) + cos(eps) * cos(x * VV_RAD);
    const double s = sin(x * VV_RAD);
    double r;
    if (fabs(s) < 1e-12) r = a < 0 ? 180 : 0;
    else if (fabs(a) < 1e-12) r = s < 0 ? -90 : 90;
    else r = atan(s / a) / VV_RAD;
    return r < 0 ? r + 180 : r;
}

static double asc1(double x, double f, double eps) {
    x = vv_wrap(x);
    if (x < 90) return asc_quadrant(x, f, eps);
    if (x < 180) return vv_wrap(180 - asc_quadrant(180 - x, -f, eps));
    if (x < 270) return vv_wrap(180 + asc_quadrant(x - 180, -f, eps));
    return vv_wrap(360 - asc_quadrant(360 - x, f, eps));
}

/* Keep each intermediate cusp inside the arc between its two angles. */
static void place_between(double cusp[13], int c, int low, int high) {
    const double span = vv_wrap(cusp[high] - cusp[low]);
    if (!(vv_wrap(cusp[c] - cusp[low]) < span)) cusp[c] = vv_wrap(cusp[c] + 180);
}

/* Cusps 2, 3, 5, 6, 8, 9, 11, 12 where position circles through the north
 * and south points of the horizon meet a parallel of declination at thirds
 * of its diurnal and nocturnal semi-arcs. */
static void horizon_circles(double cusp[13], double theta, double lat, double eps,
                            double dec) {
    const vec north = v(-sin(lat) * cos(theta), -sin(lat) * sin(theta), cos(lat));
    for (int side = 0; side < 2; ++side) {
        const double day = acos(fmax(-1, fmin(1, -tan(lat) * tan(dec))));
        const double night = VV_PI - day;
        /* East: cusps 11, 12 above and 2, 3 below. West: 9, 8 and 6, 5. */
        const double hour[4] = {
            side ? day / 3 : -day / 3, side ? 2 * day / 3 : -2 * day / 3,
            side ? day + night / 3 : -day - night / 3,
            side ? day + 2 * night / 3 : -day - 2 * night / 3};
        const int house[4] = {side ? 9 : 11, side ? 8 : 12, side ? 6 : 2, side ? 5 : 3};
        for (int k = 0; k < 4; ++k) {
            const vec p = on_parallel(theta - hour[k], dec);
            cusp[house[k]] = ecliptic_crossing(crossp(north, p), eps, p);
        }
    }
}

static void fill_angles(double cusp[13], double asc, double mc) {
    cusp[1] = asc;
    cusp[4] = vv_wrap(mc + 180);
    cusp[7] = vv_wrap(asc + 180);
    cusp[10] = mc;
}

static void order_quadrants(double cusp[13]) {
    static const int between[8][3] = {
        {2, 1, 4}, {3, 1, 4}, {5, 4, 7}, {6, 4, 7},
        {8, 7, 10}, {9, 7, 10}, {11, 10, 1}, {12, 10, 1}};
    for (int i = 0; i < 8; ++i) place_between(cusp, between[i][0], between[i][1], between[i][2]);
}

/* Pullen sinusoidal ratio: in the quadrant of size q the houses are r x,
 * x, r x; in the other r^3 x, r^4 x, r^3 x. Solve r^3 (2 + r) / (1 + 2 r)
 * = (180 - q) / q. */
static double pullen_ratio(double q) {
    const double k = (180 - q) / q;
    double low = 1e-9, high = 1e3;
    for (int i = 0; i < 200; ++i) {
        const double r = (low + high) / 2;
        if (r * r * r * (2 + r) / (1 + 2 * r) < k) low = r; else high = r;
    }
    return (low + high) / 2;
}

static void quadrant_sizes(double cusp[13], int first, double start, const double size[3]) {
    cusp[first] = start;
    cusp[first + 1] = vv_wrap(start + size[0]);
    cusp[first + 2] = vv_wrap(start + size[0] + size[1]);
}

int vv_more_houses(double jd, int system, double theta, double lat, double eps,
                   double asc, double mc, double offset, double out[12]) {
    double cusp[13];
    switch (system) {
    case VV_VEHLOW:
    case VV_EQUAL_MC:
    case VV_EQUAL_ARIES: {
        double origin = system == VV_VEHLOW ? asc - 15
                      : system == VV_EQUAL_MC ? mc + 90 : offset;
        for (int i = 0; i < 12; ++i) out[i] = vv_wrap(origin + 30 * i - offset);
        return VV_OK;
    }
    case VV_CARTER: {
        const double ra = ra_of(asc, eps);
        for (int i = 0; i < 12; ++i) cusp[i + 1] = from_ra(ra + i * 30 * VV_RAD, eps);
        break;
    }
    case VV_KRUSINSKI: {
        /* The great circle through the Ascendant and the zenith, divided from
         * the Ascendant (cusp 1) so that the zenith is cusp 10, projected on
         * the ecliptic along hour circles. */
        const vec a = v(cos(asc * VV_RAD), sin(asc * VV_RAD) * cos(eps),
                        sin(asc * VV_RAD) * sin(eps));
        const vec zenith = v(cos(lat) * cos(theta), cos(lat) * sin(theta), sin(lat));
        const double k = dotp(zenith, a);
        vec b = v(zenith.x - k * a.x, zenith.y - k * a.y, zenith.z - k * a.z);
        const double nb = sqrt(dotp(b, b));
        if (!(nb > 1e-12)) return VV_UNDEFINED_HOUSES;
        b = v(b.x / nb, b.y / nb, b.z / nb);
        for (int i = 0; i < 12; ++i) {
            const double t = -i * 30 * VV_RAD;
            const vec p = v(a.x * cos(t) + b.x * sin(t), a.y * cos(t) + b.y * sin(t),
                            a.z * cos(t) + b.z * sin(t));
            cusp[i + 1] = from_ra(atan2(p.y, p.x), eps);
        }
        break;
    }
    case VV_HORIZONTAL: {
        /* Vertical circles at 30° steps of azimuth from the east point;
         * cusp 10 lies on the meridian at the MC. */
        const vec zenith = v(cos(lat) * cos(theta), cos(lat) * sin(theta), sin(lat));
        const vec east = v(-sin(theta), cos(theta), 0);
        const vec north = v(-sin(lat) * cos(theta), -sin(lat) * sin(theta), cos(lat));
        for (int i = 0; i < 12; ++i) {
            const double az = (lat >= 0 ? 90 - 30 * i : 90 + 30 * i) * VV_RAD;
            const vec h = v(north.x * cos(az) + east.x * sin(az),
                            north.y * cos(az) + east.y * sin(az),
                            north.z * cos(az) + east.z * sin(az));
            cusp[i + 1] = ecliptic_crossing(crossp(zenith, h), eps, h);
        }
        if (fabs(vv_signed_angle(cusp[10] - mc)) > 90)
            for (int i = 1; i <= 12; ++i) cusp[i] = vv_wrap(cusp[i] + 180);
        break;
    }
    case VV_APC:
    case VV_SUNSHINE: {
        /* APC: the Ascendant's parallel divided into six arcs above and
         * below the horizon; the western cusps use the same parallel, so
         * they are not exactly opposite the eastern ones. Sunshine: the
         * Sun's diurnal and nocturnal semi-arcs, each divided in three.
         * Where the ecliptic can be circumpolar the semi-arcs and the MC
         * side are ambiguous; treat these like the quadrant systems. */
        if (fabs(lat) + eps >= 90 * VV_RAD) return VV_UNDEFINED_HOUSES;
        double dec = asin(sin(asc * VV_RAD) * sin(eps));
        if (system == VV_SUNSHINE) {
            double sun[3];
            const int status = vv_equatorial(jd, VV_SUN, sun);
            if (status) return status;
            dec = sun[1] * VV_RAD;
        }
        fill_angles(cusp, asc, mc);
        horizon_circles(cusp, theta, lat, eps, dec);
        order_quadrants(cusp);
        break;
    }
    case VV_PULLEN_SD:
    case VV_PULLEN_SR: {
        const double q = vv_wrap(mc + 180 - asc);   /* houses 1 to 3 */
        double small[3], large[3];
        if (system == VV_PULLEN_SD) {
            for (int quadrant = 0; quadrant < 2; ++quadrant) {
                const double size = quadrant ? 180 - q : q;
                double middle = 30 + (size - 90) / 2, outer = 30 + (size - 90) / 4;
                if (middle < 0) { middle = 0; outer = size / 2; }
                double *s = quadrant ? large : small;
                s[0] = outer; s[1] = middle; s[2] = outer;
            }
        } else {
            const double narrow = fmin(q, 180 - q);
            const double r = pullen_ratio(narrow);
            const double x = narrow / (2 * r + 1);
            const double a[3] = {r * x, x, r * x};
            const double b[3] = {r * r * r * x, r * r * r * r * x, r * r * r * x};
            for (int i = 0; i < 3; ++i) {
                small[i] = q <= 90 ? a[i] : b[i];
                large[i] = q <= 90 ? b[i] : a[i];
            }
        }
        quadrant_sizes(cusp, 1, asc, small);
        quadrant_sizes(cusp, 4, vv_wrap(mc + 180), large);
        quadrant_sizes(cusp, 7, vv_wrap(asc + 180), small);
        quadrant_sizes(cusp, 10, mc, large);
        break;
    }
    default:
        return VV_INVALID;
    }
    for (int i = 0; i < 12; ++i) {
        if (!isfinite(cusp[i + 1])) return VV_UNDEFINED_HOUSES;
        out[i] = vv_wrap(cusp[i + 1] - offset);
    }
    return VV_OK;
}

VV_EXPORT int vv_gauquelin_sectors(double jd, double lat, double lon, int mode,
                                   double out[36]) {
    if (!out || !isfinite(jd) || !isfinite(lat) || !isfinite(lon) ||
        fabs(lat) >= 90 || fabs(lon) > 180)
        return VV_INVALID;
    double offset, theta, eps, dpsi;
    if (vv_get_ayanamsa(jd, mode, &offset)) return VV_INVALID;
    vv_true_frame(jd, lon, &theta, &eps, &dpsi);
    const double f = lat * VV_RAD;
    if (fabs(f) + eps >= 90 * VV_RAD) return VV_UNDEFINED_HOUSES;
    /* Sector k starts where a point has covered (k - 1) ninths of its
     * diurnal semi-arc from rising (sectors 1 to 18), then of its
     * nocturnal semi-arc (19 to 36); found by fixed-point iteration as for
     * Placidus. */
    for (int k = 1; k <= 36; ++k) {
        double ra = theta + VV_PI / 2;
        for (int iter = 0; iter < 200; ++iter) {
            const double l = atan2(sin(ra), cos(ra) * cos(eps));
            const double dec = asin(sin(l) * sin(eps));
            const double day = acos(fmax(-1, fmin(1, -tan(f) * tan(dec))));
            const double night = VV_PI - day;
            const double hour = k <= 19 ? -day + day * (k - 1) / 9.0
                                        : day + night * (k - 19) / 9.0;
            const double next = theta - hour;
            const double change = remainder(next - ra, 2 * VV_PI);
            ra = next;
            if (fabs(change) < 1e-13) break;
        }
        out[k - 1] = vv_wrap(from_ra(ra, eps) - dpsi - offset);
    }
    return VV_OK;
}

VV_EXPORT int vv_angles(double jd, double lat, double lon, int mode, double out[8]) {
    if (!out || !isfinite(jd) || !isfinite(lat) || !isfinite(lon) ||
        fabs(lat) >= 90 || fabs(lon) > 180)
        return VV_INVALID;
    double offset, theta, eps, dpsi;
    if (vv_get_ayanamsa(jd, mode, &offset)) return VV_INVALID;
    vv_true_frame(jd, lon, &theta, &eps, &dpsi);
    if (!isfinite(theta) || !isfinite(eps)) return VV_INVALID;
    const double th = theta / VV_RAD, f = lat * VV_RAD;
    const double asc = vv_ascendant_angle(theta, f, eps);
    const double mc = vv_wrap(atan2(sin(theta), cos(theta) * cos(eps)) / VV_RAD);
    const double co_lat = (lat >= 0 ? 90 - lat : -90 - lat) * VV_RAD;
    double vertex = asc1(th - 90, co_lat, eps);
    /* In the tropics keep the Vertex in the western half, as the
     * Ascendant is kept in the eastern half in the polar circles. */
    if (fabs(f) <= eps && vv_signed_angle(vertex - mc) > 0) vertex = vv_wrap(vertex + 180);
    const double values[8] = {
        asc, mc, th, vertex,
        asc1(th + 90, 0, eps),                  /* equatorial ascendant */
        asc1(th + 90, -f, eps),                 /* co-ascendant (Koch) */
        asc1(th + 90, co_lat, eps),             /* co-ascendant (Munkasey) */
        vv_wrap(asc1(th + 90, -f, eps) + 180),  /* polar ascendant (Munkasey) */
    };
    for (int i = 0; i < 8; ++i)
        out[i] = i == 2 ? vv_wrap(values[i]) : vv_wrap(values[i] - dpsi - offset);
    return VV_OK;
}

/* --- House position of a point ---------------------------------------- */

/* Equatorial direction of an ecliptic point of the true equinox (radians):
 * hour angle west of the meridian and declination. */
static void hour_angle_dec(double theta, double eps, double lon, double lat,
                           double *hour, double *dec) {
    const double l = lon * VV_RAD, b = lat * VV_RAD;
    const double x = cos(b) * cos(l);
    const double y = cos(b) * sin(l) * cos(eps) - sin(b) * sin(eps);
    const double z = cos(b) * sin(l) * sin(eps) + sin(b) * cos(eps);
    *hour = remainder(theta - atan2(y, x), 2 * VV_PI);
    *dec = asin(fmax(-1, fmin(1, z)));
}

/* Position from a semi-arc fraction (Placidus): 1 at rising, 10 at upper
 * culmination, 7 at setting, 4 at lower culmination. */
static int semi_arc_position(double hour, double dec, double lat, double *pos) {
    const double c = -tan(lat) * tan(dec);
    if (fabs(c) >= 1) return VV_UNDEFINED_HOUSES;
    const double day = acos(c), night = VV_PI - day;
    if (hour >= -day && hour <= 0) *pos = 10 - 3 * hour / day;
    else if (hour > 0 && hour <= day) *pos = 10 - 3 * hour / day;
    else if (hour > day) *pos = 7 - 3 * (hour - day) / night;
    else *pos = 4 - 3 * (hour + VV_PI) / night;
    return VV_OK;
}

/* Local frame: x to the upper meridian on the equator, y to the west
 * point, z to the north celestial pole. */
static void local_vector(double hour, double dec, double v[3]) {
    v[0] = cos(dec) * cos(hour);
    v[1] = cos(dec) * sin(hour);
    v[2] = sin(dec);
}

static double position_from_angle(double angle) {
    /* angle in degrees west of the upper meridian, 0 = cusp 10. */
    double p = 10 - angle / 30;
    while (p < 1) p += 12;
    while (p >= 13) p -= 12;
    return p;
}

VV_EXPORT int vv_house_position(double jd, double lat, double lon, int system,
                                double ecl_lon, double ecl_lat, double *pos) {
    if (!pos || !isfinite(jd) || !isfinite(lat) || !isfinite(lon) || fabs(lat) >= 90 ||
        fabs(lon) > 180 || !isfinite(ecl_lon) || !isfinite(ecl_lat) ||
        system < VV_WHOLE_SIGN || system >= VV_HOUSE_SYSTEM_COUNT)
        return VV_INVALID;
    double theta, eps, dpsi;
    vv_true_frame(jd, lon, &theta, &eps, &dpsi);
    const double phi = lat * VV_RAD;
    const double l_true = ecl_lon + dpsi;
    double hour, dec;
    hour_angle_dec(theta, eps, l_true, ecl_lat, &hour, &dec);
    double v[3];
    local_vector(hour, dec, v);
    /* North point of the horizon and zenith in the local frame. */
    const double north[3] = {-sin(phi), 0, cos(phi)}, zenith[3] = {cos(phi), 0, sin(phi)};
    switch (system) {
    case VV_PLACIDUS:
        return semi_arc_position(hour, dec, phi, pos);
    case VV_REGIOMONTANUS:
    case VV_CAMPANUS: {
        /* The position circle through the north and south points and the
         * point meets the equator (Regiomontanus) or the prime vertical
         * (Campanus); measure that meeting point from the meridian. */
        const double n[3] = {north[1] * v[2] - north[2] * v[1], north[2] * v[0] - north[0] * v[2],
                             north[0] * v[1] - north[1] * v[0]};
        double angle;
        if (system == VV_REGIOMONTANUS) {
            /* Equator normal is z: direction (n x z) projected. */
            double d[3] = {n[1], -n[0], 0};
            if (d[0] * v[0] + d[1] * v[1] + d[2] * v[2] < 0) { d[0] = -d[0]; d[1] = -d[1]; }
            angle = atan2(d[1], d[0]) / VV_RAD;
        } else {
            /* Prime vertical: the plane of the zenith and the west point;
             * its normal is the north point. */
            double d[3] = {n[1] * north[2] - n[2] * north[1], n[2] * north[0] - n[0] * north[2],
                           n[0] * north[1] - n[1] * north[0]};
            if (d[0] * v[0] + d[1] * v[1] + d[2] * v[2] < 0) { d[0] = -d[0]; d[1] = -d[1]; d[2] = -d[2]; }
            /* Angle along the prime vertical from the zenith towards west. */
            angle = atan2(d[1], d[0] * zenith[0] + d[2] * zenith[2]) / VV_RAD;
        }
        *pos = position_from_angle(angle);
        return VV_OK;
    }
    case VV_HORIZONTAL: {
        /* Verticals at 30° steps of azimuth. Orientation and origin come
         * from the cusps: the azimuths of cusps 1 and 2. */
        double cusps[12];
        const int status = vv_houses(jd, lat, lon, system, VV_TROPICAL, cusps);
        if (status) return status;
        double az[2];
        for (int i = 0; i < 2; ++i) {
            double h, d, c[3];
            hour_angle_dec(theta, eps, cusps[i] + dpsi, 0, &h, &d);
            local_vector(h, d, c);
            az[i] = atan2(-c[1], c[0] * north[0] + c[2] * north[2]) / VV_RAD;
        }
        const double point_az = atan2(-v[1], v[0] * north[0] + v[2] * north[2]) / VV_RAD;
        const double step = vv_signed_angle(az[1] - az[0]);
        double p = 1 + vv_wrap((point_az - az[0]) * (step < 0 ? -1 : 1)) / 30;
        *pos = p >= 13 ? p - 12 : p;
        return VV_OK;
    }
    case VV_MERIDIAN:
    case VV_CARTER: {
        /* Right-ascension systems: hour angle from the meridian (Carter
         * from the Ascendant's right ascension). */
        double angle = hour / VV_RAD;
        if (system == VV_CARTER) {
            const double asc = vv_ascendant_angle(theta, phi, eps);
            const double ra_asc = atan2(sin(asc * VV_RAD) * cos(eps), cos(asc * VV_RAD));
            double p = 1 + vv_wrap((theta - hour - ra_asc) / VV_RAD) / 30;
            *pos = p >= 13 ? p - 12 : p;
            return VV_OK;
        }
        *pos = position_from_angle(angle);
        return VV_OK;
    }
    case VV_ALCABITIUS: {
        /* Cusps are hour circles dividing the Ascendant degree's semi-arcs
         * in right ascension; the point goes by its own right ascension. */
        const double asc = vv_ascendant_angle(theta, phi, eps);
        const double asc_dec = asin(sin(asc * VV_RAD) * sin(eps));
        const double c = -tan(phi) * tan(asc_dec);
        if (fabs(c) >= 1) return VV_UNDEFINED_HOUSES;
        const double day = acos(c) / VV_RAD, night = 180 - day;
        const double o = vv_wrap(-hour / VV_RAD);    /* RA east of the meridian */
        if (o < day) *pos = 10 + 3 * o / day;
        else if (o < 180) *pos = 1 + 3 * (o - day) / night;
        else if (o < 180 + day) *pos = 4 + 3 * (o - 180) / day;
        else *pos = 7 + 3 * (o - 180 - day) / night;
        if (*pos >= 13) *pos -= 12;
        return VV_OK;
    }
    case VV_MORINUS: {
        /* Equator divided from RAMC + 90 and carried to the ecliptic along
         * circles through the ecliptic poles: the point counts by the
         * equator point of its own longitude. */
        const double l = l_true * VV_RAD;
        const double ra = atan2(sin(l), cos(l) * cos(eps));
        double p = 1 + vv_wrap((ra - theta) / VV_RAD - 90) / 30;
        *pos = p >= 13 ? p - 12 : p;
        return VV_OK;
    }
    case VV_KOCH:
    case VV_TOPOCENTRIC: {
        /* The house circles are oblique horizons: Koch at the observer's
         * pole for sidereal times shifted by steps of 30° plus a third of
         * the MC's ascensional difference; Topocentric shifted by 30° with
         * pole tangents falling by thirds. Find the circle through the
         * point (rising side in the east, setting side in the west). */
        const int east = hour < 0;
        double ad3 = 0;
        if (system == VV_KOCH) {
            const double mc = atan2(sin(theta), cos(theta) * cos(eps));
            const double decl = asin(sin(mc) * sin(eps));
            ad3 = asin(fmax(-1, fmin(1, tan(phi) * tan(decl)))) / 3;
        }
        double lo = -3, hi = 3, flo = 0;
        for (int iter = 0; iter < 100; ++iter) {
            const double x = iter == 0 ? lo : (lo + hi) / 2;
            const double pole = system == VV_KOCH ? phi : atan(tan(phi) * (1 - fabs(x) / 3));
            const double shift = system == VV_KOCH ? x * (30 * VV_RAD + ad3) : x * 30 * VV_RAD;
            const double c = -tan(pole) * tan(dec);
            if (fabs(c) >= 1) return VV_UNDEFINED_HOUSES;
            const double sa = acos(c);
            const double f = remainder(hour + shift + (east ? sa : -sa), 2 * VV_PI);
            if (iter == 0) { flo = f; continue; }
            if ((f < 0) == (flo < 0)) { lo = x; flo = f; } else hi = x;
        }
        const double x = (lo + hi) / 2;
        double p = (east ? 1 : 7) + x;
        while (p < 1) p += 12;
        while (p >= 13) p -= 12;
        *pos = p;
        return VV_OK;
    }
    case VV_KRUSINSKI: {
        /* House circles are hour circles through the divisions of the great
         * circle through the Ascendant and the zenith. */
        const double asc = vv_ascendant_angle(theta, phi, eps) * VV_RAD;
        double a[3] = {cos(asc), sin(asc) * cos(eps), sin(asc) * sin(eps)};
        const double z[3] = {cos(phi) * cos(theta), cos(phi) * sin(theta), sin(phi)};
        const double k = a[0] * z[0] + a[1] * z[1] + a[2] * z[2];
        double b[3] = {z[0] - k * a[0], z[1] - k * a[1], z[2] - k * a[2]};
        const double nb = sqrt(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]);
        if (!(nb > 1e-12)) return VV_UNDEFINED_HOUSES;
        for (int i = 0; i < 3; ++i) b[i] /= nb;
        const double ra = theta - hour;
        const double ca = (a[1] * cos(ra) - a[0] * sin(ra)), cb = (b[1] * cos(ra) - b[0] * sin(ra));
        double t = atan2(-ca, cb);
        const double px = a[0] * cos(t) + b[0] * sin(t), py = a[1] * cos(t) + b[1] * sin(t);
        if (px * cos(ra) + py * sin(ra) < 0) t += VV_PI;
        double p = 1 - t / VV_RAD / 30;
        while (p < 1) p += 12;
        while (p >= 13) p -= 12;
        *pos = p;
        return VV_OK;
    }
    case VV_APC:
    case VV_SUNSHINE: {
        /* The position circle through the north and south points and the
         * point meets the defining parallel (the Ascendant's, or the
         * Sun's) at an hour angle that the semi-arcs divide. */
        double pdec;
        if (system == VV_APC) {
            const double asc = vv_ascendant_angle(theta, phi, eps);
            pdec = asin(sin(asc * VV_RAD) * sin(eps));
        } else {
            double sun[3];
            if (vv_equatorial(jd, VV_SUN, sun)) return VV_INVALID;
            pdec = sun[1] * VV_RAD;
        }
        const double n[3] = {north[1] * v[2] - north[2] * v[1], north[2] * v[0] - north[0] * v[2],
                             north[0] * v[1] - north[1] * v[0]};
        /* n . (cos d cos h, cos d sin h, sin d) = 0 */
        const double r = hypot(n[0], n[1]) * cos(pdec);
        if (!(r > 1e-12)) return VV_UNDEFINED_HOUSES;
        const double c = -n[2] * sin(pdec) / r;
        if (fabs(c) > 1) return VV_UNDEFINED_HOUSES;
        const double psi = atan2(n[1], n[0]), delta = acos(c);
        double best = 0, best_dot = -2;
        for (int sgn = -1; sgn <= 1; sgn += 2) {
            const double h = psi + sgn * delta;
            const double d = cos(pdec) * cos(h) * v[0] + cos(pdec) * sin(h) * v[1] + sin(pdec) * v[2];
            if (d > best_dot) { best_dot = d; best = h; }
        }
        return semi_arc_position(remainder(best, 2 * VV_PI), pdec, phi, pos);
    }
    default: {
        /* Systems defined on the ecliptic: interpolate the longitude
         * between the cusps. */
        double cusps[12];
        const int status = vv_houses(jd, lat, lon, system, VV_TROPICAL, cusps);
        if (status) return status;
        for (int i = 0; i < 12; ++i) {
            const double start = cusps[i], span = vv_wrap(cusps[(i + 1) % 12] - start);
            const double offset = vv_wrap(ecl_lon - start);
            if (offset < span || (span == 0 && offset == 0)) {
                *pos = 1 + i + (span > 0 ? offset / span : 0);
                return VV_OK;
            }
        }
        return VV_INVALID;
    }
    }
}

VV_EXPORT int vv_gauquelin_sector(double jd, double lat, double lon, double ecl_lon,
                                  double ecl_lat, double *sector) {
    double pos;
    const int status = vv_house_position(jd, lat, lon, VV_PLACIDUS, ecl_lon, ecl_lat, &pos);
    if (status) return status;
    /* Placidus position: 13 rising, 10 culminating, 7 setting, 4 lower
     * culmination. Sectors run the other way from 1 at rising. */
    double s = 1 + (13 - pos) * 3;
    while (s < 1) s += 36;
    while (s >= 37) s -= 36;
    *sector = s;
    return VV_OK;
}

/* Gauquelin sector from the body's rising and setting (Swiss Ephemeris
 * methods 2-5): above the horizon 1 + 18 x (time since rising / day arc),
 * below it 19 + 18 x (time since setting / night arc). */
VV_EXPORT int vv_gauquelin_sector_rise(double jd, double lat, double lon, int body, int method,
                                       double *sector) {
    if (!sector || !isfinite(jd) || !isfinite(lat) || fabs(lat) >= 90 || !isfinite(lon) ||
        fabs(lon) > 180 || method < 2 || method > 5)
        return VV_INVALID;
    const int flags = (method == 2 || method == 4 ? VV_NO_REFRACTION : 0) |
                      (method == 2 || method == 3 ? VV_DISC_CENTER : 0);
    /* The last rising and setting at or before jd, and the next ones. */
    double last[2] = {NAN, NAN}, next[2] = {NAN, NAN};
    for (int which = 0; which < 2; ++which) {
        const int event = which == 0 ? VV_RISE : VV_SET;
        double t = jd - 2.5, found;
        for (int i = 0; i < 8; ++i) {
            const int status = vv_rise_transit(t, lat, lon, body, event, 0, flags, &found);
            if (status == VV_INVALID) return VV_INVALID;
            if (status) {
                t += 1.2;
                if (t > jd + 2.5) break;
                continue;
            }
            if (found <= jd) {
                last[which] = found;
                t = found + 0.01;
            } else {
                next[which] = found;
                break;
            }
        }
    }
    if (!isnan(last[0]) && (isnan(last[1]) || last[0] > last[1])) {
        if (isnan(next[1])) return VV_NO_EVENT;
        *sector = 1 + 18 * (jd - last[0]) / (next[1] - last[0]);
    } else {
        if (isnan(last[1]) || isnan(next[0])) return VV_NO_EVENT;
        *sector = 19 + 18 * (jd - last[1]) / (next[0] - last[1]);
    }
    return VV_OK;
}
