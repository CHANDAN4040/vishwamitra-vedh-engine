/* Asteroid element catalogues (VVAST packs) and positions from them. */
#include "fuzz_common.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    unsigned char *pack = malloc(size ? size : 1);
    memcpy(pack, data, size);
    if (vv_load_asteroids_memory(pack, size) == VV_OK) {
        vv_position_result out;
        const char *name = NULL;
        int number;
        for (int i = 0; i < 4; ++i) {
            vv_asteroid_position(2451545.0 + 4000 * i, i, &out);
            vv_asteroid_name(i + 1, &name);
            touch_text(name);
        }
        vv_find_asteroid("Ceres", &number);
    }
    vv_unload_asteroids();
    free(pack);
    return 0;
}
