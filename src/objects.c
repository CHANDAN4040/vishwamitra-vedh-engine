#include "internal.h"

#include <math.h>
#include <stddef.h>

#define CHANNELS(name) {CH_##name##_0, CH_##name##_1, CH_##name##_2}

static const int moons[][3] = {
    CHANNELS(io), CHANNELS(europa), CHANNELS(ganymede), CHANNELS(callisto)
};
static const int planet_moons[][3] = {
    CHANNELS(phobos), CHANNELS(deimos), CHANNELS(mimas), CHANNELS(enceladus),
    CHANNELS(tethys), CHANNELS(dione), CHANNELS(rhea), CHANNELS(titan), CHANNELS(hyperion),
    CHANNELS(iapetus), CHANNELS(phoebe), CHANNELS(miranda), CHANNELS(ariel), CHANNELS(umbriel),
    CHANNELS(titania), CHANNELS(oberon), CHANNELS(triton), CHANNELS(nereid)
};
static const int asteroids[][3] = {
    CHANNELS(ceres), CHANNELS(pallas), CHANNELS(juno), CHANNELS(vesta),
    CHANNELS(chiron),
    CHANNELS(astraea), CHANNELS(iris), CHANNELS(flora),
    CHANNELS(hygiea), CHANNELS(psyche), CHANNELS(eros),
    CHANNELS(haumea), CHANNELS(eris)
};

static int evaluate(const int data[3], double jd,
                    const double scales[3], double out[3]) {
    if (!out || !isfinite(jd) || jd < 2458849.5 || jd >= 2466154.5)
        return VV_INVALID;
    const double tt = vv_terrestrial(jd);
    double position[3];
    for (size_t i = 0; i < 3; ++i) {
        position[i] = vv_curve(data[i], tt, scales[i]);
        if (!isfinite(position[i])) return VV_INVALID;
    }
    for (size_t i = 0; i < 3; ++i) out[i] = position[i];
    return VV_OK;
}

VV_EXPORT int vv_jovian_moon_position(double jd, int moon, double out[3]) {
    if (moon < VV_IO || moon > VV_CALLISTO || !out || !isfinite(jd)) return VV_INVALID;
    const double scales[3] = {100, 100, 100};
    if (evaluate(moons[moon], jd, scales, out) == VV_OK) return VV_OK;
    /* Outside the JUP365 window, the L1.2 theory (Lainey, Duriez and
     * Vienne) within the planetary data range. */
    vv_position_result jupiter;
    if (vv_position(jd, VV_JUPITER, &jupiter)) return VV_INVALID;
    vv_jovian_moon_l12(vv_terrestrial(jd), moon, out);
    for (int i = 0; i < 3; ++i) out[i] *= VV_AU_KM;
    return VV_OK;
}

VV_EXPORT int vv_asteroid_position(double jd, int asteroid, vv_position_result *out) {
    if (!out || asteroid < VV_CERES || asteroid >= VV_ASTEROID_COUNT) return VV_INVALID;
    const double scales[3] = {1e6, 1e6, 1e7};
    double position[3];
    int status = evaluate(asteroids[asteroid], jd, scales, position);
    if (status != VV_OK) return status;
    *out = (vv_position_result){vv_wrap(position[0]), position[1], position[2]};
    return VV_OK;
}

VV_EXPORT int vv_planet_moon_position(double jd, int moon, double out[3]) {
    if (!out || !isfinite(jd) || moon < VV_PHOBOS || moon >= VV_PLANET_MOON_COUNT)
        return VV_INVALID;
    const double tt = vv_terrestrial(jd);
    for (int i = 0; i < 3; ++i) {
        out[i] = vv_curve(planet_moons[moon][i], tt, 10);
        if (!isfinite(out[i])) return VV_INVALID;
    }
    return VV_OK;
}

int vv_planet_moon_parent(int moon) {
    if (moon < VV_PHOBOS) return -1;
    if (moon <= VV_DEIMOS) return VV_MARS;
    if (moon <= VV_PHOEBE) return VV_SATURN;
    if (moon <= VV_OBERON) return VV_URANUS;
    if (moon <= VV_NEREID) return VV_NEPTUNE;
    return -1;
}
