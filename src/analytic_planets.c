/* Truncated VSOP87E: barycentric positions in its fixed J2000 ecliptic. */
#include "internal.h"

#include <math.h>

typedef struct { double amplitude, phase, frequency; } vsop_term;
typedef struct { int axis, power, first, end; } vsop_block;

#include "vsop87/sun.inc"
#include "vsop87/mer.inc"
#include "vsop87/ven.inc"
#include "vsop87/ear.inc"
#include "vsop87/mar.inc"
#include "vsop87/jup.inc"
#include "vsop87/sat.inc"
#include "vsop87/ura.inc"
#include "vsop87/nep.inc"

#include "vsop87/mar_adjustment.inc"
#include "vsop87/sat_adjustment.inc"
#include "vsop87/ura_adjustment.inc"
#include "vsop87/nep_adjustment.inc"
#include "vsop87/plu_adjustment.inc"

static void adjust(double tdb, double start, double step, int records, int terms,
                   const float *values, double out[3]) {
    const double record = (tdb - start) / step;
    const int index = record < 0 ? 0 : record >= records ? records - 1 : (int)record;
    const double x = 2 * (record - index) - 1;
    const float *coeff = values + 3 * index * terms;
    for (int i = 0; i < 3; ++i, coeff += terms) {
        double a = 0, b = 0;
        for (int j = terms - 1; j > 0; --j) {
            const double next = 2 * x * a - b + coeff[j];
            b = a;
            a = next;
        }
        out[i] += x * a - b + coeff[0];
    }
}

