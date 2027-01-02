#include "internal.h"

#include "saros_table.h"
#include <math.h>
#include <stddef.h>
#include <stdlib.h>

typedef double (*measure)(double jd, const void *context);

typedef struct {
    int first, second;
    double angle;
} angular_query;

static int valid_span(double start, double end) {
    return isfinite(start) && isfinite(end) && start <= end;
}

static double bisect(measure f, const void *context, double a, double b) {
    double left = f(a, context);
    if (left == 0) return a;
    if (f(b, context) == 0) return b;
    while (b - a > 1e-7) {
        const double m = (a + b) / 2;
        const double value = f(m, context);
        if (value == 0) return m;
        if (signbit(value) == signbit(left)) {
            a = m;
            left = value;
        } else {
            b = m;
        }
    }
    return (a + b) / 2;
}

static int next_zero(measure f, const void *context, double start, double end,
                     double step, int angle, double *event) {
    if (!event || !valid_span(start, end)) return VV_INVALID;
    double a = start, left = f(a, context);
    if (!isfinite(left)) return VV_INVALID;
    if (left == 0) {
        *event = start;
        return VV_OK;
    }
    while (a < end) {
        const double b = fmin(a + step, end);
        const double right = f(b, context);
        if (!isfinite(right)) return VV_INVALID;
        if ((!angle || fabs(right - left) < 180) &&
            (right == 0 || signbit(left) != signbit(right))) {
            *event = bisect(f, context, a, b);
            return VV_OK;
        }
        a = b;
        left = right;
    }
    return VV_NO_EVENT;
}

static double angular_separation(double jd, const void *context) {
    const angular_query *q = context;
    vv_position_result a, b;
    if (vv_position(jd, q->first, &a) || vv_position(jd, q->second, &b)) return NAN;
    return vv_signed_angle(a.longitude - b.longitude - q->angle);
}

VV_EXPORT int vv_next_alignment(int first, int second, double angle,
                                double start, double end, double *event) {
    if (first == second || !isfinite(angle)) return VV_INVALID;
    const angular_query query = {first, second, vv_wrap(angle)};
    return next_zero(angular_separation, &query, start, end, 0.25, 1, event);
}

/* Largest terms in the nutation in longitude, in arcseconds.
 * Angles are mean longitude of Sun and Moon and mean lunar node. */
static double nutation_longitude(double jd) {
    const double t = (vv_terrestrial(jd) - VV_J2000) / 36525;
    const double solar = VV_RAD * vv_wrap(280.4665 + 36000.7698 * t);
    const double lunar = VV_RAD * vv_wrap(218.3165 + 481267.8813 * t);
    const double node = VV_RAD * vv_wrap(125.04452 - 1934.136261 * t);
    return (-17.20 * sin(node) - 1.32 * sin(2 * solar) -
            0.23 * sin(2 * lunar) + 0.21 * sin(2 * node)) / 3600;
}

static double season_angle(double jd, const void *context) {
    vv_position_result p;
    if (vv_position(jd, VV_SUN, &p)) return NAN;
    return vv_signed_angle(p.longitude + nutation_longitude(jd) - *(const double *)context);
}

VV_EXPORT int vv_next_season(double longitude, double start, double end, double *event) {
    if (!isfinite(longitude)) return VV_INVALID;
    return next_zero(season_angle, &longitude, start, end, 1, 1, event);
}

typedef struct {
    int body, flags, mode;
    double longitude;
} crossing_query;

static double crossing_angle(double jd, const void *context) {
    const crossing_query *q = context;
    double out[6];
    if (vv_calc(jd, q->body, q->flags, q->mode, out)) return NAN;
    return vv_signed_angle(out[0] - q->longitude);
}

VV_EXPORT int vv_next_crossing(int body, double longitude, int flags, int mode, double start,
                               double end, double out[2]) {
    const int not_longitude = VV_FLG_EQUATORIAL | VV_FLG_XYZ | VV_FLG_ICRF;
    if (!out || !isfinite(longitude) || (flags & not_longitude) || !valid_span(start, end))
        return VV_INVALID;
    const crossing_query q = {body, flags & ~VV_FLG_SPEED, mode, vv_wrap(longitude)};
    double probe[6];
    if (vv_calc(start, body, q.flags, mode, probe)) return VV_INVALID;
    /* Steps short enough that a retrograde loop cannot cross the target
     * twice between two samples: the Moon moves up to 15 degrees a day,
     * the rest at most 2 (geocentric Mercury) or less. */
    const double step = (body == VV_MOON && !(flags & (VV_FLG_HELIOCENTRIC | VV_FLG_BARYCENTRIC)))
                            ? 0.25 : 1;
    double event;
    const int status = next_zero(crossing_angle, &q, start, end, step, 1, &event);
    if (status) return status;
    double at[6];
    if (vv_calc(event, body, q.flags | VV_FLG_SPEED, mode, at)) return VV_INVALID;
    out[0] = event;
    out[1] = at[3];
    return VV_OK;
}

static double lunar_radial_rate(double jd, const void *unused) {
    (void)unused;
    vv_position_result a, b;
    if (vv_position(jd - .012, VV_MOON, &a) || vv_position(jd + .012, VV_MOON, &b))
        return NAN;
    return b.distance_au - a.distance_au;
}

VV_EXPORT int vv_next_lunar_apsis(int apogee, double start, double end,
                                  double *event, double *distance_au) {
    if ((apogee != 0 && apogee != 1) || !event || !distance_au ||
        !valid_span(start, end)) return VV_INVALID;
    while (start <= end) {
        double jd;
        const int status = next_zero(lunar_radial_rate, NULL, start, end, .25, 0, &jd);
        if (status) return status;
        const double later = lunar_radial_rate(jd + .03, NULL);
        if (!isfinite(later)) return VV_INVALID;
        if ((later < 0) == apogee) {
            vv_position_result moon;
            if (vv_position(jd, VV_MOON, &moon)) return VV_INVALID;
            *event = jd;
            *distance_au = moon.distance_au;
            return VV_OK;
        }
        start = jd + .001;
    }
    return VV_NO_EVENT;
}

/* Derivative at the shared knot of two intervals. The weighted
 * harmonic mean preserves the shape of each sampled coordinate. */
static double apsis_slope(double left_width, double right_width, double left, double right) {
    if (left == 0 || right == 0 || signbit(left) != signbit(right)) return 0;
    const double a = 2 * right_width + left_width, b = right_width + 2 * left_width;
    return (a + b) / (a / left + b / right);
}

static double interpolate_apsis(const double times[4], const double values[4], double jd) {
    const double h0 = times[1] - times[0], h1 = times[2] - times[1], h2 = times[3] - times[2];
    const double d0 = (values[1] - values[0]) / h0, d1 = (values[2] - values[1]) / h1;
    const double d2 = (values[3] - values[2]) / h2;
    const double m1 = apsis_slope(h0, h1, d0, d1), m2 = apsis_slope(h1, h2, d1, d2);
    const double t = (jd - times[1]) / h1, u = 1 - t;
    return u * u * ((1 + 2 * t) * values[1] + t * h1 * m1) +
           t * t * ((1 + 2 * u) * values[2] - u * h1 * m2);
}

