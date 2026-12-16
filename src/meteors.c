/* Meteor showers of the IMO working list: peaks from the Sun's J2000
 * longitude, radiant positions and expected hourly rates at a site. */
#include "internal.h"

#include <ctype.h>
#include <math.h>
#include <string.h>

#include "meteor_showers.h"

#define SHOWERS ((int)(sizeof(meteor_showers) / sizeof(meteor_showers[0])))

/* The Sun's apparent longitude referred to the J2000 equinox (degrees). */
static int sun_j2000(double jd, double *out) {
    vv_position_result sun;
    if (vv_position(jd, VV_SUN, &sun)) return VV_INVALID;
    const double t = (vv_terrestrial(jd) - VV_J2000) / 36525;
    *out = vv_wrap(sun.longitude - (5028.796195 * t + 1.1054348 * t * t) / 3600);
    return VV_OK;
}

VV_EXPORT int vv_meteor_shower_count(void) { return SHOWERS; }

static int same(const char *a, const char *b) {
    for (; *a && *b; ++a, ++b)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return !*a && !*b;
}

VV_EXPORT int vv_find_meteor_shower(const char *name) {
    if (!name) return -1;
    for (int i = 0; i < SHOWERS; ++i)
        if (same(name, meteor_showers[i].name) || same(name, meteor_showers[i].code)) return i;
    return -1;
}

VV_EXPORT int vv_meteor_shower_info(int index, double out[9], const char **name) {
    if (!out || index < 0 || index >= SHOWERS) return VV_INVALID;
    const meteor_shower *m = &meteor_showers[index];
    const double v[9] = {m->begin, m->peak, m->end, m->ra, m->dec, m->velocity, m->r, m->zhr,
                         m->number};
    memcpy(out, v, sizeof v);
    if (name) *name = m->name;
    return VV_OK;
}

VV_EXPORT int vv_next_meteor_shower_peak(int index, double start, double *peak) {
    if (!peak || index < 0 || index >= SHOWERS || !isfinite(start)) return VV_INVALID;
    double lon;
    if (sun_j2000(start, &lon)) return VV_INVALID;
    double jd = start + vv_wrap(meteor_showers[index].peak - lon) / 0.9856;
    for (int i = 0; i < 10; ++i) {
        if (sun_j2000(jd, &lon)) return VV_INVALID;
        const double step = vv_signed_angle(meteor_showers[index].peak - lon) / 0.9856;
        jd += step;
        if (fabs(step) < 1e-7) break;
    }
    *peak = jd;
    return VV_OK;
}

VV_EXPORT int vv_meteor_radiant(int index, double jd, double lat, double lon, double out[5]) {
    if (!out || index < 0 || index >= SHOWERS || !isfinite(jd) || !isfinite(lat) ||
        !isfinite(lon) || fabs(lat) > 90)
        return VV_INVALID;
    const meteor_shower *m = &meteor_showers[index];
    /* The radiant at the peak, J2000, carried to the equator of date. */
    vv_position_result p;
    double dpsi, deps, eq[2], hz[2], sun;
    if (vv_star_position(jd, m->ra, m->dec, 0, 0, &p) || vv_nutation(jd, &dpsi, &deps) ||
        sun_j2000(jd, &sun))
        return VV_INVALID;
    const double eps = vv_obliquity(vv_terrestrial(jd)) / VV_RAD + deps;
    if (vv_cotrans(p.longitude + dpsi, p.latitude, -eps, eq) ||
        vv_equatorial_to_horizontal(jd, lat, lon, eq[0], eq[1], hz))
        return VV_INVALID;
    out[0] = hz[0];
    out[1] = hz[1];
    /* Activity: the Sun's longitude inside begin..end (which may wrap). */
    const double from = vv_wrap(sun - m->begin), span = vv_wrap(m->end - m->begin);
    out[2] = from <= span;
    /* Expected hourly rate under a sky of limiting magnitude 6.5: the
     * ZHR times the sine of the radiant's altitude, while active. */
    out[3] = out[2] && hz[1] > 0 ? m->zhr * sin(hz[1] * VV_RAD) : 0;
    out[4] = vv_signed_angle(sun - m->peak);
    return VV_OK;
}