#define APPLY_ADJUSTMENT(body) \
    adjust(tdb, body##_start, body##_step, sizeof body##_adjustment / sizeof body##_adjustment[0], \
           sizeof body##_adjustment[0][0] / sizeof(float), &body##_adjustment[0][0][0], out)

static const struct {
    const vsop_term *terms;
    const vsop_block *blocks;
    int count;
} models[] = {
#define VSOP_TABLE(body) {vsop_##body##_terms, vsop_##body##_blocks, \
                          sizeof vsop_##body##_blocks / sizeof(vsop_block)}
    VSOP_TABLE(sun), VSOP_TABLE(mer), VSOP_TABLE(ven), VSOP_TABLE(ear),
    VSOP_TABLE(mar), VSOP_TABLE(jup), VSOP_TABLE(sat), VSOP_TABLE(ura), VSOP_TABLE(nep)
#undef VSOP_TABLE
};

static void barycentric(double tdb, int model, double out[3], double rate[3]) {
    const double t = (tdb - VV_J2000) / 365250;
    const double powers[6] = {1, t, t*t, t*t*t, t*t*t*t, t*t*t*t*t};
    for (int i = 0; i < 3; ++i) out[i] = 0;
    if (model == 9) {
        APPLY_ADJUSTMENT(plu);
        return;
    }
    const vsop_term *terms = models[model].terms;
    if (rate) for (int i = 0; i < 3; ++i) rate[i] = 0;
    for (int i = 0; i < models[model].count; ++i) {
        const vsop_block block = models[model].blocks[i];
        double value = 0, derivative = 0;
        for (int k = block.first; k < block.end; ++k) {
            const vsop_term q = terms[k];
            const double phase = q.phase + q.frequency * t;
            value += q.amplitude * cos(phase);
            if (rate) derivative -= q.amplitude * q.frequency * sin(phase);
        }
        out[block.axis] += powers[block.power] * value;
        if (rate) {
            rate[block.axis] += powers[block.power] * derivative;
            if (block.power)
                rate[block.axis] += block.power * powers[block.power - 1] * value;
        }
    }
    if (rate) for (int i = 0; i < 3; ++i) rate[i] /= 365250;
    switch (model) {
    case 4: APPLY_ADJUSTMENT(mar); break;
    case 6: APPLY_ADJUSTMENT(sat); break;
    case 7: APPLY_ADJUSTMENT(ura); break;
    case 8: APPLY_ADJUSTMENT(nep); break;
    default: break;
    }
}
#undef APPLY_ADJUSTMENT

/* Heliocentric Earth and barycentric daily velocity in equatorial axes
 * for apparent stellar directions. Same VSOP rotation as the planets. */
int vv_analytic_earth_state(double tt, double e[3], double v[3]) {
    if (!vv_fallback_enabled() || !(tt >= 2287185.5 && tt < 2688975.5))
        return VV_INVALID;
    const double tdb = tt + vv_tdb_lookup_offset(tt) / 86400;
    double sun[3];
    barycentric(tdb, 3, e, v);
    barycentric(tdb, 0, sun, NULL);
    for (int i = 0; i < 3; ++i) e[i] -= sun[i];
    const double eps = 84381.448 * VV_RAD / 3600;
    for (int i = 0; i < 2; ++i) {
        double *p = i ? v : e;
        const double y = p[1], z = p[2];
        p[1] = cos(eps) * y - sin(eps) * z;
        p[2] = sin(eps) * y + cos(eps) * z;
    }
    vv_fallback_note_use();
    return VV_OK;
}

/* Apparent geocentric place in the mean ecliptic of date. */
void vv_analytic_planet(double tt, int body, double *lon, double *lat, double *distance) {
    static const int model_for_body[] = {0, -1, 1, 2, 4, 5, 6, 7, 8, 9};
    const int model = model_for_body[body];
    const double c = 173.1446326742403;
    const double tdb = tt + vv_tdb_lookup_offset(tt) / 86400;
    double earth[3], velocity[3], target[3], ray[3], elong = 0;
    barycentric(tdb, 3, earth, velocity);
    for (int iteration = 0; iteration < 3; ++iteration) {
        barycentric(tdb - elong / c, model, target, NULL);
        for (int i = 0; i < 3; ++i) ray[i] = target[i] - earth[i];
        elong = hypot(hypot(ray[0], ray[1]), ray[2]);
    }
    for (int i = 0; i < 3; ++i) ray[i] /= elong;
    if (body != VV_SUN) {
        double solar_now[3], solar_then[3], q[3], e[3];
        barycentric(tdb, 0, solar_now, NULL);
        barycentric(tdb - elong / c, 0, solar_then, NULL);
        for (int i = 0; i < 3; ++i) {
            e[i] = earth[i] - solar_now[i];
            q[i] = target[i] - solar_then[i];
        }
        const double em = hypot(hypot(e[0], e[1]), e[2]);
        const double qm = hypot(hypot(q[0], q[1]), q[2]);
        for (int i = 0; i < 3; ++i) {
            e[i] /= em;
            q[i] /= qm;
        }
        vv_deflect(ray, q, e, em);
    }
    double projection = 0;
    for (int i = 0; i < 3; ++i) projection += ray[i] * velocity[i] / c;
    for (int i = 0; i < 3; ++i) ray[i] += velocity[i] / c - ray[i] * projection;

    /* VSOP87's dynamical J2000 axes differ slightly from ICRF. Transform
     * first through the defining IAU 1976 obliquity, then use the same
     * dynamical J2000 and mean-of-date reductions as the fitted engine. */
    const double eps = 84381.448 * VV_RAD / 3600, y = ray[1], z = ray[2];
    ray[1] = cos(eps) * y - sin(eps) * z;
    ray[2] = sin(eps) * y + cos(eps) * z;
    vv_icrf_to_j2000_ecliptic(ray);
    double matrix[3][3], of_date[3];
    vv_precession_matrix((tt - VV_J2000) / 36525, matrix);
    for (int i = 0; i < 3; ++i)
        of_date[i] = matrix[i][0] * ray[0] + matrix[i][1] * ray[1] + matrix[i][2] * ray[2];
    *lon = vv_wrap(atan2(of_date[1], of_date[0]) / VV_RAD);
    *lat = atan2(of_date[2], hypot(of_date[0], of_date[1])) / VV_RAD;
    *distance = elong;
}