/* Keep the search inside the same usable ephemeris when the nominal
 * window extends past a data boundary. The end probe also leaves room
 * for vv_next_lunar_apsis to classify the last extremum. */
static double limit_apsis_search(double edge, double center, double probe_after) {
    if (isfinite(lunar_radial_rate(edge + probe_after, NULL))) return edge;
    double outside = edge, inside = center;
    for (int i = 0; i < 14; ++i) {
        const double middle = (outside + inside) / 2;
        if (isfinite(lunar_radial_rate(middle + probe_after, NULL))) inside = middle;
        else outside = middle;
    }
    return inside;
}

VV_EXPORT int vv_interpolated_lunar_apsis(double jd, int apogee, double out[3]) {
    if (!out || !isfinite(jd) || (apogee != 0 && apogee != 1)) return VV_INVALID;
    double times[4];
    int before = 0, after = 0;
    /* Two anomalistic months to either side, with margin for perturbations. */
    if (!isfinite(lunar_radial_rate(jd, NULL))) {
        vv_position_result moon;
        return vv_position(jd, VV_MOON, &moon) == VV_OK ? VV_NO_EVENT : VV_INVALID;
    }
    const double first = limit_apsis_search(jd - 65, jd, 0);
    const double end = limit_apsis_search(jd + 65, jd, .03);
    for (double start = first; start < end && after < 2;) {
        double event, distance;
        const int status = vv_next_lunar_apsis(apogee, start, end, &event, &distance);
        if (status == VV_INVALID) {
            vv_position_result moon;
            return vv_position(jd, VV_MOON, &moon) == VV_OK ? VV_NO_EVENT : VV_INVALID;
        }
        if (status != VV_OK) break;
        if (event < jd) {
            if (before == 2) {
                times[0] = times[1];
                times[1] = event;
            } else times[before++] = event;
        } else times[2 + after++] = event;
        start = event + 0.001;
        if (start <= event) return VV_INVALID;
    }
    if (before != 2 || after != 2) return VV_NO_EVENT;
    double coordinates[3][4];
    for (int i = 0; i < 4; ++i) {
        vv_position_result moon;
        if (vv_position(times[i], VV_MOON, &moon)) return VV_INVALID;
        coordinates[0][i] = i ? coordinates[0][i - 1] +
                                 vv_signed_angle(moon.longitude - coordinates[0][i - 1]) : moon.longitude;
        coordinates[1][i] = moon.latitude;
        coordinates[2][i] = moon.distance_au;
    }
    out[0] = vv_wrap(interpolate_apsis(times, coordinates[0], jd));
    out[1] = interpolate_apsis(times, coordinates[1], jd);
    out[2] = interpolate_apsis(times, coordinates[2], jd);
    return VV_OK;
}

typedef struct { double x, y, z; } vector;
static const double sun_radius = 695700;
static const double moon_radius = 1737.4;
static const double earth_radius = 6378.137;
static const double earth_polar_radius = 6356.752314245;

static vector scale(vector v, double factor) {
    return (vector){v.x * factor, v.y * factor, v.z * factor};
}

static vector subtract(vector a, vector b) {
    return (vector){a.x - b.x, a.y - b.y, a.z - b.z};
}

static vector sum(vector a, vector b) {
    return (vector){a.x + b.x, a.y + b.y, a.z + b.z};
}

