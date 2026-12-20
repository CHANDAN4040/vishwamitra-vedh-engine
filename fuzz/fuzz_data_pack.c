/* Data packs from memory: the directory, channel headers, the integrity
 * trailer and every check policy, then lookups through the loaded pack. */
#include "fuzz_common.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 1) return 0;
    const int mode = data[0] % 3;
    /* An exact-size copy: any read past the pack is reported. */
    unsigned char *pack = malloc(size - 1 ? size - 1 : 1);
    memcpy(pack, data + 1, size - 1);
    vv_set_data_check(mode);
    if (vv_load_data_memory(pack, size - 1) == VV_OK) {
        double out[6], first, last;
        vv_data_pack_info(0, out);
        vv_data_verify(0);
        if (vv_data_range(&first, &last) == VV_OK && isfinite(first) && isfinite(last)) {
            const double jd = first + (last - first) * 0.5;
            for (int body = 0; body < 12; ++body) vv_calc(jd, body, VV_FLG_SPEED, 0, out);
            vv_calc(first, 1, 0, 0, out);
            vv_calc(last, 1, 0, 0, out);
        }
        for (int body = 0; body < 12; ++body) vv_calc(2451545.0, body, 0, 0, out);
    }
    vv_unload_data();
    vv_set_data_check(VV_DATA_CHECK_NONE);
    free(pack);
    return 0;
}
