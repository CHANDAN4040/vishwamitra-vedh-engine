/* Lal Kitab natal houses, counted in whole signs from the birth lagna. */
#include "internal.h"

static int house_from_signs(int lagna, int sign) {
    return 1 + (sign - lagna + 12) % 12;
}

VV_EXPORT int vv_lal_kitab_house(int ascendant_sign, int planet_sign, int *house) {
    if (!house || ascendant_sign < 1 || ascendant_sign > 12 ||
        planet_sign < 1 || planet_sign > 12)
        return VV_INVALID;
    *house = house_from_signs(ascendant_sign, planet_sign);
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_chart(double jd, double lat, double lon, int mode, int true_node,
                                 double out[9]) {
    double chart[17];
    if (!out || (true_node != 0 && true_node != 1) ||
        vv_chart_ex(jd, lat, lon, mode, true_node, chart))
        return VV_INVALID;

    const int lagna = 1 + (int)(chart[0] / 30);
    for (int i = 0; i < 8; ++i) {
        const int sign = 1 + (int)(chart[1 + 2 * i] / 30);
        out[i] = house_from_signs(lagna, sign);
    }
    /* The south node is exactly opposite the north node. */
    out[8] = 1 + ((int)out[7] - 1 + 6) % 12;
    return VV_OK;
}
