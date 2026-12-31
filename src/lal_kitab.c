/* Lal Kitab natal charts, Varshphal and graha periods. */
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

/* The 1952 edition, pp. 38–40. Each intermediary rules one third
 * of its main period, measured in whole months. */
static const struct {
    int graha, months;
    int intermediary[3];
} cycle[] = {
    {VV_JUPITER, 72, {VV_KETU, VV_JUPITER, VV_SUN}},
    {VV_SUN,     24, {VV_SUN, VV_MOON, VV_MARS}},
    {VV_MOON,    12, {VV_JUPITER, VV_SUN, VV_MOON}},
    {VV_VENUS,   36, {VV_MARS, VV_VENUS, VV_MERCURY}},
    {VV_MARS,    72, {VV_MARS, VV_SATURN, VV_VENUS}},
    {VV_MERCURY, 24, {VV_MOON, VV_MARS, VV_JUPITER}},
    {VV_SATURN,  72, {VV_RAHU, VV_MERCURY, VV_SATURN}},
    {VV_RAHU,    72, {VV_MARS, VV_KETU, VV_RAHU}},
    {VV_KETU,    36, {VV_SATURN, VV_RAHU, VV_KETU}},
};

static int cycle_index(int graha) {
    for (size_t period = 0; period < sizeof cycle / sizeof cycle[0]; ++period)
        if (cycle[period].graha == graha)
            return (int)period;
    return -1;
}

static void cycle_position(int period, int month, double out[6]) {
    while (month >= cycle[period].months) {
        month -= cycle[period].months;
        period = (period + 1) % 9;
    }

    const int third = cycle[period].months / 3;
    out[0] = cycle[period].graha;
    out[1] = cycle[period].intermediary[month / third];
    out[2] = month;
    out[3] = cycle[period].months;
    out[4] = month % third;
    out[5] = third;
}

