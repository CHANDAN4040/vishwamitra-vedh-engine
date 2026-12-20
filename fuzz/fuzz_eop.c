/* IERS EOP tables (finals2000A and C04 text) and the lookups using them. */
#include "fuzz_common.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    char *text = malloc(size ? size : 1);
    memcpy(text, data, size);
    if (vv_load_eop_memory(text, size) == VV_OK) {
        double out[8], seconds;
        int flags;
        for (double jd = 2400000.5; jd < 2500000; jd += 7919.37) {
            vv_eop_full(jd, out);
            vv_delta_t(jd, &seconds);
        }
        double t[2];
        vv_time_convert(2460000.5, 0.25, VV_SCALE_UTC, VV_SCALE_UT1, t, &flags);
    }
    vv_unload_eop();
    free(text);
    return 0;
}