static double dot(vector a, vector b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static double norm(vector v) {
    return sqrt(dot(v, v));
}

static vector cross(vector a, vector b) {
    return (vector){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
                    a.x * b.y - a.y * b.x};
}

static vector sphere(double lon, double lat, double radius) {
    return scale((vector){cos(lat) * cos(lon), cos(lat) * sin(lon), sin(lat)}, radius);
}

static vector ecliptic_vector(vv_position_result p) {
    return sphere(p.longitude * VV_RAD, p.latitude * VV_RAD, p.distance_au * VV_AU_KM);
}

static vector observer_ecliptic(double jd, vv_observer observer, double height, int zenith) {
    const double theta = vv_local_sidereal_time(jd, observer.longitude);
    const double phi = observer.latitude * VV_RAD;
    vector equatorial = sphere(theta, phi, 1);
    if (!zenith) {
        const double eccentricity2 = 0.00669437999014;
        const double prime_vertical = earth_radius / sqrt(1 - eccentricity2 * sin(phi) * sin(phi));
        equatorial.x *= prime_vertical + height / 1000;
        equatorial.y *= prime_vertical + height / 1000;
        equatorial.z *= prime_vertical * (1 - eccentricity2) + height / 1000;
    }
    const double eps = vv_obliquity(vv_terrestrial(jd));
    return (vector){equatorial.x, equatorial.y * cos(eps) + equatorial.z * sin(eps),
                    equatorial.z * cos(eps) - equatorial.y * sin(eps)};
}

typedef struct {
    int type, body;
    const vv_observer *observer;
    int topocentric_transit;
    double height, horizon;
} eclipse_query;

typedef struct {
    double separation, outer, inner, signed_inner, altitude, lunar_distance;
} geometry;

static int geometric_event(double jd, const eclipse_query *q, geometry *g) {
    vv_position_result solar, secondary;
    if (vv_position(jd, VV_SUN, &solar) || vv_position(jd, q->body, &secondary))
        return VV_INVALID;
    const vector sun = ecliptic_vector(solar), occulter = ecliptic_vector(secondary);
    const double sun_distance = norm(sun);
    g->altitude = NAN;
    const vector offset = q->observer
        ? observer_ecliptic(jd, *q->observer, q->height, 0) : (vector){0, 0, 0};
    if (q->type == VV_LUNAR_ECLIPSE) {
        const vector axis = scale(sun, -1 / sun_distance);
        const double along = dot(occulter, axis);
        if (along <= 0) return VV_NO_EVENT;
        g->separation = norm(subtract(occulter, scale(axis, along)));
        g->lunar_distance = norm(occulter);
        const double shadow_earth = earth_radius * 1.01;
        g->outer = shadow_earth + (sun_radius + shadow_earth) * along / sun_distance + moon_radius;
        g->inner = shadow_earth - (sun_radius - shadow_earth) * along / sun_distance;
        g->signed_inner = g->inner - moon_radius;
    } else if (q->type == VV_SOLAR_ECLIPSE && !q->observer) {
        const vector ray = subtract(occulter, sun);
        const double length = norm(ray);
        const vector axis = scale(ray, 1 / length);
        const double along = -dot(occulter, axis);
        if (along <= 0) return VV_NO_EVENT;
        g->separation = norm(subtract(occulter, scale(axis, -along)));
        /* For classification project the oblate Earth onto the plane
         * normal to the shadow axis. Scale only the polar coordinate
         * when finding the axis entry point (distances stay in km). */
        const double eps = vv_obliquity(vv_terrestrial(jd));
        const vector pole = {0, sin(eps), cos(eps)};
        const double ratio = earth_radius / earth_polar_radius;
        const double k = ratio * ratio - 1;
        const vector foot = sum(occulter, scale(axis, along));
        const double h = dot(foot, pole), p = dot(axis, pole);
        const double a = 1 + k * p * p;
        const double offset = -k * h * p / a;
        const double d2 = dot(foot, foot);
        const double scaled2 = d2 + k * h * h / a;
        const double chord2 = (earth_radius * earth_radius - scaled2) / a;
        const double near_surface = along + offset - sqrt(fmax(0, chord2));
        const double limb = scaled2 > 0 ? earth_radius * sqrt(d2 / scaled2) : earth_radius;
        /* Conventional mean limbs for global type, including hybrid
         * transitions. Local contacts keep the physical radii above. */
        const double mean_moon = 1738.0, mean_sun = 696000.0;
        const double penumbra = (mean_sun + mean_moon) / length;
        g->outer = limb + (mean_moon + penumbra * (along + offset)) / sqrt(1 - penumbra * penumbra);
        const double slope = (mean_sun - mean_moon) / length;
        g->signed_inner = (mean_moon - slope * near_surface) / sqrt(1 - slope * slope);
        g->inner = limb + fabs(g->signed_inner);
    } else {
        /* Solar eclipses and explicitly local transits use topocentric
         * contacts. The legacy transit search uses geocentric contacts. */
        const vector contact_offset = q->type == VV_SOLAR_ECLIPSE || q->topocentric_transit
            ? offset : (vector){0, 0, 0};
        const vector a = subtract(sun, contact_offset), b = subtract(occulter, contact_offset);
        const double d1 = norm(a), d2 = norm(b);
        if (d2 >= d1) return VV_NO_EVENT;
        const double radius = q->type == VV_SOLAR_ECLIPSE ? moon_radius :
                              q->body == VV_MERCURY ? 2439.7 : 6051.8;
        const double rs = asin(sun_radius / d1), rb = asin(radius / d2);
        g->separation = atan2(norm(cross(a, b)), dot(a, b));
        g->outer = rs + rb;
        g->inner = fabs(rb - rs);
        g->signed_inner = rb - rs;
    }
    if (q->observer) {
        const vector point = q->type == VV_LUNAR_ECLIPSE ? occulter : sun;
        const vector topocentric = subtract(point, offset);
        const double distance = norm(topocentric);
        const double sine = dot(topocentric, observer_ecliptic(jd, *q->observer, 0, 1)) / distance;
        g->altitude = asin(fmax(-1, fmin(1, sine))) / VV_RAD;
        if (isfinite(q->horizon)) {
            const double radius = q->type == VV_LUNAR_ECLIPSE ? moon_radius : sun_radius;
            g->altitude += asin(radius / distance) / VV_RAD + 34.0 / 60;
        }
    }
    return VV_OK;
}

static double eclipse_separation(double jd, const void *context) {
    const eclipse_query *query = context;
    geometry g;
    const int status = geometric_event(jd, query, &g);
    if (status != VV_OK) return status == VV_NO_EVENT ? INFINITY : NAN;
    /* At lunar maximum minimize the apparent angular offset from the
     * shadow axis. Contacts still use the linear shadow geometry. */
    return query->type == VV_LUNAR_ECLIPSE ? g.separation / g.lunar_distance : g.separation;
}

static double eclipse_contact(double jd, const void *context) {
    geometry g;
    const int status = geometric_event(jd, context, &g);
    return status == VV_OK ? g.separation - g.outer : status == VV_NO_EVENT ? INFINITY : NAN;
}

/* The phase search establishes the syzygy. A grid finds the basin of the
 * deepest minimum before refining it. This accommodates local parallax. */
static double eclipse_peak(double phase, const eclipse_query *q) {
    const double step = 1.0 / 48;
    double best = phase;
    double value = INFINITY;
    for (int i = -36; i <= 36; ++i) {
        const double jd = phase + i * step;
        const double measure = eclipse_separation(jd, q);
        if (isnan(measure)) return NAN;
        if (measure < value) {
            best = jd;
            value = measure;
        }
    }
    double lo = best - step, hi = best + step;
    while (hi - lo > 1e-7) {
        const double a = lo + (hi - lo) / 3, b = hi - (hi - lo) / 3;
        if (eclipse_separation(a, q) <= eclipse_separation(b, q)) hi = b;
        else lo = a;
    }
    return (lo + hi) / 2;
}

static double eclipse_edge(double peak, int direction, const eclipse_query *q) {
    double within = peak;
    for (int i = 1; i <= 72; ++i) {
        const double next = peak + direction * i / 96.0;
        const double edge = eclipse_contact(next, q);
        if (isnan(edge)) return NAN;
        if (edge >= 0)
            return bisect(eclipse_contact, q, fmin(within, next), fmax(within, next));
        within = next;
    }
    return NAN;
}

static int is_visible(const vv_event_result *event, const eclipse_query *q) {
    if (!q->observer) return -1;
    const double limit = isfinite(q->horizon) ? q->horizon : -0.833;
    for (int i = 0; i <= 144; ++i) {
        geometry g;
        const double jd = event->start + (event->end - event->start) * i / 144;
        if (geometric_event(jd, q, &g) == VV_OK && g.altitude > limit) return 1;
    }
    return 0;
}

static int shadow_intersection(double jd, vv_observer *site);

static int global_solar_kind(const vv_event_result *event) {
    vv_observer site;
    if (shadow_intersection(event->peak, &site) != VV_OK) return event->kind;
    for (int edge = 0; edge < 2; ++edge) {
        double outside = edge == 0 ? event->start : event->end;
        double inside = event->peak;
        while (fabs(outside - inside) > 1e-7) {
            const double mid = (outside + inside) / 2;
            if (shadow_intersection(mid, &site) == VV_OK) inside = mid;
            else outside = mid;
        }
        if (shadow_intersection(inside, &site) != VV_OK) continue;
        const eclipse_query q = {VV_SOLAR_ECLIPSE, VV_MOON, NULL, 0, 0, NAN};
        geometry g;
        if (geometric_event(inside, &q, &g) == VV_OK) {
            const int kind = g.signed_inner < 0 ? VV_ANNULAR : VV_TOTAL;
            if (kind != event->kind) return VV_HYBRID;
        }
    }
    return event->kind;
}

static int next_event(int type, int body, double start, double end,
                      const vv_observer *observer, double height, double horizon,
                      int topocentric_transit, vv_event_result *out) {
    if (!out || !valid_span(start, end) || type < VV_SOLAR_ECLIPSE || type > VV_SOLAR_TRANSIT)
        return VV_INVALID;
    if (observer && (!isfinite(observer->latitude) || !isfinite(observer->longitude) ||
                     fabs(observer->latitude) >= 90 || fabs(observer->longitude) > 180))
        return VV_INVALID;
    if (type != VV_SOLAR_TRANSIT) body = VV_MOON;
    if (type == VV_SOLAR_TRANSIT && body != VV_MERCURY && body != VV_VENUS) return VV_INVALID;
    const eclipse_query query = {type, body, observer, topocentric_transit, height, horizon};
    const double angle = type == VV_LUNAR_ECLIPSE ? 180 : 0;
    double cursor = start - .8;
    while (cursor <= end + .8) {
        double phase;
        const int status = vv_next_alignment(body, VV_SUN, angle, cursor, end + .8, &phase);
        if (status) return status;
        const double peak = eclipse_peak(phase, &query);
        geometry g;
        const int geometry_status = geometric_event(peak, &query, &g);
        if (!isfinite(peak) || geometry_status == VV_INVALID) return VV_INVALID;
        if (geometry_status == VV_OK && g.separation < g.outer && peak >= start && peak <= end) {
            vv_event_result event = {
                eclipse_edge(peak, -1, &query), peak, eclipse_edge(peak, 1, &query), VV_PARTIAL, -1
            };
            if (!isfinite(event.start) || !isfinite(event.end)) return VV_INVALID;
            if (type == VV_LUNAR_ECLIPSE) {
                if (g.separation < g.signed_inner) event.kind = VV_TOTAL;
                else if (g.separation >= g.inner + moon_radius) event.kind = VV_PENUMBRAL;
            } else if (type == VV_SOLAR_TRANSIT) {
                event.kind = VV_TRANSIT;
            } else if (g.separation < g.inner) {
                event.kind = g.signed_inner >= 0 ? VV_TOTAL : VV_ANNULAR;
            }
            if (type == VV_SOLAR_ECLIPSE && !observer && event.kind != VV_PARTIAL)
                event.kind = global_solar_kind(&event);
            event.visible = is_visible(&event, &query);
            *out = event;
            return VV_OK;
        }
        cursor = phase + .02;
    }
    return VV_NO_EVENT;
}

VV_EXPORT int vv_next_event(int type, int body, double start, double end,
                            const vv_observer *observer, vv_event_result *out) {
    return next_event(type, body, start, end, observer, 0, NAN, 0, out);
}

VV_EXPORT int vv_next_event_at_site(int type, int body, double start, double end,
                                   double lat, double lon, double height, double horizon,
                                   double out[5]) {
    if (!out || !isfinite(height) || height <= -1000 * earth_polar_radius ||
        !isfinite(horizon) || fabs(horizon) > 90) return VV_INVALID;
    const vv_observer observer = {lat, lon};
    vv_event_result event;
    const int status = next_event(type, body, start, end, &observer, height, horizon, 1, &event);
    if (status) return status;
    out[0] = event.start;
    out[1] = event.peak;
    out[2] = event.end;
    out[3] = event.kind;
    out[4] = event.visible;
    return VV_OK;
}

typedef struct {
    const double *samples, *epochs;
    int sample_count, epoch_count;
} limb_series;

typedef struct {
    eclipse_query eclipse;
    int phase;
    limb_series limb;
} contact_query;

typedef struct {
    const double *before, *after;
    double fraction;
} limb_slice;

static limb_slice limb_at(const limb_series *series, double jd) {
    if (!series->epochs) return (limb_slice){series->samples, series->samples, 0};
    int lo = 0, hi = series->epoch_count - 1;
    while (hi - lo > 1) {
        const int middle = lo + (hi - lo) / 2;
        if (jd < series->epochs[middle]) hi = middle;
        else lo = middle;
    }
    const double f = (jd - series->epochs[lo]) / (series->epochs[hi] - series->epochs[lo]);
    return (limb_slice){series->samples + lo * series->sample_count,
                        series->samples + hi * series->sample_count, f};
}

static double limb_offset(limb_slice slice, int sample) {
    return slice.before[sample] + slice.fraction * (slice.after[sample] - slice.before[sample]);
}

static double profile_sample(const double *profile, int count, double angle) {
    const double position = vv_wrap(angle / VV_RAD) * count / 360;
    const int lo = (int)position % count;
    const int hi = (lo + 1) % count;
    return profile[lo] + (position - floor(position)) * (profile[hi] - profile[lo]);
}

static vector limb_direction(vector centre, vector north, vector east, double angle,
                             double radius, double distance) {
    const double sine = radius / distance;
    const vector tangent = sum(scale(north, cos(angle)), scale(east, sin(angle)));
    return sum(scale(centre, sqrt(1 - sine * sine)), scale(tangent, sine));
}

typedef struct {
    vector sun, moon, north, east;
    double radius, distance;
} limb_sky;

static int local_limb_sky(double jd, const vv_observer *site, double height, limb_sky *sky) {
    vv_position_result solar, lunar;
    if (vv_position(jd, VV_SUN, &solar) || vv_position(jd, VV_MOON, &lunar)) return VV_INVALID;
    const vector offset = observer_ecliptic(jd, *site, height, 0);
    const vector a = subtract(ecliptic_vector(solar), offset);
    const vector b = subtract(ecliptic_vector(lunar), offset);
    const double ds = norm(a), dm = norm(b);
    if (!(ds > sun_radius) || !(dm > moon_radius + 50) || dm >= ds) return VV_INVALID;
    const vector sun = scale(a, 1 / ds), moon = scale(b, 1 / dm);
    const double eps = vv_obliquity(vv_terrestrial(jd));
    const vector axis = cross((vector){0, sin(eps), cos(eps)}, moon);
    const double axis_length = norm(axis);
    if (!(axis_length > 0)) return VV_INVALID;
    const vector east = scale(axis, 1 / axis_length);
    *sky = (limb_sky){sun, moon, cross(moon, east), east, asin(sun_radius / ds), dm};
    return VV_OK;
}

/* The apparent lunar polygon is joined by short great-circle arcs. The
 * closest and farthest boundary points from the Sun determine whether the
 * two discs intersect or one contains the other. */
static double limb_clearance(double jd, const contact_query *query) {
    const eclipse_query *q = &query->eclipse;
    limb_sky sky;
    if (local_limb_sky(jd, q->observer, q->height, &sky)) return NAN;
    const vector sun = sky.sun, moon = sky.moon, north = sky.north, east = sky.east;
    const double rs = sky.radius, dm = sky.distance;
    const double angle = atan2(dot(sun, east), dot(sun, north));
    const double separation = atan2(norm(cross(sun, moon)), dot(sun, moon));
    const limb_slice slice = limb_at(&query->limb, jd);
    const int count = query->limb.sample_count;
    const double before = profile_sample(slice.before, count, angle);
    const double after = profile_sample(slice.after, count, angle);
    const double local_radius = moon_radius + (before + slice.fraction * (after - before)) / 1000;
    const int inside = separation <= asin(local_radius / dm);
    const double step = 2 * VV_PI / count;
    const vector first = limb_direction(moon, north, east, 0, moon_radius + limb_offset(slice, 0) / 1000, dm);
    vector previous = first;
    double nearest = dot(first, sun), farthest = nearest;
    for (int i = 1; i <= count; ++i) {
        const vector next = i == count ? first :
            limb_direction(moon, north, east, i * step, moon_radius + limb_offset(slice, i) / 1000, dm);
        const double a_dot = dot(previous, sun), b_dot = dot(next, sun);
        nearest = fmax(nearest, b_dot);
        farthest = fmin(farthest, b_dot);
        const double cosine = dot(previous, next);
        const vector tangent = subtract(next, scale(previous, cosine));
        const double sine = norm(tangent), forward = dot(tangent, sun) / sine;
        if (forward > 0 && forward * cosine <= a_dot * sine)
            nearest = fmax(nearest, hypot(a_dot, forward));
        previous = next;
    }
    const double near_angle = acos(fmin(1, fmax(-1, nearest)));
    if (query->phase != 2) return (inside ? -near_angle : near_angle) - rs;
    const double far_angle = acos(fmin(1, fmax(-1, farthest)));
    return fmin(rs + (inside ? -near_angle : near_angle), far_angle - rs);
}

static double phase_clearance(double jd, const void *context) {
    const contact_query *q = context;
    if (q->limb.samples) return limb_clearance(jd, q);
    geometry g;
    const int status = geometric_event(jd, &q->eclipse, &g);
    if (status != VV_OK) return status == VV_NO_EVENT ? INFINITY : NAN;
    if (q->phase == 2)
        return g.separation - (q->eclipse.type == VV_LUNAR_ECLIPSE ? g.signed_inner : g.inner);
    if (q->phase == 1 && q->eclipse.type == VV_LUNAR_ECLIPSE)
        return g.separation - g.inner - moon_radius;
    return g.separation - g.outer;
}

static double phase_edge(double peak, int direction, const contact_query *q) {
    double within = peak;
    const int dynamic = q->limb.epochs != NULL;
    const double step = dynamic ? (q->phase == 2 ? 2.0 : 60.0) / 86400 : 1.0 / 192;
    const double limit = dynamic ? q->limb.epochs[direction < 0 ? 0 : q->limb.epoch_count - 1]
                                 : peak + direction * 0.5;
    for (int i = 1; within != limit; ++i) {
        const double candidate = dynamic ? peak + direction * i * step : peak + direction * i / 192.0;
        const double next = direction < 0 ? fmax(limit, candidate) : fmin(limit, candidate);
        if (next == within) return NAN;
        const double clearance = phase_clearance(next, q);
        if (isnan(clearance)) return NAN;
        if (clearance >= 0)
            return bisect(phase_clearance, q, fmin(within, next), fmax(within, next));
        within = next;
    }
    return NAN;
}

static int event_contacts(int type, int body, double peak, const vv_observer *observer,
                          double height, limb_series limb, double out[6]) {
    if (!out || !isfinite(peak) || type < VV_SOLAR_ECLIPSE || type > VV_SOLAR_TRANSIT ||
        (type == VV_SOLAR_ECLIPSE && !observer)) return VV_INVALID;
    if (observer && (!isfinite(observer->latitude) || !isfinite(observer->longitude) ||
                     fabs(observer->latitude) >= 90 || fabs(observer->longitude) > 180))
        return VV_INVALID;
    if (type != VV_SOLAR_TRANSIT) body = VV_MOON;
    if (type == VV_SOLAR_TRANSIT && body != VV_MERCURY && body != VV_VENUS) return VV_INVALID;
    const eclipse_query eclipse = {type, body, observer, 1, height, NAN};
    /* Re-centre a transit for positions using topocentric contacts. */
    if (type == VV_SOLAR_TRANSIT && observer) peak = eclipse_peak(peak, &eclipse);
    const int first_phase = type == VV_LUNAR_ECLIPSE ? 0 : 1;
    contact_query query = {eclipse, first_phase, limb};
    const double outer = phase_clearance(peak, &query);
    if (isnan(outer)) return VV_INVALID;
    if (outer >= 0) return VV_NO_EVENT;
    for (int i = 0; i < 6; ++i) out[i] = NAN;
    for (int phase = first_phase; phase < 3; ++phase) {
        query.phase = phase;
        if (phase_clearance(peak, &query) >= 0) continue;
        out[phase * 2] = phase_edge(peak, -1, &query);
        out[phase * 2 + 1] = phase_edge(peak, 1, &query);
        if (!isfinite(out[phase * 2]) || !isfinite(out[phase * 2 + 1])) return VV_INVALID;
    }
    return VV_OK;
}

VV_EXPORT int vv_event_contacts(int type, int body, double peak,
                                const vv_observer *observer, double out[6]) {
    return event_contacts(type, body, peak, observer, 0, (limb_series){0}, out);
}

VV_EXPORT int vv_event_contacts_at_site(int type, int body, double peak,
                                       double lat, double lon, double height, double out[6]) {
    if (!isfinite(height) || height <= -1000 * earth_polar_radius) return VV_INVALID;
    const vv_observer observer = {lat, lon};
    return event_contacts(type, body, peak, &observer, height, (limb_series){0}, out);
}

static int valid_profile(const double *values, int count, double limit) {
    if (count == 0) return !values;
    if (!values || count < 8 || count > 4096) return 0;
    for (int i = 0; i < count; ++i)
        if (!isfinite(values[i]) || fabs(values[i]) > limit) return 0;
    return 1;
}

static int solar_contacts_profile(double peak, double lat, double lon, double height,
                                  limb_series limb, const double *horizon,
                                  int horizon_count, double out[5]) {
    if (!out || !isfinite(height) || height <= -1000 * earth_polar_radius ||
        !valid_profile(horizon, horizon_count, 90))
        return VV_INVALID;
    const vv_observer observer = {lat, lon};
    double times[6];
    const int status = event_contacts(VV_SOLAR_ECLIPSE, VV_MOON, peak, &observer,
                                      height, limb, times);
    if (status) return status;
    int visible = 0;
    const double contacts[4] = {times[2], times[4], times[5], times[3]};
    for (int i = 0; i < 4; ++i) {
        const double jd = contacts[i];
        if (!isfinite(jd)) continue;
        vv_position_result solar;
        if (vv_position(jd, VV_SUN, &solar)) return VV_INVALID;
        const vector sun = subtract(ecliptic_vector(solar), observer_ecliptic(jd, observer, height, 0));
        const vector zenith = observer_ecliptic(jd, observer, 0, 1);
        const vv_observer east_site = {0, lon + 90};
        const vector east = observer_ecliptic(jd, east_site, 0, 1);
        const vector north = cross(zenith, east);
        const double az = atan2(dot(sun, east), dot(sun, north));
        const double altitude = atan2(dot(sun, zenith), hypot(dot(sun, east), dot(sun, north))) / VV_RAD;
        const double upper_limb = altitude + asin(sun_radius / norm(sun)) / VV_RAD + 34.0 / 60;
        const double skyline = horizon ? profile_sample(horizon, horizon_count, az) : 0;
        if (upper_limb > skyline) visible |= 1 << i;
    }
    for (int i = 0; i < 4; ++i) out[i] = contacts[i];
    out[4] = visible;
    return VV_OK;
}

VV_EXPORT int vv_solar_contacts_profile(double peak, double lat, double lon, double height,
                                       const double *limb, int limb_count,
                                       const double *horizon, int horizon_count, double out[5]) {
    if (!valid_profile(limb, limb_count, 50000)) return VV_INVALID;
    return solar_contacts_profile(peak, lat, lon, height, (limb_series){limb, NULL, limb_count, 0},
                                  horizon, horizon_count, out);
}

static int valid_limb_series(const limb_series *series) {
    if (!series->epochs || !series->samples || series->epoch_count < 2 || series->epoch_count > 1024 ||
        series->sample_count < 8 || series->sample_count > 4096) return 0;
    for (int i = 0; i < series->epoch_count; ++i)
        if (!isfinite(series->epochs[i]) || (i && series->epochs[i - 1] >= series->epochs[i]) ||
            !valid_profile(series->samples + i * series->sample_count, series->sample_count, 50000))
            return 0;
    return 1;
}

VV_EXPORT int vv_solar_contacts_profile_series(double peak, double lat, double lon, double height,
                                              const double *epochs, int epoch_count, const double *limb,
                                              int limb_count, const double *horizon, int horizon_count,
                                              double out[5]) {
    const limb_series series = {limb, epochs, limb_count, epoch_count};
    if (!valid_limb_series(&series) || !isfinite(peak) ||
        !(epochs[0] < peak && peak < epochs[epoch_count - 1]) ||
        peak - epochs[0] > 0.5 || epochs[epoch_count - 1] - peak > 0.5) return VV_INVALID;
    return solar_contacts_profile(peak, lat, lon, height, series,
                                  horizon, horizon_count, out);
}

/* The exterior of the Moon on a ray of fixed lunar position angle is a
 * great-circle arc from the limb outward. Maximise its dot product with
 * the solar centre; a positive result intersects the photosphere. */
typedef struct {
    double axial, north, east, solar_edge, distance;
    limb_slice slice;
} bead_sky;

static int bead_sky_at(double jd, const vv_observer *site, double height, const limb_series *series,
                       bead_sky *out) {
    limb_sky sky;
    if (local_limb_sky(jd, site, height, &sky)) return VV_INVALID;
    *out = (bead_sky){dot(sky.sun, sky.moon), dot(sky.sun, sky.north), dot(sky.sun, sky.east),
                      cos(sky.radius), sky.distance, limb_at(series, jd)};
    return VV_OK;
}

static double bead_ray(const bead_sky *sky, int i, const double *cosines, const double *sines) {
    if (sky->axial < 0.9) return -1;
    const double transverse = sky->north * cosines[i] + sky->east * sines[i];
    const double sine = (moon_radius + limb_offset(sky->slice, i) / 1000) / sky->distance;
    const double cosine = sqrt(1 - sine * sine);
    const double best = transverse * cosine > sky->axial * sine
        ? hypot(transverse, sky->axial) : sky->axial * cosine + transverse * sine;
    return best - sky->solar_edge;
}

typedef struct {
    int left, right, bottom;
    double open_at, score;
} bead_valley;

static double bead_score(const bead_sky *sky, const bead_valley *valley, int count,
                         const double *cosines, const double *sines) {
    const double ridges = -fmax(bead_ray(sky, valley->left, cosines, sines),
                                 bead_ray(sky, valley->right % count, cosines, sines));
    if (ridges <= 0) return ridges;
    double sunlight = -INFINITY;
    for (int k = valley->left + 1; k < valley->right; ++k)
        sunlight = fmax(sunlight, bead_ray(sky, k % count, cosines, sines));
    return fmin(ridges, sunlight);
}

static double bead_boundary(const vv_observer *site, double height, const limb_series *series,
                            const bead_valley *valley, const double *cosines, const double *sines,
                            double a, double b, int opening) {
    while (b - a > 1e-8) {
        const double mid = (a + b) / 2;
        if (mid == a || mid == b) break;
        bead_sky sky;
        if (bead_sky_at(mid, site, height, series, &sky)) return NAN;
        const int lit = bead_score(&sky, valley, series->sample_count, cosines, sines) > 0;
        if (lit == opening) b = mid;
        else a = mid;
    }
    return (a + b) / 2;
}

static void record_bead(const bead_valley *valley, int n, double end, double *out,
                        int capacity, int *found) {
    if (*found < capacity) {
        out[3 * *found] = valley->open_at;
        out[3 * *found + 1] = end;
        out[3 * *found + 2] = 360.0 * valley->bottom / n;
    }
    ++*found;
}

VV_EXPORT int vv_solar_beads_profile_series(double start, double end, double lat, double lon,
                                            double height, const double *epochs, int epoch_count,
                                            const double *limb, int limb_count, double step_seconds,
                                            double *out, int capacity, int *count) {
    const limb_series series = {limb, epochs, limb_count, epoch_count};
    if (!count || capacity < 0 || (capacity && !out) || !valid_limb_series(&series) ||
        !valid_span(start, end) || start == end || start < epochs[0] || end > epochs[epoch_count - 1] ||
        !isfinite(lat) || fabs(lat) >= 90 || !isfinite(lon) || fabs(lon) > 180 ||
        !isfinite(height) || height <= -1000 * earth_polar_radius ||
        !isfinite(step_seconds) || step_seconds < 0.01 || step_seconds > 5)
        return VV_INVALID;
    const double estimated_steps = (end - start) * 86400 / step_seconds;
    if (estimated_steps > 20000000.0 / limb_count) return VV_INVALID;
    const int steps = (int)ceil(estimated_steps);

    bead_valley *valleys = calloc((size_t)limb_count, sizeof *valleys);
    double *directions = malloc((size_t)limb_count * 2 * sizeof(double));
    if (!valleys || !directions) {
        free(valleys);
        free(directions);
        return VV_INVALID;
    }
    double *cosines = directions, *sines = directions + limb_count;
    const limb_slice anchor = limb_at(&series, start + (end - start) / 2);
    int ridges = 0;
    for (int i = 0; i < limb_count; ++i) {
        const double angle = 2 * VV_PI * i / limb_count;
        cosines[i] = cos(angle);
        sines[i] = sin(angle);
        const double v = limb_offset(anchor, i);
        if (v > limb_offset(anchor, (i + limb_count - 1) % limb_count) &&
            v >= limb_offset(anchor, (i + 1) % limb_count))
            valleys[ridges++].left = i;
    }
    int n = 0;
    if (ridges) {
        const int first = valleys[0].left;
        for (int i = 0; i < ridges; ++i) {
            const int left = valleys[i].left;
            const int right = i + 1 == ridges ? first + limb_count : valleys[i + 1].left;
            int best = left;
            for (int k = left + 1; k < right; ++k)
                if (limb_offset(anchor, k % limb_count) < limb_offset(anchor, best % limb_count))
                    best = k;
            if (best != left)
                valleys[n++] = (bead_valley){left, right, best % limb_count, NAN, -1};
        }
    }

    const vv_observer site = {lat, lon};
    int found = 0, status = VV_OK;
    double previous = start;
    for (int k = 0; k <= steps && n; ++k) {
        const double jd = k == steps ? end : fmin(end, start + k * step_seconds / 86400);
        bead_sky sky;
        if (bead_sky_at(jd, &site, height, &series, &sky)) {
            status = VV_INVALID;
            break;
        }
        for (int i = 0; i < n; ++i) {
            bead_valley *valley = &valleys[i];
            const double score = bead_score(&sky, valley, limb_count, cosines, sines);
            if ((valley->score > 0) != (score > 0)) {
                const double at = k == 0 ? start :
                    bead_boundary(&site, height, &series, valley, cosines, sines, previous, jd, score > 0);
                if (!isfinite(at)) { status = VV_INVALID; break; }
                if (score > 0) valley->open_at = at;
                else record_bead(valley, limb_count, at, out, capacity, &found);
            }
            valley->score = score;
        }
        if (status) break;
        previous = jd;
    }
    if (!status) {
        for (int i = 0; i < n; ++i)
            if (valleys[i].score > 0) record_bead(&valleys[i], limb_count, end, out, capacity, &found);
        *count = found;
    }
    free(valleys);
    free(directions);
    return status;
}

static int shadow_intersection(double jd, vv_observer *site) {
    vv_position_result solar, lunar;
    if (vv_position(jd, VV_SUN, &solar) || vv_position(jd, VV_MOON, &lunar))
        return VV_INVALID;
    const vector moon = ecliptic_vector(lunar);
    const vector ray = subtract(moon, ecliptic_vector(solar));
    const double eps = vv_obliquity(vv_terrestrial(jd));
    const double c = cos(eps), s = sin(eps);
    const double flatten = 1.0 - 1.0 / 298.257223563;
    const vector origin = {moon.x, c * moon.y - s * moon.z,
                           (s * moon.y + c * moon.z) / flatten};
    const vector dir = {ray.x, c * ray.y - s * ray.z, (s * ray.y + c * ray.z) / flatten};
    const double quadratic = dot(dir, dir), projection = dot(origin, dir);
    const double discriminant = projection * projection -
        quadratic * (dot(origin, origin) - earth_radius * earth_radius);
    if (projection >= 0 || discriminant < 0) return VV_NO_EVENT;
    const double distance = (-projection - sqrt(discriminant)) / quadratic;
    if (distance <= 0) return VV_NO_EVENT;
    const vector point = sum(origin, scale(dir, distance));
    site->latitude = atan2(point.z / flatten, hypot(point.x, point.y)) / VV_RAD;
    site->longitude = vv_signed_angle((atan2(point.y, point.x) -
                                       vv_local_sidereal_time(jd, 0)) / VV_RAD);
    return VV_OK;
}

static vector site_vector(vv_observer site) {
    return sphere(site.longitude * VV_RAD, site.latitude * VV_RAD, 1);
}

static vv_observer surface_site(vector center, vector tangent, double angle) {
    const vector point = sum(scale(center, cos(angle)), scale(tangent, sin(angle)));
    return (vv_observer){atan2(point.z, hypot(point.x, point.y)) / VV_RAD,
                         atan2(point.y, point.x) / VV_RAD};
}

static double shadow_margin(double jd, vv_observer site) {
    const eclipse_query query = {VV_SOLAR_ECLIPSE, VV_MOON, &site, 0, 0, NAN};
    geometry g;
    if (geometric_event(jd, &query, &g) != VV_OK) return INFINITY;
    /* Requiring the solar disc above the geometric horizon also closes the
     * central path where it intersects the day/night terminator. */
    return fmax(g.separation - g.inner, -g.altitude * VV_RAD);
}

static vv_observer track_edge(double jd, vector center, vector tangent) {
    double low = 0, high = .0003;
    while (high < .3 && shadow_margin(jd, surface_site(center, tangent, high)) < 0)
        high *= 2;
    if (high >= .3) return (vv_observer){NAN, NAN};
    for (int i = 0; i < 30; ++i) {
        const double at = (low + high) / 2;
        if (shadow_margin(jd, surface_site(center, tangent, at)) < 0) low = at;
        else high = at;
    }
    return surface_site(center, tangent, (low + high) / 2);
}

VV_EXPORT int vv_solar_track_at(double jd, double out[6]) {
    if (!out || !isfinite(jd)) return VV_INVALID;
    vv_observer site;
    const int status = shadow_intersection(jd, &site);
    if (status != VV_OK) return status;
    const eclipse_query query = {VV_SOLAR_ECLIPSE, VV_MOON, &site, 0, 0, NAN};
    geometry g;
    if (geometric_event(jd, &query, &g) != VV_OK || g.altitude < 0 ||
        g.separation >= g.inner) return VV_NO_EVENT;

    vv_observer before = site, after = site;
    const double step = 20.0 / 86400;
    shadow_intersection(jd - step, &before);
    shadow_intersection(jd + step, &after);
    const vector center = site_vector(site);
    vector across = cross(center, subtract(site_vector(after), site_vector(before)));
    const double norm_across = norm(across);
    vv_observer left = {NAN, NAN}, right = {NAN, NAN};
    if (norm_across > 1e-10) {
        across = scale(across, 1 / norm_across);
        left = track_edge(jd, center, across);
        right = track_edge(jd, center, scale(across, -1));
    }
    out[0] = site.latitude;
    out[1] = site.longitude;
    out[2] = left.latitude;
    out[3] = left.longitude;
    out[4] = right.latitude;
    out[5] = right.longitude;
    return g.signed_inner >= 0 ? VV_TOTAL : VV_ANNULAR;
}

static double overlap_fraction(double sun, double moon, double separation) {
    if (separation >= sun + moon) return 0;
    if (separation <= fabs(sun - moon)) {
        const double radius_ratio = fmin(sun, moon) / sun;
        return radius_ratio * radius_ratio;
    }
    const double d2 = separation * separation;
    const double s2 = sun * sun, m2 = moon * moon;
    const double p = (d2 + s2 - m2) / (2 * separation * sun);
    const double q = (d2 + m2 - s2) / (2 * separation * moon);
    const double area = s2 * acos(fmax(-1, fmin(1, p))) +
                        m2 * acos(fmax(-1, fmin(1, q))) -
                        separation * sun * sqrt(fmax(0, 1 - p * p));
    return fmax(0, fmin(1, area / (acos(-1.0) * s2)));
}

static int valid_grid(double jd, int columns, int rows, const double *out) {
    return out && isfinite(jd) && columns > 0 && columns <= 720 && rows > 0 && rows <= 360;
}

VV_EXPORT int vv_solar_coverage(double jd, int columns, int rows, double out[]) {
    if (!valid_grid(jd, columns, rows, out)) return VV_INVALID;
    vv_position_result solar, lunar;
    if (vv_position(jd, VV_SUN, &solar) || vv_position(jd, VV_MOON, &lunar))
        return VV_INVALID;
    const vector sun = ecliptic_vector(solar), moon = ecliptic_vector(lunar);
    for (int row = 0; row < rows; ++row) {
        const double lat = 90 - 180 * (row + .5) / rows;
        for (int column = 0; column < columns; ++column) {
            const vv_observer site = {lat, -180 + 360 * (column + .5) / columns};
            const vector offset = observer_ecliptic(jd, site, 0, 0);
            const vector a = subtract(sun, offset);
            const double sun_distance = norm(a);
            const double elevation_sin = dot(a, observer_ecliptic(jd, site, 0, 1)) / sun_distance;
            double obscuration = 0;
            if (elevation_sin > sin(-.833 * VV_RAD)) {
                const vector b = subtract(moon, offset);
                const double separation = atan2(norm(cross(a, b)), dot(a, b));
                obscuration = overlap_fraction(asin(sun_radius / sun_distance),
                                               asin(moon_radius / norm(b)), separation);
            }
            out[row * columns + column] = obscuration;
        }
    }
    return VV_OK;
}

VV_EXPORT int vv_lunar_visibility(double jd, int columns, int rows, double out[]) {
    if (!valid_grid(jd, columns, rows, out)) return VV_INVALID;
    vv_position_result lunar;
    if (vv_position(jd, VV_MOON, &lunar)) return VV_INVALID;
    const vector moon = ecliptic_vector(lunar);
    for (int row = 0; row < rows; ++row) {
        const double lat = 90 - 180 * (row + .5) / rows;
        for (int column = 0; column < columns; ++column) {
            const vv_observer site = {lat, -180 + 360 * (column + .5) / columns};
            const vector direction = subtract(moon, observer_ecliptic(jd, site, 0, 0));
            const double distance = norm(direction);
            const double horizon = -.5667 * VV_RAD - asin(moon_radius / distance);
            out[row * columns + column] =
                dot(direction, observer_ecliptic(jd, site, 0, 1)) / distance > sin(horizon);
        }
    }
    return VV_OK;
}

/* Saros series from the lunation (Meeus numbering, k = 0 at the new moon
 * of 2000 January 6). Eclipses one Saros (223 lunations) apart share a
 * series; one Inex (358 lunations) apart belong to neighbouring series.
 * References: the solar eclipse of 1999 August 11 is Saros 145 and the
 * lunar eclipse of 2000 January 21 is Saros 124. */
static double saros_series(int lunar, double jd) {
    const double k = (jd - 2451550.09766) / 29.530588861 - (lunar ? 0.5 : 0);
    const long n = lround(k) - (lunar ? 0 : -5);       /* lunations from the reference */
    /* n = 223 a + 358 b, series = reference + b; 358 = 135 (mod 223) and the
     * inverse of 135 modulo 223 is 38. */
    long b = (((n % 223) + 223) % 223) * 38 % 223;
    if (b > 111) b -= 223;
    return (double)((lunar ? 124 : 145) + b);
}

/* Member number within the Saros series, counted from the series' first
 * eclipse (tools/generate_saros_table.py); NaN for a series that began
 * before 3000 BCE. */
static double saros_member(int lunar, double jd, double series) {
    const long k = lround((jd - 2451550.09766) / 29.530588861 - (lunar ? 0.5 : 0));
    const int (*table)[2] = lunar ? saros_first_lunar : saros_first_solar;
    const size_t count = lunar ? sizeof saros_first_lunar / sizeof saros_first_lunar[0]
                               : sizeof saros_first_solar / sizeof saros_first_solar[0];
    for (size_t i = 0; i < count; ++i)
        if (table[i][0] == (int)series) {
            const long steps = k - table[i][1];
            return steps >= 0 && steps % 223 == 0 ? (double)(steps / 223 + 1) : NAN;
        }
    return NAN;
}

VV_EXPORT int vv_eclipse_attributes(int type, double jd, double lat, double lon,
                                    double out[8]) {
    if (!out || !isfinite(jd) || (type != VV_SOLAR_ECLIPSE && type != VV_LUNAR_ECLIPSE))
        return VV_INVALID;
    const int site = !isnan(lat) || !isnan(lon);
    if (site && (!isfinite(lat) || !isfinite(lon) || fabs(lat) >= 90 || fabs(lon) > 180))
        return VV_INVALID;
    if (type == VV_SOLAR_ECLIPSE && !site) return VV_INVALID;
    const vv_observer place = {lat, lon};
    const vv_observer *observer = site ? &place : NULL;
    for (int i = 0; i < 8; ++i) out[i] = 0;
    const eclipse_query query = {type, VV_MOON, observer, 0, 0, NAN};
    geometry g;
    const int status = geometric_event(jd, &query, &g);
    if (status == VV_INVALID) return VV_INVALID;
    out[5] = saros_series(type == VV_LUNAR_ECLIPSE, jd);
    out[6] = saros_member(type == VV_LUNAR_ECLIPSE, jd, out[5]);
    if (status == VV_NO_EVENT) return VV_OK;
    if (type == VV_SOLAR_ECLIPSE) {
        /* Topocentric discs: rs, rm and separation in radians. */
        const double rs = (g.outer - g.signed_inner) / 2, rm = (g.outer + g.signed_inner) / 2;
        out[0] = fmax(0, (rs + rm - g.separation) / (2 * rs));     /* magnitude */
        out[1] = rm / rs;                                           /* diameter ratio */
        out[2] = overlap_fraction(rs, rm, g.separation);            /* obscuration */
        out[3] = g.separation / VV_RAD;                             /* separation, degrees */
    } else {
        /* Shadow radii at the Moon's distance (km). */
        const double umbra = g.inner, penumbra = g.outer - moon_radius;
        out[0] = fmax(0, (umbra + moon_radius - g.separation) / (2 * moon_radius));
        out[1] = fmax(0, (penumbra + moon_radius - g.separation) / (2 * moon_radius));
        out[2] = umbra;
        out[3] = g.separation;
    }
    out[4] = observer ? g.altitude : NAN;
    return VV_OK;
}

/* --- Besselian elements ------------------------------------------------- */

/* Lunar radius in Earth equatorial radii for the penumbra and the umbra,
 * as NASA's eclipse bulletins use them (Espenak): k1 for the mean limb,
 * the smaller k2 for the valleys that let the last of the Sun through. */
static const double bessel_k1 = 0.272488, bessel_k2 = 0.272281;

VV_EXPORT int vv_besselian_elements(double tt, double out[9]) {
    if (!out || !isfinite(tt)) return VV_INVALID;
    /* The UT of this TT instant, for the vv_calc calls and for mu. */
    double dt, ut = tt;
    for (int i = 0; i < 3; ++i) {
        if (vv_delta_t(ut, &dt)) return VV_INVALID;
        ut = tt - dt / 86400;
    }
    /* Apparent geocentric Sun and Moon, true equator and equinox of date,
     * in Earth equatorial radii. */
    double s[6], m[6];
    const int flags = VV_FLG_EQUATORIAL | VV_FLG_NUTATION | VV_FLG_XYZ;
    if (vv_calc(ut, VV_SUN, flags, 0, s) || vv_calc(ut, VV_MOON, flags, 0, m))
        return VV_INVALID;
    const double scale = VV_AU_KM / earth_radius;
    for (int i = 0; i < 3; ++i) {
        s[i] *= scale;
        m[i] *= scale;
    }
    /* The shadow axis, from the Moon away from the Sun's direction. */
    const double g[3] = {s[0] - m[0], s[1] - m[1], s[2] - m[2]};
    const double gn = sqrt(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
    const double a = atan2(g[1], g[0]), d = asin(g[2] / gn);
    const double ca = cos(a), sa = sin(a), cd = cos(d), sd = sin(d);
    /* The Moon on the fundamental plane: x east, y north, z along the axis. */
    const double x = -sa * m[0] + ca * m[1];
    const double y = -sd * ca * m[0] - sd * sa * m[1] + cd * m[2];
    const double z = cd * ca * m[0] + cd * sa * m[1] + sd * m[2];
    /* The Sun's radius: 959.63 arcsec at 1 AU, in Earth radii. */
    const double sun = tan(959.63 / 3600 * VV_RAD) * scale;
    const double f1 = asin((sun + bessel_k1) / gn), f2 = asin((sun - bessel_k2) / gn);
    const double l1 = (z + bessel_k1 / sin(f1)) * tan(f1);
    const double l2 = (z - bessel_k2 / sin(f2)) * tan(f2);
    /* mu on the ephemeris meridian, as the Explanatory Supplement and NASA
     * tabulate it: sidereal time at UT = TT. A site's longitude enters as
     * lambda + 1.002738 * 15 * Delta T (arcsec per second of Delta T). */
    double gast;
    if (vv_sidereal_time(tt, 0, 1, &gast)) return VV_INVALID;
    out[0] = x;
    out[1] = y;
    out[2] = d / VV_RAD;
    out[3] = l1;
    out[4] = l2;
    out[5] = vv_wrap(gast * 15 - a / VV_RAD);
    out[6] = tan(f1);
    out[7] = tan(f2);
    out[8] = ut;
    return VV_OK;
}