VV_EXPORT int vv_lal_kitab_cycle(int first_graha, int elapsed_months, double out[6]) {
    const int first = cycle_index(first_graha);
    if (!out || elapsed_months < 0 || first < 0)
        return VV_INVALID;
    cycle_position(first, elapsed_months % (35 * 12), out);
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_cycle_from_event(int event_graha, int event_age_months,
                                            int ends_period, int age_months, double out[6]) {
    const int anchor = cycle_index(event_graha);
    if (!out || anchor < 0 || event_age_months < 0 || age_months < 0 ||
        (ends_period != 0 && ends_period != 1))
        return VV_INVALID;

    const int cycle_months = 35 * 12;
    int phase = (age_months - event_age_months) % cycle_months;
    if (ends_period)
        phase += cycle[anchor].months;
    cycle_position(anchor, (phase + cycle_months) % cycle_months, out);
    return VV_OK;
}

/* Lal Kitab (1952), pp. 222–225, Hindi transcription by Haresh Pancholi.
 * Each row maps a birth house to its annual house for that year of life.
 * Every row and, within each block of twelve years, every column is a
 * permutation of houses 1-12. Eleven printed cells break that structure
 * and are corrected (years 51, 52, 82-88, 117, 120); see LAL_KITAB.md. */
static const unsigned char varshphal_house[120][12] = {
    { 1,  9, 10,  3,  5,  2, 11,  7,  6, 12,  4,  8}, /* 1 */
    { 4,  1, 12,  9,  3,  7,  5,  6,  2,  8, 10, 11}, /* 2 */
    { 9,  4,  1,  2,  8,  3, 10,  5,  7, 11, 12,  6}, /* 3 */
    { 3,  8,  4,  1, 10,  9,  6, 11,  5,  7,  2, 12}, /* 4 */
    {11,  3,  8,  4,  1,  5,  9,  2, 12,  6,  7, 10}, /* 5 */
    { 5, 12,  3,  8,  4, 11,  2,  9,  1, 10,  6,  7}, /* 6 */
    { 7,  6,  9,  5, 12,  4,  1, 10, 11,  2,  8,  3}, /* 7 */
    { 2,  7,  6, 12,  9, 10,  3,  1,  8,  5, 11,  4}, /* 8 */
    {12,  2,  7,  6, 11,  1,  8,  4, 10,  3,  5,  9}, /* 9 */
    {10, 11,  2,  7,  6, 12,  4,  8,  3,  1,  9,  5}, /* 10 */
    { 8,  5, 11, 10,  7,  6, 12,  3,  9,  4,  1,  2}, /* 11 */
    { 6, 10,  5, 11,  2,  8,  7, 12,  4,  9,  3,  1}, /* 12 */
    { 1,  5, 10,  8, 11,  6,  7,  2, 12,  3,  9,  4}, /* 13 */
    { 4,  1,  3,  2,  5,  7,  8, 11,  6, 12, 10,  9}, /* 14 */
    { 9,  4,  1,  6,  8,  5,  2,  7, 11, 10, 12,  3}, /* 15 */
    { 3,  9,  4,  1, 12,  8,  6,  5,  2,  7, 11, 10}, /* 16 */
    {11,  3,  9,  4,  1, 10,  5,  6,  7,  8,  2, 12}, /* 17 */
    { 5, 11,  6,  9,  4,  1, 12,  8, 10,  2,  3,  7}, /* 18 */
    { 7, 10, 11,  3,  9,  4,  1, 12,  8,  5,  6,  2}, /* 19 */
    { 2,  7,  5, 12,  3,  9, 10,  1,  4,  6,  8, 11}, /* 20 */
    {12,  2,  8,  5, 10,  3,  9,  4,  1, 11,  7,  6}, /* 21 */
    {10, 12,  2,  7,  6, 11,  3,  9,  5,  1,  4,  8}, /* 22 */
    { 8,  6, 12, 10,  7,  2, 11,  3,  9,  4,  1,  5}, /* 23 */
    { 6,  8,  7, 11,  2, 12,  4, 10,  3,  9,  5,  1}, /* 24 */
    { 1,  6, 10,  3,  2,  8,  7,  4, 11,  5, 12,  9}, /* 25 */
    { 4,  1,  3,  8,  6,  7,  2, 11, 12,  9,  5, 10}, /* 26 */
    { 9,  4,  1,  5, 10, 11, 12,  7,  6,  8,  2,  3}, /* 27 */
    { 3,  9,  4,  1, 11,  5,  6,  8,  7,  2, 10, 12}, /* 28 */
    {11,  3,  9,  4,  1,  6,  8,  2, 10, 12,  7,  5}, /* 29 */
    { 5, 11,  8,  9,  4,  1,  3, 12,  2, 10,  6,  7}, /* 30 */
    { 7,  5, 11, 12,  9,  4,  1, 10,  8,  6,  3,  2}, /* 31 */
    { 2,  7,  5, 11,  3, 12, 10,  6,  4,  1,  9,  8}, /* 32 */
    {12,  2,  6, 10,  8,  3,  9,  1,  5,  7,  4, 11}, /* 33 */
    {10, 12,  2,  7,  5,  9, 11,  3,  1,  4,  8,  6}, /* 34 */
    { 8, 10, 12,  6,  7,  2,  4,  5,  9,  3, 11,  1}, /* 35 */
    { 6,  8,  7,  2, 12, 10,  5,  9,  3, 11,  1,  4}, /* 36 */
    { 1,  3, 10,  6,  9, 12,  7,  5, 11,  2,  4,  8}, /* 37 */
    { 4,  1,  3,  8,  6,  5,  2,  7, 12, 10, 11,  9}, /* 38 */
    { 9,  4,  1, 12,  8,  2, 10, 11,  6,  3,  5,  7}, /* 39 */
    { 3,  9,  4,  1, 11,  8,  6, 12,  2,  5,  7, 10}, /* 40 */
    {11,  7,  9,  4,  1,  6,  8,  2, 10, 12,  3,  5}, /* 41 */
    { 5, 11,  8,  9, 12,  1,  3,  4,  7,  6, 10,  2}, /* 42 */
    { 7,  5, 11,  2,  3,  4,  1, 10,  8,  9, 12,  6}, /* 43 */
    { 2, 10,  5,  3,  4,  9, 12,  8,  1,  7,  6, 11}, /* 44 */
    {12,  2,  6,  5, 10,  7,  9,  1,  3, 11,  8,  4}, /* 45 */
    {10, 12,  2,  7,  5,  3, 11,  6,  4,  8,  9,  1}, /* 46 */
    { 8,  6, 12, 10,  7, 11,  4,  9,  5,  1,  2,  3}, /* 47 */
    { 6,  8,  7, 11,  2, 10,  5,  3,  9,  4,  1, 12}, /* 48 */
    { 1,  7, 10,  6, 12,  2,  8,  4, 11,  9,  3,  5}, /* 49 */
    { 4,  1,  8,  3,  6, 12,  5, 11,  2,  7, 10,  9}, /* 50 */
    { 9,  4,  1,  2,  8,  3, 12,  6,  7, 10,  5, 11}, /* 51 */
    { 3,  9,  4,  1, 11,  7,  2, 12,  5,  8,  6, 10}, /* 52 */
    {11, 10,  7,  4,  1,  6,  3,  9, 12,  5,  8,  2}, /* 53 */
    { 5, 11,  3,  9,  4,  1,  6,  2, 10, 12,  7,  8}, /* 54 */
    { 7,  5, 11,  8,  3,  9,  1, 10,  6,  4,  2, 12}, /* 55 */
    { 2,  3,  5, 11,  9,  4, 10,  1,  8,  6, 12,  7}, /* 56 */
    {12,  2,  6,  5, 10,  8,  9,  7,  4, 11,  1,  3}, /* 57 */
    {10, 12,  2,  7,  5, 11,  4,  8,  3,  1,  9,  6}, /* 58 */
    { 8,  6, 12, 10,  7,  5, 11,  3,  9,  2,  4,  1}, /* 59 */
    { 6,  8,  9, 12,  2, 10,  7,  5,  1,  3, 11,  4}, /* 60 */
    { 1, 11, 10,  6, 12,  2,  4,  7,  8,  9,  5,  3}, /* 61 */
    { 4,  1,  6,  8,  3, 12,  2, 10,  9,  5,  7, 11}, /* 62 */
    { 9,  4,  1,  2,  8,  6, 12, 11,  7,  3, 10,  5}, /* 63 */
    { 3,  9,  4,  1,  6,  8,  7, 12,  5,  2, 11, 10}, /* 64 */
    {11,  2,  9,  4,  1,  5,  8,  3, 10, 12,  6,  7}, /* 65 */
    { 5, 10,  3,  9,  2,  1,  6,  8, 11,  7, 12,  4}, /* 66 */
    { 7,  5, 11,  3, 10,  4,  1,  9, 12,  6,  8,  2}, /* 67 */
    { 2,  3,  5, 11,  9,  7, 10,  1,  6,  8,  4, 12}, /* 68 */
    {12,  8,  7,  5, 11,  3,  9,  4,  1, 10,  2,  6}, /* 69 */
    {10, 12,  2,  7,  5, 11,  3,  6,  4,  1,  9,  8}, /* 70 */
    { 8,  6, 12, 10,  7,  9, 11,  5,  2,  4,  3,  1}, /* 71 */
    { 6,  7,  8, 12,  4, 10,  5,  2,  3, 11,  1,  9}, /* 72 */
    { 1,  4, 10,  6, 12, 11,  7,  8,  2,  5,  9,  3}, /* 73 */
    { 4,  2,  3,  8,  6, 12,  1, 11,  7, 10,  5,  9}, /* 74 */
    { 9, 10,  1,  3,  8,  6,  2,  7,  5,  4, 12, 11}, /* 75 */
    { 3,  9,  6,  1,  2,  8,  5, 12, 11,  7, 10,  4}, /* 76 */
    {11,  3,  9,  4,  1,  2,  8, 10, 12,  6,  7,  5}, /* 77 */
    { 5, 11,  4,  9,  7,  1,  6,  2, 10, 12,  3,  8}, /* 78 */
    { 7,  5, 11,  2,  9,  4, 12,  6,  3,  1,  8, 10}, /* 79 */
    { 2,  8,  5, 11,  4,  7, 10,  3,  1,  9,  6, 12}, /* 80 */
    {12,  1,  7,  5, 11, 10,  9,  4,  8,  3,  2,  6}, /* 81 */
    {10, 12,  2,  7,  5,  3,  4,  9,  6,  8, 11,  1}, /* 82 */
    { 8,  6, 12, 10,  3,  5, 11,  1,  9,  2,  4,  7}, /* 83 */
    { 6,  7,  8, 12, 10,  9,  3,  5,  4, 11,  1,  2}, /* 84 */
    { 1,  3, 10,  6, 12,  2,  8, 11,  5,  4,  9,  7}, /* 85 */
    { 4,  1,  8,  3,  6, 12, 11,  2,  7,  9, 10,  5}, /* 86 */
    { 9,  4,  1,  7,  3,  8, 12,  5,  2,  6, 11, 10}, /* 87 */
    { 3,  9,  4,  1,  8, 10,  2,  7, 12,  5,  6, 11}, /* 88 */
    {11, 10,  9,  4,  1,  6,  7, 12,  3,  8,  5,  2}, /* 89 */
    { 5, 11,  6,  9,  4,  1,  3,  8, 10,  2,  7, 12}, /* 90 */
    { 7,  5, 11,  2, 10,  4,  6,  9,  8,  3, 12,  1}, /* 91 */
    { 2,  7,  5, 11,  9,  3, 10,  4,  1, 12,  8,  6}, /* 92 */
    {12,  8,  7,  5,  2, 11,  9,  1,  6, 10,  3,  4}, /* 93 */
    {10, 12,  2,  8, 11,  5,  4,  6,  9,  7,  1,  3}, /* 94 */
    { 8,  6, 12, 10,  5,  7,  1,  3,  4, 11,  2,  9}, /* 95 */
    { 6,  2,  3, 12,  7,  9,  5, 10, 11,  1,  4,  8}, /* 96 */
    { 1,  9, 10,  6, 12,  2,  7,  5,  3,  4,  8, 11}, /* 97 */
    { 4,  1,  6,  8, 10, 12, 11,  2,  9,  7,  3,  5}, /* 98 */
    { 9,  4,  1,  2,  6,  8, 12, 11,  5,  3, 10,  7}, /* 99 */
    { 3, 10,  8,  1,  5,  7,  6, 12,  2,  9, 11,  4}, /* 100 */
    {11,  3,  9,  4,  1,  6,  8, 10,  7,  5, 12,  2}, /* 101 */
    { 5, 11,  3,  9,  4,  1,  2,  6,  8, 12,  7, 10}, /* 102 */
    { 7,  5, 11,  3,  9,  4,  1,  8, 12, 10,  2,  6}, /* 103 */
    { 2,  7,  5, 11,  3,  9, 10,  1,  6,  8,  4, 12}, /* 104 */
    {12,  2,  4,  5, 11,  3,  9,  7, 10,  6,  1,  8}, /* 105 */
    {10, 12,  2,  7,  8,  5,  3,  9,  4, 11,  6,  1}, /* 106 */
    { 8,  6, 12, 10,  7, 11,  4,  3,  1,  2,  5,  9}, /* 107 */
    { 6,  8,  7, 12,  2, 10,  5,  4, 11,  1,  9,  3}, /* 108 */
    { 1,  9, 10,  6, 12,  2,  7, 11,  5,  3,  4,  8}, /* 109 */
    { 4,  1,  6,  8, 10, 12,  3,  5,  7,  2, 11,  9}, /* 110 */
    { 9,  4,  1,  2,  5,  8, 12, 10,  6,  7,  3, 11}, /* 111 */
    { 3, 10,  8,  9, 11,  7,  4,  1,  2, 12,  6,  5}, /* 112 */
    {11,  3,  9,  4,  1,  6,  2,  7, 10,  5,  8, 12}, /* 113 */
    { 5, 11,  3,  1,  4, 10,  6,  8, 12,  9,  7,  2}, /* 114 */
    { 7,  5, 11,  3,  9,  4,  1, 12,  8, 10,  2,  6}, /* 115 */
    { 2,  7,  5, 11,  3,  9, 10,  6,  4,  8, 12,  1}, /* 116 */
    {12,  2,  4,  5,  6,  1,  8,  9,  3, 11, 10,  7}, /* 117 */
    {10, 12,  2,  7,  8, 11,  9,  3,  1,  6,  5,  4}, /* 118 */
    { 8,  6, 12, 10,  7,  5, 11,  2,  9,  4,  1,  3}, /* 119 */
    { 6,  8,  7, 12,  2,  3,  5,  4, 11,  1,  9, 10}, /* 120 */
};

VV_EXPORT int vv_lal_kitab_varshphal_house(int year_of_life, int natal_house, int *house) {
    if (!house || year_of_life < 1 || year_of_life > 120 ||
        natal_house < 1 || natal_house > 12)
        return VV_INVALID;
    *house = varshphal_house[year_of_life - 1][natal_house - 1];
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_varshphal(double jd, double lat, double lon, int mode, int true_node,
                                     int year_of_life, double out[9]) {
    double natal[9];
    if (!out || year_of_life < 1 || year_of_life > 120 ||
        vv_lal_kitab_chart(jd, lat, lon, mode, true_node, natal) != VV_OK)
        return VV_INVALID;

    for (int i = 0; i < 9; ++i)
        out[i] = varshphal_house[year_of_life - 1][(int)natal[i] - 1];
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_individual_effect_house(int year_of_life, int natal_house, int *house) {
    if (!house || year_of_life < 1 || year_of_life > 120 || natal_house < 1 || natal_house > 12)
        return VV_INVALID;
    const int remainder = year_of_life % natal_house;
    *house = remainder ? remainder : natal_house;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_ordinary_effect_house(int year_of_life, int natal_house,
                                                 int occupied_houses, int *house) {
    if (!house || year_of_life < 1 || year_of_life > 120 || natal_house < 1 || natal_house > 12 ||
        (occupied_houses & ~0xfff))
        return VV_INVALID;
    const int divisor = natal_house <= 3 ? 13 - natal_house : natal_house;
    const int remainder = year_of_life % divisor;
    *house = remainder && (occupied_houses & (1 << (remainder - 1))) ? remainder : natal_house;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_children_effect_house(int year_of_life, int ketu_natal_house,
                                                 int occupied_houses, double out[2]) {
    if (!out || ketu_natal_house < 1 || ketu_natal_house > 12 ||
        (occupied_houses & ~0xfff) || !(occupied_houses & (1 << (ketu_natal_house - 1))))
        return VV_INVALID;
    int house;
    const int annual = !(occupied_houses & (1 << 4));
    const int status = annual ? vv_lal_kitab_varshphal_house(year_of_life, ketu_natal_house, &house)
                              : vv_lal_kitab_ordinary_effect_house(year_of_life, 5, occupied_houses, &house);
    if (status != VV_OK)
        return status;
    out[0] = house;
    out[1] = annual;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_varshphal_month(int annual_house, int natal_house_occupied,
                                           int annual_sun_house, int *month) {
    if (!month || annual_house < 1 || annual_house > 12 ||
        annual_sun_house < 1 || annual_sun_house > 12 ||
        (natal_house_occupied != 0 && natal_house_occupied != 1))
        return VV_INVALID;
    *month = natal_house_occupied ? annual_house : annual_sun_house;
    return VV_OK;
}

static int rotate_house_number(int house, int anchor, int target) {
    return 1 + (house - anchor + target - 1 + 12) % 12;
}

VV_EXPORT int vv_lal_kitab_rotate_house(int house, int anchor_house, int target_house,
                                        int *rotated_house) {
    if (!rotated_house || house < 1 || house > 12 || anchor_house < 1 ||
        anchor_house > 12 || target_house < 1 || target_house > 12)
        return VV_INVALID;
    *rotated_house = rotate_house_number(house, anchor_house, target_house);
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_palm_sign_chart(int marked_house, int marked_sign, double out[12]) {
    if (!out || marked_house < 1 || marked_house > 12 || marked_sign < 1 || marked_sign > 12)
        return VV_INVALID;
    for (int house = 1; house <= 12; ++house)
        out[house - 1] = rotate_house_number(house, marked_house, marked_sign);
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_house_direction(int house, double out[2]) {
    static const struct {
        int kind, bearing;
    } direction[12] = {
        {VV_LK_PROPERTY_DIRECTION, 90},  {VV_LK_PROPERTY_DIRECTION, 315},
        {VV_LK_PROPERTY_DIRECTION, 180}, {VV_LK_PROPERTY_DIRECTION, 45},
        {VV_LK_PROPERTY_WALL, 90},       {VV_LK_PROPERTY_DIRECTION, 0},
        {VV_LK_PROPERTY_DIRECTION, 225}, {VV_LK_PROPERTY_WALL, 180},
        {VV_LK_PROPERTY_COURTYARD, -1},  {VV_LK_PROPERTY_DIRECTION, 270},
        {VV_LK_PROPERTY_WALL, 270},      {VV_LK_PROPERTY_DIRECTION, 135},
    };
    if (!out || house < 1 || house > 12)
        return VV_INVALID;
    out[0] = direction[house - 1].kind;
    out[1] = direction[house - 1].bearing;
    return VV_OK;
}

/* ---------------------------------------------------------------------
 * Rules of the 1952 edition (Pancholi transcription). Graha indices
 * follow vv_lal_kitab_chart: Sun, Moon, Mercury, Venus, Mars, Jupiter,
 * Saturn, Rahu, Ketu = 0..8. Graha sets are bitmasks over those indices,
 * house sets bitmasks with house 1 in bit 0.
 * ------------------------------------------------------------------- */

enum { SU, MO, ME, VE, MA, JU, SA, RA, KE };
#define B(g) (1 << (g))
#define H(h) (1 << ((h) - 1))

static int graha_index(int body) {
    if (body >= VV_SUN && body <= VV_SATURN) {
        static const int map[7] = {SU, MO, ME, VE, MA, JU, SA};
        return map[body - VV_SUN];
    }
    if (body == VV_RAHU) return RA;
    if (body == VV_KETU) return KE;
    return -1;
}

VV_EXPORT int vv_lal_kitab_birth_rulers(int weekday, int time_graha, double out[3]) {
    static const struct {
        int graha, house;
    } weekdays[] = {
        {VV_MOON, 4}, {VV_MARS, 3}, {VV_MERCURY, 7}, {VV_JUPITER, 9},
        {VV_VENUS, 7}, {VV_SATURN, 10}, {VV_SUN, 1},
    };
    if (!out || weekday < 0 || weekday > 6 || graha_index(time_graha) < 0)
        return VV_INVALID;
    out[0] = weekdays[weekday].graha;
    out[1] = time_graha;
    out[2] = weekdays[weekday].house;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_birth_upay(int weekday, int time_graha, int affected_house,
                                      int time_effect_manda, int *helper_grahas) {
    double rulers[3];
    if (!helper_grahas || affected_house < 1 || affected_house > 12 ||
        (time_effect_manda != 0 && time_effect_manda != 1) ||
        vv_lal_kitab_birth_rulers(weekday, time_graha, rulers) != VV_OK)
        return VV_INVALID;

    *helper_grahas = time_effect_manda && affected_house == (int)rulers[2]
                  ? B(graha_index((int)rulers[0])) : 0;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_upay_reference(int graha, int family, double out[4]) {
    static const unsigned char printed_row[] = {2, 3, 6, 4, 5, 1, 7, 8, 9};
    const int index = graha_index(graha);
    if (!out || index < 0 || (family != 0 && family != 1))
        return VV_INVALID;
    out[0] = printed_row[index];
    out[1] = 40;
    out[2] = 43;
    out[3] = family ? 7 : 1;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_upay_helper_mask(int context, int mars_house, int mercury_house,
                                            int rashiphal_grahas, int *helper_grahas) {
    if (!helper_grahas || mars_house < 1 || mars_house > 12 ||
        mercury_house < 1 || mercury_house > 12 || (rashiphal_grahas & ~(B(9) - 1)))
        return VV_INVALID;

    int candidate;
    switch (context) {
    case VV_LK_UPAY_MANDA_RAHU:
        candidate = B(KE);
        break;
    case VV_LK_UPAY_MANDA_KETU:
        candidate = B(RA);
        break;
    case VV_LK_UPAY_PAPI_PAIR:
        candidate = (rashiphal_grahas & B(MA)) && !((H(1) | H(3) | H(8)) & H(mars_house))
                    ? B(MA) : B(ME);
        break;
    case VV_LK_UPAY_MOON_VENUS:
        candidate = (rashiphal_grahas & B(ME)) && !((H(3) | H(6) | H(7) | H(9)) & H(mercury_house))
                    ? B(ME) : B(MA);
        break;
    default:
        return VV_INVALID;
    }
    *helper_grahas = candidate & rashiphal_grahas;
    return VV_OK;
}

/* p. 31: friends and enemies; every other pair is equal (barabar). */
static const int lk_friends[9] = {
    [SU] = B(JU) | B(MA) | B(MO),  [MO] = B(SU) | B(ME),
    [ME] = B(SU) | B(VE) | B(RA),  [VE] = B(SA) | B(ME) | B(KE),
    [MA] = B(SU) | B(MO) | B(JU),  [JU] = B(SU) | B(MA) | B(MO),
    [SA] = B(ME) | B(VE) | B(RA),  [RA] = B(ME) | B(SA) | B(KE),
    [KE] = B(VE) | B(RA),
};
static const int lk_enemies[9] = {
    [SU] = B(VE) | B(SA) | B(RA),  [MO] = B(KE) | B(RA),
    [ME] = B(MO),                  [VE] = B(SU) | B(MO) | B(RA),
    [MA] = B(ME) | B(KE),          [JU] = B(VE) | B(ME),
    [SA] = B(SU) | B(MO) | B(MA),  [RA] = B(SU) | B(VE) | B(MA),
    [KE] = B(MO) | B(MA),
};

/* p. 51, by house (fixed sign) 1..12. */
static const int lk_lord[12] = {
    B(MA), B(VE), B(ME), B(MO), B(SU), B(ME), B(VE), B(MA), B(JU), B(SA), B(SA), B(JU)};
static const int lk_exalted[12] = {
    B(SU), B(MO), B(RA), B(JU), 0, B(ME) | B(RA), B(SA), 0, B(KE), B(MA), 0, B(VE) | B(KE)};
static const int lk_debilitated[12] = {
    B(SA), 0, B(KE), B(MA), 0, B(VE) | B(KE), B(SU), B(MO), B(RA), B(JU), 0, B(ME) | B(RA)};
/* p. 29 (chart) and p. 51. */
static const int lk_pakka[12] = {
    B(SU), B(JU), B(MA), B(MO), B(JU), B(KE), B(VE) | B(ME), B(MA) | B(SA),
    B(JU), B(SA), B(JU), B(RA)};
/* pp. 51 and 97–98: the graha that awakens a sleeping house. */
static const int lk_awakener[12] = {
    B(MA), B(MO), B(ME), B(MO), B(SU), B(RA), B(VE), B(MO), B(JU), B(SA), B(JU), B(KE)};

/* p. 102: aspect arrows, from house -> target houses and strength %. */
static const struct { int to[2], pct; } lk_aspect[12] = {
    {{7, 0}, 100}, {{0, 0}, 0},   {{9, 11}, 50}, {{10, 0}, 100},
    {{9, 0}, 50},  {{12, 0}, 25}, {{0, 0}, 0},   {{2, 0}, 25},
    {{0, 0}, 0},   {{0, 0}, 0},   {{0, 0}, 0},   {{0, 0}, 0},
};

VV_EXPORT int vv_lal_kitab_relation(int graha, int other, int *relation) {
    const int a = graha_index(graha), b = graha_index(other);
    if (!relation || a < 0 || b < 0) return VV_INVALID;
    *relation = (lk_friends[a] & B(b)) ? 1 : (lk_enemies[a] & B(b)) ? -1 : 0;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_palm_effect_classes(int sign_mark_house, int marked_sign,
                                               int graha_mark_house, int marked_graha,
                                               int subject_house, double out[3]) {
    const int mark = graha_index(marked_graha);
    double signs[12];
    if (!out || subject_house < 1 || subject_house > 12 ||
        graha_mark_house < 0 || graha_mark_house > 12 ||
        (graha_mark_house != 0 && mark < 0) ||
        vv_lal_kitab_palm_sign_chart(sign_mark_house, marked_sign, signs) != VV_OK)
        return VV_INVALID;

    out[0] = signs[0];
    out[1] = lk_lord[(int)signs[0] - 1];
    out[2] = graha_mark_house == subject_house ? B(mark) : 0;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_house_info(int house, double out[5]) {
    if (!out || house < 1 || house > 12) return VV_INVALID;
    out[0] = lk_lord[house - 1];
    out[1] = lk_exalted[house - 1];
    out[2] = lk_debilitated[house - 1];
    out[3] = lk_pakka[house - 1];
    out[4] = lk_awakener[house - 1];
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_drishti(int house, double out[3]) {
    if (!out || house < 1 || house > 12) return VV_INVALID;
    out[0] = lk_aspect[house - 1].to[0];
    out[1] = lk_aspect[house - 1].to[1];
    out[2] = lk_aspect[house - 1].pct;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_graha_drishti(int graha, int house, double out[4]) {
    const int index = graha_index(graha);
    if (index < 0 || vv_lal_kitab_drishti(house, out) != VV_OK)
        return VV_INVALID;
    static const struct { int from, to; } exceptional[9] = {
        [ME] = {12, 6},
        [SA] = {6, 2},
    };
    out[3] = exceptional[index].from == house ? exceptional[index].to : 0;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_saturn_eye_houses(int saturn_house, int *target_houses) {
    static const int targets[12] = {
        [0] = H(7), [1] = H(8) | H(12), [2] = H(5) | H(9) | H(11),
        [3] = H(2) | H(8) | H(10) | H(11), [9] = H(2) | H(3) | H(4) | H(5),
    };
    if (!target_houses || saturn_house < 1 || saturn_house > 12)
        return VV_INVALID;
    *target_houses = targets[saturn_house - 1];
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_mercury_reference(int mercury_house, double out[2]) {
    static const int references[12] = {
        B(SU), B(JU), B(MA), B(MO), B(JU), B(KE),
        B(ME) | B(VE), B(MA), 0, B(SA), B(JU), B(RA),
    };
    if (!out || mercury_house < 1 || mercury_house > 12)
        return VV_INVALID;
    out[0] = references[mercury_house - 1];
    out[1] = mercury_house == 3 ? 1 : mercury_house == 8 ? -1 : 0;
    return VV_OK;
}

static int read_houses(const int in[9], int h[9], int occ[13]) {
    for (int i = 0; i <= 12; ++i) occ[i] = 0;
    for (int g = 0; g < 9; ++g) {
        if (in[g] < 1 || in[g] > 12) return VV_INVALID;
        h[g] = in[g];
        occ[h[g]] |= B(g);
    }
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_effect_classes(int sun, int moon, int mercury, int venus, int mars,
                                          int jupiter, int saturn, int rahu, int ketu,
                                          double out[4]) {
    static const int grahaphal_by_house[] = {
        B(MA), B(RA) | B(KE), B(SA), B(MO), B(JU) | B(SU), B(ME) | B(KE),
        B(VE), B(MA), B(JU), B(SA), B(JU) | B(SA), B(RA),
    };
    static const int rashiphal_by_house[] = {
        B(RA), 0, B(SA), B(MA), 0, 0,
        0, B(VE) | B(KE), B(SA), B(ME) | B(KE), B(SA), B(ME) | B(JU) | B(RA),
    };
    static const int wealth_by_house[12] = {
        [5] = B(JU) | B(SU) | B(MA), [6] = B(SU),
    };
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!out || read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    int grahaphal = 0, rashiphal = 0, wealth = 0, neech = 0;
    for (int graha = 0; graha < 9; ++graha) {
        const int house = houses[graha] - 1;
        const int bit = B(graha);
        grahaphal |= grahaphal_by_house[house] & bit;
        rashiphal |= rashiphal_by_house[house] & bit;
        wealth |= wealth_by_house[house] & bit;
        neech |= lk_debilitated[house] & bit;
    }
    out[0] = grahaphal;
    out[1] = rashiphal;
    out[2] = wealth;
    out[3] = neech;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_chart_upay(int sun, int moon, int mercury, int venus, int mars,
                                      int jupiter, int saturn, int rahu, int ketu,
                                      int manda_grahas, int rashiphal_grahas, double out[5]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    const int valid_grahas = B(9) - 1;
    if (!out || ((manda_grahas | rashiphal_grahas) & ~valid_grahas) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    const int active[] = {
        [VV_LK_UPAY_MANDA_RAHU] = !!(manda_grahas & B(RA)),
        [VV_LK_UPAY_MANDA_KETU] = !!(manda_grahas & B(KE)),
        [VV_LK_UPAY_PAPI_PAIR] = saturn == rahu || saturn == ketu || rahu == ketu,
        [VV_LK_UPAY_MOON_VENUS] = moon == venus,
    };
    int contexts = 0;
    for (int context = 0; context < 4; ++context) {
        int helpers = 0;
        if (active[context]) {
            contexts |= B(context);
            vv_lal_kitab_upay_helper_mask(context, mars, mercury, rashiphal_grahas, &helpers);
        }
        out[context + 1] = helpers;
    }
    out[0] = contexts;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_ninth_house_upay(int sun, int moon, int mercury, int venus, int mars,
                                             int jupiter, int saturn, int rahu, int ketu,
                                             int manda_grahas, int rashiphal_grahas, double out[10]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!out || ((manda_grahas | rashiphal_grahas) & ~(B(9) - 1)) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    const int affected = occupied[9] & manda_grahas;
    out[0] = affected;
    for (int graha = 0; graha < 9; ++graha)
        out[graha + 1] = affected & B(graha) ? lk_friends[graha] & rashiphal_grahas : 0;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_subchart(int kind, int ordinal, int sun, int moon, int mercury,
                                    int venus, int mars, int jupiter, int saturn, int rahu,
                                    int ketu, double out[9]) {
    static const struct {
        int graha, first, last, relative;
    } rules[] = {
        [VV_LK_SUBCHART_MONTH]    = {SU, 1, 12, 0},
        [VV_LK_SUBCHART_DAY]      = {MA, 1, 31, 1},
        [VV_LK_SUBCHART_HOUR]     = {JU, 1, 24, 1},
        [VV_LK_SUBCHART_MINUTE]   = {SA, 1, 60, 0},
        [VV_LK_SUBCHART_SECOND]   = {ME, 1, 60, 1},
        [VV_LK_SUBCHART_NIGHT]    = {RA, 2,  2, 0},
        [VV_LK_SUBCHART_DAYLIGHT] = {KE, 2,  2, 0},
        [VV_LK_SUBCHART_WEEK]     = {VE, 1, 12, 0},
        [VV_LK_SUBCHART_DEGREE]   = {MO, 1, 12, 0},
    };
    if (!out || kind < VV_LK_SUBCHART_MONTH || kind > VV_LK_SUBCHART_DEGREE ||
        ordinal < rules[kind].first || ordinal > rules[kind].last)
        return VV_INVALID;

    const int houses[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    for (int g = 0; g < 9; ++g) {
        if (houses[g] < 1 || houses[g] > 12)
            return VV_INVALID;
    }
    const int anchor = houses[rules[kind].graha];
    const int target = 1 + (ordinal - 1 + rules[kind].relative * (anchor - 1)) % 12;
    for (int g = 0; g < 9; ++g)
        out[g] = rotate_house_number(houses[g], anchor, target);
    return VV_OK;
}

static int sleeping_grahas(const int h[9], const int occ[13]) {
    int mask = 0;
    for (int g = 0; g < 9; ++g) {
        const int house = h[g];
        int sleeps;
        if (lk_pakka[house - 1] & B(g)) continue;   /* p. 97: always awake */
        switch (house) {
        /* pp. 60, 73, 77, 79 and 97-98: houses of the later side sleep when the
         * house that wakes them is empty. */
        case 2:  sleeps = !occ[10]; break;
        case 7:  sleeps = !occ[1]; break;
        case 9:  sleeps = !occ[3] && !occ[5] && !occ[2]; break;
        case 10: sleeps = !occ[2]; break;
        case 11: sleeps = !occ[3]; break;
        case 12: sleeps = !occ[6]; break;
        default: {  /* p. 97: a graha whose aspect meets no graha sleeps. */
            const int t1 = lk_aspect[house - 1].to[0], t2 = lk_aspect[house - 1].to[1];
            sleeps = !occ[t1] && !(t2 && occ[t2]);
        }
        }
        if (sleeps) mask |= B(g);
    }
    return mask;
}

static int sleeping_houses(const int occ[13]) {
    int mask = 0;
    for (int k = 1; k <= 12; ++k) {
        int aspected = 0;
        if (occ[k]) continue;
        for (int f = 1; f <= 12; ++f)
            if (occ[f] && (lk_aspect[f - 1].to[0] == k || lk_aspect[f - 1].to[1] == k))
                aspected = 1;
        if (!aspected) mask |= H(k);
    }
    return mask;
}

/* pp. 125–127: debts, in the order of the VV_LK_RIN_* constants. */
static const struct { int houses, enemies; } lk_rin[9] = {
    {H(2) | H(5) | H(9) | H(12), B(VE) | B(ME) | B(RA)}, /* Pitri (Jupiter) */
    {H(5), B(VE) | B(SA) | B(RA) | B(KE)},               /* Self (Sun) */
    {H(4), B(KE)},                                       /* Matri (Moon) */
    {H(2) | H(7), B(SU) | B(RA) | B(MO)},                /* Stri (Venus) */
    {H(1) | H(8), B(ME) | B(KE)},                        /* Relatives (Mars) */
    {H(3) | H(6), B(MO)},                                /* Sister/daughter (Mercury) */
    {H(10) | H(11), B(SU) | B(MO) | B(MA)},              /* Zalimana (Saturn) */
    {H(12), B(SU) | B(VE) | B(MA)},                      /* Unborn (Rahu) */
    {H(6), B(MO) | B(MA)},                               /* Dargahi (Ketu) */
};

static int rin_mask(const int occ[13]) {
    int mask = 0;
    for (int r = 0; r < 9; ++r)
        for (int k = 1; k <= 12; ++k)
            if ((lk_rin[r].houses & H(k)) && (occ[k] & lk_rin[r].enemies)) mask |= 1 << r;
    return mask;
}

VV_EXPORT int vv_lal_kitab_rin_confirmed(int placement_rin, int manda_grahas, int *confirmed_rin) {
    static const int afflicted[] = {JU, SU, MO, VE, MA, ME, SA, RA, KE};
    const int all_flags = B(9) - 1;
    if (!confirmed_rin || (placement_rin & ~all_flags) || (manda_grahas & ~all_flags))
        return VV_INVALID;
    int matched = 0;
    for (int r = 0; r < 9; ++r) {
        if (manda_grahas & B(afflicted[r]))
            matched |= B(r);
    }
    *confirmed_rin = placement_rin & matched;
    return VV_OK;
}

/* p. 226, note 1: enemy pairs that blind house 10. */
static const int lk_blind_pairs[9] = {
    [ME] = B(JU) | B(MO) | B(MA), [VE] = B(JU) | B(MO) | B(RA),
    [SA] = B(SU) | B(MO) | B(MA), [RA] = B(SU) | B(MO) | B(MA) | B(JU),
    [KE] = B(SU) | B(MO) | B(MA),
};

static int teva_flags(const int h[9], const int occ[13]) {
    int flags = 0;
    for (int g = 0; g < 9; ++g)
        if ((occ[10] & B(g)) && (occ[10] & lk_blind_pairs[g])) flags |= 1;   /* blind */
    if (h[SU] == 4 && h[SA] == 7) flags |= 2;                                /* half blind */
    {   /* pp. 48–49 and 226: houses 1, 4, 7 and 10 (the closed fist). */
        const int fist = occ[1] | occ[4] | occ[7] | occ[10];
        const int papi = B(SA) | B(RA) | B(KE);
        if (!fist || !(fist & ~papi) || fist == B(ME)) flags |= 4;           /* minor */
    }
    {   /* pp. 43–44 and 227: both conditions together make the chart dharmi. */
        const int papa = h[RA] == 4 || h[KE] == 4 || h[RA] == h[MO] || h[KE] == h[MO];
        const int shani = h[SA] == 11 || h[SA] == h[JU];
        if (papa) flags |= 16;
        if (shani) flags |= 32;
        if (papa && shani) flags |= 8;
    }
    if (h[JU] == h[VE]) flags |= 64;                                         /* p. 227 */
    return flags;
}

static int kayam_mask(const int h[9], const int occ[13]) {
    int mask = 0;
    for (int g = 0; g < 9; ++g) {
        const int k = h[g], enemy = lk_enemies[g];
        int touched = (occ[k] & enemy) || (lk_lord[k - 1] & enemy) ||
                      (lk_pakka[k - 1] & enemy) || (lk_debilitated[k - 1] & B(g));
        for (int f = 1; f <= 12 && !touched; ++f)
            if ((lk_aspect[f - 1].to[0] == k || lk_aspect[f - 1].to[1] == k) &&
                (occ[f] & enemy))
                touched = 1;
        if (!touched) mask |= B(g);
    }
    return mask;
}

VV_EXPORT int vv_lal_kitab_saturn_eye_conditions(int sun, int moon, int mercury, int venus,
                                                 int mars, int jupiter, int saturn, int rahu,
                                                 int ketu, double out[2]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!out || read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    const int pap = B(RA) | B(KE);
    const int papi = pap | B(SA);
    const int friends = lk_friends[SA];
    int flags = 0;
    switch (houses[SA]) {
    case 5:
        if (!occupied[10])
            flags = VV_LK_SATURN_FIFTH_EMPTY_TENTH;
        else if (occupied[10] & (B(JU) | B(KE)))
            flags = VV_LK_SATURN_FIFTH_JUPITER_KETU_TENTH;
        break;
    case 6:
        if (!occupied[2])
            flags = VV_LK_SATURN_SIXTH_EMPTY_SECOND;
        break;
    case 7:
        if ((kayam_mask(houses, occupied) & B(SA)) ||
            !(sleeping_grahas(houses, occupied) & B(SA)))
            flags = VV_LK_SATURN_SEVENTH_KAYAM_OR_AWAKE;
        break;
    case 8:
        if (!occupied[3] || (occupied[3] & papi))
            flags = VV_LK_SATURN_EIGHTH_PAPI_OR_EMPTY_THIRD;
        break;
    case 9:
        if (occupied[2] & friends)
            flags = VV_LK_SATURN_NINTH_FRIEND_SECOND;
        break;
    case 11:
        if ((occupied[3] & pap) || (occupied[1] & friends))
            flags = VV_LK_SATURN_ELEVENTH_PAP_THIRD_OR_FRIEND_FIRST;
        break;
    case 12: {
        const int venus_mars = B(VE) | B(MA);
        if ((occupied[2] & friends) ||
            (kayam_mask(houses, occupied) & venus_mars) == venus_mars)
            flags = VV_LK_SATURN_TWELFTH_FRIEND_OR_KAYAM;
        break;
    }
    default:
        break;
    }
    int targets = 0;
    vv_lal_kitab_saturn_eye_houses(houses[SA], &targets);
    out[0] = targets;
    out[1] = flags;
    return VV_OK;
}

/* p. 27: pairs sharing a house and the artificial graha they make,
 * in the order of the VV_LK_MASNUI_* constants. */
static const int lk_masnui[13] = {
    B(SU) | B(VE), B(ME) | B(VE), B(SU) | B(JU), B(RA) | B(KE), B(SU) | B(ME),
    B(SU) | B(SA), B(JU) | B(RA), B(VE) | B(JU), B(MA) | B(ME), B(MA) | B(SA),
    B(SU) | B(SA), B(VE) | B(SA), B(MO) | B(SA)};

static int masnui_mask(const int occ[13]) {
    int mask = 0;
    for (int m = 0; m < 13; ++m)
        for (int k = 1; k <= 12; ++k)
            if ((occ[k] & lk_masnui[m]) == lk_masnui[m]) mask |= 1 << m;
    return mask;
}

VV_EXPORT int vv_lal_kitab_analysis(int sun, int moon, int mercury, int venus, int mars,
                                    int jupiter, int saturn, int rahu, int ketu,
                                    double out[6]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int h[9], occ[13];
    if (!out || read_houses(in, h, occ)) return VV_INVALID;
    out[0] = sleeping_grahas(h, occ);
    out[1] = sleeping_houses(occ);
    out[2] = rin_mask(occ);
    out[3] = teva_flags(h, occ);
    out[4] = kayam_mask(h, occ);
    out[5] = masnui_mask(occ);
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_pair_page(int grahas, int *printed_page) {
    static const unsigned short pages[9][9] = {
        [SU] = {[MO]=801, [ME]=811, [VE]=804, [MA]=808, [JU]=750, [SA]=820, [RA]=827, [KE]=831},
        [MO] = {[ME]=842, [VE]=833, [MA]=837, [JU]=755, [SA]=846, [RA]=853, [KE]=856},
        [ME] = {[VE]=863, [MA]=879, [JU]=775, [SA]=897, [RA]=899, [KE]=902},
        [VE] = {[MA]=858, [JU]=763, [SA]=869, [RA]=875, [KE]=877},
        [MA] = {[JU]=769, [SA]=885, [RA]=893, [KE]=894},
        [JU] = {[SA]=780, [RA]=790, [KE]=797},
        [SA] = {[RA]=903, [KE]=907},
        [RA] = {[KE]=909},
    };
    if (!printed_page || (grahas & ~(B(9) - 1)))
        return VV_INVALID;
    int first = -1, second = -1;
    for (int g = 0; g < 9; ++g) {
        if (!(grahas & B(g)))
            continue;
        if (second >= 0)
            return VV_INVALID;
        if (first < 0)
            first = g;
        else
            second = g;
    }
    if (second < 0)
        return VV_INVALID;
    *printed_page = pages[first][second];
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_pair_placement(int grahas, int first_house, int second_house,
                                          double out[3]) {
    /* First selected printed heading by chapter and house. The text
     * sometimes returns to the same house under a different assessment. */
    static const struct { int chapter; unsigned short page[12]; } entries[] = {
        {858, {0,0,860,862,0,0,860,860,862,861,0,0}},
        {863, {864,864,864,864,864,864,865,867,865,865,868,865}},
        {869, {870,0,870,871,0,0,874,0,871,871,0,872}},
        {875, {876,0,876,0,0,0,876,0,0,0,0,875}},
        {877, {878,0,0,0,0,878,0,0,878,0,0,878}},
        {879, {880,880,881,881,0,881,883,881,0,0,884,0}},
        {885, {887,887,887,887,887,887,888,887,887,888,892,889}},
        {893, {0,0,0,0,0,0,0,0,0,894,0,0}},
        {894, {0,895,0,896,0,896,0,896,895,895,896,0}},
        {897, {0,897,0,898,0,0,898,0,898,0,898,897}},
        {899, {901,0,901,0,0,0,0,901,901,0,901,901}},
        {902, {0,0,903,0,903,903,0,0,0,0,903,903}},
        {903, {0,905,0,0,0,0,906,0,905,0,0,905}},
        {907, {0,0,0,0,0,907,0,908,908,0,0,0}}
    };
    int chapter;
    if (!out || first_house < 1 || first_house > 12 || second_house < 1 ||
        second_house > 12 || vv_lal_kitab_pair_page(grahas, &chapter))
        return VV_INVALID;
    for (unsigned i = 0; i < sizeof entries / sizeof entries[0]; ++i) {
        if (entries[i].chapter != chapter) continue;
        const int shared = first_house == second_house ? first_house : 0;
        out[0] = chapter;
        out[1] = shared;
        out[2] = shared ? entries[i].page[shared - 1] : 0;
        return VV_OK;
    }
    return VV_INVALID;
}

VV_EXPORT int vv_lal_kitab_pair_context_flags(int sun, int moon, int mercury, int venus,
                                             int mars, int jupiter, int saturn, int rahu,
                                             int ketu, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int h[9], occ[13];
    if (!flags || read_houses(in, h, occ) != VV_OK) return VV_INVALID;
    int bits = 0;
    if (h[ME] == 2 && h[MA] == 2 && !occ[8])
        bits |= VV_LK_PAIR_ME_MA_2_EMPTY_8;
    if (h[ME] == 3 && h[MA] == 3 && h[VE] == 9)
        bits |= VV_LK_PAIR_ME_MA_3_VE_9;
    if (h[MA] == 10 && h[SA] == 10 && h[MO] == 4)
        bits |= VV_LK_PAIR_MA_SA_10_MO_4;
    if (h[ME] == h[RA]) {
        switch (h[ME]) {
        case 2: case 3: case 5: case 6: bits |= VV_LK_PAIR_ME_RA_2_3_5_6; break;
        case 7: case 10: case 11: bits |= VV_LK_PAIR_ME_RA_7_10_11; break;
        case 1: case 4: case 8: case 9: bits |= VV_LK_PAIR_ME_RA_1_4_8_9; break;
        case 12: bits |= VV_LK_PAIR_ME_RA_12; break;
        }
    }
    if (h[VE] == 10 && h[MA] == 10 && occ[2])
        bits |= VV_LK_PAIR_VE_MA_10_OCC_2;
    if (h[VE] == 9 && h[ME] == 9 &&
        ((occ[1] | occ[3] | occ[6] | occ[7] | occ[9] | occ[11]) & (B(MO) | B(KE) | B(JU))))
        bits |= VV_LK_PAIR_VE_ME_9_SUPPORT;
    if (h[VE] == 4 && h[SA] == 4 && h[SU] == 10)
        bits |= VV_LK_PAIR_VE_SA_4_SU_10;
    if (h[VE] == 3 && h[RA] == 3)
        bits |= VV_LK_PAIR_VE_RA_3;
    if (h[VE] == 1 && h[KE] == 1 && h[MA] == 4)
        bits |= VV_LK_PAIR_VE_KE_1_MA_4;
    if (h[MA] == 10 && h[RA] == 10 && h[KE] == 4 && h[SU] == 6)
        bits |= VV_LK_PAIR_MA_RA_10_KE_4_SU_6;
    if (h[MA] == h[KE] && h[VE] == h[SA])
        bits |= VV_LK_PAIR_MA_KE_VE_SA;
    if (h[ME] == 4 && h[SA] == 4 && h[MO] == 4)
        bits |= VV_LK_PAIR_ME_SA_4_MO_4;
    if (h[ME] == h[KE] && (h[ME] == 3 || h[ME] == 11))
        bits |= VV_LK_PAIR_ME_KE_3_11;
    if (h[SA] == 7 && h[RA] == 7 && (h[VE] == 4 || h[VE] == 8 || h[VE] == 9))
        bits |= VV_LK_PAIR_SA_RA_7_VE_4_8_9;
    if (h[SA] == 8 && h[KE] == 8)
        bits |= VV_LK_PAIR_SA_KE_8;
    *flags = bits;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_node_helper(int house, int adverse, int *helper) {
    static const int helpers[12] = {[0] = B(SU), [3] = B(JU), [6] = B(SA), [9] = B(MA)};
    if (!helper || house < 1 || house > 12 || (adverse != 0 && adverse != 1))
        return VV_INVALID;
    *helper = adverse ? helpers[house - 1] : 0;
    return VV_OK;
}

/* Dedicated group headings in the Pancholi transcription, in page order. */
static const unsigned short lk_group_pages[1 << 9] = {
    [B(JU) | B(SU) | B(MO)] = 917,
    [B(JU) | B(SU) | B(VE)] = 917,
    [B(JU) | B(SU) | B(MA)] = 917,
    [B(JU) | B(SU) | B(ME)] = 918,
    [B(JU) | B(SU) | B(SA)] = 919,
    [B(JU) | B(SU) | B(RA)] = 920,
    [B(JU) | B(SU) | B(KE)] = 920,
    [B(JU) | B(MO) | B(VE)] = 920,
    [B(JU) | B(MO) | B(MA)] = 921,
    [B(JU) | B(MO) | B(ME)] = 921,
    [B(JU) | B(MO) | B(SA)] = 922,
    [B(JU) | B(MO) | B(RA)] = 922,
    [B(JU) | B(MO) | B(KE)] = 923,
    [B(JU) | B(VE) | B(MA)] = 923,
    [B(JU) | B(VE) | B(ME)] = 923,
    [B(JU) | B(VE) | B(SA)] = 924,
    [B(JU) | B(MA) | B(ME)] = 924,
    [B(JU) | B(MA) | B(SA)] = 924,
    [B(JU) | B(MA) | B(KE)] = 925,
    [B(JU) | B(ME) | B(SA)] = 925,
    [B(JU) | B(ME) | B(RA)] = 926,
    [B(JU) | B(ME) | B(KE)] = 926,
    [B(JU) | B(SA) | B(RA)] = 926,
    [B(JU) | B(SA) | B(KE)] = 927,
    [B(JU) | B(RA) | B(KE)] = 927,
    [B(SU) | B(MO) | B(VE)] = 927,
    [B(SU) | B(MO) | B(ME)] = 928,
    [B(SU) | B(MO) | B(RA)] = 928,
    [B(SU) | B(MO) | B(KE)] = 929,
    [B(SU) | B(VE) | B(ME)] = 929,
    [B(SU) | B(VE) | B(SA)] = 931,
    [B(SU) | B(VE) | B(RA)] = 931,
    [B(SU) | B(VE) | B(KE)] = 931,
    [B(SU) | B(MA) | B(ME)] = 932,
    [B(SU) | B(MA) | B(SA)] = 932,
    [B(SU) | B(ME) | B(SA)] = 932,
    [B(SU) | B(ME) | B(RA)] = 933,
    [B(SU) | B(ME) | B(KE)] = 934,
    [B(MO) | B(VE) | B(ME)] = 934,
    [B(MO) | B(VE) | B(SA)] = 935,
    [B(MO) | B(MA) | B(ME)] = 936,
    [B(MO) | B(MA) | B(SA)] = 936,
    [B(MO) | B(MA) | B(RA)] = 937,
    [B(MO) | B(MA) | B(KE)] = 937,
    [B(MO) | B(ME) | B(SA)] = 937,
    [B(MO) | B(ME) | B(RA)] = 938,
    [B(MO) | B(SA) | B(RA)] = 938,
    [B(VE) | B(MA) | B(ME)] = 938,
    [B(VE) | B(MA) | B(SA)] = 938,
    [B(VE) | B(ME) | B(SA)] = 939,
    [B(VE) | B(ME) | B(RA)] = 940,
    [B(VE) | B(ME) | B(KE)] = 940,
    [B(VE) | B(SA) | B(KE)] = 940,
    [B(VE) | B(RA) | B(KE)] = 940,
    [B(MA) | B(ME) | B(SA)] = 941,
    [B(MA) | B(SA) | B(KE)] = 941,
    [B(ME) | B(SA) | B(RA)] = 942,
    [B(ME) | B(RA) | B(KE)] = 942,
    [B(SA) | B(RA) | B(KE)] = 942,
    [B(JU) | B(SU) | B(MO) | B(MA)] = 944,
    [B(JU) | B(SU) | B(VE) | B(MA)] = 945,
    [B(JU) | B(SU) | B(VE) | B(ME)] = 945,
    [B(JU) | B(MO) | B(ME) | B(SA)] = 945,
    [B(JU) | B(MO) | B(ME) | B(RA)] = 945,
    [B(JU) | B(ME) | B(SA) | B(RA)] = 946,
    [B(SU) | B(MO) | B(VE) | B(ME)] = 946,
    [B(SU) | B(MO) | B(MA) | B(SA)] = 946,
    [B(SU) | B(MO) | B(ME) | B(KE)] = 946,
    [B(SU) | B(VE) | B(ME) | B(SA)] = 947,
    [B(SU) | B(MA) | B(ME) | B(SA)] = 947,
    [B(MO) | B(VE) | B(MA) | B(ME)] = 947,
    [B(MO) | B(VE) | B(MA) | B(SA)] = 947,
    [B(MO) | B(VE) | B(ME) | B(SA)] = 948,
    [B(VE) | B(MA) | B(ME) | B(RA)] = 948,
    [B(VE) | B(MA) | B(ME) | B(KE)] = 948,
    [B(MA) | B(ME) | B(SA) | B(RA)] = 948,
    [B(JU) | B(SU) | B(VE) | B(ME) | B(SA)] = 949,
};

VV_EXPORT int vv_lal_kitab_group_page(int grahas, int *printed_page) {
    if (!printed_page || (grahas & ~(B(9) - 1)))
        return VV_INVALID;
    const int others = grahas & (grahas - 1);
    if (!(others & (others - 1)))
        return VV_INVALID;
    *printed_page = lk_group_pages[grahas];
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_group_match(int grahas, int year_of_life, int sun, int moon, int mercury,
                                    int venus, int mars, int jupiter, int saturn, int rahu, int ketu,
                                    int manda_grahas, int manda_houses, int nasht_grahas,
                                    int kayam_grahas, double out[4]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int h[9], occ[13];
    if (!out || year_of_life < 1 || year_of_life > 120 ||
        ((grahas | manda_grahas | nasht_grahas | kayam_grahas) & ~511) ||
        (manda_houses & ~4095) || (nasht_grahas & kayam_grahas) ||
        read_houses(in, h, occ) != VV_OK)
        return VV_INVALID;
    int count = 0;
    for (int bits = grahas; bits; bits &= bits - 1) ++count;
    if (count < 3 || count > 5) return VV_INVALID;

    const int page = lk_group_pages[grahas];
    out[0] = page;
    out[1] = out[2] = out[3] = 0;
    if (!page) return VV_OK;
    for (int house = 1; house <= 12; ++house) {
        if ((occ[house] & grahas) != grahas) continue;
        const int extra = occ[house] & ~grahas;
        int flags = extra ? VV_LK_MATCH_SUBSET : VV_LK_MATCH_EXACT;
        if (grahas == (B(JU) | B(MA) | B(ME)) && house == 8 && rahu == 11 && ketu == 5)
            flags |= VV_LK_MATCH_JU_MA_ME_8_RA_11_KE_5;
        if (grahas == (B(JU) | B(MA) | B(KE)) && year_of_life <= 45)
            flags |= VV_LK_MATCH_JU_MA_KE_THROUGH_45;
        if (grahas == (B(MO) | B(MA) | B(KE))) {
            if (year_of_life <= 48)
                flags |= VV_LK_MATCH_MO_MA_KE_THROUGH_48;
            if ((manda_houses & H(7)) || (manda_grahas & B(VE)))
                flags |= VV_LK_MATCH_MO_MA_KE_MANDA_7_OR_VE;
        }
        /* p. 942 refers to p. 940. Do not alter Venus's actual placement. */
        if (grahas == (B(ME) | B(SA) | B(RA)) && house == 7)
            flags |= VV_LK_MATCH_ME_SA_RA_REFERENCE_7;
        if (grahas == (B(SU) | B(MA) | B(ME) | B(SA))) {
            if ((nasht_grahas & grahas) == grahas)
                flags |= VV_LK_MATCH_SU_MA_ME_SA_NASHT;
            if ((kayam_grahas & grahas) == grahas)
                flags |= VV_LK_MATCH_SU_MA_ME_SA_KAYAM;
        }
        if (grahas == (B(MA) | B(ME) | B(SA) | B(RA)) && (manda_grahas & B(ME)))
            flags |= VV_LK_MATCH_MA_ME_SA_RA_ME_MANDA;
        if (grahas == (B(JU) | B(MO) | B(VE))) {
            if (house == 7 && (manda_grahas & B(SU)))
                flags |= VV_LK_MATCH_JU_MO_VE_7_SU_MANDA;
            if (house == 2 && (nasht_grahas & B(MA)))
                flags |= VV_LK_MATCH_JU_MO_VE_2_MA_NASHT;
        }
        if (grahas == (B(JU) | B(ME) | B(SA)) && house != 12 && (manda_grahas & B(ME)))
            flags |= VV_LK_MATCH_JU_ME_SA_OUTSIDE_12_ME_MANDA;
        if (grahas == (B(MO) | B(SA) | B(RA))) {
            if (year_of_life >= 33 && year_of_life <= 36)
                flags |= VV_LK_MATCH_MO_SA_RA_33_36;
            if (year_of_life == 39)
                flags |= VV_LK_MATCH_MO_SA_RA_39;
        }
        if (grahas == (B(JU) | B(MO) | B(ME) | B(RA)) && year_of_life <= 42)
            flags |= VV_LK_MATCH_JU_MO_ME_RA_THROUGH_42;
        out[1] = house;
        out[2] = extra;
        out[3] = flags;
        break;
    }
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_chart_reading_pages(int sun, int moon, int mercury, int venus,
                                               int mars, int jupiter, int saturn, int rahu,
                                               int ketu, double out[12]) {
    static const int bodies[9] = {
        VV_SUN, VV_MOON, VV_MERCURY, VV_VENUS, VV_MARS, VV_JUPITER, VV_SATURN, VV_RAHU, VV_KETU,
    };
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupants[13];
    if (!out || read_houses(in, houses, occupants) != VV_OK)
        return VV_INVALID;
    for (int house = 1; house <= 12; ++house) {
        const int grahas = occupants[house];
        const int others = grahas & (grahas - 1);
        int page = 0;
        if (others & (others - 1))
            page = lk_group_pages[grahas];
        else if (others)
            vv_lal_kitab_pair_page(grahas, &page);
        else if (grahas) {
            int graha = 0;
            while (!(grahas & B(graha)))
                ++graha;
            vv_lal_kitab_phaladesh_page(bodies[graha], house, &page);
        }
        out[house - 1] = page;
    }
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_group_context(int year_of_life, int sun, int moon, int mercury,
                                      int venus, int mars, int jupiter, int saturn, int rahu,
                                      int ketu, double out[4]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int h[9], occ[13];
    if (!out || year_of_life < 1 || year_of_life > 120 || read_houses(in, h, occ) != VV_OK)
        return VV_INVALID;
    const int four = occ[jupiter] == (B(JU) | B(MO) | B(ME) | B(RA));
    out[0] = four ? jupiter : 0;
    out[1] = four ? (year_of_life <= 42 ? 1 : 2) : 0;
    out[2] = out[3] = 0;
    for (int house = 1; house <= 12; ++house) {
        int count = 0;
        for (int mask = occ[house]; mask; mask &= mask - 1) ++count;
        if (count != 5) continue;
        const int nodes = occ[house] & (B(RA) | B(KE));
        out[2] = house;
        out[3] = !(occ[house] & B(ME)) && (nodes == B(RA) || nodes == B(KE));
        break;
    }
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_extra_triple_flags(int sun, int moon, int mercury, int venus, int mars,
                                           int jupiter, int saturn, int rahu, int ketu, int *flags) {
    static const struct { int a, b, c, allowed, flag; } rules[] = {
        {JU, SU, RA, H(5), VV_LK_EXTRA_JU_SU_RA_5},
        {JU, SU, KE, H(5), VV_LK_EXTRA_JU_SU_KE_5},
        {JU, MO, VE, H(7), VV_LK_EXTRA_JU_MO_VE_7},
        {JU, MO, ME, H(2) | H(3) | H(4), VV_LK_EXTRA_JU_MO_ME_2_3_4},
        {JU, MO, SA, H(2) | H(9) | H(11), VV_LK_EXTRA_JU_MO_SA_2_9_11},
        {JU, MO, RA, H(12), VV_LK_EXTRA_JU_MO_RA_12},
        {JU, SA, RA, H(2) | H(12), VV_LK_EXTRA_JU_SA_RA_2_12},
        {SU, MO, VE, H(9), VV_LK_EXTRA_SU_MO_VE_9},
        {SU, MO, ME, H(1) | H(7) | H(10) | H(2), VV_LK_EXTRA_SU_MO_ME_1_7_10_2},
        {SU, MO, RA, H(5), VV_LK_EXTRA_SU_MO_RA_5},
        {SU, VE, ME, H(8), VV_LK_EXTRA_SU_VE_ME_8},
        {SU, VE, ME, H(9) | H(10), VV_LK_EXTRA_SU_VE_ME_9_10},
        {SU, VE, RA, H(1), VV_LK_EXTRA_SU_VE_RA_1},
        {SU, VE, KE, H(1), VV_LK_EXTRA_SU_VE_KE_1},
        {MO, MA, ME, H(1) | H(4) | H(5), VV_LK_EXTRA_MO_MA_ME_1_4_5},
        {MO, MA, SA, H(11), VV_LK_EXTRA_MO_MA_SA_11},
        {MO, MA, SA, H(3) | H(4) | H(8), VV_LK_EXTRA_MO_MA_SA_3_4_8},
        {MO, ME, SA, H(4), VV_LK_EXTRA_MO_ME_SA_4},
        {MO, SA, RA, H(12), VV_LK_EXTRA_MO_SA_RA_12},
        {VE, MA, ME, H(3), VV_LK_EXTRA_VE_MA_ME_3},
        {VE, ME, RA, H(7), VV_LK_EXTRA_VE_ME_RA_7},
        {VE, ME, KE, H(7), VV_LK_EXTRA_VE_ME_KE_7},
        {MA, ME, SA, H(6), VV_LK_EXTRA_MA_ME_SA_6},
        {MA, ME, SA, H(2) | H(12), VV_LK_EXTRA_MA_ME_SA_2_12},
        {ME, RA, KE, H(1), VV_LK_EXTRA_ME_RA_KE_1},
    };
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int h[9], occ[13];
    if (!flags || read_houses(in, h, occ) != VV_OK) return VV_INVALID;
    int mask = 0;
    for (size_t i = 0; i < sizeof rules / sizeof rules[0]; ++i) {
        const int shared = h[rules[i].a];
        if (shared == h[rules[i].b] && shared == h[rules[i].c] && (rules[i].allowed & H(shared)))
            mask |= rules[i].flag;
    }
    if (sun == moon && moon == mercury && (jupiter == 3 || saturn == 3 || rahu == 3))
        mask |= VV_LK_EXTRA_SU_MO_ME_WITH_JU_SA_RA_ANY_3;
    if (sun == 3 && venus == 3 && mercury == 3 && saturn == 12)
        mask |= VV_LK_EXTRA_SU_VE_ME_3_SA_12;
    *flags = mask;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_triple_flags(int sun, int moon, int mercury, int venus, int mars,
                                        int jupiter, int saturn, int rahu, int ketu, int *flags) {
    static const struct {
        int grahas, houses, flag;
    } criteria[] = {
        {B(JU) | B(VE) | B(ME), H(7), VV_LK_TRIPLE_JU_VE_ME_7},
        {B(JU) | B(VE) | B(SA), H(9), VV_LK_TRIPLE_JU_VE_SA_9},
        {B(JU) | B(MA) | B(SA), H(2), VV_LK_TRIPLE_JU_MA_SA_2},
        {B(JU) | B(ME) | B(SA), H(12), VV_LK_TRIPLE_JU_ME_SA_12},
        {B(JU) | B(ME) | B(RA), H(12), VV_LK_TRIPLE_JU_ME_RA_12},
        {B(JU) | B(ME) | B(KE), H(2), VV_LK_TRIPLE_JU_ME_KE_2},
        {B(SU) | B(MA) | B(SA), H(11), VV_LK_TRIPLE_SU_MA_SA_11},
        {B(SU) | B(ME) | B(SA), H(2) | H(5) | H(9) | H(12), VV_LK_TRIPLE_SU_ME_SA_2_5_9_12},
        {B(JU) | B(SU) | B(MA), H(8), VV_LK_TRIPLE_JU_SU_MA_8},
        {B(JU) | B(SU) | B(ME), H(5), VV_LK_TRIPLE_JU_SU_ME_5},
        {B(JU) | B(SU) | B(SA), H(6), VV_LK_TRIPLE_JU_SU_SA_6},
        {B(JU) | B(ME) | B(SA), H(7), VV_LK_TRIPLE_JU_ME_SA_7},
        {B(MO) | B(VE) | B(ME), H(4), VV_LK_TRIPLE_MO_VE_ME_4},
        {B(MO) | B(VE) | B(ME), H(5), VV_LK_TRIPLE_MO_VE_ME_5},
        {B(SA) | B(RA) | B(KE), H(8), VV_LK_TRIPLE_SA_RA_KE_8},
        {B(SU) | B(MO) | B(KE), H(5), VV_LK_TRIPLE_SU_MO_KE_5},
    };
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupants[13];
    if (!flags || read_houses(in, houses, occupants) != VV_OK)
        return VV_INVALID;
    int result = 0;
    for (size_t i = 0; i < sizeof criteria / sizeof criteria[0]; ++i) {
        for (int house = 1; house <= 12; ++house) {
            if ((criteria[i].houses & H(house)) &&
                (occupants[house] & criteria[i].grahas) == criteria[i].grahas)
                result |= criteria[i].flag;
        }
    }
    const int sun_mercury_saturn = B(SU) | B(ME) | B(SA);
    if (houses[JU] == 2 && (occupants[8] & sun_mercury_saturn) == sun_mercury_saturn)
        result |= VV_LK_TRIPLE_SU_ME_SA_8_JU_2;
    const int jupiter_sun_mercury = B(JU) | B(SU) | B(ME);
    if (houses[SA] == 2 && (occupants[8] & jupiter_sun_mercury) == jupiter_sun_mercury)
        result |= VV_LK_TRIPLE_JU_SU_ME_8_SA_2;
    if (houses[VE] == 3 && (occupants[2] & jupiter_sun_mercury) == jupiter_sun_mercury)
        result |= VV_LK_TRIPLE_JU_SU_ME_2_VE_3;
    if (houses[ME] == 1 && houses[RA] == 1 && houses[KE] == 1 && houses[SA] == 8)
        result |= VV_LK_TRIPLE_ME_RA_KE_1_SA_8;
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_large_group_flags(int sun, int moon, int mercury, int venus, int mars,
                                             int jupiter, int saturn, int rahu, int ketu, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    static const struct {
        int grahas, house, flag;
    } conditions[] = {
        {B(JU) | B(MO) | B(ME) | B(SA), 2, VV_LK_GROUP_JU_MO_ME_SA_2},
        {B(JU) | B(MO) | B(ME) | B(SA), 6, VV_LK_GROUP_JU_MO_ME_SA_6},
        {B(JU) | B(ME) | B(SA) | B(RA), 12, VV_LK_GROUP_JU_ME_SA_RA_12},
        {B(SU) | B(VE) | B(ME) | B(SA), 4, VV_LK_GROUP_SU_VE_ME_SA_4},
        {B(MO) | B(VE) | B(MA) | B(SA), 2, VV_LK_GROUP_MO_VE_MA_SA_2},
        {B(VE) | B(MA) | B(ME) | B(RA), 7, VV_LK_GROUP_VE_MA_ME_NODE_7},
        {B(VE) | B(MA) | B(ME) | B(KE), 7, VV_LK_GROUP_VE_MA_ME_NODE_7},
    };
    int result = 0;
    for (size_t i = 0; i < sizeof conditions / sizeof conditions[0]; ++i) {
        if (occupied[conditions[i].house] == conditions[i].grahas)
            result |= conditions[i].flag;
    }
    if (occupied[3] == (B(JU) | B(SU) | B(VE) | B(ME)) && !occupied[11])
        result |= VV_LK_GROUP_JU_SU_VE_ME_3_EMPTY_11;
    if ((H(sun) | H(moon) | H(mars) | H(saturn)) == (H(2) | H(6) | H(8) | H(12)))
        result |= VV_LK_GROUP_SU_MO_MA_SA_SPLIT;
    if (occupied[jupiter] == (B(JU) | B(SU) | B(VE) | B(ME) | B(SA)))
        result |= jupiter <= 6 ? VV_LK_GROUP_PANCHAYAT_FIRST_SIX : VV_LK_GROUP_PANCHAYAT_LAST_SIX;
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_jupiter_first_flags(int year_of_life, int sun, int moon, int mercury,
                                               int venus, int mars, int jupiter, int saturn,
                                               int rahu, int ketu, int saturn_manda, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        (saturn_manda != 0 && saturn_manda != 1) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;
    if (jupiter != 1) {
        *flags = 0;
        return VV_OK;
    }

    int result = 0;
    if (occupied[7] && !(occupied[1] & lk_enemies[JU]))
        result |= VV_LK_JUPITER_FIRST_OCCUPIED_SEVENTH;
    if (!occupied[7])
        result |= VV_LK_JUPITER_FIRST_EMPTY_SEVENTH;
    if (mars == 7)
        result |= VV_LK_JUPITER_FIRST_MARS_SEVENTH;
    if (sun == 9)
        result |= VV_LK_JUPITER_FIRST_SUN_NINTH;
    if (saturn == 9)
        result |= VV_LK_JUPITER_FIRST_SATURN_NINTH;

    /* The p. 252 conditions name either Jupiter's company in 1 or
     * a placement in the four houses specified in that passage. */
    const int relevant = H(1) | H(2) | H(5) | H(9) | H(12);
    if ((relevant & H(rahu)) && year_of_life >= 8 && year_of_life <= 12)
        result |= VV_LK_JUPITER_FIRST_RAHU_8_12;
    if ((relevant & H(venus)) && year_of_life >= 13 && year_of_life <= 15)
        result |= VV_LK_JUPITER_FIRST_VENUS_13_15;
    if (relevant & H(mercury)) {
        if (year_of_life >= 16 && year_of_life <= 19)
            result |= VV_LK_JUPITER_FIRST_MERCURY_16_19;
        else if (year_of_life >= 20 && year_of_life <= 21)
            result |= VV_LK_JUPITER_FIRST_MERCURY_LIMIT_20_21;
    }
    if (saturn_manda && year_of_life >= 18 && year_of_life <= 27 &&
        varshphal_house[year_of_life - 1][saturn - 1] == 7)
        result |= VV_LK_JUPITER_FIRST_MANDA_SATURN_ANNUAL_SEVENTH;
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_jupiter_second_flags(int year_of_life, int sun, int moon, int mercury,
                                                int venus, int mars, int jupiter, int saturn,
                                                int rahu, int ketu, int manda_grahas,
                                                int uttam_grahas, int kayam_grahas, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        ((manda_grahas | uttam_grahas | kayam_grahas) & ~(B(9) - 1)) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;
    if (jupiter != 2) {
        *flags = 0;
        return VV_OK;
    }

    const int sixth_grahas = B(SU) | B(MO) | B(SA) | B(RA) | B(ME);
    const int ninth_exclusions = B(ME) | B(VE) | B(RA) | manda_grahas;
    const int moon_mars = B(MO) | B(MA);
    int result = 0;
    if (!occupied[8]) {
        result |= VV_LK_JUPITER_SECOND_EMPTY_EIGHTH;
        if (occupied[6] & sixth_grahas)
            result |= VV_LK_JUPITER_SECOND_EMPTY_EIGHTH_WITH_SIXTH;
    }
    if (year_of_life == 27)
        result |= VV_LK_JUPITER_SECOND_YEAR_27;
    if (year_of_life >= 16 && year_of_life <= 32)
        result |= VV_LK_JUPITER_SECOND_YEARS_16_32;
    if (occupied[2] == B(JU) && (uttam_grahas & B(JU)) &&
        !(occupied[9] & ninth_exclusions) && (kayam_grahas & B(JU)))
        result |= VV_LK_JUPITER_SECOND_LONE_KAYAM_CLEAR_NINTH;
    if (occupied[8] && occupied[9] && occupied[10] && occupied[12])
        result |= VV_LK_JUPITER_SECOND_FOUR_HOUSES_OCCUPIED;
    if ((occupied[8] & moon_mars) == moon_mars)
        result |= VV_LK_JUPITER_SECOND_MOON_MARS_EIGHTH;
    if (varshphal_house[year_of_life - 1][saturn - 1] == 2)
        result |= VV_LK_JUPITER_SECOND_SATURN_ANNUAL_SECOND;
    if ((occupied[2] | occupied[8]) & manda_grahas)
        result |= VV_LK_JUPITER_SECOND_MANDA_SECOND_OR_EIGHTH;
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_jupiter_third_flags(int year_of_life, int sun, int moon, int mercury,
                                               int venus, int mars, int jupiter, int saturn,
                                               int rahu, int ketu, int context, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    const int context_mask = (VV_LK_JUPITER_THIRD_INPUT_SATURN_NEK << 1) - 1;
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        (context & ~context_mask) || read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;
    if (jupiter != 3) {
        *flags = 0;
        return VV_OK;
    }

    int result = 0;
    const int friends = lk_friends[JU];
    if (context & VV_LK_JUPITER_THIRD_INPUT_JUPITER_KAYAM) {
        result |= VV_LK_JUPITER_THIRD_KAYAM;
        if (occupied[11])
            result |= VV_LK_JUPITER_THIRD_KAYAM_ELEVENTH_OCCUPIED;
        if (occupied[9])
            result |= VV_LK_JUPITER_THIRD_KAYAM_NINTH_OCCUPIED;
        if (occupied[5] & friends)
            result |= VV_LK_JUPITER_THIRD_KAYAM_FRIEND_FIFTH;
    }
    const int mars_and_second = VV_LK_JUPITER_THIRD_INPUT_MARS_NEK |
                                VV_LK_JUPITER_THIRD_INPUT_HOUSE_TWO_UTTAM;
    if (year_of_life >= 26 && varshphal_house[year_of_life - 1][jupiter - 1] == 3 &&
        ((context & mars_and_second) == mars_and_second || (occupied[2] & friends)))
        result |= VV_LK_JUPITER_THIRD_JUPITER_ANNUAL_RETURN;
    if (mars == 2 || saturn == 9)
        result |= VV_LK_JUPITER_THIRD_MARS_SECOND_OR_SATURN_NINTH;
    if (saturn == 2)
        result |= VV_LK_JUPITER_THIRD_SATURN_SECOND;
    if (saturn == 9)
        result |= VV_LK_JUPITER_THIRD_SATURN_NINTH;
    if (mercury == 7)
        result |= VV_LK_JUPITER_THIRD_MERCURY_SEVENTH;
    if (moon == 12)
        result |= VV_LK_JUPITER_THIRD_MOON_TWELFTH;
    if (saturn == 4 && (context & VV_LK_JUPITER_THIRD_INPUT_MERCURY_MANDA))
        result |= VV_LK_JUPITER_THIRD_SATURN_FOURTH_MERCURY_MANDA;
    if (context & VV_LK_JUPITER_THIRD_INPUT_MARS_BAD)
        result |= VV_LK_JUPITER_THIRD_MARS_BAD;
    if (context & VV_LK_JUPITER_THIRD_INPUT_SATURN_NEK)
        result |= VV_LK_JUPITER_THIRD_SATURN_NEK;
    if (sleeping_grahas(houses, occupied) & B(JU))
        result |= VV_LK_JUPITER_THIRD_JUPITER_SLEEPING;
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_jupiter_fourth_flags(int year_of_life, int sun, int moon, int mercury,
                                                int venus, int mars, int jupiter, int saturn,
                                                int rahu, int ketu, int manda_grahas,
                                                int uttam_grahas, int context, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    const int context_mask = VV_LK_JUPITER_FOURTH_INPUT_MOON_KAYAM |
                             VV_LK_JUPITER_FOURTH_INPUT_SATURN_PAPI;
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        ((manda_grahas | uttam_grahas) & ~(B(9) - 1)) || (context & ~context_mask) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;
    if (jupiter != 4) {
        *flags = 0;
        return VV_OK;
    }

    const int reference_grahas = occupied[2] | occupied[5] | occupied[9] |
                                 occupied[11] | occupied[12];
    int enemies = B(ME) | B(VE) | B(RA);
    if (context & VV_LK_JUPITER_FOURTH_INPUT_SATURN_PAPI)
        enemies |= B(SA);

    int result = 0;
    if (!(reference_grahas & enemies))
        result |= VV_LK_JUPITER_FOURTH_REFERENCE_HOUSES_CLEAR;
    if (moon == 1 && saturn == 10)
        result |= VV_LK_JUPITER_FOURTH_MOON_FIRST_SATURN_TENTH;
    if (uttam_grahas & (B(SU) | B(MA)))
        result |= VV_LK_JUPITER_FOURTH_SUN_OR_MARS_UTTAM;
    if (moon == 2)
        result |= VV_LK_JUPITER_FOURTH_MOON_SECOND;
    else
        result |= VV_LK_JUPITER_FOURTH_MOON_SUPPORT;
    if (sleeping_grahas(houses, occupied) & B(JU))
        result |= VV_LK_JUPITER_FOURTH_JUPITER_SLEEPING;
    if (context & VV_LK_JUPITER_FOURTH_INPUT_MOON_KAYAM)
        result |= VV_LK_JUPITER_FOURTH_MOON_KAYAM;
    if (uttam_grahas & B(KE))
        result |= VV_LK_JUPITER_FOURTH_KETU_UTTAM;
    if ((uttam_grahas & B(ME)) || sun == 10)
        result |= VV_LK_JUPITER_FOURTH_MERCURY_UTTAM_OR_SUN_TENTH;
    if (H(saturn) & (H(2) | H(9) | H(10)))
        result |= VV_LK_JUPITER_FOURTH_SATURN_SECOND_NINTH_TENTH;
    if (uttam_grahas & B(RA))
        result |= VV_LK_JUPITER_FOURTH_RAHU_UTTAM;
    if (mercury == 10 && varshphal_house[year_of_life - 1][9] == 4)
        result |= VV_LK_JUPITER_FOURTH_MERCURY_RETURN;
    if (manda_grahas & B(SA))
        result |= VV_LK_JUPITER_FOURTH_SATURN_MANDA;
    if (occupied[10] & enemies)
        result |= VV_LK_JUPITER_FOURTH_ENEMY_TENTH;
    if (manda_grahas & B(RA))
        result |= VV_LK_JUPITER_FOURTH_RAHU_MANDA;
    if (manda_grahas & B(KE))
        result |= VV_LK_JUPITER_FOURTH_KETU_MANDA;
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_jupiter_fifth_sixth_flags(int year_of_life, int sun, int moon, int mercury,
                                                     int venus, int mars, int jupiter, int saturn,
                                                     int rahu, int ketu, int manda_grahas,
                                                     int uttam_grahas, int context, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    const int context_mask = VV_LK_JUPITER_MIDDLE_INPUT_SATURN_PAPI |
                             VV_LK_JUPITER_MIDDLE_INPUT_SECOND_DRISHTI_CLEAR;
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        ((manda_grahas | uttam_grahas) & ~(B(9) - 1)) || (context & ~context_mask) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    int enemies = B(ME) | B(VE) | B(RA);
    if (context & VV_LK_JUPITER_MIDDLE_INPUT_SATURN_PAPI)
        enemies |= B(SA);

    const int common_reference = occupied[2] | occupied[5] | occupied[9] | occupied[12];
    const int reference = common_reference | occupied[11];
    int result = 0;
    if (jupiter == 5) {
        const int friend_reference = occupied[2] | occupied[9] | occupied[11] | occupied[12];
        if (friend_reference & lk_friends[JU])
            result |= VV_LK_JUPITER_FIFTH_FRIEND_REFERENCE;
        if (occupied[9] & lk_friends[JU])
            result |= VV_LK_JUPITER_FIFTH_FRIEND_NINTH;
        if (!(reference & enemies))
            result |= VV_LK_JUPITER_FIFTH_REFERENCE_CLEAR;
        if (saturn == 9)
            result |= VV_LK_JUPITER_FIFTH_SATURN_NINTH;
        if (varshphal_house[year_of_life - 1][saturn - 1] == 9)
            result |= VV_LK_JUPITER_FIFTH_SATURN_ANNUAL_NINTH;
        if (uttam_grahas & B(SA))
            result |= VV_LK_JUPITER_FIFTH_SATURN_UTTAM;
        if (uttam_grahas & B(ME))
            result |= VV_LK_JUPITER_FIFTH_MERCURY_UTTAM;
        if (ketu == 11)
            result |= VV_LK_JUPITER_FIFTH_KETU_ELEVENTH;
        if (manda_grahas & B(KE))
            result |= VV_LK_JUPITER_FIFTH_KETU_MANDA;
        if (ketu != 5 && ketu != 9)
            result |= VV_LK_JUPITER_FIFTH_KETU_OUTSIDE_FIFTH_NINTH;
        if (rahu == 9)
            result |= VV_LK_JUPITER_FIFTH_RAHU_NINTH;
        if (manda_grahas & B(RA))
            result |= VV_LK_JUPITER_FIFTH_RAHU_MANDA;
    } else if (jupiter == 6) {
        if (!(reference & enemies))
            result |= VV_LK_JUPITER_SIXTH_REFERENCE_CLEAR;
        if (!(common_reference & enemies)) {
            result |= VV_LK_JUPITER_SIXTH_NO_ENEMIES_IN_2_5_9_12;
            if ((common_reference & lk_friends[JU]) && occupied[6] == B(JU) &&
                (context & VV_LK_JUPITER_MIDDLE_INPUT_SECOND_DRISHTI_CLEAR))
                result |= VV_LK_JUPITER_SIXTH_LONE_JUPITER_CLEAR_DRISHTI;
        }
        if (uttam_grahas & B(ME))
            result |= VV_LK_JUPITER_SIXTH_MERCURY_UTTAM;
        if (uttam_grahas & B(KE))
            result |= VV_LK_JUPITER_SIXTH_KETU_UTTAM;
        if (manda_grahas & B(ME))
            result |= VV_LK_JUPITER_SIXTH_MERCURY_MANDA;
        if (manda_grahas & B(KE))
            result |= VV_LK_JUPITER_SIXTH_KETU_MANDA;
    }
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_jupiter_seventh_eighth_flags(int sun, int moon, int mercury, int venus,
                                                         int mars, int jupiter, int saturn, int rahu,
                                                         int ketu, int manda_grahas, int uttam_grahas,
                                                         int uttam_houses, int context, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    const int context_mask = (VV_LK_JUPITER_7_8_INPUT_MARS_NEK_LINK_SECOND << 1) - 1;
    if (!flags || ((manda_grahas | uttam_grahas) & ~(B(9) - 1)) ||
        (uttam_houses & ~(B(12) - 1)) || (context & ~context_mask) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    int enemies = B(ME) | B(VE) | B(RA);
    if (context & VV_LK_JUPITER_7_8_INPUT_SATURN_PAPI)
        enemies |= B(SA);
    const int reference = occupied[2] | occupied[5] | occupied[9] | occupied[12];
    int result = 0;
    if (jupiter == 7) {
        if (saturn == 7 || saturn == 9)
            result |= VV_LK_JUPITER_SEVENTH_SATURN_7_OR_9;
        if (uttam_grahas & B(KE))
            result |= VV_LK_JUPITER_SEVENTH_KETU_UTTAM;
        if (uttam_grahas & B(ME))
            result |= VV_LK_JUPITER_SEVENTH_MERCURY_UTTAM;
        if (uttam_grahas & B(RA))
            result |= VV_LK_JUPITER_SEVENTH_RAHU_UTTAM;
        if (sun == 1)
            result |= VV_LK_JUPITER_SEVENTH_SUN_FIRST;
        if ((reference | occupied[1]) & lk_friends[JU])
            result |= VV_LK_JUPITER_SEVENTH_FRIEND_REFERENCE;
        if (!occupied[2]) {
            result |= VV_LK_JUPITER_SEVENTH_SECOND_EMPTY;
            if (!occupied[1])
                result |= VV_LK_JUPITER_SEVENTH_FIRST_SECOND_EMPTY;
        }
        if ((reference | occupied[7]) & enemies)
            result |= VV_LK_JUPITER_SEVENTH_ENEMY_REFERENCE;
        if (manda_grahas & B(VE))
            result |= VV_LK_JUPITER_SEVENTH_VENUS_MANDA;
        if ((occupied[2] | occupied[6] | occupied[12]) & (B(SA) | B(ME)))
            result |= VV_LK_JUPITER_SEVENTH_SATURN_OR_MERCURY_2_6_12;
        if ((occupied[9] | occupied[11]) & (B(SA) | B(ME)) & manda_grahas)
            result |= VV_LK_JUPITER_SEVENTH_MANDA_SATURN_OR_MERCURY_9_11;
        if (manda_grahas & B(JU))
            result |= VV_LK_JUPITER_SEVENTH_JUPITER_MANDA;
    } else if (jupiter == 8) {
        const int favorable_pair = H(2) | H(4);
        const int favorable_group = H(2) | H(5) | H(9) | H(12);
        if ((uttam_houses & favorable_pair) == favorable_pair)
            result |= VV_LK_JUPITER_EIGHTH_HOUSES_2_4_UTTAM;
        if ((uttam_grahas & B(MO)) && (uttam_houses & favorable_group) == favorable_group)
            result |= VV_LK_JUPITER_EIGHTH_MOON_REF_UTTAM;
        if (H(venus) & (H(2) | H(6) | H(8)))
            result |= VV_LK_JUPITER_EIGHTH_VENUS_2_6_8;
        if (mercury != 9)
            result |= VV_LK_JUPITER_EIGHTH_MERCURY_OUTSIDE_9;
        if (context & (VV_LK_JUPITER_7_8_INPUT_MARS_NEK | VV_LK_JUPITER_7_8_INPUT_MARS_NEK_LINK_SECOND))
            result |= VV_LK_JUPITER_EIGHTH_MARS_NEK_OR_LINK_SECOND;
        if ((H(saturn) | H(mars)) & (H(4) | H(7)))
            result |= VV_LK_JUPITER_EIGHTH_SATURN_OR_MARS_4_7;
        if ((manda_grahas & B(JU)) || (context & VV_LK_JUPITER_7_8_INPUT_JUPITER_SURROUNDED_BY_ENEMIES))
            result |= VV_LK_JUPITER_EIGHTH_JUPITER_MANDA_OR_SURROUNDED;
        if ((manda_grahas & B(MA)) || (context & VV_LK_JUPITER_7_8_INPUT_MARS_BAD))
            result |= VV_LK_JUPITER_EIGHTH_MARS_MANDA_OR_BAD;
        if (reference & enemies)
            result |= VV_LK_JUPITER_EIGHTH_ENEMY_REFERENCE;
        if (manda_grahas & B(ME))
            result |= VV_LK_JUPITER_EIGHTH_MERCURY_MANDA;
        /* Printed p. 286, before the ninth-house heading. */
        if (!occupied[12])
            result |= VV_LK_JUPITER_EIGHTH_TWELFTH_EMPTY;
        if (manda_grahas & B(RA))
            result |= VV_LK_JUPITER_EIGHTH_RAHU_MANDA;
        if (manda_grahas & B(KE))
            result |= VV_LK_JUPITER_EIGHTH_KETU_MANDA;
        if (saturn == 2)
            result |= VV_LK_JUPITER_EIGHTH_SATURN_SECOND;
    }
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_jupiter_ninth_twelfth_flags(int year_of_life, int sun, int moon, int mercury,
                                                       int venus, int mars, int jupiter, int saturn,
                                                       int rahu, int ketu, int manda_grahas,
                                                       int uttam_grahas, int kayam_grahas, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        ((manda_grahas | uttam_grahas | kayam_grahas) & ~(B(9) - 1)) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    const int papi = B(SA) | B(RA) | B(KE);
    int result = 0;
    switch (jupiter) {
    case 9:
        if (!((occupied[2] | occupied[5] | occupied[9] | occupied[11]) & (B(ME) | B(VE) | papi)))
            result |= VV_LK_JUPITER_NINTH_REFERENCE_CLEAR;
        if (!(occupied[3] | occupied[5]))
            result |= VV_LK_JUPITER_NINTH_THIRD_FIFTH_EMPTY;
        if (!occupied[1])
            result |= VV_LK_JUPITER_NINTH_FIRST_EMPTY;
        if (uttam_grahas & B(SU))
            result |= VV_LK_JUPITER_NINTH_SUN_UTTAM;
        if (mercury == 4 || mercury == 5)
            result |= VV_LK_JUPITER_NINTH_MERCURY_4_OR_5;
        if (kayam_grahas & B(SU))
            result |= VV_LK_JUPITER_NINTH_SUN_KAYAM;
        if ((occupied[3] | occupied[5]) & (B(SU) | B(JU) | B(MA)))
            result |= VV_LK_JUPITER_NINTH_MALE_THIRD_OR_FIFTH;
        if (saturn == 5)
            result |= VV_LK_JUPITER_NINTH_SATURN_FIFTH;
        if ((H(moon) & (H(3) | H(5))) && (H(venus) & (H(3) | H(5))))
            result |= VV_LK_JUPITER_NINTH_MOON_VENUS_THIRD_FIFTH;
        break;
    case 10:
        if (saturn == 11)
            result |= VV_LK_JUPITER_TENTH_SATURN_ELEVENTH;
        if (!(occupied[2] | occupied[4] | occupied[5] | occupied[6]))
            result |= VV_LK_JUPITER_TENTH_REFERENCE_EMPTY;
        if (!occupied[2])
            result |= VV_LK_JUPITER_TENTH_SECOND_EMPTY;
        if (sun == 4)
            result |= VV_LK_JUPITER_TENTH_SUN_FOURTH;
        if (saturn == 10)
            result |= VV_LK_JUPITER_TENTH_SATURN_TENTH;
        if (venus == 4 || mars == 4)
            result |= VV_LK_JUPITER_TENTH_VENUS_OR_MARS_FOURTH;
        if (saturn == 2)
            result |= VV_LK_JUPITER_TENTH_SATURN_SECOND;
        if ((sun == 3 || sun == 5) && saturn == 9)
            result |= VV_LK_JUPITER_TENTH_SUN_3_OR_5_SATURN_9;
        if (sun == 2 || moon == 2)
            result |= VV_LK_JUPITER_TENTH_SUN_OR_MOON_SECOND;
        if (H(sun) & (H(1) | H(4) | H(5)))
            result |= VV_LK_JUPITER_TENTH_SUN_1_4_5;
        if (manda_grahas & B(SA))
            result |= VV_LK_JUPITER_TENTH_SATURN_MANDA;
        if (H(mercury) & (H(4) | H(9) | H(10)))
            result |= VV_LK_JUPITER_TENTH_MERCURY_4_9_10;
        if ((uttam_grahas & B(SA)) && (kayam_grahas & (B(SU) | B(MO)) &
            (occupied[2] | occupied[6])))
            result |= VV_LK_JUPITER_TENTH_LUMINARY_2_OR_6_SATURN_UTTAM;
        if (saturn == 11 && (kayam_grahas & (B(SU) | B(MO)) &
            (occupied[2] | occupied[4] | occupied[5] | occupied[6])))
            result |= VV_LK_JUPITER_TENTH_SATURN_11_KAYAM_LUMINARY;
        break;
    case 11:
        if (!occupied[3])
            result |= VV_LK_JUPITER_ELEVENTH_THIRD_EMPTY;
        if (occupied[3] & lk_friends[JU])
            result |= VV_LK_JUPITER_ELEVENTH_FRIEND_THIRD;
        if (occupied[5] & lk_friends[JU])
            result |= VV_LK_JUPITER_ELEVENTH_FRIEND_FIFTH;
        if (H(sun) & (H(1) | H(4) | H(5)))
            result |= VV_LK_JUPITER_ELEVENTH_SUN_1_4_5;
        if (rahu == 9)
            result |= VV_LK_JUPITER_ELEVENTH_RAHU_NINTH;
        if (uttam_grahas & B(ME))
            result |= VV_LK_JUPITER_ELEVENTH_MERCURY_UTTAM;
        if (moon == 1 || (manda_grahas & B(JU)))
            result |= VV_LK_JUPITER_ELEVENTH_MOON_FIRST_OR_JUPITER_MANDA;
        if (mercury == 6 && moon == 2)
            result |= VV_LK_JUPITER_ELEVENTH_MERCURY_6_MOON_2;
        if (mars == 3)
            result |= VV_LK_JUPITER_ELEVENTH_MARS_THIRD;
        if (mercury == 3)
            result |= VV_LK_JUPITER_ELEVENTH_MERCURY_THIRD;
        break;
    case 12: {
        static const unsigned char years_299[121] = {
            [11] = 1, [19] = 1, [31] = 1, [42] = 1, [53] = 1, [67] = 1,
            [84] = 1, [101] = 1, [114] = 1,
        };
        static const unsigned char years_301[121] = {
            [9] = 1, [11] = 1, [19] = 1, [31] = 1, [42] = 1, [53] = 1,
            [67] = 1, [84] = 1, [89] = 1, [101] = 1, [114] = 1,
        };
        const int relevant_papi = ketu == 9 || ketu == 12 ? papi & ~B(KE) : papi;
        if (years_299[year_of_life])
            result |= VV_LK_JUPITER_TWELFTH_PAGE_299_YEAR;
        if (years_301[year_of_life])
            result |= VV_LK_JUPITER_TWELFTH_PAGE_301_YEAR;
        if (rahu == 6)
            result |= VV_LK_JUPITER_TWELFTH_RAHU_SIXTH;
        if (uttam_grahas & B(RA))
            result |= VV_LK_JUPITER_TWELFTH_RAHU_UTTAM;
        if ((uttam_grahas & B(KE)) || (lk_exalted[ketu - 1] & B(KE)))
            result |= VV_LK_JUPITER_TWELFTH_KETU_UTTAM;
        if (manda_grahas & B(ME))
            result |= VV_LK_JUPITER_TWELFTH_MERCURY_MANDA;
        if (!(occupied[2] | occupied[8] | occupied[9] | occupied[10]))
            result |= VV_LK_JUPITER_TWELFTH_REFERENCE_EMPTY;
        if (manda_grahas & B(JU))
            result |= VV_LK_JUPITER_TWELFTH_JUPITER_MANDA;
        if (lk_debilitated[rahu - 1] & B(RA))
            result |= VV_LK_JUPITER_TWELFTH_RAHU_NEECH;
        if ((occupied[2] | occupied[5] | occupied[9] | occupied[12]) & relevant_papi)
            result |= VV_LK_JUPITER_TWELFTH_PAPI_REFERENCE;
        break;
    }
    default:
        break;
    }
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_jupiter_pair_flags(int companion, int year_of_life,
                                                int sun, int moon, int mercury, int venus,
                                                int mars, int jupiter, int saturn, int rahu, int ketu,
                                                int manda_grahas, int uttam_grahas, int kayam_grahas,
                                                int manda_houses, double out[2]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    const int allowed = B(MO) | B(ME) | B(VE) | B(MA) | B(SA) | B(RA) | B(KE);
    if (!out || year_of_life < 1 || year_of_life > 120 ||
        companion <= 0 || (companion & ~allowed) || (companion & (companion - 1)) ||
        ((manda_grahas | uttam_grahas | kayam_grahas) & ~(B(9) - 1)) ||
        (manda_houses & ~(B(12) - 1)) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;
    if (!(occupied[jupiter] & companion)) {
        out[0] = out[1] = 0;
        return VV_OK;
    }
    const unsigned char *annual = varshphal_house[year_of_life - 1];
    int result = 0;
    switch (companion) {
    case B(MO):
        if (uttam_grahas & B(MO))
            result |= VV_LK_JUPITER_MOON_MOON_UTTAM;
        if (jupiter < mercury)
            result |= VV_LK_JUPITER_MOON_BEFORE_MERCURY;
        if (jupiter >= 7 && (sun <= 6 || mars <= 6 || mercury <= 6))
            result |= VV_LK_JUPITER_MOON_LATE_EARLY_FRIEND;
        if (jupiter <= 6 && (sun >= 7 || mars >= 7 || mercury >= 7))
            result |= VV_LK_JUPITER_MOON_EARLY_LATE_FRIEND;
        if (uttam_grahas & B(SA))
            result |= VV_LK_JUPITER_MOON_SATURN_UTTAM;
        if (jupiter == 11 && !occupied[3])
            result |= VV_LK_JUPITER_MOON_ELEVENTH_THIRD_EMPTY;
        if (jupiter > mercury)
            result |= VV_LK_JUPITER_MOON_AFTER_MERCURY;
        if (manda_grahas & B(SA))
            result |= VV_LK_JUPITER_MOON_SATURN_MANDA;
        if (jupiter == 11 && mercury == 3 && venus == 3 && rahu == 3)
            result |= VV_LK_JUPITER_MOON_ELEVENTH_THIRD_MERCURY_VENUS_RAHU;
        break;
    case B(VE):
        if (jupiter == 7 && mars == 4)
            result |= VV_LK_JUPITER_VENUS_SEVENTH_MARS_FOURTH;
        if (jupiter == 11 && !occupied[3])
            result |= VV_LK_JUPITER_VENUS_ELEVENTH_THIRD_EMPTY;
        break;
    case B(MA):
        if (uttam_grahas & B(MA))
            result |= VV_LK_JUPITER_MARS_MARS_UTTAM;
        if (jupiter >= 2 && jupiter <= 5)
            result |= VV_LK_JUPITER_MARS_SECOND_TO_FIFTH;
        if (jupiter == 10 && !occupied[4] && !occupied[6])
            result |= VV_LK_JUPITER_MARS_TENTH_FOURTH_SIXTH_EMPTY;
        break;
    case B(ME):
        if (H(annual[jupiter - 1]) & (H(5) | H(10) | H(11)))
            result |= VV_LK_JUPITER_MERCURY_ANNUAL_PAIR_5_10_11;
        if ((H(annual[saturn - 1]) | H(annual[sun - 1])) & (H(2) | H(5) | H(9) | H(12)))
            result |= VV_LK_JUPITER_MERCURY_ANNUAL_SATURN_OR_SUN_2_5_9_12;
        if (jupiter == 2 || jupiter == 6)
            result |= VV_LK_JUPITER_MERCURY_SECOND_OR_SIXTH;
        if (jupiter == 8 && !occupied[2])
            result |= VV_LK_JUPITER_MERCURY_EIGHTH_SECOND_EMPTY;
        if (jupiter == 11 && (manda_houses & H(3)) && annual[jupiter - 1] == 1)
            result |= VV_LK_JUPITER_MERCURY_ELEVENTH_THIRD_MANDA_ANNUAL_FIRST;
        break;
    case B(SA):
        if ((manda_grahas & B(JU)) && (kayam_grahas & B(SA)))
            result |= VV_LK_JUPITER_SATURN_JUPITER_MANDA_SATURN_KAYAM;
        if ((uttam_grahas & (B(JU) | B(SA))) == (B(JU) | B(SA)))
            result |= VV_LK_JUPITER_SATURN_BOTH_UTTAM;
        if (jupiter == 6 && (kayam_grahas & B(SA)) && (rahu == 2 || ketu == 2))
            result |= VV_LK_JUPITER_SATURN_SIXTH_SECOND_NODE_SATURN_KAYAM;
        if (jupiter == 11 && !occupied[3])
            result |= VV_LK_JUPITER_SATURN_ELEVENTH_THIRD_EMPTY;
        if (jupiter == 1 && (manda_grahas & B(SA)))
            result |= VV_LK_JUPITER_SATURN_FIRST_SATURN_MANDA;
        if (jupiter == 2 && annual[jupiter - 1] == 2)
            result |= VV_LK_JUPITER_SATURN_SECOND_ANNUAL_SECOND;
        if (jupiter == 6 && (kayam_grahas & B(JU)) && (manda_houses & H(2)))
            result |= VV_LK_JUPITER_SATURN_SIXTH_JUPITER_KAYAM_SECOND_MANDA;
        if (jupiter == 10 && sun == 4)
            result |= VV_LK_JUPITER_SATURN_TENTH_SUN_FOURTH;
        break;
    case B(RA):
        if (jupiter <= 6)
            result |= VV_LK_JUPITER_RAHU_FIRST_SIX;
        if (jupiter >= 7)
            result |= VV_LK_JUPITER_RAHU_LAST_SIX;
        if (jupiter == 12 && (manda_grahas & B(SA)))
            result |= VV_LK_JUPITER_RAHU_TWELFTH_SATURN_MANDA;
        if (jupiter == 2 && (occupied[8] & manda_grahas))
            result |= VV_LK_JUPITER_RAHU_SECOND_EIGHTH_MANDA_GRAHA;
        break;
    case B(KE):
        if (jupiter == 2 && !occupied[8])
            result |= VV_LK_JUPITER_KETU_SECOND_EIGHTH_EMPTY;
        if (jupiter == 4 && (manda_grahas & B(KE)))
            result |= VV_LK_JUPITER_KETU_FOURTH_KETU_MANDA;
        if (jupiter == 6 && !occupied[2])
            result |= VV_LK_JUPITER_KETU_SIXTH_SECOND_EMPTY;
        if (jupiter == 7 || jupiter == 8 || jupiter == 12)
            result |= VV_LK_JUPITER_KETU_SEVENTH_EIGHTH_TWELFTH;
        break;
    }
    out[0] = jupiter;
    out[1] = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_sun_jupiter_year(int sun_house, int jupiter_house, int *last_year) {
    if (!last_year || sun_house < 1 || sun_house > 12 || jupiter_house < 1 || jupiter_house > 12)
        return VV_INVALID;
    *last_year = sun_house == jupiter_house ? 37 + sun_house : 0;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_sun_house_flags(int year_of_life, int sun, int moon, int mercury,
                                         int venus, int mars, int jupiter, int saturn,
                                         int rahu, int ketu, int manda_grahas, int uttam_grahas,
                                         int kayam_grahas, int manda_houses, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        ((manda_grahas | uttam_grahas | kayam_grahas) & ~(B(9) - 1)) ||
        (manda_houses & ~(B(12) - 1)) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    const int papi = B(SA) | B(RA) | B(KE);
    const unsigned char *annual = varshphal_house[year_of_life - 1];
    int result = 0;
    switch (sun) {
    case 1: /* pp. 318–319 */
        if (mercury == 7)
            result |= VV_LK_SUN_FIRST_MERCURY_SEVENTH;
        if (venus == 7)
            result |= VV_LK_SUN_FIRST_VENUS_SEVENTH;
        if (mars == 5)
            result |= VV_LK_SUN_FIRST_MARS_FIFTH;
        if (saturn == 8)
            result |= VV_LK_SUN_FIRST_SATURN_EIGHTH;
        if (!occupied[7])
            result |= VV_LK_SUN_FIRST_SEVENTH_EMPTY;
        if (moon == 2 && saturn == 11)
            result |= VV_LK_SUN_FIRST_MOON_2_SATURN_11;
        break;
    case 2: /* pp. 320–322 */
        if (!occupied[8])
            result |= VV_LK_SUN_SECOND_EIGHTH_EMPTY;
        if (moon == 6)
            result |= VV_LK_SUN_SECOND_MOON_SIXTH;
        if (mercury == 8)
            result |= VV_LK_SUN_SECOND_MERCURY_EIGHTH;
        if (rahu == 8)
            result |= VV_LK_SUN_SECOND_RAHU_EIGHTH;
        if (ketu == 8)
            result |= VV_LK_SUN_SECOND_KETU_EIGHTH;
        if (mercury == 9 || mercury == 10)
            result |= VV_LK_SUN_SECOND_MERCURY_9_OR_10;
        if (rahu == 9)
            result |= VV_LK_SUN_SECOND_RAHU_NINTH;
        if (ketu == 9)
            result |= VV_LK_SUN_SECOND_KETU_NINTH;
        if (mars == 9)
            result |= VV_LK_SUN_SECOND_MARS_NINTH;
        if (saturn == 10 || saturn == 11)
            result |= VV_LK_SUN_SECOND_SATURN_10_OR_11;
        if (occupied[2] == B(SU))
            result |= VV_LK_SUN_SECOND_SUN_ALONE;
        if (moon == 8)
            result |= VV_LK_SUN_SECOND_MOON_EIGHTH;
        if (mars == 1 && moon == 12)
            result |= VV_LK_SUN_SECOND_MARS_1_MOON_12;
        if (mars == 8)
            result |= VV_LK_SUN_SECOND_MARS_EIGHTH;
        break;
    case 3: /* pp. 324–325 */
        if (uttam_grahas & B(MO))
            result |= VV_LK_SUN_THIRD_MOON_UTTAM;
        if (mercury == sun)
            result |= VV_LK_SUN_THIRD_MERCURY_COMPANION;
        if (manda_grahas & B(MO))
            result |= VV_LK_SUN_THIRD_MOON_MANDA;
        if (manda_houses & H(9))
            result |= VV_LK_SUN_THIRD_NINTH_MANDA;
        if (manda_houses & H(11))
            result |= VV_LK_SUN_THIRD_ELEVENTH_MANDA;
        if (manda_grahas & (B(ME) | papi))
            result |= VV_LK_SUN_THIRD_MERCURY_OR_PAPI_MANDA;
        break;
    case 4: /* pp. 328–329 */
        if (jupiter == 10)
            result |= VV_LK_SUN_FOURTH_JUPITER_TENTH;
        if (venus == sun && moon == sun)
            result |= VV_LK_SUN_FOURTH_VENUS_MOON_COMPANIONS;
        if (mercury == sun)
            result |= VV_LK_SUN_FOURTH_MERCURY_COMPANION;
        if (manda_grahas & papi)
            result |= VV_LK_SUN_FOURTH_PAPI_MANDA;
        if (saturn == 7)
            result |= VV_LK_SUN_FOURTH_SATURN_SEVENTH;
        if ((manda_grahas & B(RA)) && saturn == 1 && jupiter == 10)
            result |= VV_LK_SUN_FOURTH_RAHU_MANDA_SATURN_1_JUPITER_10;
        if (mars == 10)
            result |= VV_LK_SUN_FOURTH_MARS_TENTH;
        if ((moon == 1 || moon == 2) && venus == 5 && saturn == 7)
            result |= VV_LK_SUN_FOURTH_MOON_1_OR_2_VENUS_5_SATURN_7;
        break;
    case 5: /* pp. 332 */
        if (venus == 2 || venus == 7)
            result |= VV_LK_SUN_FIFTH_VENUS_2_OR_7;
        if (saturn == 11)
            result |= VV_LK_SUN_FIFTH_SATURN_ELEVENTH;
        if (moon == 4)
            result |= VV_LK_SUN_FIFTH_MOON_FOURTH;
        if (uttam_grahas & B(JU))
            result |= VV_LK_SUN_FIFTH_JUPITER_UTTAM;
        if ((jupiter == 9 || jupiter == 12) && moon == 4 && (kayam_grahas & B(SU)))
            result |= VV_LK_SUN_FIFTH_JUPITER_9_OR_12_MOON_4_SUN_KAYAM;
        break;
    case 6: /* pp. 333–337 */
        if (rahu == 1 || saturn == 1)
            result |= VV_LK_SUN_SIXTH_RAHU_OR_SATURN_FIRST;
        if (ketu == 1 || ketu == 7)
            result |= VV_LK_SUN_SIXTH_KETU_1_OR_7;
        if (mars == 4)
            result |= VV_LK_SUN_SIXTH_MARS_FOURTH;
        if (occupied[6] == B(SU))
            result |= VV_LK_SUN_SIXTH_SUN_ALONE;
        if (!occupied[2] && year_of_life == 22)
            result |= VV_LK_SUN_SIXTH_SECOND_EMPTY_YEAR_22;
        if (mars == 10)
            result |= VV_LK_SUN_SIXTH_MARS_TENTH;
        if (mercury == 12)
            result |= VV_LK_SUN_SIXTH_MERCURY_TWELFTH;
        if (rahu == 2 && saturn == 8)
            result |= VV_LK_SUN_SIXTH_RAHU_2_SATURN_8;
        if (moon == 12 && rahu == 1)
            result |= VV_LK_SUN_SIXTH_MOON_12_RAHU_1;
        if (annual[ketu - 1] == 1 || annual[ketu - 1] == 7)
            result |= VV_LK_SUN_SIXTH_ANNUAL_KETU_1_OR_7;
        break;
    case 7: /* pp. 338–343 */
        if (!occupied[1])
            result |= VV_LK_SUN_SEVENTH_FIRST_EMPTY;
        if (occupied[7] == B(SU))
            result |= VV_LK_SUN_SEVENTH_SUN_ALONE;
        if (occupied[2] & (B(VE) | papi))
            result |= VV_LK_SUN_SEVENTH_VENUS_OR_PAPI_SECOND;
        if (mercury == 9)
            result |= VV_LK_SUN_SEVENTH_MERCURY_NINTH;
        if (occupied[8] && annual[7] == 2)
            result |= VV_LK_SUN_SEVENTH_EIGHTH_OCCUPIED_ANNUAL_SECOND;
        if (saturn == 1)
            result |= VV_LK_SUN_SEVENTH_SATURN_FIRST;
        break;
    case 8: /* pp. 345–346 */
        if (occupied[1] & lk_friends[SU])
            result |= VV_LK_SUN_EIGHTH_FRIEND_FIRST;
        if (occupied[8] & lk_friends[SU])
            result |= VV_LK_SUN_EIGHTH_FRIEND_COMPANION;
        if (occupied[8] == B(SU))
            result |= VV_LK_SUN_EIGHTH_SUN_ALONE;
        if (venus == 1 || venus == 5 || venus == 10)
            result |= VV_LK_SUN_EIGHTH_VENUS_1_5_10;
        if (manda_grahas & B(JU))
            result |= VV_LK_SUN_EIGHTH_JUPITER_MANDA;
        if (mercury == 2)
            result |= VV_LK_SUN_EIGHTH_MERCURY_SECOND;
        break;
    case 9: /* pp. 348–349 */
        if (mercury == 3 || mercury == 5)
            result |= VV_LK_SUN_NINTH_MERCURY_3_OR_5;
        if (rahu == 1 || rahu == 3 || rahu == 5)
            result |= VV_LK_SUN_NINTH_RAHU_1_3_5;
        break;
    case 10: /* pp. 351–352 */
        if (occupied[10] == B(SU))
            result |= VV_LK_SUN_TENTH_SUN_ALONE;
        if (moon == 4)
            result |= VV_LK_SUN_TENTH_MOON_FOURTH;
        if (venus == 4 && (manda_grahas & B(SA)))
            result |= VV_LK_SUN_TENTH_VENUS_4_SATURN_MANDA;
        if (year_of_life <= 34 && ((occupied[6] | occupied[7]) & papi))
            result |= VV_LK_SUN_TENTH_PAPI_6_OR_7_THROUGH_34;
        if (manda_grahas & B(SA))
            result |= VV_LK_SUN_TENTH_SATURN_MANDA;
        if (!occupied[4])
            result |= VV_LK_SUN_TENTH_FOURTH_EMPTY;
        break;
    case 11: /* pp. 354–355 */
        if (occupied[11] == B(SU))
            result |= VV_LK_SUN_ELEVENTH_SUN_ALONE;
        if (moon == 8 && (manda_grahas & B(SA)) && mercury == 3)
            result |= VV_LK_SUN_ELEVENTH_MOON_8_SATURN_MANDA_MERCURY_3;
        break;
    case 12: /* pp. 357–358 */
        if (venus == mercury)
            result |= VV_LK_SUN_TWELFTH_VENUS_MERCURY_COMPANIONS;
        if (saturn == 6)
            result |= VV_LK_SUN_TWELFTH_SATURN_SIXTH;
        if (ketu == 2 && year_of_life > 24)
            result |= VV_LK_SUN_TWELFTH_KETU_SECOND_AFTER_24;
        if (occupied[12] == B(SU))
            result |= VV_LK_SUN_TWELFTH_SUN_ALONE;
        if (occupied[1] & papi)
            result |= VV_LK_SUN_TWELFTH_PAPI_FIRST;
        if (moon == 6)
            result |= VV_LK_SUN_TWELFTH_MOON_SIXTH;
        break;
    }
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_moon_house_flags(int year_of_life, int sun, int moon, int mercury,
                                          int venus, int mars, int jupiter, int saturn,
                                          int rahu, int ketu, int manda_grahas, int uttam_grahas,
                                          int kayam_grahas, int manda_houses, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        ((manda_grahas | uttam_grahas | kayam_grahas) & ~(B(9) - 1)) ||
        (manda_houses & ~(B(12) - 1)) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    const int papi = B(SA) | B(RA) | B(KE);
    const unsigned char *annual = varshphal_house[year_of_life - 1];
    int result = 0;
    switch (moon) {
    case 1: /* pp. 372–377 */
        if (jupiter == 4 && saturn == 10)
            result |= VV_LK_MOON_FIRST_JUPITER_4_SATURN_10;
        if (venus == 7)
            result |= VV_LK_MOON_FIRST_VENUS_SEVENTH;
        if (mercury == 7)
            result |= VV_LK_MOON_FIRST_MERCURY_SEVENTH;
        if (!occupied[7] && year_of_life < 24)
            result |= VV_LK_MOON_FIRST_SEVENTH_EMPTY_BEFORE_24;
        if (manda_houses & H(8))
            result |= VV_LK_MOON_FIRST_EIGHTH_MANDA;
        if (annual[0] == 1)
            result |= VV_LK_MOON_FIRST_ANNUAL_FIRST;
        if (venus == 7 && mercury == 7)
            result |= VV_LK_MOON_FIRST_VENUS_MERCURY_7;
        if (mars == 7 && mercury == 7)
            result |= VV_LK_MOON_FIRST_MARS_MERCURY_7;
        break;
    case 2: /* pp. 378–382 */
        if (mercury == 6)
            result |= VV_LK_MOON_SECOND_MERCURY_SIXTH;
        if (sun == 1 && saturn == 11)
            result |= VV_LK_MOON_SECOND_SUN_1_SATURN_11;
        if (uttam_grahas & B(JU))
            result |= VV_LK_MOON_SECOND_JUPITER_UTTAM;
        if (uttam_grahas & B(VE))
            result |= VV_LK_MOON_SECOND_VENUS_UTTAM;
        if (ketu == 12)
            result |= VV_LK_MOON_SECOND_KETU_TWELFTH;
        if (sun == 1 && saturn == 10)
            result |= VV_LK_MOON_SECOND_SUN_1_SATURN_10;
        if (jupiter == 11)
            result |= VV_LK_MOON_SECOND_JUPITER_ELEVENTH;
        if ((occupied[9] | occupied[10] | occupied[12]) & papi)
            result |= VV_LK_MOON_SECOND_PAPI_9_10_12;
        if (occupied[1] & (B(ME) | B(VE) | B(RA) | B(KE)))
            result |= VV_LK_MOON_SECOND_NAMED_ENEMY_FIRST;
        if (mercury == 3 && jupiter == 9)
            result |= VV_LK_MOON_SECOND_MERCURY_3_JUPITER_9;
        if (annual[1] == 1)
            result |= VV_LK_MOON_SECOND_ANNUAL_FIRST;
        break;
    case 3: /* pp. 383–387 */
        if ((uttam_grahas & B(ME)) || (kayam_grahas & B(MO)))
            result |= VV_LK_MOON_THIRD_MERCURY_UTTAM_OR_MOON_KAYAM;
        if ((manda_grahas & B(ME)) && (annual[2] == 1 || mercury == 11))
            result |= VV_LK_MOON_THIRD_MERCURY_MANDA_ANNUAL_FIRST_OR_11;
        if (sun == 1 && saturn == 11 && mercury == 5 && jupiter == 9)
            result |= VV_LK_MOON_THIRD_SUN_1_SATURN_11_MERCURY_5_JUPITER_9;
        if (mars == 4)
            result |= VV_LK_MOON_THIRD_MARS_FOURTH;
        if (mercury == 11)
            result |= VV_LK_MOON_THIRD_MERCURY_ELEVENTH;
        if (ketu == 11)
            result |= VV_LK_MOON_THIRD_KETU_ELEVENTH;
        if (year_of_life == 8 && (occupied[8] & manda_grahas))
            result |= VV_LK_MOON_THIRD_EIGHTH_MANDA_GRAHA_YEAR_8;
        break;
    case 4: { /* pp. 388–391 */
        const int companions = occupied[4] & ~B(MO);
        const int remaining = companions & (companions - 1);
        if (occupied[4] == B(MO))
            result |= VV_LK_MOON_FOURTH_MOON_ALONE;
        if (jupiter == 6)
            result |= VV_LK_MOON_FOURTH_JUPITER_SIXTH;
        if (saturn == 9 || saturn == 11)
            result |= VV_LK_MOON_FOURTH_SATURN_9_OR_11;
        if (sun == 5 && jupiter == 5)
            result |= VV_LK_MOON_FOURTH_SUN_JUPITER_FIFTH;
        if ((jupiter == 2 || jupiter == 9) && sun == 5)
            result |= VV_LK_MOON_FOURTH_JUPITER_2_OR_9_SUN_5;
        if (rahu == 10)
            result |= VV_LK_MOON_FOURTH_RAHU_TENTH;
        if (remaining && !(remaining & (remaining - 1)))
            result |= VV_LK_MOON_FOURTH_TWO_COMPANIONS;
        if (jupiter == 10)
            result |= VV_LK_MOON_FOURTH_JUPITER_TENTH;
        break;
    }
    case 5: /* pp. 392–395 */
        if (sun == 10)
            result |= VV_LK_MOON_FIFTH_SUN_TENTH;
        if (sun == 11)
            result |= VV_LK_MOON_FIFTH_SUN_ELEVENTH;
        if (mercury == 7 || mercury == 11)
            result |= VV_LK_MOON_FIFTH_MERCURY_7_OR_11;
        if (!occupied[9])
            result |= VV_LK_MOON_FIFTH_NINTH_EMPTY;
        if (manda_grahas & B(MO))
            result |= VV_LK_MOON_FIFTH_MOON_MANDA;
        break;
    case 6: /* pp. 397–398 */
        if (jupiter == 2)
            result |= VV_LK_MOON_SIXTH_JUPITER_SECOND;
        if (mercury == 2 || mercury == 12)
            result |= VV_LK_MOON_SIXTH_MERCURY_2_OR_12;
        if (sun == 12)
            result |= VV_LK_MOON_SIXTH_SUN_TWELFTH;
        if ((mars == 4 || mars == 8) && mercury == 6)
            result |= VV_LK_MOON_SIXTH_MARS_4_OR_8_MERCURY_6;
        if ((mars == 6 || mars == 12) && mercury == 8)
            result |= VV_LK_MOON_SIXTH_MARS_6_OR_12_MERCURY_8;
        break;
    case 7: /* pp. 401–402 */
        if (uttam_grahas & B(ME))
            result |= VV_LK_MOON_SEVENTH_MERCURY_UTTAM;
        if (!occupied[8])
            result |= VV_LK_MOON_SEVENTH_EIGHTH_EMPTY;
        if (saturn == 3)
            result |= VV_LK_MOON_SEVENTH_SATURN_THIRD;
        if (jupiter == 7)
            result |= VV_LK_MOON_SEVENTH_JUPITER_SEVENTH;
        if (manda_grahas & B(MO))
            result |= VV_LK_MOON_SEVENTH_MOON_MANDA;
        if (venus == 1 && mercury == 1)
            result |= VV_LK_MOON_SEVENTH_VENUS_1_MERCURY_1;
        break;
    case 8: /* pp. 403–406 */
        if (uttam_grahas & (B(SU) | B(VE)))
            result |= VV_LK_MOON_EIGHTH_SUN_OR_VENUS_UTTAM;
        if ((manda_grahas & (B(ME) | B(SA))) == (B(ME) | B(SA)))
            result |= VV_LK_MOON_EIGHTH_MERCURY_SATURN_MANDA;
        if (jupiter == 4)
            result |= VV_LK_MOON_EIGHTH_JUPITER_FOURTH;
        if (jupiter == 2 && saturn == 2)
            result |= VV_LK_MOON_EIGHTH_JUPITER_SATURN_SECOND;
        if (uttam_grahas & B(ME))
            result |= VV_LK_MOON_EIGHTH_MERCURY_UTTAM;
        if (mercury == 2 && (jupiter == 9 || jupiter == 12))
            result |= VV_LK_MOON_EIGHTH_MERCURY_2_JUPITER_9_OR_12;
        if (!occupied[2])
            result |= VV_LK_MOON_EIGHTH_SECOND_EMPTY;
        if (mercury == 4 || mercury == 12)
            result |= VV_LK_MOON_EIGHTH_MERCURY_4_OR_12;
        if (rahu == 12)
            result |= VV_LK_MOON_EIGHTH_RAHU_TWELFTH;
        if (manda_grahas & (B(JU) | B(SU)))
            result |= VV_LK_MOON_EIGHTH_JUPITER_OR_SUN_MANDA;
        if (manda_houses & H(2))
            result |= VV_LK_MOON_EIGHTH_SECOND_MANDA;
        break;
    case 9: /* pp. 407–409 */
        if (occupied[5] & lk_friends[MO])
            result |= VV_LK_MOON_NINTH_FRIEND_FIFTH;
        if ((occupied[3] | occupied[9]) & papi)
            result |= VV_LK_MOON_NINTH_PAPI_THIRD_OR_COMPANION;
        if (occupied[4])
            result |= VV_LK_MOON_NINTH_FOURTH_OCCUPIED;
        if (mercury == 5)
            result |= VV_LK_MOON_NINTH_MERCURY_FIFTH;
        if (venus == 3)
            result |= VV_LK_MOON_NINTH_VENUS_THIRD;
        break;
    case 10: /* pp. 410–414 */
        if (sun != 1 && sun != 7 && sun != 10)
            result |= VV_LK_MOON_TENTH_SUN_OUTSIDE_1_7_10;
        if (sun == 7)
            result |= VV_LK_MOON_TENTH_SUN_SEVENTH;
        if (saturn == 1 || saturn == 4)
            result |= VV_LK_MOON_TENTH_SATURN_1_OR_4;
        if (saturn == 3)
            result |= VV_LK_MOON_TENTH_SATURN_THIRD;
        if (manda_houses & H(3))
            result |= VV_LK_MOON_TENTH_THIRD_MANDA;
        if (occupied[3] & lk_enemies[MO])
            result |= VV_LK_MOON_TENTH_ENEMY_THIRD;
        if ((occupied[4] & papi) && venus == 7)
            result |= VV_LK_MOON_TENTH_PAPI_4_VENUS_7;
        if ((occupied[2] | occupied[3]) & papi)
            result |= VV_LK_MOON_TENTH_PAPI_2_OR_3;
        if ((occupied[5] | occupied[8]) & (papi | B(ME) | B(VE)))
            result |= VV_LK_MOON_TENTH_PAPI_MERCURY_VENUS_5_OR_8;
        if (saturn == 4 || venus == 1)
            result |= VV_LK_MOON_TENTH_SATURN_4_OR_VENUS_1;
        if (ketu == 4 && jupiter == 5 && (rahu == 2 || rahu == 10) && sun == 6 && mercury == 8)
            result |= VV_LK_MOON_TENTH_KETU_4_JUPITER_5_RAHU_2_OR_10_SUN_6_ME_8;
        if (!occupied[2])
            result |= VV_LK_MOON_TENTH_SECOND_EMPTY;
        break;
    case 11: /* pp. 415–417 */
        if (sun == 4 && mercury == 4)
            result |= VV_LK_MOON_ELEVENTH_SUN_MERCURY_FOURTH;
        if (mercury == 5)
            result |= VV_LK_MOON_ELEVENTH_MERCURY_FIFTH;
        if (annual[10] == 2)
            result |= VV_LK_MOON_ELEVENTH_ANNUAL_SECOND;
        if (saturn == 3)
            result |= VV_LK_MOON_ELEVENTH_SATURN_THIRD;
        break;
    case 12: /* pp. 418–422 */
        if ((occupied[2] | occupied[12]) & (papi | B(ME) | B(VE)))
            result |= VV_LK_MOON_TWELFTH_PAPI_MERCURY_VENUS_2_OR_12;
        if (mars == 4)
            result |= VV_LK_MOON_TWELFTH_MARS_FOURTH;
        if (mercury == 4)
            result |= VV_LK_MOON_TWELFTH_MERCURY_FOURTH;
        if (sun == 3 && mercury == 3)
            result |= VV_LK_MOON_TWELFTH_SUN_MERCURY_THIRD;
        if (uttam_grahas & B(JU))
            result |= VV_LK_MOON_TWELFTH_JUPITER_UTTAM;
        break;
    }
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_venus_house_flags(int year_of_life, int sun, int moon, int mercury,
                                           int venus, int mars, int jupiter, int saturn,
                                           int rahu, int ketu, int manda_grahas, int uttam_grahas,
                                           int kayam_grahas, int manda_houses, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        ((manda_grahas | uttam_grahas | kayam_grahas) & ~(B(9) - 1)) ||
        (manda_houses & ~(B(12) - 1)) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    const int papi = B(SA) | B(RA) | B(KE);
    const int enemies = lk_enemies[VE];
    const unsigned char *annual = varshphal_house[year_of_life - 1];
    int result = 0;
    switch (venus) {
    case 1:
        if (manda_grahas & B(SA)) /* p. 433 */
            result |= VV_LK_VENUS_FIRST_SATURN_MANDA;
        if (uttam_grahas & B(SA)) /* p. 433 */
            result |= VV_LK_VENUS_FIRST_SATURN_UTTAM;
        if (!((occupied[7] | occupied[10]) & ~(papi | B(ME)))) /* p. 433 */
            result |= VV_LK_VENUS_FIRST_SEVEN_TEN_CLEAR_OF_OTHERS;
        if (mars == 6 || mars == 7 || mars == 12) /* p. 435 */
            result |= VV_LK_VENUS_FIRST_MARS_6_7_12;
        if (mercury == 3 || mercury == 6) /* p. 435 */
            result |= VV_LK_VENUS_FIRST_MERCURY_3_OR_6;
        if (rahu == 7) /* p. 436 */
            result |= VV_LK_VENUS_FIRST_RAHU_SEVENTH;
        if (((occupied[1] | occupied[7]) & enemies) && (manda_grahas & B(ME)) && mercury != 3) /* p. 437 */
            result |= VV_LK_VENUS_FIRST_ENEMY_1_OR_7_MERCURY_MANDA_OUTSIDE_3;
        break;
    case 2:
        if (saturn == 2 || saturn == 9) /* p. 441 */
            result |= VV_LK_VENUS_SECOND_SATURN_2_OR_9;
        if (saturn == 9) /* p. 441 */
            result |= VV_LK_VENUS_SECOND_SATURN_NINTH;
        if (jupiter == 6 || jupiter == 12) /* p. 441 */
            result |= VV_LK_VENUS_SECOND_JUPITER_6_OR_12;
        if (occupied[2] & papi) /* p. 441 */
            result |= VV_LK_VENUS_SECOND_PAPI_COMPANION;
        break;
    case 3:
        if (uttam_grahas & B(KE)) /* p. 443 */
            result |= VV_LK_VENUS_THIRD_KETU_UTTAM;
        if (saturn == 9) /* p. 444 */
            result |= VV_LK_VENUS_THIRD_SATURN_NINTH;
        if (((occupied[2] | occupied[7]) & (lk_friends[VE] | B(MA))) && (uttam_grahas & B(ME))) /* p. 444 */
            result |= VV_LK_VENUS_THIRD_FRIEND_OR_MARS_2_OR_7_MERCURY_UTTAM;
        if ((uttam_grahas & B(MO)) && !(manda_houses & H(8))) /* p. 444 */
            result |= VV_LK_VENUS_THIRD_MOON_UTTAM_EIGHTH_NOT_MARKED_MANDA;
        if (jupiter == 9) /* p. 444 */
            result |= VV_LK_VENUS_THIRD_JUPITER_NINTH;
        if (mercury == 11) /* p. 444 */
            result |= VV_LK_VENUS_THIRD_MERCURY_ELEVENTH;
        if ((occupied[9] | occupied[11]) & enemies) /* p. 445 */
            result |= VV_LK_VENUS_THIRD_ENEMY_9_OR_11;
        if ((manda_grahas & (B(MA) | B(ME))) == (B(MA) | B(ME))) /* p. 445 */
            result |= VV_LK_VENUS_THIRD_MARS_MERCURY_MANDA;
        break;
    case 4:
        if (occupied[4] == B(VE) && !occupied[2] && !occupied[7]) /* p. 448 */
            result |= VV_LK_VENUS_FOURTH_ALONE_EMPTY_2_7;
        if (saturn == 4) /* p. 448 */
            result |= VV_LK_VENUS_FOURTH_SATURN_COMPANION;
        if (moon == 4) /* p. 448 */
            result |= VV_LK_VENUS_FOURTH_MOON_COMPANION;
        if (manda_grahas & B(SA)) /* p. 448 */
            result |= VV_LK_VENUS_FOURTH_SATURN_MANDA;
        if ((manda_grahas & (B(VE) | B(MO))) == (B(VE) | B(MO))) /* p. 448 */
            result |= VV_LK_VENUS_FOURTH_VENUS_MOON_MANDA;
        if (jupiter == 1) /* p. 449 */
            result |= VV_LK_VENUS_FOURTH_JUPITER_FIRST;
        if (mercury == 6 || (manda_grahas & (B(ME) | B(MO)))) /* p. 449 */
            result |= VV_LK_VENUS_FOURTH_MERCURY_6_OR_MANDA_OR_MOON_MANDA;
        break;
    case 5:
        if (sun == 1 && mars == 3) /* p. 451 */
            result |= VV_LK_VENUS_FIFTH_SUN_1_MARS_3;
        if (manda_grahas & B(VE)) /* p. 451 */
            result |= VV_LK_VENUS_FIFTH_VENUS_MANDA;
        if ((occupied[1] | occupied[7]) & enemies) /* p. 451 */
            result |= VV_LK_VENUS_FIFTH_ENEMY_1_OR_7;
        if (manda_grahas & B(MO)) /* p. 452 */
            result |= VV_LK_VENUS_FIFTH_MOON_MANDA;
        break;
    case 6:
        if ((occupied[2] | occupied[8]) & enemies) /* p. 456 */
            result |= VV_LK_VENUS_SIXTH_ENEMY_2_OR_8;
        if (manda_houses & (H(2) | H(8))) /* p. 456 */
            result |= VV_LK_VENUS_SIXTH_HOUSE_2_OR_8_MANDA;
        if ((kayam_grahas | uttam_grahas) & B(MO)) /* p. 456 */
            result |= VV_LK_VENUS_SIXTH_MOON_KAYAM_OR_UTTAM;
        if (mars == 6) /* p. 456 */
            result |= VV_LK_VENUS_SIXTH_MARS_COMPANION;
        if ((sun == 2 || sun == 6 || jupiter == 2 || jupiter == 6) && occupied[12]) /* p. 456 */
            result |= VV_LK_VENUS_SIXTH_SUN_OR_JUPITER_2_OR_6_OCCUPIED_12;
        if (!occupied[2]) /* p. 458 */
            result |= VV_LK_VENUS_SIXTH_SECOND_EMPTY;
        if (ketu == 6 && jupiter == 12) /* p. 458 */
            result |= VV_LK_VENUS_SIXTH_KETU_COMPANION_JUPITER_12;
        if (rahu == 2) /* p. 458 */
            result |= VV_LK_VENUS_SIXTH_RAHU_SECOND;
        if (mercury == 8) /* p. 459 */
            result |= VV_LK_VENUS_SIXTH_MERCURY_EIGHTH;
        if (manda_grahas & B(SA)) /* p. 459 */
            result |= VV_LK_VENUS_SIXTH_SATURN_MANDA;
        if (ketu == 6 || (manda_grahas & B(KE))) /* p. 459 */
            result |= VV_LK_VENUS_SIXTH_KETU_COMPANION_OR_MANDA;
        break;
    case 7:
        if (occupied[7] == B(VE)) /* p. 462 */
            result |= VV_LK_VENUS_SEVENTH_VENUS_ALONE;
        if (annual[6] == 1) /* p. 463 */
            result |= VV_LK_VENUS_SEVENTH_ANNUAL_FIRST;
        if (saturn == 11) /* p. 463 */
            result |= VV_LK_VENUS_SEVENTH_SATURN_ELEVENTH;
        if (mercury == 2 || mercury == 4 || mercury == 6) /* p. 464 */
            result |= VV_LK_VENUS_SEVENTH_MERCURY_2_4_6;
        if (occupied[7] == B(VE) && occupied[4] == B(MO)) /* p. 464 */
            result |= VV_LK_VENUS_SEVENTH_ALONE_MOON_ALONE_4;
        if (jupiter == 7 || (manda_grahas & B(JU))) /* p. 464 */
            result |= VV_LK_VENUS_SEVENTH_JUPITER_COMPANION_OR_MANDA;
        if (moon == 1) /* p. 465 */
            result |= VV_LK_VENUS_SEVENTH_MOON_FIRST;
        if (sun == 4 && moon == 1 && saturn == 7) /* p. 465 */
            result |= VV_LK_VENUS_SEVENTH_SUN_4_MOON_1_SATURN_7;
        if (sun == 8 || mercury == 8) /* p. 465 */
            result |= VV_LK_VENUS_SEVENTH_SUN_OR_MERCURY_EIGHTH;
        if (rahu == 7 || (manda_grahas & B(RA))) /* p. 465 */
            result |= VV_LK_VENUS_SEVENTH_RAHU_COMPANION_OR_MANDA;
        if (!occupied[1]) /* p. 465 */
            result |= VV_LK_VENUS_SEVENTH_FIRST_EMPTY;
        if (!occupied[8]) /* p. 466 */
            result |= VV_LK_VENUS_SEVENTH_EIGHTH_EMPTY;
        break;
    case 8:
        if (occupied[2]) /* p. 468 */
            result |= VV_LK_VENUS_EIGHTH_SECOND_OCCUPIED;
        if (annual[7] == 12) /* p. 468 */
            result |= VV_LK_VENUS_EIGHTH_ANNUAL_TWELFTH;
        if (kayam_grahas & (B(MO) | B(MA) | B(ME))) /* p. 469 */
            result |= VV_LK_VENUS_EIGHTH_MOON_OR_MARS_OR_MERCURY_KAYAM;
        if (!occupied[2]) /* p. 469 */
            result |= VV_LK_VENUS_EIGHTH_SECOND_EMPTY;
        if (occupied[8] & enemies) /* p. 469 */
            result |= VV_LK_VENUS_EIGHTH_ENEMY_COMPANION;
        if (manda_grahas & B(VE)) /* p. 467 */
            result |= VV_LK_VENUS_EIGHTH_VENUS_MANDA;
        break;
    case 9:
        if (manda_grahas & (B(MO) | B(JU))) /* p. 470 */
            result |= VV_LK_VENUS_NINTH_MOON_OR_JUPITER_MANDA;
        if (occupied[4] & enemies) /* p. 470 */
            result |= VV_LK_VENUS_NINTH_ENEMY_FOURTH;
        if (annual[3] == 1 && (occupied[4] & (enemies | manda_grahas))) /* p. 472 */
            result |= VV_LK_VENUS_NINTH_FOURTH_ANNUAL_FIRST_ENEMY_OR_MANDA;
        if (moon == 7 || (manda_grahas & B(MO))) /* p. 472 */
            result |= VV_LK_VENUS_NINTH_MOON_SEVENTH_OR_MANDA;
        if (!occupied[1]) /* p. 472 */
            result |= VV_LK_VENUS_NINTH_FIRST_EMPTY;
        if (jupiter == 9 || (manda_grahas & B(JU))) /* p. 472 */
            result |= VV_LK_VENUS_NINTH_JUPITER_COMPANION_OR_MANDA;
        break;
    case 10:
        if (saturn == 10 || saturn == 1) /* p. 474 */
            result |= VV_LK_VENUS_TENTH_SATURN_COMPANION_OR_FIRST;
        if (!occupied[4]) /* p. 474 */
            result |= VV_LK_VENUS_TENTH_FOURTH_EMPTY;
        if (uttam_grahas & B(SA)) /* p. 475 */
            result |= VV_LK_VENUS_TENTH_SATURN_UTTAM;
        if ((saturn == 9 || saturn == 11) && !(occupied[saturn] & lk_enemies[SA])) /* p. 475 */
            result |= VV_LK_VENUS_TENTH_SATURN_9_OR_11_WITHOUT_ENEMY;
        if (occupied[1] | occupied[5]) /* p. 475 */
            result |= VV_LK_VENUS_TENTH_FIRST_OR_FIFTH_OCCUPIED;
        if ((moon == 2 || moon == 4 || moon == 7) && occupied[moon] == B(MO)) /* p. 475 */
            result |= VV_LK_VENUS_TENTH_MOON_ALONE_2_4_7;
        if (annual[9] == 1 || annual[9] == 7) /* p. 475 */
            result |= VV_LK_VENUS_TENTH_ANNUAL_FIRST_OR_SEVENTH;
        if (annual[saturn - 1] == saturn) /* p. 475 */
            result |= VV_LK_VENUS_TENTH_SATURN_ANNUAL_RETURN;
        break;
    case 11:
        if (kayam_grahas & (B(ME) | B(MO))) /* p. 477 */
            result |= VV_LK_VENUS_ELEVENTH_MERCURY_OR_MOON_KAYAM;
        if (rahu == 12) /* p. 477 */
            result |= VV_LK_VENUS_ELEVENTH_RAHU_TWELFTH;
        if (mercury == 3 || mercury == 11) /* p. 478 */
            result |= VV_LK_VENUS_ELEVENTH_MERCURY_3_OR_COMPANION;
        if (!occupied[3]) /* p. 478 */
            result |= VV_LK_VENUS_ELEVENTH_THIRD_EMPTY;
        break;
    case 12:
        if (jupiter == saturn) /* p. 480 */
            result |= VV_LK_VENUS_TWELFTH_JUPITER_SATURN_COMPANIONS;
        if ((mercury == 2 || mercury == 6) && (kayam_grahas & B(ME))) /* p. 480 */
            result |= VV_LK_VENUS_TWELFTH_MERCURY_2_OR_6_KAYAM;
        if (!occupied[2] || !occupied[7]) /* p. 481 */
            result |= VV_LK_VENUS_TWELFTH_SECOND_OR_SEVENTH_EMPTY;
        if (manda_houses & (H(2) | H(7))) /* p. 481 */
            result |= VV_LK_VENUS_TWELFTH_SECOND_OR_SEVENTH_MANDA;
        if (manda_grahas & B(ME)) /* p. 481 */
            result |= VV_LK_VENUS_TWELFTH_MERCURY_MANDA;
        if (rahu == 2 || rahu == 6 || rahu == 7 || rahu == 12) /* p. 481 */
            result |= VV_LK_VENUS_TWELFTH_RAHU_2_6_7_12;
        break;
    }
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_sun_jupiter_reading(int sun_house, int jupiter_house, int moon_house,
                                               int mercury_house, int saturn_house, double out[3]) {
    int last_year;
    if (!out || moon_house < 1 || moon_house > 12 || mercury_house < 1 || mercury_house > 12 ||
        saturn_house < 1 || saturn_house > 12 ||
        vv_lal_kitab_sun_jupiter_year(sun_house, jupiter_house, &last_year) != VV_OK)
        return VV_INVALID;
    int flags = 0;
    if (last_year) {
        if (mercury_house == sun_house)
            flags |= VV_LK_SUN_JUPITER_MERCURY_COMPANION;
        if (lk_aspect[sun_house - 1].to[0] == moon_house ||
            lk_aspect[sun_house - 1].to[1] == moon_house)
            flags |= VV_LK_SUN_JUPITER_ASPECTS_MOON;
        if (sun_house == 5 && moon_house == 4)
            flags |= VV_LK_SUN_JUPITER_FIFTH_MOON_FOURTH;

        double targets[4];
        vv_lal_kitab_graha_drishti(VV_SATURN, saturn_house, targets);
        if (targets[0] == sun_house || targets[1] == sun_house || targets[3] == sun_house ||
            (sun_house == 4 && saturn_house == 10))
            flags |= VV_LK_SUN_JUPITER_SATURN_CONDITION;
    }
    out[0] = last_year ? sun_house : 0;
    out[1] = last_year;
    out[2] = flags;
    return VV_OK;
}

/* Ordinary house drishti plus the source's two graha-specific reverse
 * aspects. Same-house occupancy is deliberately not an aspect. */
static int lk_moon_pair_aspects(int graha, int from, int to) {
    return lk_aspect[from - 1].to[0] == to || lk_aspect[from - 1].to[1] == to ||
        (graha == ME && from == 12 && to == 6) ||
        (graha == SA && from == 6 && to == 2);
}

VV_EXPORT int vv_lal_kitab_moon_pair_flags(int companion, int year_of_life,
                                             int sun, int moon, int mercury, int venus,
                                             int mars, int jupiter, int saturn, int rahu, int ketu,
                                             int manda_grahas, int uttam_grahas, int manda_houses,
                                             int mars_bad, double out[2]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    const int allowed = B(ME) | B(VE) | B(MA) | B(SA) | B(RA) | B(KE);
    if (!out || year_of_life < 1 || year_of_life > 120 ||
        companion <= 0 || (companion & ~allowed) || (companion & (companion - 1)) ||
        ((manda_grahas | uttam_grahas) & ~(B(9) - 1)) ||
        (manda_houses & ~(B(12) - 1)) || (mars_bad != 0 && mars_bad != 1) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;
    if (!(occupied[moon] & companion)) {
        out[0] = out[1] = 0;
        return VV_OK;
    }
    int incoming = 0, linked = 0;
    for (int g = 0; g < 9; ++g) {
        if (g == MO || B(g) == companion) continue;
        if (lk_moon_pair_aspects(g, houses[g], moon)) incoming |= B(g);
        if (houses[g] == moon ||
            lk_moon_pair_aspects(MO, moon, houses[g]) ||
            (companion == B(ME) && lk_moon_pair_aspects(ME, moon, houses[g])) ||
            (companion == B(SA) && lk_moon_pair_aspects(SA, moon, houses[g])))
            linked |= B(g);
    }
    const int colocated = occupied[moon] & ~(B(MO) | companion);
    linked = (linked | incoming) & ~colocated;
    const int male = B(SU) | B(MA) | B(JU);
    int result = 0;
    switch (companion) {
    case B(VE):
        if (moon == 4 && saturn == 10)
            result |= VV_LK_MOON_PAIR_VENUS_FOURTH_SATURN_TENTH;
        if (moon == 4 && sun == 10)
            result |= VV_LK_MOON_PAIR_VENUS_FOURTH_SUN_TENTH;
        if (moon == 4 && sun == 5)
            result |= VV_LK_MOON_PAIR_VENUS_FOURTH_SUN_FIFTH;
        if (moon == 4 && !occupied[10])
            result |= VV_LK_MOON_PAIR_VENUS_FOURTH_TENTH_EMPTY;
        if (moon == 4 && sun == 3)
            result |= VV_LK_MOON_PAIR_VENUS_FOURTH_SUN_THIRD;
        if (moon == 7 && sun == 1)
            result |= VV_LK_MOON_PAIR_VENUS_SEVENTH_SUN_FIRST;
        break;
    case B(MA):
        if (uttam_grahas & B(MO))
            result |= VV_LK_MOON_PAIR_MARS_MOON_UTTAM;
        if (uttam_grahas & B(MA))
            result |= VV_LK_MOON_PAIR_MARS_MARS_UTTAM;
        if (mars_bad)
            result |= VV_LK_MOON_PAIR_MARS_MARS_BAD_ASSESSED;
        if (moon == 3 || moon == 4 || moon == 8)
            result |= VV_LK_MOON_PAIR_MARS_THIRD_FOURTH_EIGHTH;
        if (linked & B(JU))
            result |= VV_LK_MOON_PAIR_MARS_JUPITER_MUTUAL_DIRECTION;
        if (linked & B(SU))
            result |= VV_LK_MOON_PAIR_MARS_SUN_MUTUAL_DIRECTION;
        if (linked & B(VE))
            result |= VV_LK_MOON_PAIR_MARS_VENUS_MUTUAL_DIRECTION;
        if (linked & B(ME))
            result |= VV_LK_MOON_PAIR_MARS_MERCURY_MUTUAL_DIRECTION;
        if (saturn != 10 && saturn != 11)
            result |= VV_LK_MOON_PAIR_MARS_SATURN_OUTSIDE_10_11;
        if (linked & B(KE))
            result |= VV_LK_MOON_PAIR_MARS_KETU_MUTUAL_DIRECTION;
        if (moon == 4 && mercury == saturn && (mercury == 4 || mercury == 10))
            result |= VV_LK_MOON_PAIR_MARS_FOURTH_MERCURY_SATURN_SAME_4_OR_10;
        if (moon == 10 && (occupied[4] & (lk_enemies[MO] | lk_enemies[MA])))
            result |= VV_LK_MOON_PAIR_MARS_TENTH_FOURTH_ENEMY;
        if (moon == 11 && (uttam_grahas & B(SA)))
            result |= VV_LK_MOON_PAIR_MARS_ELEVENTH_SATURN_UTTAM;
        if (moon == 7 && saturn == 1)
            result |= VV_LK_MOON_PAIR_MARS_SEVENTH_SATURN_FIRST;
        break;
    case B(ME):
        if (uttam_grahas & B(ME))
            result |= VV_LK_MOON_PAIR_MERCURY_MERCURY_UTTAM;
        if (!!(manda_grahas & B(MO)) != !!(manda_grahas & B(ME)))
            result |= VV_LK_MOON_PAIR_MERCURY_EXACTLY_ONE_MANDA;
        if (moon != 4 && moon != 7 && !linked && !colocated)
            result |= VV_LK_MOON_PAIR_MERCURY_OUTSIDE_4_7_NO_LINKED_OTHER;
        if (incoming & (B(JU) | B(SU) | B(SA)))
            result |= VV_LK_MOON_PAIR_MERCURY_JUPITER_SUN_SATURN_ASPECTS_PAIR;
        if (moon == 6 && (mars == 4 || mars == 8))
            result |= VV_LK_MOON_PAIR_MERCURY_SIXTH_MARS_4_OR_8;
        if (manda_grahas & B(ME))
            result |= VV_LK_MOON_PAIR_MERCURY_MERCURY_MANDA;
        if (mars_bad && (incoming & B(MA)))
            result |= VV_LK_MOON_PAIR_MERCURY_MARS_BAD_ASPECTS_PAIR;
        if (moon == 3 && !(occupied[6] & (B(SU) | B(VE) | B(RA))))
            result |= VV_LK_MOON_PAIR_MERCURY_THIRD_SIXTH_NO_MERCURY_FRIEND;
        if (moon == 10 && (manda_houses & H(8)))
            result |= VV_LK_MOON_PAIR_MERCURY_TENTH_EIGHTH_MANDA_HOUSE;
        break;
    case B(SA):
        if (manda_grahas & B(SU))
            result |= VV_LK_MOON_PAIR_SATURN_SUN_MANDA;
        if (uttam_grahas & B(SA))
            result |= VV_LK_MOON_PAIR_SATURN_SATURN_UTTAM;
        if (uttam_grahas & B(MO))
            result |= VV_LK_MOON_PAIR_SATURN_MOON_UTTAM;
        if (moon == 4 && mercury == 4)
            result |= VV_LK_MOON_PAIR_SATURN_FOURTH_MERCURY_FOURTH;
        if (occupied[1] & lk_enemies[MO])
            result |= VV_LK_MOON_PAIR_SATURN_FIRST_MOON_ENEMY;
        if (moon == 3 && (manda_grahas & B(KE)))
            result |= VV_LK_MOON_PAIR_SATURN_THIRD_KETU_MANDA;
        if (moon == 4 && (sun == 1 || sun == 7 || sun == 10))
            result |= VV_LK_MOON_PAIR_SATURN_FOURTH_SUN_1_7_10;
        if (moon == 4 && (occupied[10] & lk_enemies[MO]))
            result |= VV_LK_MOON_PAIR_SATURN_FOURTH_TENTH_MOON_ENEMY;
        break;
    case B(RA):
        if (moon <= 6)
            result |= VV_LK_MOON_PAIR_RAHU_FIRST_SIX;
        if (moon >= 7)
            result |= VV_LK_MOON_PAIR_RAHU_LAST_SIX;
        if (uttam_grahas & B(SA))
            result |= VV_LK_MOON_PAIR_RAHU_SATURN_UTTAM;
        if (moon == 7 && sun == 11)
            result |= VV_LK_MOON_PAIR_RAHU_SEVENTH_SUN_ELEVENTH;
        if (moon == 11 && mercury == 2 && jupiter == 2)
            result |= VV_LK_MOON_PAIR_RAHU_ELEVENTH_MERCURY_JUPITER_SECOND;
        break;
    case B(KE):
        if (lk_debilitated[moon - 1] & B(MO))
            result |= VV_LK_MOON_PAIR_KETU_MOON_NEECH;
        if (moon == 6)
            result |= VV_LK_MOON_PAIR_KETU_SIXTH;
        if (uttam_grahas & B(ME))
            result |= VV_LK_MOON_PAIR_KETU_MERCURY_UTTAM;
        if ((uttam_grahas & male) == male)
            result |= VV_LK_MOON_PAIR_KETU_MALE_GRAHAS_UTTAM;
        if (mars == moon || (incoming & B(MA)))
            result |= VV_LK_MOON_PAIR_KETU_MARS_COMPANION_OR_ASPECT;
        if (year_of_life == 28 && (mars == moon || (incoming & B(MA))))
            result |= VV_LK_MOON_PAIR_KETU_YEAR_28_MARS_COMPANION_OR_ASPECT;
        if (moon == 1 || moon == 8)
            result |= VV_LK_MOON_PAIR_KETU_FIRST_OR_EIGHTH;
        if (moon == 2)
            result |= VV_LK_MOON_PAIR_KETU_SECOND;
        break;
    }
    out[0] = moon;
    out[1] = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_phaladesh_page(int graha, int house, int *printed_page) {
    /* Individual readings, printed pp. 246–744. */
    static const unsigned short pages[9][12] = {
        {317, 320, 323, 326, 330, 333, 338, 344, 347, 350, 353, 356}, /* Sun */
        {372, 378, 383, 388, 392, 395, 399, 403, 407, 410, 414, 418}, /* Moon */
        {544, 547, 551, 556, 559, 562, 564, 567, 572, 576, 578, 581}, /* Mercury */
        {433, 438, 442, 446, 449, 453, 461, 467, 470, 473, 476, 479}, /* Venus */
        {489, 492, 495, 498, 506, 509, 513, 516, 520, 522, 525, 527}, /* Mars */
        {246, 255, 262, 266, 271, 275, 278, 283, 286, 290, 295, 299}, /* Jupiter */
        {599, 602, 606, 609, 612, 616, 620, 625, 628, 632, 636, 641}, /* Saturn */
        {651, 656, 660, 663, 666, 670, 673, 677, 680, 683, 686, 690}, /* Rahu */
        {701, 704, 706, 709, 712, 715, 724, 727, 732, 738, 741, 744}, /* Ketu */
    };
    const int index = graha_index(graha);
    if (!printed_page || index < 0 || house < 1 || house > 12)
        return VV_INVALID;
    *printed_page = pages[index][house - 1];
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_sun_pair_flags(int companion, int year_of_life,
                                            int sun, int moon, int mercury, int venus,
                                            int mars, int jupiter, int saturn, int rahu, int ketu,
                                            int manda_grahas, int uttam_grahas, int kayam_grahas,
                                            int mars_bad, double out[2]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    const int allowed = B(ME) | B(VE) | B(MA) | B(SA) | B(RA) | B(KE);
    if (!out || year_of_life < 1 || year_of_life > 120 ||
        companion <= 0 || (companion & ~allowed) || (companion & (companion - 1)) ||
        ((manda_grahas | uttam_grahas | kayam_grahas) & ~(B(9) - 1)) ||
        (mars_bad != 0 && mars_bad != 1) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;
    if (!(occupied[sun] & companion)) {
        out[0] = out[1] = 0;
        return VV_OK;
    }
    const int friends = B(MO) | B(MA) | B(JU);
    const int saturn_aspects = lk_aspect[saturn - 1].to[0] == sun ||
        lk_aspect[saturn - 1].to[1] == sun || (saturn == 6 && sun == 2);
    const unsigned char *annual = varshphal_house[year_of_life - 1];
    int result = 0;
    switch (companion) {
    case B(VE):
        if (occupied[sun] & friends)
            result |= VV_LK_SUN_PAIR_VENUS_FRIEND_COMPANION;
        if (sun == 10 && !occupied[4])
            result |= VV_LK_SUN_PAIR_VENUS_TENTH_FOURTH_EMPTY;
        if (sun == 10 && occupied[4])
            result |= VV_LK_SUN_PAIR_VENUS_TENTH_FOURTH_OCCUPIED;
        if (year_of_life == 22 || year_of_life == 25)
            result |= VV_LK_SUN_PAIR_VENUS_YEAR_22_OR_25_REFERENCE;
        break;
    case B(MA):
        if (uttam_grahas & B(MA))
            result |= VV_LK_SUN_PAIR_MARS_MARS_UTTAM;
        if (sun == 1 || sun == 2)
            result |= VV_LK_SUN_PAIR_MARS_FIRST_OR_SECOND;
        if (sun == 10 && saturn == 11 && moon == 6)
            result |= VV_LK_SUN_PAIR_MARS_TENTH_SATURN_11_MOON_6;
        if ((sun == 1 || sun == 2) && mars_bad)
            result |= VV_LK_SUN_PAIR_MARS_FIRST_SECOND_MARS_BAD;
        if ((sun == 9 || sun == 10) && mars_bad)
            result |= VV_LK_SUN_PAIR_MARS_NINTH_TENTH_MARS_BAD;
        break;
    case B(ME):
        if (saturn_aspects)
            result |= VV_LK_SUN_PAIR_MERCURY_SATURN_ASPECTS_PAIR;
        if (saturn >= 3 && saturn <= 5)
            result |= VV_LK_SUN_PAIR_MERCURY_SATURN_3_4_5;
        if (sun == 1 && (manda_grahas & B(SA)))
            result |= VV_LK_SUN_PAIR_MERCURY_FIRST_SATURN_MANDA;
        if (sun == 5 && saturn == 9)
            result |= VV_LK_SUN_PAIR_MERCURY_FIFTH_SATURN_NINTH;
        if (sun == 6 && !occupied[2])
            result |= VV_LK_SUN_PAIR_MERCURY_SIXTH_SECOND_EMPTY;
        if (sun == 6 && (kayam_grahas & B(SU)) && (manda_grahas & B(ME)))
            result |= VV_LK_SUN_PAIR_MERCURY_SIXTH_SUN_KAYAM_MERCURY_MANDA;
        if (sun == 7 && (kayam_grahas & B(VE)))
            result |= VV_LK_SUN_PAIR_MERCURY_SEVENTH_VENUS_KAYAM;
        if (sun == 8 && !occupied[2])
            result |= VV_LK_SUN_PAIR_MERCURY_EIGHTH_SECOND_EMPTY;
        if (sun == 10 && !(occupied[1] | occupied[2]))
            result |= VV_LK_SUN_PAIR_MERCURY_TENTH_FIRST_SECOND_EMPTY;
        if (lk_aspect[sun - 1].to[0] == saturn || lk_aspect[sun - 1].to[1] == saturn || (sun == 12 && saturn == 6))
            result |= VV_LK_SUN_PAIR_MERCURY_PAIR_ASPECTS_SATURN;
        if (sun == 6 && (kayam_grahas & B(ME)) && (manda_grahas & B(SU)))
            result |= VV_LK_SUN_PAIR_MERCURY_SIXTH_MERCURY_KAYAM_SUN_MANDA;
        if (sun == 7 && (manda_grahas & B(VE)))
            result |= VV_LK_SUN_PAIR_MERCURY_SEVENTH_VENUS_MANDA;
        if (sun == 8 && mars_bad)
            result |= VV_LK_SUN_PAIR_MERCURY_EIGHTH_MARS_BAD;
        if (sun == 9 && (manda_grahas & B(ME)) && year_of_life >= 17 && year_of_life <= 34)
            result |= VV_LK_SUN_PAIR_MERCURY_NINTH_MERCURY_MANDA_17_34;
        break;
    case B(SA):
        if (occupied[sun] & friends)
            result |= VV_LK_SUN_PAIR_SATURN_FRIEND_COMPANION;
        if (mercury == sun)
            result |= VV_LK_SUN_PAIR_SATURN_MERCURY_COMPANION;
        if (sun == 1 || lk_aspect[mars - 1].to[0] == sun || lk_aspect[mars - 1].to[1] == sun)
            result |= VV_LK_SUN_PAIR_SATURN_FIRST_OR_MARS_ASPECT;
        if (sun == 6 && (kayam_grahas & (B(ME) | B(MO))) == (B(ME) | B(MO)))
            result |= VV_LK_SUN_PAIR_SATURN_SIXTH_MERCURY_MOON_KAYAM;
        if (sun == 1 && (lk_debilitated[annual[sun - 1] - 1] & B(SU)))
            result |= VV_LK_SUN_PAIR_SATURN_FIRST_ANNUAL_SUN_NEECH;
        if (sun == 5 && (manda_grahas & B(SA)))
            result |= VV_LK_SUN_PAIR_SATURN_FIFTH_SATURN_MANDA;
        if (sun == 6 && (uttam_grahas & (B(ME) | B(MO))) == (B(ME) | B(MO)))
            result |= VV_LK_SUN_PAIR_SATURN_SIXTH_MERCURY_MOON_UTTAM;
        if (sun == 6 && (manda_grahas & B(SU)) && (kayam_grahas & B(SA)))
            result |= VV_LK_SUN_PAIR_SATURN_SIXTH_SUN_MANDA_SATURN_KAYAM;
        if (sun == 7 && mercury == 5 && moon <= 6)
            result |= VV_LK_SUN_PAIR_SATURN_SEVENTH_MERCURY_FIFTH_MOON_EARLY;
        if (sun == 8 && rahu == 11 && jupiter == 12)
            result |= VV_LK_SUN_PAIR_SATURN_EIGHTH_RAHU_11_JUPITER_12;
        if (sun == 10 && mercury == 8)
            result |= VV_LK_SUN_PAIR_SATURN_TENTH_MERCURY_EIGHTH;
        break;
    case B(RA):
        if (occupied[sun] & friends)
            result |= VV_LK_SUN_PAIR_RAHU_FRIEND_COMPANION;
        if (venus == mercury)
            result |= VV_LK_SUN_PAIR_RAHU_VENUS_MERCURY_CONJUNCTION;
        if (sun == 9 || sun == 12)
            result |= VV_LK_SUN_PAIR_RAHU_NINTH_OR_TWELFTH;
        if (manda_grahas & B(MA))
            result |= VV_LK_SUN_PAIR_RAHU_MARS_MANDA;
        if (sun == 1 && (saturn == 5 || saturn == 9 || mars == 5 || mars == 9))
            result |= VV_LK_SUN_PAIR_RAHU_FIRST_SATURN_OR_MARS_5_9;
        if (sun == 5 && moon == 4)
            result |= VV_LK_SUN_PAIR_RAHU_FIFTH_MOON_FOURTH;
        if (sun == 10 || sun == 11)
            result |= VV_LK_SUN_PAIR_RAHU_TENTH_OR_ELEVENTH;
        if (manda_grahas & B(SA))
            result |= VV_LK_SUN_PAIR_RAHU_SATURN_MANDA;
        break;
    case B(KE):
        if (occupied[sun] & friends)
            result |= VV_LK_SUN_PAIR_KETU_FRIEND_COMPANION;
        if (sun == 2)
            result |= VV_LK_SUN_PAIR_KETU_SECOND;
        break;
    }
    out[0] = sun;
    out[1] = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_sun_moon_reading(int sun, int moon, int mercury, int venus, int mars,
                                            int jupiter, int saturn, int rahu, int ketu, double out[3]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!out || read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    const int pap = B(RA) | B(KE);
    const int papi = pap | B(SA);
    int count_until = 0, shared_house = 0, result = 0;
    if (sun == moon) {
        shared_house = sun;
        count_until = 40;
        if (sun <= 6)
            result |= VV_LK_SUN_MOON_FIRST_SIX;
        if (sun == 4 && !occupied[10])
            result |= VV_LK_SUN_MOON_FOURTH_TENTH_VACANT;
        if (sun == 4 && saturn == 10)
            result |= VV_LK_SUN_MOON_FOURTH_SATURN_TENTH;
        if (sun == 6 && !(occupied[6] & papi))
            result |= VV_LK_SUN_MOON_SIXTH_NO_PAPI;
        if (sun == 6 && !occupied[2])
            result |= VV_LK_SUN_MOON_SIXTH_SECOND_VACANT;
        if (sun == 6 && (occupied[2] & pap))
            result |= VV_LK_SUN_MOON_SIXTH_SECOND_PAP;
        if ((occupied[4] | occupied[5]) & (B(VE) | papi))
            result |= VV_LK_SUN_MOON_HOSTILE_ROOTS;
    }
    out[0] = shared_house;
    out[1] = count_until;
    out[2] = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_mercury_nature(int sun, int moon, int mercury, int venus, int mars,
    int jupiter, int saturn, int rahu, int ketu, double out[3]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    static const int weights[9] = {9, 8, 4, 7, 5, 6, 3, 2, 1};
    int houses[9], occupied[13];
    if (!out || read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;
    int sum = 0, reference = 0;
    for (int g = 0; g < 9; ++g) sum += houses[g] * weights[g];
    int remainder = sum % 9;
    if (remainder == 0)
        reference = occupied[5] ? occupied[5] : B(SU);
    else
        for (int g = 0; g < 9; ++g)
            if (weights[g] == remainder) reference = B(g);
    out[0] = sum;
    out[1] = remainder;
    out[2] = reference;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_mercury_house_flags(int year_of_life, int sun, int moon, int mercury,
    int venus, int mars, int jupiter, int saturn, int rahu, int ketu,
    int manda_grahas, int uttam_grahas, int kayam_grahas,
    int manda_houses, int uttam_houses, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        ((manda_grahas | uttam_grahas | kayam_grahas) & ~(B(9) - 1)) ||
        ((manda_houses | uttam_houses) & ~(B(12) - 1)) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;
    const int papi = B(SA) | B(RA) | B(KE);
    const unsigned char *annual = varshphal_house[year_of_life - 1];
    int result = 0;
    switch (mercury) {
    case 1: /* pp. 544–547 */
        if (occupied[7])
            result |= VV_LK_MERCURY_FIRST_SEVENTH_OCCUPIED;
        if (saturn == 7)
            result |= VV_LK_MERCURY_FIRST_SATURN_SEVENTH;
        if (venus == 7)
            result |= VV_LK_MERCURY_FIRST_VENUS_SEVENTH;
        if (mars == 12)
            result |= VV_LK_MERCURY_FIRST_MARS_TWELFTH;
        if (occupied[1] == B(ME) && !occupied[7])
            result |= VV_LK_MERCURY_FIRST_ALONE_SEVENTH_EMPTY;
        if (moon == 7)
            result |= VV_LK_MERCURY_FIRST_MOON_SEVENTH;
        if (manda_grahas & B(ME))
            result |= VV_LK_MERCURY_FIRST_MERCURY_MANDA;
        break;
    case 2: /* pp. 548–551 */
        if (rahu == 8 || rahu == 9)
            result |= VV_LK_MERCURY_SECOND_RAHU_8_OR_9;
        if (mars == 8 || mars == 9)
            result |= VV_LK_MERCURY_SECOND_MARS_8_OR_9;
        if (occupied[2] == B(ME))
            result |= VV_LK_MERCURY_SECOND_MERCURY_ALONE;
        if (!occupied[6] && !occupied[8])
            result |= VV_LK_MERCURY_SECOND_SIXTH_EIGHTH_EMPTY;
        if (moon == 8 || moon == 12)
            result |= VV_LK_MERCURY_SECOND_MOON_8_OR_12;
        if (ketu == 8 || ketu == 9)
            result |= VV_LK_MERCURY_SECOND_KETU_8_OR_9;
        if (jupiter == 9 || jupiter == 12)
            result |= VV_LK_MERCURY_SECOND_JUPITER_9_OR_12;
        if (occupied[6] == B(MA) || occupied[6] == (B(MA) | B(JU)))
            result |= VV_LK_MERCURY_SECOND_MARS_ALONE_6_OR_WITH_JUPITER;
        if (sun == 8)
            result |= VV_LK_MERCURY_SECOND_SUN_EIGHTH;
        if (saturn == 6)
            result |= VV_LK_MERCURY_SECOND_SATURN_SIXTH;
        if (jupiter == 8)
            result |= VV_LK_MERCURY_SECOND_JUPITER_EIGHTH;
        if (saturn == 12)
            result |= VV_LK_MERCURY_SECOND_SATURN_TWELFTH;
        break;
    case 3: /* pp. 551–555 */
        if (mars == 1)
            result |= VV_LK_MERCURY_THIRD_MARS_FIRST;
        if (jupiter == 9 || jupiter == 11)
            result |= VV_LK_MERCURY_THIRD_JUPITER_9_OR_11;
        if (venus == 7)
            result |= VV_LK_MERCURY_THIRD_VENUS_SEVENTH;
        if (sun == 11)
            result |= VV_LK_MERCURY_THIRD_SUN_ELEVENTH;
        if (!occupied[9] && !occupied[11])
            result |= VV_LK_MERCURY_THIRD_NINTH_ELEVENTH_EMPTY;
        if (kayam_grahas & B(VE))
            result |= VV_LK_MERCURY_THIRD_VENUS_KAYAM;
        if (venus == 4)
            result |= VV_LK_MERCURY_THIRD_VENUS_FOURTH;
        if (moon == 8)
            result |= VV_LK_MERCURY_THIRD_MOON_EIGHTH;
        if ((occupied[6] | occupied[7]) & papi)
            result |= VV_LK_MERCURY_THIRD_PAPI_6_OR_7;
        break;
    case 4: /* pp. 556–559 */
        if (occupied[4] == B(ME))
            result |= VV_LK_MERCURY_FOURTH_MERCURY_ALONE;
        if (moon == 2)
            result |= VV_LK_MERCURY_FOURTH_MOON_SECOND;
        if (moon == 3 || moon == 6)
            result |= VV_LK_MERCURY_FOURTH_MOON_3_OR_6;
        if (!occupied[2])
            result |= VV_LK_MERCURY_FOURTH_SECOND_EMPTY;
        if (uttam_grahas & B(JU))
            result |= VV_LK_MERCURY_FOURTH_JUPITER_UTTAM;
        if (manda_grahas & (B(RA) | B(KE)))
            result |= VV_LK_MERCURY_FOURTH_RAHU_OR_KETU_MANDA;
        if (moon == 6 && (manda_grahas & B(MO)))
            result |= VV_LK_MERCURY_FOURTH_MOON_SIXTH_MANDA;
        break;
    case 5: /* pp. 560–561 */
        if (moon == 3 || moon == 9 || jupiter == 3 || jupiter == 9)
            result |= VV_LK_MERCURY_FIFTH_MOON_OR_JUPITER_3_OR_9;
        if (sun == 3 || sun == 9)
            result |= VV_LK_MERCURY_FIFTH_SUN_3_OR_9;
        if (!occupied[9])
            result |= VV_LK_MERCURY_FIFTH_NINTH_EMPTY;
        if ((sun == 3 || sun == 9) && (moon == 3 || moon == 9) && (jupiter == 3 || jupiter == 9))
            result |= VV_LK_MERCURY_FIFTH_SUN_MOON_JUPITER_3_OR_9;
        if (moon == 1 || moon == 2 || moon == 4)
            result |= VV_LK_MERCURY_FIFTH_MOON_1_2_4;
        if ((moon == 6 || moon == 12) && (manda_grahas & B(MO)))
            result |= VV_LK_MERCURY_FIFTH_MOON_6_OR_12_MANDA;
        if ((manda_grahas & (B(JU) | B(MO))) == (B(JU) | B(MO)))
            result |= VV_LK_MERCURY_FIFTH_JUPITER_MOON_MANDA;
        break;
    case 6: /* pp. 562–564 */
        if (occupied[6] == B(ME))
            result |= VV_LK_MERCURY_SIXTH_MERCURY_ALONE;
        if (!occupied[12])
            result |= VV_LK_MERCURY_SIXTH_TWELFTH_EMPTY;
        if (saturn == 9 || saturn == 11)
            result |= VV_LK_MERCURY_SIXTH_SATURN_9_OR_11;
        if ((occupied[1] & (B(JU) | B(SU) | B(SA))))
            result |= VV_LK_MERCURY_SIXTH_JUPITER_SUN_OR_SATURN_FIRST;
        if (kayam_grahas & B(JU))
            result |= VV_LK_MERCURY_SIXTH_JUPITER_KAYAM;
        if (mars == 4 || mars == 8)
            result |= VV_LK_MERCURY_SIXTH_MARS_4_OR_8;
        if (venus == 4 && (manda_grahas & B(KE)))
            result |= VV_LK_MERCURY_SIXTH_VENUS_4_KETU_MANDA;
        if (moon == 2 && (jupiter == 2 || jupiter == 11))
            result |= VV_LK_MERCURY_SIXTH_MOON_2_JUPITER_2_OR_11;
        break;
    case 7: /* pp. 564–566 */
        if (!occupied[1])
            result |= VV_LK_MERCURY_SEVENTH_FIRST_EMPTY;
        if (occupied[1])
            result |= VV_LK_MERCURY_SEVENTH_FIRST_OCCUPIED;
        if (mars == 1 || mars == 7 || mars == 8)
            result |= VV_LK_MERCURY_SEVENTH_MARS_1_7_8;
        if (moon == 7)
            result |= VV_LK_MERCURY_SEVENTH_MOON_COMPANION;
        if (moon == 1)
            result |= VV_LK_MERCURY_SEVENTH_MOON_FIRST;
        if (saturn == 3)
            result |= VV_LK_MERCURY_SEVENTH_SATURN_THIRD;
        if (ketu == 1 || ketu == 8)
            result |= VV_LK_MERCURY_SEVENTH_KETU_1_OR_8;
        if (jupiter == 9)
            result |= VV_LK_MERCURY_SEVENTH_JUPITER_NINTH;
        break;
    case 8: /* pp. 567–571 */
        if ((uttam_grahas & (B(SU) | B(MO))) || (uttam_houses & H(4)))
            result |= VV_LK_MERCURY_EIGHTH_SUN_OR_MOON_OR_FOURTH_UTTAM;
        if (mars == 8 || mars == 12)
            result |= VV_LK_MERCURY_EIGHTH_MARS_8_OR_12;
        if (occupied[8] == B(ME))
            result |= VV_LK_MERCURY_EIGHTH_MERCURY_ALONE;
        if (!occupied[2])
            result |= VV_LK_MERCURY_EIGHTH_SECOND_EMPTY;
        if (occupied[2])
            result |= VV_LK_MERCURY_EIGHTH_SECOND_OCCUPIED;
        if (jupiter == 2)
            result |= VV_LK_MERCURY_EIGHTH_JUPITER_SECOND;
        if (moon == 2)
            result |= VV_LK_MERCURY_EIGHTH_MOON_SECOND;
        if (annual[7] == 8)
            result |= VV_LK_MERCURY_EIGHTH_ANNUAL_EIGHTH;
        if (manda_houses & H(6))
            result |= VV_LK_MERCURY_EIGHTH_SIXTH_MANDA;
        if (occupied[6] & (B(SU) | B(MA) | B(JU)))
            result |= VV_LK_MERCURY_EIGHTH_MALE_GRAHA_SIXTH;
        if (!occupied[12])
            result |= VV_LK_MERCURY_EIGHTH_TWELFTH_EMPTY;
        break;
    case 9: /* pp. 572–575 */
        if (!occupied[11])
            result |= VV_LK_MERCURY_NINTH_ELEVENTH_EMPTY;
        if (occupied[9] & (B(MA) | B(SU)))
            result |= VV_LK_MERCURY_NINTH_MARS_OR_SUN_COMPANION;
        if (!(occupied[11] & (B(MO) | B(KE))))
            result |= VV_LK_MERCURY_NINTH_ELEVENTH_NO_MOON_KETU;
        if ((jupiter == 6 || jupiter == 8 || jupiter == 10 || jupiter == 11) && occupied[jupiter] == B(JU))
            result |= VV_LK_MERCURY_NINTH_JUPITER_ALONE_6_8_10_11;
        if (moon == 3 || moon == 6 || moon == 7 || jupiter == 3 || jupiter == 6 || jupiter == 7)
            result |= VV_LK_MERCURY_NINTH_MOON_OR_JUPITER_3_6_7;
        if (!occupied[1])
            result |= VV_LK_MERCURY_NINTH_FIRST_EMPTY;
        if (occupied[9] == B(ME))
            result |= VV_LK_MERCURY_NINTH_MERCURY_ALONE;
        if (annual[8] == 11)
            result |= VV_LK_MERCURY_NINTH_ANNUAL_ELEVENTH;
        break;
    case 10: /* pp. 576–578 */
        if (moon == 1 || moon == 3 || moon == 4 || moon == 5)
            result |= VV_LK_MERCURY_TENTH_MOON_1_3_4_5;
        if (!occupied[2])
            result |= VV_LK_MERCURY_TENTH_SECOND_EMPTY;
        if (uttam_grahas & B(SA))
            result |= VV_LK_MERCURY_TENTH_SATURN_UTTAM;
        if (manda_grahas & B(SA))
            result |= VV_LK_MERCURY_TENTH_SATURN_MANDA;
        if (uttam_houses & H(2))
            result |= VV_LK_MERCURY_TENTH_SECOND_UTTAM;
        if (manda_houses & H(8))
            result |= VV_LK_MERCURY_TENTH_EIGHTH_MANDA;
        break;
    case 11: /* pp. 578–580 */
        if (occupied[11] & (B(JU) | B(MO)))
            result |= VV_LK_MERCURY_ELEVENTH_JUPITER_OR_MOON_COMPANION;
        if (!occupied[2])
            result |= VV_LK_MERCURY_ELEVENTH_SECOND_EMPTY;
        if (annual[10] == 1 && (manda_houses & H(3)))
            result |= VV_LK_MERCURY_ELEVENTH_ANNUAL_FIRST_THIRD_MANDA;
        break;
    case 12: /* pp. 581–588 */
        if (occupied[12] & (B(SU) | B(SA)))
            result |= VV_LK_MERCURY_TWELFTH_SUN_OR_SATURN_COMPANION;
        if (jupiter == 2 || jupiter == 12)
            result |= VV_LK_MERCURY_TWELFTH_JUPITER_2_OR_12;
        if (jupiter == 7 && saturn == 7)
            result |= VV_LK_MERCURY_TWELFTH_JUPITER_SATURN_SEVENTH;
        if (sun == 6 || mars == 6)
            result |= VV_LK_MERCURY_TWELFTH_SUN_OR_MARS_SIXTH;
        if (jupiter == 6)
            result |= VV_LK_MERCURY_TWELFTH_JUPITER_SIXTH;
        if (mars == 6)
            result |= VV_LK_MERCURY_TWELFTH_MARS_SIXTH;
        if (rahu == 6 || ketu == 6)
            result |= VV_LK_MERCURY_TWELFTH_RAHU_OR_KETU_SIXTH;
        if (!occupied[2])
            result |= VV_LK_MERCURY_TWELFTH_SECOND_EMPTY;
        if (rahu == 8 || rahu == 12)
            result |= VV_LK_MERCURY_TWELFTH_RAHU_8_OR_12;
        if (moon == 6)
            result |= VV_LK_MERCURY_TWELFTH_MOON_SIXTH;
        if (saturn == 6)
            result |= VV_LK_MERCURY_TWELFTH_SATURN_SIXTH;
        if (moon == 2)
            result |= VV_LK_MERCURY_TWELFTH_MOON_SECOND;
        if (rahu == 2)
            result |= VV_LK_MERCURY_TWELFTH_RAHU_SECOND;
        if (sun == 6)
            result |= VV_LK_MERCURY_TWELFTH_SUN_SIXTH;
        if (moon == 5 && saturn == 9)
            result |= VV_LK_MERCURY_TWELFTH_MOON_5_SATURN_9;
        break;
    }
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_saturn_house_flags(int year_of_life, int sun, int moon, int mercury,
    int venus, int mars, int jupiter, int saturn, int rahu, int ketu,
    int manda_grahas, int uttam_grahas, int kayam_grahas,
    int manda_houses, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        ((manda_grahas | uttam_grahas | kayam_grahas) & ~(B(9) - 1)) ||
        (manda_houses & ~(B(12) - 1)) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;
    const int enemies = B(SU) | B(MO) | B(MA);
    const unsigned char *annual = varshphal_house[year_of_life - 1];
    int result = 0;
    switch (saturn) {
    case 1: /* pp. 599–602 */
        if (mercury == 7)
            result |= VV_LK_SATURN_FIRST_MERCURY_SEVENTH;
        if (((occupied[4] | occupied[10]) & (B(RA) | B(KE))) && mars >= 6)
            result |= VV_LK_SATURN_FIRST_RAHU_OR_KETU_4_OR_10_MARS_6_TO_12;
        if ((manda_grahas & (B(RA) | B(KE))) == (B(RA) | B(KE)))
            result |= VV_LK_SATURN_FIRST_RAHU_KETU_MANDA;
        if (!occupied[7])
            result |= VV_LK_SATURN_FIRST_SEVENTH_EMPTY;
        if (manda_grahas & B(ME))
            result |= VV_LK_SATURN_FIRST_MERCURY_MANDA;
        if (sun == 7)
            result |= VV_LK_SATURN_FIRST_SUN_SEVENTH;
        if (sun == 10 || sun == 11)
            result |= VV_LK_SATURN_FIRST_SUN_10_OR_11;
        if (manda_grahas & B(MA))
            result |= VV_LK_SATURN_FIRST_MARS_MANDA;
        break;
    case 2: /* pp. 602–606 */
        if (kayam_grahas & B(SA))
            result |= VV_LK_SATURN_SECOND_SATURN_KAYAM;
        if (occupied[8] || occupied[10] || occupied[12])
            result |= VV_LK_SATURN_SECOND_OCCUPIED_8_10_12;
        if (uttam_grahas & B(MO))
            result |= VV_LK_SATURN_SECOND_MOON_UTTAM;
        if (jupiter == 4)
            result |= VV_LK_SATURN_SECOND_JUPITER_FOURTH;
        if (ketu == 8 || ketu == 9)
            result |= VV_LK_SATURN_SECOND_KETU_8_OR_9;
        if (mars == 8)
            result |= VV_LK_SATURN_SECOND_MARS_EIGHTH;
        if (mercury == 8)
            result |= VV_LK_SATURN_SECOND_MERCURY_EIGHTH;
        if (jupiter == 10)
            result |= VV_LK_SATURN_SECOND_JUPITER_TENTH;
        if (sun == 10)
            result |= VV_LK_SATURN_SECOND_SUN_TENTH;
        if (jupiter == 11)
            result |= VV_LK_SATURN_SECOND_JUPITER_ELEVENTH;
        if (sun == 12)
            result |= VV_LK_SATURN_SECOND_SUN_TWELFTH;
        if (mercury == 12)
            result |= VV_LK_SATURN_SECOND_MERCURY_TWELFTH;
        if ((rahu == 8 || rahu == 12) && (manda_grahas & B(SA)))
            result |= VV_LK_SATURN_SECOND_RAHU_8_OR_12_SATURN_MANDA;
        if (sun == 11)
            result |= VV_LK_SATURN_SECOND_SUN_ELEVENTH;
        if (manda_grahas & B(MA))
            result |= VV_LK_SATURN_SECOND_MARS_MANDA;
        if (rahu == 9)
            result |= VV_LK_SATURN_SECOND_RAHU_NINTH;
        if (mars == 9)
            result |= VV_LK_SATURN_SECOND_MARS_NINTH;
        if (mercury == 9)
            result |= VV_LK_SATURN_SECOND_MERCURY_NINTH;
        if (jupiter == 8)
            result |= VV_LK_SATURN_SECOND_JUPITER_EIGHTH;
        if (sun == 8 && mercury == 8 && jupiter == 8)
            result |= VV_LK_SATURN_SECOND_SUN_MERCURY_JUPITER_EIGHTH;
        if (sun == 8)
            result |= VV_LK_SATURN_SECOND_SUN_EIGHTH;
        break;
    case 3: /* pp. 606–608 */
        if (ketu == 3 || ketu == 10)
            result |= VV_LK_SATURN_THIRD_KETU_3_OR_10;
        if (manda_grahas & B(MA))
            result |= VV_LK_SATURN_THIRD_MARS_MANDA;
        if (sun == 1 || sun == 3 || sun == 5)
            result |= VV_LK_SATURN_THIRD_SUN_1_3_5;
        if (moon == 10)
            result |= VV_LK_SATURN_THIRD_MOON_TENTH;
        if (occupied[3] & enemies)
            result |= VV_LK_SATURN_THIRD_ENEMY_COMPANION;
        break;
    case 4: /* pp. 609–611 */
        if (moon == 2 || moon == 3)
            result |= VV_LK_SATURN_FOURTH_MOON_2_OR_3;
        if (jupiter == 3)
            result |= VV_LK_SATURN_FOURTH_JUPITER_THIRD;
        if (moon == 4 || moon == 10)
            result |= VV_LK_SATURN_FOURTH_MOON_4_OR_10;
        break;
    case 5: /* pp. 612–615 */
        if (uttam_grahas & B(KE))
            result |= VV_LK_SATURN_FIFTH_KETU_UTTAM;
        if (uttam_grahas & B(RA))
            result |= VV_LK_SATURN_FIFTH_RAHU_UTTAM;
        if (venus == 7 || venus == 12)
            result |= VV_LK_SATURN_FIFTH_VENUS_7_OR_12;
        if (sun == 5 || sun == 9 || sun == 10 || moon == 5 || moon == 9 || moon == 10)
            result |= VV_LK_SATURN_FIFTH_SUN_OR_MOON_5_9_10;
        if (mars == 7 || mars == 10 || jupiter == 7 || jupiter == 10)
            result |= VV_LK_SATURN_FIFTH_MARS_OR_JUPITER_7_OR_10;
        if (!occupied[11])
            result |= VV_LK_SATURN_FIFTH_ELEVENTH_EMPTY;
        if (jupiter == 9)
            result |= VV_LK_SATURN_FIFTH_JUPITER_NINTH;
        if (ketu == 4)
            result |= VV_LK_SATURN_FIFTH_KETU_FOURTH;
        if (annual[sun-1] == 7 || annual[moon-1] == 7 || annual[mars-1] == 7)
            result |= VV_LK_SATURN_FIFTH_ANNUAL_SUN_MOON_OR_MARS_SEVENTH;
        if (annual[4] == 5)
            result |= VV_LK_SATURN_FIFTH_ANNUAL_SATURN_FIFTH;
        if (rahu == 10 || ketu == 10)
            result |= VV_LK_SATURN_FIFTH_RAHU_OR_KETU_TENTH;
        if (mars == mercury)
            result |= VV_LK_SATURN_FIFTH_MARS_MERCURY_SAME_HOUSE;
        if (!occupied[10])
            result |= VV_LK_SATURN_FIFTH_TENTH_EMPTY;
        if (annual[sun-1] == 1 || annual[4] == 1)
            result |= VV_LK_SATURN_FIFTH_ANNUAL_SUN_OR_SATURN_FIRST;
        break;
    case 6: /* pp. 616–620 */
        if (occupied[2])
            result |= VV_LK_SATURN_SIXTH_SECOND_OCCUPIED;
        if (rahu == 8)
            result |= VV_LK_SATURN_SIXTH_RAHU_EIGHTH;
        if (rahu == 3 || rahu == 6 || annual[rahu-1] == 3 || annual[rahu-1] == 6)
            result |= VV_LK_SATURN_SIXTH_RAHU_NATAL_OR_ANNUAL_3_OR_6;
        if (ketu == 10 || (uttam_grahas & B(KE)))
            result |= VV_LK_SATURN_SIXTH_KETU_TENTH_OR_UTTAM;
        if (sun == 12)
            result |= VV_LK_SATURN_SIXTH_SUN_TWELFTH;
        if (annual[5] == 6)
            result |= VV_LK_SATURN_SIXTH_ANNUAL_SATURN_SIXTH;
        if (!occupied[2])
            result |= VV_LK_SATURN_SIXTH_SECOND_EMPTY;
        break;
    case 7: /* pp. 620–624 */
        if ((occupied[3] | occupied[5] | occupied[7] | occupied[11]) & (B(ME) | B(VE) | B(RA)))
            result |= VV_LK_SATURN_SEVENTH_FRIEND_3_5_7_11;
        if (uttam_grahas & B(MA))
            result |= VV_LK_SATURN_SEVENTH_MARS_UTTAM;
        if (mercury == 11)
            result |= VV_LK_SATURN_SEVENTH_MERCURY_ELEVENTH;
        if (mars == 7 && venus == 7)
            result |= VV_LK_SATURN_SEVENTH_MARS_VENUS_COMPANIONS;
        if (annual[sun-1] == 7 || annual[moon-1] == 7 || annual[mars-1] == 7)
            result |= VV_LK_SATURN_SEVENTH_ANNUAL_SUN_MOON_OR_MARS_SEVENTH;
        if ((manda_grahas & (B(MA) | B(MO) | B(VE))) == (B(MA) | B(MO) | B(VE)))
            result |= VV_LK_SATURN_SEVENTH_MARS_MOON_VENUS_MANDA;
        if (manda_grahas & B(JU))
            result |= VV_LK_SATURN_SEVENTH_JUPITER_MANDA;
        if (mars == mercury || jupiter == venus)
            result |= VV_LK_SATURN_SEVENTH_MARS_MERCURY_OR_JUPITER_VENUS_PAIR;
        if (manda_grahas & B(MO))
            result |= VV_LK_SATURN_SEVENTH_MOON_MANDA;
        if ((occupied[3] | occupied[5] | occupied[7] | occupied[10]) & (B(ME) | enemies))
            result |= VV_LK_SATURN_SEVENTH_MERCURY_OR_ENEMY_3_5_7_10;
        if (venus == 7)
            result |= VV_LK_SATURN_SEVENTH_VENUS_COMPANION;
        if (!occupied[1])
            result |= VV_LK_SATURN_SEVENTH_FIRST_EMPTY;
        if (mercury == 1)
            result |= VV_LK_SATURN_SEVENTH_MERCURY_FIRST;
        if (annual[mercury-1] == 7)
            result |= VV_LK_SATURN_SEVENTH_ANNUAL_MERCURY_SEVENTH;
        if (sun == 4)
            result |= VV_LK_SATURN_SEVENTH_SUN_FOURTH;
        if (manda_grahas & B(MA))
            result |= VV_LK_SATURN_SEVENTH_MARS_MANDA;
        break;
    case 8: /* pp. 625–627 */
        if (occupied[8] == B(SA))
            result |= VV_LK_SATURN_EIGHTH_SATURN_ALONE;
        if (occupied[8] & enemies)
            result |= VV_LK_SATURN_EIGHTH_ENEMY_COMPANION;
        if (!occupied[12])
            result |= VV_LK_SATURN_EIGHTH_TWELFTH_EMPTY;
        if (ketu < rahu)
            result |= VV_LK_SATURN_EIGHTH_KETU_BEFORE_RAHU;
        break;
    case 9: /* pp. 628–632 */
        if (mercury == 6 || venus == 7)
            result |= VV_LK_SATURN_NINTH_MERCURY_SIXTH_OR_VENUS_SEVENTH;
        if (occupied[3] & enemies)
            result |= VV_LK_SATURN_NINTH_ENEMY_THIRD;
        if (!occupied[2])
            result |= VV_LK_SATURN_NINTH_SECOND_EMPTY;
        if (jupiter == 5)
            result |= VV_LK_SATURN_NINTH_JUPITER_FIFTH;
        if (moon == 4)
            result |= VV_LK_SATURN_NINTH_MOON_FOURTH;
        if (sun == 5)
            result |= VV_LK_SATURN_NINTH_SUN_FIFTH;
        if (jupiter == 12)
            result |= VV_LK_SATURN_NINTH_JUPITER_TWELFTH;
        if (ketu == 5)
            result |= VV_LK_SATURN_NINTH_KETU_FIFTH;
        if (mars == 4)
            result |= VV_LK_SATURN_NINTH_MARS_FOURTH;
        break;
    case 10: /* pp. 633–636 */
        if (occupied[10] == B(SA))
            result |= VV_LK_SATURN_TENTH_SATURN_ALONE;
        if (moon == 1 && jupiter == 4)
            result |= VV_LK_SATURN_TENTH_MOON_FIRST_JUPITER_FOURTH;
        if (annual[mercury-1] == 7)
            result |= VV_LK_SATURN_TENTH_ANNUAL_MERCURY_SEVENTH;
        if (!occupied[2])
            result |= VV_LK_SATURN_TENTH_SECOND_EMPTY;
        if (occupied[10] & (enemies | (manda_grahas & ~B(SA))))
            result |= VV_LK_SATURN_TENTH_ENEMY_OR_MANDA_COMPANION;
        if (manda_houses & H(4))
            result |= VV_LK_SATURN_TENTH_FOURTH_MANDA;
        break;
    case 11: /* pp. 637–640 */
        if (mercury == 3)
            result |= VV_LK_SATURN_ELEVENTH_MERCURY_THIRD;
        if (jupiter == 11)
            result |= VV_LK_SATURN_ELEVENTH_JUPITER_COMPANION;
        if ((manda_grahas & B(JU)) && !occupied[3])
            result |= VV_LK_SATURN_ELEVENTH_JUPITER_MANDA_THIRD_EMPTY;
        if (sun == 10 && mars == 10 && moon == 6)
            result |= VV_LK_SATURN_ELEVENTH_SUN_MARS_TENTH_MOON_SIXTH;
        if (sun == 1 && moon == 2)
            result |= VV_LK_SATURN_ELEVENTH_SUN_FIRST_MOON_SECOND;
        if (venus == 7)
            result |= VV_LK_SATURN_ELEVENTH_VENUS_SEVENTH;
        if (annual[10] == 1)
            result |= VV_LK_SATURN_ELEVENTH_ANNUAL_SATURN_FIRST;
        if (mercury == 3 && jupiter == 9)
            result |= VV_LK_SATURN_ELEVENTH_MERCURY_THIRD_JUPITER_NINTH;
        break;
    case 12: /* pp. 641–644 */
        if (!(occupied[2] & enemies))
            result |= VV_LK_SATURN_TWELFTH_SECOND_NO_ENEMY;
        if ((rahu == 3 || rahu == 6) && (ketu == 9 || ketu == 12) && mars >= 6)
            result |= VV_LK_SATURN_TWELFTH_RAHU_3_OR_6_KETU_9_OR_12_MARS_6_TO_12;
        if (rahu == 12)
            result |= VV_LK_SATURN_TWELFTH_RAHU_COMPANION;
        if (sun == 6)
            result |= VV_LK_SATURN_TWELFTH_SUN_SIXTH;
        if (moon == 12 && rahu == 12)
            result |= VV_LK_SATURN_TWELFTH_MOON_RAHU_COMPANIONS;
        if (manda_grahas & B(ME))
            result |= VV_LK_SATURN_TWELFTH_MERCURY_MANDA;
        break;
    }
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_rahu_house_flags(int year_of_life, int sun, int moon, int mercury,
    int venus, int mars, int jupiter, int saturn, int rahu, int ketu,
    int manda_grahas, int uttam_grahas,
    int manda_houses, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        ((manda_grahas | uttam_grahas) & ~(B(9) - 1)) ||
        (manda_houses & ~(B(12) - 1)) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;
    const int enemies = B(SU) | B(VE) | B(MA);
    const unsigned char *annual = varshphal_house[year_of_life - 1];
    int result = 0;
    switch (rahu) {
    case 1: /* pp. 651–655 */
        if (sun == 3 && mercury == 3)
            result |= VV_LK_RAHU_FIRST_SUN_MERCURY_THIRD;
        if ((uttam_grahas & (B(ME) | B(VE))) == (B(ME) | B(VE)))
            result |= VV_LK_RAHU_FIRST_MERCURY_VENUS_UTTAM;
        if (mars == 12)
            result |= VV_LK_RAHU_FIRST_MARS_TWELFTH;
        if (venus == 7)
            result |= VV_LK_RAHU_FIRST_VENUS_SEVENTH;
        if (sun == 9)
            result |= VV_LK_RAHU_FIRST_SUN_NINTH;
        if (manda_houses & H(sun))
            result |= VV_LK_RAHU_FIRST_SUN_HOUSE_MANDA;
        break;
    case 2: /* pp. 656–660 */
        if (uttam_grahas & B(SA))
            result |= VV_LK_RAHU_SECOND_SATURN_UTTAM;
        if (uttam_grahas & B(JU))
            result |= VV_LK_RAHU_SECOND_JUPITER_UTTAM;
        if (annual[saturn-1] == 1 && (uttam_grahas & B(JU)))
            result |= VV_LK_RAHU_SECOND_ANNUAL_SATURN_FIRST_JUPITER_UTTAM;
        if (manda_grahas & B(SA))
            result |= VV_LK_RAHU_SECOND_SATURN_MANDA;
        break;
    case 3: /* pp. 660–662 */
        if (occupied[3] == B(RA))
            result |= VV_LK_RAHU_THIRD_RAHU_ALONE;
        if (mars == 3)
            result |= VV_LK_RAHU_THIRD_MARS_COMPANION;
        if (occupied[3] & enemies)
            result |= VV_LK_RAHU_THIRD_ENEMY_COMPANION;
        if ((occupied[3] | occupied[12]) & ~(B(RA) | B(MA)))
            result |= VV_LK_RAHU_THIRD_OTHER_THAN_MARS_IN_3_OR_12;
        if (sun == 3 && mercury == 3)
            result |= VV_LK_RAHU_THIRD_SUN_MERCURY_COMPANIONS;
        break;
    case 4: /* pp. 663–666 */
        if (!(occupied[4] & ~(B(RA) | B(MO))))
            result |= VV_LK_RAHU_FOURTH_ALONE_OR_ONLY_MOON;
        if (moon == 1 || (uttam_grahas & B(MO)))
            result |= VV_LK_RAHU_FOURTH_MOON_UTTAM_OR_FIRST;
        if (moon == 1 && mercury == 10)
            result |= VV_LK_RAHU_FOURTH_MOON_FIRST_MERCURY_TENTH;
        if (uttam_grahas & B(VE))
            result |= VV_LK_RAHU_FOURTH_VENUS_UTTAM;
        if (sun == 2 || mars == 2)
            result |= VV_LK_RAHU_FOURTH_SUN_OR_MARS_SECOND;
        if (uttam_grahas & B(KE))
            result |= VV_LK_RAHU_FOURTH_KETU_UTTAM;
        if (moon == 4 || (occupied[10] & (B(MO) | B(SU) | B(MA) | B(JU))))
            result |= VV_LK_RAHU_FOURTH_MOON_OR_MALE_TENTH_OR_MOON_COMPANION;
        break;
    case 5: /* pp. 666–669 */
        if (moon == 5 || sun == 1 || sun == 5 || sun == 11)
            result |= VV_LK_RAHU_FIFTH_MOON_COMPANION_OR_SUN_1_5_11;
        if ((occupied[4] | occupied[6] | occupied[12]) & (B(SU) | B(MO) | B(MA)))
            result |= VV_LK_RAHU_FIFTH_SUN_MOON_OR_MARS_4_6_12;
        if (jupiter == 5)
            result |= VV_LK_RAHU_FIFTH_JUPITER_COMPANION;
        break;
    case 6: /* pp. 670–672 */
        if (occupied[6] == B(RA))
            result |= VV_LK_RAHU_SIXTH_RAHU_ALONE;
        if (mars == 11)
            result |= VV_LK_RAHU_SIXTH_MARS_ELEVENTH;
        if (mercury == 12 && sun == 2)
            result |= VV_LK_RAHU_SIXTH_MERCURY_TWELFTH_SUN_SECOND;
        break;
    case 7: /* pp. 673–676 */
        if ((mercury == 2 || mercury == 11) && (venus == 2 || venus == 11))
            result |= VV_LK_RAHU_SEVENTH_MERCURY_VENUS_2_OR_11;
        if (occupied[11] & (B(ME) | B(SA) | B(KE)))
            result |= VV_LK_RAHU_SEVENTH_MERCURY_SATURN_OR_KETU_ELEVENTH;
        if (mars == saturn)
            result |= VV_LK_RAHU_SEVENTH_MARS_SATURN_CONJUNCTION;
        if (mars == 5 || saturn == 5)
            result |= VV_LK_RAHU_SEVENTH_MARS_OR_SATURN_FIFTH;
        if (annual[6] == 7)
            result |= VV_LK_RAHU_SEVENTH_ANNUAL_RAHU_SEVENTH;
        break;
    case 8: /* pp. 677–679 */
        if (mars == 12 && (uttam_grahas & B(MA)))
            result |= VV_LK_RAHU_EIGHTH_MARS_TWELFTH_UTTAM;
        if ((uttam_grahas & B(MA)) || annual[mars-1] == 1 || annual[mars-1] == 8)
            result |= VV_LK_RAHU_EIGHTH_MARS_UTTAM_OR_ANNUAL_1_OR_8;
        if ((uttam_grahas & B(SA)) || annual[saturn-1] == 8)
            result |= VV_LK_RAHU_EIGHTH_SATURN_UTTAM_OR_ANNUAL_EIGHTH;
        if (annual[7] == 8)
            result |= VV_LK_RAHU_EIGHTH_ANNUAL_RAHU_EIGHTH;
        if ((manda_grahas & (B(MA) | B(ME))) && mars != 12)
            result |= VV_LK_RAHU_EIGHTH_MARS_OR_MERCURY_MANDA_MARS_NOT_12;
        if (saturn == 2 || saturn == 3)
            result |= VV_LK_RAHU_EIGHTH_SATURN_2_OR_3;
        if (saturn == 6)
            result |= VV_LK_RAHU_EIGHTH_SATURN_SIXTH;
        break;
    case 9: /* pp. 680–682 */
        if (jupiter == 5 || jupiter == 11)
            result |= VV_LK_RAHU_NINTH_JUPITER_5_OR_11;
        if (occupied[4] && annual[3] == 1)
            result |= VV_LK_RAHU_NINTH_FOURTH_OCCUPIED_ANNUAL_FIRST;
        if (!occupied[1])
            result |= VV_LK_RAHU_NINTH_FIRST_EMPTY;
        if (saturn == 5)
            result |= VV_LK_RAHU_NINTH_SATURN_FIFTH;
        break;
    case 10: /* pp. 683–685 */
        if (uttam_grahas & B(SA))
            result |= VV_LK_RAHU_TENTH_SATURN_UTTAM;
        if (manda_grahas & B(SA))
            result |= VV_LK_RAHU_TENTH_SATURN_MANDA;
        if (manda_grahas & B(MA))
            result |= VV_LK_RAHU_TENTH_MARS_MANDA;
        if (uttam_grahas & B(MA))
            result |= VV_LK_RAHU_TENTH_MARS_UTTAM;
        if (occupied[4] == B(MO))
            result |= VV_LK_RAHU_TENTH_MOON_ALONE_FOURTH;
        if (!occupied[2])
            result |= VV_LK_RAHU_TENTH_SECOND_EMPTY;
        break;
    case 11: /* pp. 686–689 */
        if (saturn == 3 || saturn == 5)
            result |= VV_LK_RAHU_ELEVENTH_SATURN_3_OR_5;
        if (occupied[2])
            result |= VV_LK_RAHU_ELEVENTH_SECOND_OCCUPIED;
        if (jupiter == 3 || jupiter == 11)
            result |= VV_LK_RAHU_ELEVENTH_JUPITER_3_OR_11;
        if (mars == 3)
            result |= VV_LK_RAHU_ELEVENTH_MARS_THIRD;
        if (ketu == 5)
            result |= VV_LK_RAHU_ELEVENTH_KETU_FIFTH;
        break;
    case 12: /* pp. 690–693 */
        if (mars == 12)
            result |= VV_LK_RAHU_TWELFTH_MARS_COMPANION;
        if (uttam_grahas & B(SA))
            result |= VV_LK_RAHU_TWELFTH_SATURN_UTTAM;
        if (venus == 11)
            result |= VV_LK_RAHU_TWELFTH_VENUS_ELEVENTH;
        if (manda_grahas & B(SA))
            result |= VV_LK_RAHU_TWELFTH_SATURN_MANDA;
        if (occupied[12] & (B(SU) | B(VE)))
            result |= VV_LK_RAHU_TWELFTH_SUN_OR_VENUS_COMPANION;
        break;
    }
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_ketu_house_flags(int year_of_life, int sun, int moon, int mercury,
    int venus, int mars, int jupiter, int saturn, int rahu, int ketu,
    int manda_grahas, int uttam_grahas, int kayam_grahas,
    int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        ((manda_grahas | uttam_grahas | kayam_grahas) & ~(B(9) - 1)) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;
    const unsigned char *annual = varshphal_house[year_of_life - 1];
    int result = 0;
    switch (ketu) {
    case 1: /* pp. 701–703 */
        if (mars == 12)
            result |= VV_LK_KETU_FIRST_MARS_TWELFTH;
        if (sun == 6 || sun == 7)
            result |= VV_LK_KETU_FIRST_SUN_6_OR_7;
        if (annual[0] == 1)
            result |= VV_LK_KETU_FIRST_ANNUAL_KETU_FIRST;
        if (!occupied[6] && !occupied[7])
            result |= VV_LK_KETU_FIRST_SIXTH_SEVENTH_EMPTY;
        if (!occupied[2] && !occupied[7])
            result |= VV_LK_KETU_FIRST_SECOND_SEVENTH_EMPTY;
        if (sun == 7)
            result |= VV_LK_KETU_FIRST_SUN_SEVENTH;
        break;
    case 2: /* pp. 704–706 */
        if (occupied[2] == B(KE) && !(occupied[8] & ~B(RA)))
            result |= VV_LK_KETU_SECOND_KETU_ALONE_EIGHTH_CLEAR_OF_NON_RAHU;
        if (sun == 12)
            result |= VV_LK_KETU_SECOND_SUN_TWELFTH;
        if (occupied[8] & ~B(RA))
            result |= VV_LK_KETU_SECOND_EIGHTH_NON_RAHU_OCCUPIED;
        if (occupied[1])
            result |= VV_LK_KETU_SECOND_FIRST_OCCUPIED;
        break;
    case 3: /* pp. 706–709 */
        if (mars == 12)
            result |= VV_LK_KETU_THIRD_MARS_TWELFTH;
        if (moon == 8 || mars == 8)
            result |= VV_LK_KETU_THIRD_MOON_OR_MARS_EIGHTH;
        if (moon == 3 || moon == 4 || mars == 3 || mars == 4)
            result |= VV_LK_KETU_THIRD_MOON_OR_MARS_3_OR_4;
        break;
    case 4: /* pp. 709–711 */
        if (uttam_grahas & B(JU))
            result |= VV_LK_KETU_FOURTH_JUPITER_UTTAM;
        if (!((occupied[3] | occupied[4]) & (B(MO) | B(MA))))
            result |= VV_LK_KETU_FOURTH_MOON_MARS_CLEAR_OF_3_OR_4;
        if ((occupied[3] | occupied[4]) & (B(MO) | B(MA)))
            result |= VV_LK_KETU_FOURTH_MOON_OR_MARS_3_OR_4;
        break;
    case 5: /* pp. 712–714 */
        if ((occupied[4] | occupied[6] | occupied[12]) & (B(JU) | B(SU) | B(MO)))
            result |= VV_LK_KETU_FIFTH_JUPITER_SUN_OR_MOON_4_6_12;
        if (saturn == 9)
            result |= VV_LK_KETU_FIFTH_SATURN_NINTH;
        if (venus == 4)
            result |= VV_LK_KETU_FIFTH_VENUS_FOURTH;
        if (manda_grahas & B(JU))
            result |= VV_LK_KETU_FIFTH_JUPITER_MANDA;
        if ((occupied[3] | occupied[4]) & (B(MO) | B(MA)))
            result |= VV_LK_KETU_FIFTH_MOON_OR_MARS_3_OR_4;
        if ((saturn == 5 || saturn == 9) && (moon == 3 || moon == 4) && (mars == 3 || mars == 4))
            result |= VV_LK_KETU_FIFTH_SATURN_5_OR_9_MOON_MARS_3_OR_4;
        break;
    case 6: /* pp. 715–724 */
        if (occupied[6] == B(KE))
            result |= VV_LK_KETU_SIXTH_KETU_ALONE;
        if (mercury == 6)
            result |= VV_LK_KETU_SIXTH_MERCURY_COMPANION;
        if (uttam_grahas & B(JU))
            result |= VV_LK_KETU_SIXTH_JUPITER_UTTAM;
        if ((uttam_grahas | kayam_grahas) & B(VE))
            result |= VV_LK_KETU_SIXTH_VENUS_UTTAM_OR_KAYAM;
        if (!(occupied[6] & (B(JU) | B(MA))) && !(occupied[12] & (B(JU) | B(MA) | B(ME))))
            result |= VV_LK_KETU_SIXTH_JUPITER_MARS_NOT_6_AND_JUPITER_MARS_MERCURY_NOT_12;
        if (manda_grahas & B(JU))
            result |= VV_LK_KETU_SIXTH_JUPITER_MANDA;
        if (moon == 2)
            result |= VV_LK_KETU_SIXTH_MOON_SECOND;
        if (occupied[6] & ~(B(KE) | B(ME)))
            result |= VV_LK_KETU_SIXTH_OTHER_THAN_MERCURY_COMPANION;
        if (manda_grahas & (B(JU) | B(VE)))
            result |= VV_LK_KETU_SIXTH_JUPITER_OR_VENUS_MANDA;
        if (venus == 6)
            result |= VV_LK_KETU_SIXTH_VENUS_COMPANION;
        break;
    case 7: /* pp. 724–726 */
        if (annual[6] == 1)
            result |= VV_LK_KETU_SEVENTH_ANNUAL_KETU_FIRST;
        if (manda_grahas & B(ME))
            result |= VV_LK_KETU_SEVENTH_MERCURY_MANDA;
        if (mercury == 7)
            result |= VV_LK_KETU_SEVENTH_MERCURY_COMPANION;
        break;
    case 8: /* pp. 727–731 */
        if (uttam_grahas & B(ME))
            result |= VV_LK_KETU_EIGHTH_MERCURY_UTTAM;
        if (uttam_grahas & B(VE))
            result |= VV_LK_KETU_EIGHTH_VENUS_UTTAM;
        if (jupiter == 1 || jupiter == 2 || moon == 2)
            result |= VV_LK_KETU_EIGHTH_JUPITER_1_OR_2_OR_MOON_2;
        if (!(occupied[2] & ~B(RA)))
            result |= VV_LK_KETU_EIGHTH_SECOND_CLEAR_OF_NON_RAHU;
        if (occupied[8] & ~B(KE))
            result |= VV_LK_KETU_EIGHTH_OTHER_COMPANION;
        if (manda_grahas & B(JU))
            result |= VV_LK_KETU_EIGHTH_JUPITER_MANDA;
        if ((occupied[6] | occupied[12]) & (B(JU) | B(MA)))
            result |= VV_LK_KETU_EIGHTH_JUPITER_OR_MARS_6_OR_12;
        if (mars == 4)
            result |= VV_LK_KETU_EIGHTH_MARS_FOURTH;
        if (saturn == 7 || mars == 7)
            result |= VV_LK_KETU_EIGHTH_SATURN_OR_MARS_SEVENTH;
        if (mars == 12 && saturn == 1)
            result |= VV_LK_KETU_EIGHTH_MARS_TWELFTH_SATURN_FIRST;
        break;
    case 9: /* pp. 732–738 */
        if (occupied[7])
            result |= VV_LK_KETU_NINTH_SEVENTH_OCCUPIED;
        if (uttam_grahas & B(MO))
            result |= VV_LK_KETU_NINTH_MOON_UTTAM;
        if (uttam_grahas & (B(JU) | B(RA)))
            result |= VV_LK_KETU_NINTH_JUPITER_OR_RAHU_UTTAM;
        break;
    case 10: /* pp. 738–740 */
        if (uttam_grahas & B(SA))
            result |= VV_LK_KETU_TENTH_SATURN_UTTAM;
        if (manda_grahas & B(SA))
            result |= VV_LK_KETU_TENTH_SATURN_MANDA;
        if (mars == 10)
            result |= VV_LK_KETU_TENTH_MARS_COMPANION;
        if (occupied[6] == B(SA))
            result |= VV_LK_KETU_TENTH_SATURN_ALONE_SIXTH;
        if (saturn == 4)
            result |= VV_LK_KETU_TENTH_SATURN_FOURTH;
        break;
    case 11: /* pp. 741–743 */
        if (mercury == 3)
            result |= VV_LK_KETU_ELEVENTH_MERCURY_THIRD;
        if (saturn == 3)
            result |= VV_LK_KETU_ELEVENTH_SATURN_THIRD;
        if (annual[10] == 1)
            result |= VV_LK_KETU_ELEVENTH_ANNUAL_KETU_FIRST;
        if (manda_grahas & B(SA))
            result |= VV_LK_KETU_ELEVENTH_SATURN_MANDA;
        if (rahu == 5)
            result |= VV_LK_KETU_ELEVENTH_RAHU_FIFTH;
        break;
    case 12: /* pp. 744–748 */
        if (kayam_grahas & B(KE))
            result |= VV_LK_KETU_TWELFTH_KETU_KAYAM;
        if (!(occupied[6] & ~B(RA)))
            result |= VV_LK_KETU_TWELFTH_SIXTH_CLEAR_OF_NON_RAHU;
        if (rahu == 6 && mars == 6)
            result |= VV_LK_KETU_TWELFTH_RAHU_MARS_SIXTH;
        if (rahu == 6 && moon == 6)
            result |= VV_LK_KETU_TWELFTH_RAHU_MOON_SIXTH;
        if (rahu == 6 && sun == 6)
            result |= VV_LK_KETU_TWELFTH_RAHU_SUN_SIXTH;
        if (rahu == 6 && venus == 6)
            result |= VV_LK_KETU_TWELFTH_RAHU_VENUS_SIXTH;
        if (rahu == 6 && mercury == 6)
            result |= VV_LK_KETU_TWELFTH_RAHU_MERCURY_SIXTH;
        if (moon == 2)
            result |= VV_LK_KETU_TWELFTH_MOON_SECOND;
        if (mars == 2 || venus == 2)
            result |= VV_LK_KETU_TWELFTH_MARS_OR_VENUS_SECOND;
        break;
    }
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_mars_house_flags(int sun, int moon, int mercury, int venus, int mars, int jupiter, int saturn, int rahu, int ketu, int manda_grahas, int kayam_grahas, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || ((manda_grahas | kayam_grahas) & ~(B(9) - 1)) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;
    int result = 0;
    switch (mars) {
    case 1:
        if (mercury == 3 && !occupied[2]) /* p. 491 */
            result |= VV_LK_MARS_FIRST_MERCURY_3_SECOND_EMPTY;
        if (mercury == 3 && !occupied[7] && !occupied[9] && !occupied[11]) /* p. 491 */
            result |= VV_LK_MARS_FIRST_MERCURY_3_7_9_11_EMPTY;
        if ((sun == 2 && moon == 12) || (sun == 12 && moon == 2)) /* p. 492 */
            result |= VV_LK_MARS_FIRST_SUN_MOON_2_12;
        if (mercury == 7 && (sun == 7 || moon == 7 || jupiter == 7)) /* p. 492 */
            result |= VV_LK_MARS_FIRST_MERCURY_7_SUN_MOON_JUPITER_COMPANION;
        break;
    case 2:
        if (kayam_grahas & B(MA)) /* p. 493 */
            result |= VV_LK_MARS_SECOND_MARS_KAYAM;
        if (mercury == 2) /* p. 494, placement component */
            result |= VV_LK_MARS_SECOND_MERCURY_COMPANION;
        if (ketu == 2) /* p. 494, placement component */
            result |= VV_LK_MARS_SECOND_KETU_COMPANION;
        if ((occupied[8] | occupied[9] | occupied[10] | occupied[12]) &
            (B(SU) | B(JU) | B(SA) | B(ME))) /* pp. 493–494, placement only */
            result |= VV_LK_MARS_SECOND_SUN_JUPITER_SATURN_OR_MERCURY_8_9_10_12;
        break;
    case 3:
        if (jupiter == 9) /* p. 496 */
            result |= VV_LK_MARS_THIRD_JUPITER_NINTH;
        if (saturn == 9) /* p. 496 */
            result |= VV_LK_MARS_THIRD_SATURN_NINTH;
        if (mercury == 3 && jupiter == 11) /* p. 495 */
            result |= VV_LK_MARS_THIRD_MERCURY_3_JUPITER_11;
        if (jupiter == 11) /* p. 497 */
            result |= VV_LK_MARS_THIRD_JUPITER_ELEVENTH;
        if (mercury == 3 || mercury == 9 || mercury == 11 || saturn == 3 || saturn == 9 || saturn == 11) /* p. 497 */
            result |= VV_LK_MARS_THIRD_MERCURY_OR_SATURN_3_9_11;
        if (saturn == 11) /* p. 497 */
            result |= VV_LK_MARS_THIRD_SATURN_ELEVENTH;
        if (jupiter == 9 && sun == 7 && moon == 11) /* p. 496 */
            result |= VV_LK_MARS_THIRD_JUPITER_9_SUN_7_MOON_11;
        if (mercury == 7 && saturn == 3) /* p. 497 */
            result |= VV_LK_MARS_THIRD_MERCURY_7_SATURN_3;
        if ((occupied[7] | occupied[9] | occupied[11]) & (B(SU) | B(MO) | B(JU))) /* p. 497 */
            result |= VV_LK_MARS_THIRD_SUN_MOON_OR_JUPITER_7_9_11;
        break;
    case 4:
        if (sun == 6) /* p. 499 */
            result |= VV_LK_MARS_FOURTH_SUN_SIXTH;
        if ((sun == 7 || sun == 10 || sun == 12) && occupied[sun] == B(SU)) /* p. 500 */
            result |= VV_LK_MARS_FOURTH_SUN_ALONE_7_10_12;
        if ((sun == 5 || sun == 9) && ketu == sun) /* p. 500 */
            result |= VV_LK_MARS_FOURTH_SUN_KETU_5_9;
        if ((sun == 6 || sun == 12) && rahu == sun) /* p. 500 */
            result |= VV_LK_MARS_FOURTH_SUN_RAHU_6_12;
        if (sun == 7 && venus == 7) /* p. 500 */
            result |= VV_LK_MARS_FOURTH_SUN_VENUS_SEVENTH;
        if (sun == 10 && saturn == 10) /* p. 500 */
            result |= VV_LK_MARS_FOURTH_SUN_SATURN_TENTH;
        if (sun == 12 && mercury == 12) /* p. 500 */
            result |= VV_LK_MARS_FOURTH_SUN_MERCURY_TWELFTH;
        if (!((occupied[3] | occupied[4] | occupied[8]) & (B(SU) | B(MO) | B(JU)))) /* p. 502 */
            result |= VV_LK_MARS_FOURTH_NO_SUN_MOON_JUPITER_3_4_8;
        if ((occupied[3] | occupied[4] | occupied[8] | occupied[9]) &
            (B(SU) | B(MO) | B(JU))) /* pp. 499–500, placement only */
            result |= VV_LK_MARS_FOURTH_SUN_MOON_OR_JUPITER_3_4_8_9;
        break;
    case 5:
        if (!occupied[10]) /* p. 506 */
            result |= VV_LK_MARS_FIFTH_TENTH_EMPTY;
        if (occupied[9] && !occupied[10] && !(manda_grahas & B(MA))) /* p. 508 */
            result |= VV_LK_MARS_FIFTH_NINTH_OCCUPIED_TENTH_EMPTY_MARS_NOT_MANDA;
        if ((mercury == 9 && ketu == 10) || (mercury == 10 && ketu == 9)) /* p. 508 */
            result |= VV_LK_MARS_FIFTH_MERCURY_KETU_9_10;
        break;
    case 6:
        if (mercury == 12) /* p. 512 */
            result |= VV_LK_MARS_SIXTH_MERCURY_TWELFTH;
        if (manda_grahas & (B(JU) | B(SU) | B(ME))) /* p. 511 */
            result |= VV_LK_MARS_SIXTH_JUPITER_SUN_OR_MERCURY_MANDA;
        if (manda_grahas & B(KE)) /* p. 511 */
            result |= VV_LK_MARS_SIXTH_KETU_MANDA;
        if (mercury == 8) /* p. 512 */
            result |= VV_LK_MARS_SIXTH_MERCURY_EIGHTH;
        if (mercury == 4) /* p. 512 */
            result |= VV_LK_MARS_SIXTH_MERCURY_FOURTH;
        if (ketu == 8 && saturn == 5) /* p. 511, example placement */
            result |= VV_LK_MARS_SIXTH_KETU_8_SATURN_5;
        if ((kayam_grahas & B(MA)) && !(sleeping_grahas(houses, occupied) & B(MA))) /* p. 510 */
            result |= VV_LK_MARS_SIXTH_AWAKE_AND_KAYAM;
        if (saturn == 7 && mercury == 7 && ketu == 7) /* p. 510, joint placement */
            result |= VV_LK_MARS_SIXTH_SATURN_MERCURY_KETU_SEVENTH;
        break;
    case 7:
        if (manda_grahas & B(ME)) /* p. 513 */
            result |= VV_LK_MARS_SEVENTH_MERCURY_MANDA;
        if (mercury == 1 || mercury == 7 || mercury == 8) /* p. 515 */
            result |= VV_LK_MARS_SEVENTH_MERCURY_1_7_8;
        if (jupiter == 1 || venus == 1) /* p. 514 */
            result |= VV_LK_MARS_SEVENTH_JUPITER_OR_VENUS_FIRST;
        if (mercury == 6 && saturn == 7) /* p. 516 */
            result |= VV_LK_MARS_SEVENTH_MERCURY_6_SATURN_7;
        break;
    case 8:
        if (!occupied[2]) /* p. 517 */
            result |= VV_LK_MARS_EIGHTH_SECOND_EMPTY;
        if (mercury == 2 && ketu == 2) /* p. 518 */
            result |= VV_LK_MARS_EIGHTH_MERCURY_KETU_SECOND;
        if (moon == 2 || jupiter == 2) /* p. 517 */
            result |= VV_LK_MARS_EIGHTH_MOON_OR_JUPITER_SECOND;
        if (moon == 1 || moon == 3 || moon == 4 || moon == 8) /* p. 517 */
            result |= VV_LK_MARS_EIGHTH_MOON_1_3_4_8;
        if (manda_grahas & B(ME)) /* p. 517 */
            result |= VV_LK_MARS_EIGHTH_MERCURY_MANDA;
        if (occupied[8] == B(MA) && occupied[2]) /* p. 518 */
            result |= VV_LK_MARS_EIGHTH_LONE_MARS_SECOND_OCCUPIED;
        if (mercury == 6) /* p. 519 */
            result |= VV_LK_MARS_EIGHTH_MERCURY_SIXTH;
        if (!((occupied[1] | occupied[3] | occupied[4] | occupied[8]) & (B(SU) | B(MO) | B(JU)))) /* p. 519 */
            result |= VV_LK_MARS_EIGHTH_NO_SUN_MOON_JUPITER_1_3_4_8;
        if (mercury != 6 && mercury != 8) /* p. 519 */
            result |= VV_LK_MARS_EIGHTH_MERCURY_OUTSIDE_6_8;
        break;
    case 9:
        if (moon == mars || venus == mars) /* p. 520 */
            result |= VV_LK_MARS_NINTH_MOON_OR_VENUS_COMPANION;
        if (occupied[9] == B(MA)) /* p. 521 */
            result |= VV_LK_MARS_NINTH_LONE_MARS;
        if (manda_grahas & B(ME)) /* p. 522 */
            result |= VV_LK_MARS_NINTH_MERCURY_MANDA;
        if (lk_aspect[moon - 1].to[0] == 9 || lk_aspect[moon - 1].to[1] == 9 ||
            lk_aspect[venus - 1].to[0] == 9 || lk_aspect[venus - 1].to[1] == 9) /* pp. 520–521 */
            result |= VV_LK_MARS_NINTH_MOON_OR_VENUS_ASPECT;
        break;
    case 10:
        if (moon == 4) /* p. 523 */
            result |= VV_LK_MARS_TENTH_MOON_FOURTH;
        if (saturn == 3) /* p. 524 */
            result |= VV_LK_MARS_TENTH_SATURN_THIRD;
        if (!occupied[5]) /* p. 524 */
            result |= VV_LK_MARS_TENTH_FIFTH_EMPTY;
        if (saturn == 10) /* p. 524 */
            result |= VV_LK_MARS_TENTH_SATURN_COMPANION;
        if (occupied[2] & (B(VE) | B(MO) | B(SA) | B(RA) | B(KE))) /* p. 524 */
            result |= VV_LK_MARS_TENTH_VENUS_MOON_OR_PAPI_SECOND;
        if (sun == 4 || moon == 6) /* p. 524 */
            result |= VV_LK_MARS_TENTH_SUN_4_OR_MOON_6;
        if (saturn == 4) /* p. 524 */
            result |= VV_LK_MARS_TENTH_SATURN_FOURTH;
        if (occupied[5]) /* p. 524 */
            result |= VV_LK_MARS_TENTH_FIFTH_OCCUPIED;
        if (sun == 6) /* p. 524 */
            result |= VV_LK_MARS_TENTH_SUN_SIXTH;
        if (occupied[10] == B(MA)) /* p. 524, placement component */
            result |= VV_LK_MARS_TENTH_LONE_MARS;
        if (occupied[10] == B(MA) && !occupied[4]) /* p. 524, p. 102 ordinary drishti */
            result |= VV_LK_MARS_TENTH_LONE_NO_ORDINARY_ASPECT;
        if (((occupied[3] | occupied[6]) & (B(SU) | B(MO) | B(JU))) ==
            (B(SU) | B(MO) | B(JU))) /* p. 524, placement only */
            result |= VV_LK_MARS_TENTH_SUN_MOON_JUPITER_3_6;
        break;
    case 11:
        if (jupiter == 12) /* p. 526 */
            result |= VV_LK_MARS_ELEVENTH_JUPITER_TWELFTH;
        if (jupiter <= 10) /* p. 526 */
            result |= VV_LK_MARS_ELEVENTH_JUPITER_1_TO_10;
        if (jupiter == 11) /* p. 526 */
            result |= VV_LK_MARS_ELEVENTH_JUPITER_ELEVENTH;
        if (!occupied[3]) /* p. 527 */
            result |= VV_LK_MARS_ELEVENTH_THIRD_EMPTY;
        break;
    case 12:
        if (jupiter == 2) /* p. 529 */
            result |= VV_LK_MARS_TWELFTH_JUPITER_SECOND;
        if (ketu == 3) /* p. 529 */
            result |= VV_LK_MARS_TWELFTH_KETU_THIRD;
        if (jupiter == 12) /* p. 529 */
            result |= VV_LK_MARS_TWELFTH_JUPITER_COMPANION;
        if (mercury == 3 || mercury == 8 || mercury == 9 || mercury == 12) /* p. 529 */
            result |= VV_LK_MARS_TWELFTH_MERCURY_3_8_9_12;
        if (sun == 3 || sun == 11) /* p. 529 */
            result |= VV_LK_MARS_TWELFTH_SUN_3_11;
        if (mercury == 4 || mercury == 8) /* p. 528 */
            result |= VV_LK_MARS_TWELFTH_MERCURY_4_8;
        if (((B(1) | B(3) | B(8) | B(11)) & B(jupiter)) &&
            ((B(1) | B(3) | B(8) | B(11)) & B(venus)) &&
            ((B(1) | B(3) | B(8) | B(11)) & B(ketu))) /* p. 529 */
            result |= VV_LK_MARS_TWELFTH_JUPITER_VENUS_KETU_1_3_8_11;
        if (ketu == 1) /* p. 528 */
            result |= VV_LK_MARS_TWELFTH_KETU_FIRST;
        break;
    }
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_mars_assessed_house_flags(int mars_house, int uttam_grahas,
                                                    int manda_houses, int *flags) {
    if (!flags || mars_house < 1 || mars_house > 12 ||
        (uttam_grahas & ~(B(9) - 1)) || (manda_houses & ~(B(12) - 1)))
        return VV_INVALID;
    int result = 0;
    if (mars_house == 6) {
        const int friends = B(JU) | B(SU) | B(ME);
        if (uttam_grahas & B(VE)) /* p. 510 */
            result |= VV_LK_MARS_ASSESSED_SIXTH_VENUS_UTTAM;
        if (uttam_grahas & friends) /* p. 511, general passage */
            result |= VV_LK_MARS_ASSESSED_SIXTH_JUPITER_SUN_OR_MERCURY_UTTAM;
        if ((uttam_grahas & friends) == friends) /* p. 511, example qualification */
            result |= VV_LK_MARS_ASSESSED_SIXTH_JUPITER_SUN_MERCURY_UTTAM;
    } else if (mars_house == 11) {
        if ((uttam_grahas & (B(ME) | B(SA))) == (B(ME) | B(SA))) /* p. 526 */
            result |= VV_LK_MARS_ASSESSED_ELEVENTH_MERCURY_SATURN_UTTAM;
        if (manda_houses & H(3)) /* p. 527 */
            result |= VV_LK_MARS_ASSESSED_ELEVENTH_THIRD_MANDA;
    }
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_mars5_drishti_reference(int from_house, double out[2]) {
    /* p. 506: unchanged, redirected target, or explicitly benefic. */
    static const int target[12] = {12, 0, -1, 3, 4, 7, 10, 9, -1, 11, 0, 0};
    if (!out || from_house < 1 || from_house > 12)
        return VV_INVALID;
    const int to = target[from_house - 1];
    out[0] = to < 0 ? VV_LK_MARS5_DRISHTI_BENEFIC :
             to > 0 ? VV_LK_MARS5_DRISHTI_REDIRECT : VV_LK_MARS5_DRISHTI_UNCHANGED;
    out[1] = to > 0 ? to : 0;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_mars_flags(int sun, int moon, int mercury, int venus, int mars,
                                      int jupiter, int saturn, int rahu, int ketu, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    int result = 0;
    if (houses[SU] == houses[ME])
        result |= VV_LK_MARS_NEK_PAIR;
    if (houses[SU] == houses[SA])
        result |= VV_LK_MARS_BAD_PAIR;

    static const int named_pairs[] = {
        B(SA) | B(RA), B(SA) | B(KE), B(ME) | B(KE), B(SU) | B(VE),
    };
    const int mars_occupants = occupied[houses[MA]];
    for (size_t p = 0; p < sizeof named_pairs / sizeof named_pairs[0]; ++p) {
        if ((mars_occupants & named_pairs[p]) == named_pairs[p])
            result |= VV_LK_MARS_NAMED_COMPANIONS;
    }
    if (houses[MA] == 10 && !(mars_occupants & ~(B(MA) | B(SA))))
        result |= VV_LK_MARS_TENTH;
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_mars_context_flags(int sun, int moon, int mercury, int venus,
                                              int mars, int jupiter, int saturn, int rahu,
                                              int ketu, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    const int special_houses = H(3) | H(4) | H(8);
    int result = 0;
    if ((special_houses & H(moon)) && !(occupied[moon] & ~(B(MO) | B(MA))))
        result |= VV_LK_MARS_CONTEXT_MOON_348;
    if ((special_houses & H(venus)) && !(occupied[venus] & ~(B(VE) | B(MA))))
        result |= VV_LK_MARS_CONTEXT_VENUS_348;
    if (occupied[mars] == B(MA) && (H(mars) | H(mercury) | H(ketu)) == special_houses)
        result |= VV_LK_MARS_CONTEXT_LONE_MARS_MERCURY_KETU_348;

    if (lk_aspect[mars - 1].to[0] == saturn || lk_aspect[mars - 1].to[1] == saturn)
        result |= VV_LK_MARS_CONTEXT_MARS_TO_SATURN;
    double targets[4] = {0};
    vv_lal_kitab_graha_drishti(VV_SATURN, saturn, targets);
    if (targets[0] == mars || targets[1] == mars || targets[3] == mars)
        result |= VV_LK_MARS_CONTEXT_SATURN_TO_MARS;

    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_sun_saturn_state(int year_of_life, int sun_house, int saturn_house,
                                            int manda_grahas, int *flags) {
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        sun_house < 1 || sun_house > 12 || saturn_house < 1 || saturn_house > 12 ||
        (manda_grahas & ~(B(9) - 1)))
        return VV_INVALID;

    int result = 0;
    if (sun_house == saturn_house && (manda_grahas & (B(SU) | B(SA)))) {
        result = VV_LK_SUN_SATURN_MARS_BAD | VV_LK_SUN_SATURN_RAHU_MANDA;
        if (year_of_life <= 22)
            result |= VV_LK_SUN_SATURN_SUN_NEECH;
        if (year_of_life <= 36)
            result |= VV_LK_SUN_SATURN_SATURN_NEECH;
    }
    *flags = result;
    return VV_OK;
}

static const int lk_savings_pairs[][2] = {
    {JU, SU}, {SU, ME}, {JU, SA}, {ME, SA},
};

VV_EXPORT int vv_lal_kitab_wealth_savings_pairs(int sun, int moon, int mercury, int venus,
                                                int mars, int jupiter, int saturn, int rahu,
                                                int ketu, int nek_houses, int companion_pairs,
                                                double out[4]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!out || (nek_houses & ~(B(12) - 1)) || (companion_pairs & ~(B(4) - 1)) ||
        read_houses(in, houses, occupied) != VV_OK)
        return VV_INVALID;

    const int kayam = kayam_mask(houses, occupied);
    int shared_nek = 0, separate_kayam = 0, separate_with_friends = 0;
    for (int p = 0; p < 4; ++p) {
        const int first = lk_savings_pairs[p][0], second = lk_savings_pairs[p][1];
        const int a = houses[first], b = houses[second];
        const int pair = B(first) | B(second);
        if (a == b) {
            if (nek_houses & H(a))
                shared_nek |= B(p);
            continue;
        }
        if ((kayam & pair) == pair)
            separate_kayam |= B(p);
        if ((occupied[a] & lk_friends[first]) && (occupied[b] & lk_friends[second]))
            separate_with_friends |= B(p);
    }
    out[0] = shared_nek;
    out[1] = companion_pairs;
    out[2] = separate_kayam;
    out[3] = separate_with_friends;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_wealth_average(int favourable, int adverse, double out[5]) {
    if (!out || favourable < 0 || adverse < 0 || (favourable & adverse) ||
        (favourable | adverse) != B(9) - 1) return VV_INVALID;
    int good = 0;
    for (int g = 0; g < 9; ++g) good += (favourable >> g) & 1;
    const int bad = 9 - good;
    out[0] = good;
    out[1] = bad;
    out[2] = good - bad;
    out[3] = ((9 + good) + (9 - bad)) / 2.0;
    out[4] = out[3] / 12;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_marriage_placements(int year_of_life, int sun, int moon,
                                            int mercury, int venus, int mars, int jupiter,
                                            int saturn, int rahu, int ketu, int *flags) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int h[9], occ[13];
    if (!flags || year_of_life < 1 || year_of_life > 120 || read_houses(in, h, occ))
        return VV_INVALID;
    int result = 0;
    if (year_of_life == 21) {
        if (rahu == 1 || rahu == 7) result |= VV_LK_PLACEMENT_RAHU_1_7_YEAR_21;
        if (rahu == venus) result |= VV_LK_PLACEMENT_RAHU_VENUS_YEAR_21;
    }
    if (sun == venus && year_of_life >= 22 && year_of_life <= 25) {
        result |= VV_LK_PLACEMENT_SUN_VENUS_YEARS_22_25;
        if (year_of_life == 22 || year_of_life == 25)
            result |= VV_LK_PLACEMENT_SUN_VENUS_YEAR_22_OR_25;
    }
    if (sun == mercury && mercury == rahu) result |= VV_LK_PLACEMENT_SUN_MERCURY_RAHU;
    if (mercury == 8) result |= VV_LK_PLACEMENT_MERCURY_8;
    const int group = B(SU) | B(MA) | B(SA);
    if (occ[1 + (venus + 2) % 12] & group) result |= VV_LK_PLACEMENT_FOURTH_FROM_VENUS;
    if (occ[1 + (venus + 6) % 12] & group) result |= VV_LK_PLACEMENT_EIGHTH_FROM_VENUS;
    if ((venus == 2 || venus == 4 || venus == 7) && occ[venus] == B(VE))
        result |= VV_LK_PLACEMENT_VENUS_ALONE_2_4_7;
    if ((mercury == 1 || mercury == 5 || mercury == 9 || mercury == 12) && occ[mercury] == B(ME))
        result |= VV_LK_PLACEMENT_MERCURY_ALONE_1_5_9_12;
    if (sun == 1 && !occ[7])
        result |= VV_LK_PLACEMENT_SUN_1_EMPTY_7;
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_wealth_references(int sun, int moon, int mercury, int venus,
                                             int mars, int jupiter, int saturn, int rahu,
                                             int ketu, double out[7]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupants[13];
    if (!out || read_houses(in, houses, occupants) != VV_OK)
        return VV_INVALID;

    static const int reference_houses[] = {11, 12, 9, 2, 5};
    static const int isolated_pairs[][2] = {{ME, JU}, {VE, JU}, {SA, SU}};
    const int kayam = kayam_mask(houses, occupants);
    int separate = 0, isolated = 0;
    for (int p = 0; p < 4; ++p) {
        const int first = lk_savings_pairs[p][0], second = lk_savings_pairs[p][1];
        const int pair = B(first) | B(second);
        if (houses[first] != houses[second] && (kayam & pair) == pair)
            separate |= B(p);
    }
    for (int p = 0; p < 3; ++p) {
        const int first = isolated_pairs[p][0], second = isolated_pairs[p][1];
        if (occupants[houses[first]] == (B(first) | B(second)))
            isolated |= B(p);
    }
    for (int i = 0; i < 5; ++i)
        out[i] = occupants[reference_houses[i]];
    out[5] = separate;
    out[6] = isolated;
    return VV_OK;
}

static void annual_house_chart(int year_of_life, const int natal[9], int annual[9]) {
    const unsigned char *row = varshphal_house[year_of_life - 1];
    for (int graha = 0; graha < 9; ++graha)
        annual[graha] = row[natal[graha] - 1];
}

VV_EXPORT int vv_lal_kitab_marriage_flags(int year_of_life, int sun, int moon, int mercury,
                                          int venus, int mars, int jupiter, int saturn,
                                          int rahu, int ketu, int *flags) {
    const int natal[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        read_houses(natal, houses, occupied) != VV_OK)
        return VV_INVALID;

    int annual[9];
    annual_house_chart(year_of_life, houses, annual);

    static const unsigned char venus4_ages[121] = {
        [22] = 1, [24] = 1, [29] = 1, [32] = 1,
        [39] = 1, [47] = 1, [51] = 1, [60] = 1,
    };
    int result = 0;
    if (venus == 4 && venus4_ages[year_of_life]) {
        result |= VV_LK_MARRIAGE_VENUS4_AGE;
        const int malefic_houses = H(annual[SU]) | H(annual[MO]) | H(annual[RA]);
        if (malefic_houses & (H(2) | H(7)))
            result |= VV_LK_MARRIAGE_VENUS4_OBSTRUCTION;
    }

    if ((year_of_life == 18 || year_of_life == 19) && annual[SA] == 6 &&
        (annual[VE] == 2 || annual[VE] == 12)) {
        int occupants = 0;
        for (int graha = 0; graha < 9; ++graha)
            occupants += annual[graha] == 6;
        if (occupants == 1)
            result |= VV_LK_MARRIAGE_SATURN6_CAUTION;
    }
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_marriage_annual_flags(int year_of_life, int sun, int moon, int mercury,
                                                 int venus, int mars, int jupiter, int saturn,
                                                 int rahu, int ketu, int *flags) {
    const int natal[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!flags || year_of_life < 1 || year_of_life > 120 ||
        read_houses(natal, houses, occupied) != VV_OK)
        return VV_INVALID;

    int annual[9];
    annual_house_chart(year_of_life, houses, annual);
    const int axis = H(1) | H(7);
    const int malefic_houses = H(annual[SU]) | H(annual[MO]) | H(annual[RA]);
    int result = 0;
    if (annual[VE] == venus)
        result |= VV_LK_MARRIAGE_ANNUAL_VENUS_RETURN;
    if (annual[ME] == mercury)
        result |= VV_LK_MARRIAGE_ANNUAL_MERCURY_RETURN;
    if (venus >= 7 && (axis & H(annual[VE])) && (axis & H(annual[ME])) &&
        !(malefic_houses & (H(3) | H(11))))
        result |= VV_LK_MARRIAGE_ANNUAL_FIRST_SEVENTH;
    if ((H(9) | H(10) | H(12)) & H(annual[ME])) {
        result |= VV_LK_MARRIAGE_ANNUAL_MERCURY_CAUTION;
        if (axis & (H(annual[RA]) | H(annual[KE])))
            result |= VV_LK_MARRIAGE_ANNUAL_NODE_CAUTION;
    }
    if (annual[MO] == 1 && (year_of_life == 24 || year_of_life == 27))
        result |= VV_LK_MARRIAGE_ANNUAL_MOON_FIRST_CAUTION;
    if (annual[RA] == 7 && year_of_life == 21)
        result |= VV_LK_MARRIAGE_ANNUAL_RAHU_SEVENTH_CAUTION;
    if (annual[SU] == 6 && annual[SA] == 12)
        result |= VV_LK_MARRIAGE_ANNUAL_SUN_6_SATURN_12;
    *flags = result;
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_marriage_table_flags(int moon_house, int mercury_house, int venus_house,
                                                int mars_house, int jupiter_house, int saturn_house,
                                                int *flags) {
    const int houses[] = {moon_house, mercury_house, venus_house, mars_house, jupiter_house, saturn_house};
    if (!flags)
        return VV_INVALID;
    for (size_t i = 0; i < sizeof houses / sizeof houses[0]; ++i) {
        if (houses[i] < 1 || houses[i] > 12)
            return VV_INVALID;
    }

    static const struct {
        int saturn_options, mercury_exclusion;
    } saturn_table[13] = {
        [1] = {H(5) | H(9), 7}, [2] = {H(6) | H(10), 8},
        [10] = {H(2) | H(6), 4}, [11] = {H(3) | H(7), 5},
        [12] = {H(4) | H(8), 6},
    };
    const int shared_saturn = H(1) | H(2) | H(7) | H(10) | H(12);
    static const int support_graha[13] = {
        [3] = B(MA), [4] = B(MO), [5] = B(JU),
        [6] = B(MA), [8] = B(MA), [9] = B(MA),
    };
    const int support_houses = H(2) | H(10) | H(11) | H(12);
    int support = 0;
    if ((support_houses & H(moon_house)) || (lk_pakka[moon_house - 1] & B(MO)))
        support |= B(MO);
    if ((support_houses & H(mars_house)) || (lk_pakka[mars_house - 1] & B(MA)))
        support |= B(MA);
    if ((support_houses & H(jupiter_house)) || (lk_pakka[jupiter_house - 1] & B(JU)))
        support |= B(JU);

    const int reading_houses[] = {venus_house, mercury_house};
    int result = 0;
    for (int i = 0; i < 2; ++i) {
        const int house = reading_houses[i];
        if (saturn_table[house].mercury_exclusion &&
            mercury_house != saturn_table[house].mercury_exclusion &&
            ((shared_saturn | saturn_table[house].saturn_options) & H(saturn_house)))
            result |= i == 0 ? VV_LK_MARRIAGE_TABLE_VENUS_SATURN : VV_LK_MARRIAGE_TABLE_MERCURY_SATURN;
        if (support_graha[house] & support) {
            result |= i == 0 ? VV_LK_MARRIAGE_TABLE_VENUS_SUPPORT : VV_LK_MARRIAGE_TABLE_MERCURY_SUPPORT;
            if (house == 4)
                result |= VV_LK_MARRIAGE_TABLE_MOON_CAUTION;
        }
    }
    *flags = result;
    return VV_OK;
}

/* Original Urdu p. 976 (Hindi transcription p. 983), with row numbers
 * preserved. Zero means an unspecified graha. */
static const struct {
    int section, row;
    unsigned char houses[7];
    unsigned int remaining_houses;
} lk_rajayoga_rows[] = {
    {0,  1, {2, 10, 1, 1, 11, 10, 0}, 0},
    {0,  2, {12, 4, 1, 1, 5, 4, 0}, 0},
    {0,  3, {0, 4, 1, 0, 5, 4, 5}, 0},
    {0,  4, {1, 0, 0, 0, 10, 4, 7}, 0},
    {0,  5, {10, 0, 0, 0, 7, 1, 4}, 0},
    {0,  6, {7, 0, 0, 0, 4, 10, 1}, 0},
    {0,  7, {4, 0, 0, 0, 1, 7, 10}, 0},
    {0,  8, {1, 2, 3, 7, 8, 5, 11}, 0},
    {0,  9, {11, 1, 11, 11, 0, 2, 0}, 0},
    {0, 10, {12, 12, 0, 0, 1, 0, 1}, 0},
    {0, 11, {12, 1, 0, 0, 1, 0, 1}, 0},
    {0, 12, {1, 7, 0, 0, 0, 9, 7}, 0},
    {0, 13, {4, 1, 0, 0, 0, 7, 10}, 0},
    {0, 14, {0, 3, 9, 0, 6, 12, 1}, 0},
    {0, 15, {6, 1, 0, 0, 11, 0, 12}, 0},
    {0, 16, {5, 12, 6, 0, 1, 4, 11}, 0},
    {1,  1, {10, 11, 11, 11, 0, 1, 0}, 0},
    {1,  2, {8, 7, 6, 10, 4, 0, 1}, 0},
    {1,  3, {12, 7, 1, 10, 5, 7, 5}, 0},
    {1,  4, {1, 1, 0, 0, 10, 9, 11}, 0},
    {1,  5, {3, 9, 0, 4, 0, 11, 1}, 0},
    /* Original Urdu p. 976: the other six grahas occupy A houses. */
    {1,  6, {0, 0, 1, 9, 0, 9, 0}, B(2) | B(3) | B(6) | B(10) | B(11)},
    {1,  7, {10, 10, 11, 11, 11, 4, 1}, 0},
    {1,  8, {10, 4, 11, 9, 1, 7, 1}, 0},
    {1,  9, {4, 10, 2, 4, 2, 1, 11}, 0},
    {1, 10, {10, 0, 1, 1, 0, 1, 7}, 0},
};

VV_EXPORT int vv_lal_kitab_rajayoga(int sun, int moon, int mercury, int venus, int mars,
                                    int jupiter, int saturn, int rahu, int ketu, double out[2]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int houses[9], occupied[13];
    if (!out || read_houses(in, houses, occupied))
        return VV_INVALID;
    int rows[2] = {0, 0};
    for (size_t i = 0; i < sizeof lk_rajayoga_rows / sizeof lk_rajayoga_rows[0]; ++i) {
        int g = 0;
        for (; g < 9; ++g) {
            const int required = g < 7 ? lk_rajayoga_rows[i].houses[g] : 0;
            if (required) {
                if (houses[g] != required) break;
            } else if (lk_rajayoga_rows[i].remaining_houses &&
                       !(lk_rajayoga_rows[i].remaining_houses & B(houses[g]))) {
                break;
            }
        }
        if (g == 9)
            rows[lk_rajayoga_rows[i].section] |= B(lk_rajayoga_rows[i].row - 1);
    }
    out[0] = rows[0];
    out[1] = rows[1];
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_rajayoga_status(int sun, int moon, int mercury, int venus, int mars,
                                           int jupiter, int saturn, int rahu, int ketu, double out[4]) {
    if (!out || vv_lal_kitab_rajayoga(sun, moon, mercury, venus, mars, jupiter, saturn,
                                       rahu, ketu, out) != VV_OK)
        return VV_INVALID;
    int resolved[2] = {0, 0};
    for (size_t i = 0; i < sizeof lk_rajayoga_rows / sizeof lk_rajayoga_rows[0]; ++i)
        resolved[lk_rajayoga_rows[i].section] |= B(lk_rajayoga_rows[i].row - 1);

    out[2] = (B(16) - 1) & ~resolved[0];
    out[3] = (B(10) - 1) & ~resolved[1];
    return VV_OK;
}

/* pp. 148–149: the deceptive (dhokha) graha of each year of life. Twelve
 * slots in this order are laid from the Sun's natal house onwards. */
VV_EXPORT int vv_lal_kitab_dhokha(int sun, int moon, int mercury, int venus, int mars,
                                  int jupiter, int saturn, int rahu, int ketu,
                                  int year_of_life, double out[1]) {
    const int in[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int h[9], occ[13], start;
    if (!out || year_of_life < 1 || year_of_life > 120 || read_houses(in, h, occ))
        return VV_INVALID;
    const int slot[12] = {
        B(SU), B(MO), B(KE), B(MA), B(ME), B(SA), B(RA),
        occ[8] ? occ[8] : B(MA) | B(SA), occ[9] ? occ[9] : B(JU),
        B(JU), B(VE), occ[12] ? occ[12] : B(JU)};
    start = h[SU];
    if (start == 6) start = 9;
    else if (start == 9) start = 6;
    else if (start == 7 && !occ[1]) start = 5;
    const int column = (year_of_life - 1) % 12 + 1;
    out[0] = slot[(column - start + 12) % 12];
    return VV_OK;
}

VV_EXPORT int vv_lal_kitab_dhokha_detail(int sun, int moon, int mercury, int venus, int mars,
                                         int jupiter, int saturn, int rahu, int ketu,
                                         int year_of_life, double out[3]) {
    if (!out || vv_lal_kitab_dhokha(sun, moon, mercury, venus, mars, jupiter, saturn,
                                     rahu, ketu, year_of_life, out) != VV_OK)
        return VV_INVALID;

    const int natal[9] = {sun, moon, mercury, venus, mars, jupiter, saturn, rahu, ketu};
    int annual_return = 0;
    if (varshphal_house[year_of_life - 1][9] == 10) {
        for (int graha = 0; graha < 9; ++graha) {
            if (natal[graha] == 10)
                annual_return |= B(graha);
        }
    }
    out[1] = annual_return;
    out[2] = (int)out[0] & annual_return;
    return VV_OK;
}


/* p. 49: for a minor (nabalig) chart, the house that governs fortune in
 * each year of life 1–12. */
VV_EXPORT int vv_lal_kitab_minor_house(int year_of_life, int *house) {
    static const int table[12] = {7, 4, 9, 10, 11, 3, 2, 5, 6, 12, 1, 8};
    if (!house || year_of_life < 1 || year_of_life > 12) return VV_INVALID;
    *house = table[year_of_life - 1];
    return VV_OK;
}
