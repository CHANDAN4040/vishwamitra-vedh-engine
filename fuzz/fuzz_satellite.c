/* Two-line elements and CCSDS OMM (KVN, XML, JSON, CSV) through every
 * satellite function. The first byte picks the split of TLE lines. */
#include "fuzz_common.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    char *text = malloc(size + 1);
    memcpy(text, data, size);
    text[size] = 0;
    double out[12], pass[16];
    int flags;
    vv_sat_elements(text, out);
    vv_sat_state(text, 2459000.5, VV_SAT_GCRS, out, &flags);
    vv_sat_observe(text, 2459000.5, 28.6, 77.2, 216, 1010, 10, VV_SAT_LIGHT_TIME, out, &flags);
    vv_sat_next_pass(text, 28.6, 77.2, 216, 1010, 10, 0, 2459000.5, 2459000.6, 10, pass, &flags);
    /* As two TLE lines: split at the first newline, or after 69 bytes. */
    char *newline = strchr(text, '\n');
    char *line2 = newline ? newline + 1 : text + (size > 69 ? 69 : size);
    char *line1 = malloc((size_t)(line2 - text) + 1);
    memcpy(line1, text, (size_t)(line2 - text));
    line1[line2 - text] = 0;
    if (newline) line1[newline - text] = 0;
    vv_satellite(line1, line2, 2459000.5, out);
    vv_satellite_since_epoch(line1, line2, 1440.0, out);
    vv_satellite_look(line1, line2, 2459000.5, 28.6, 77.2, 216, out);
    vv_next_satellite_pass(line1, line2, 28.6, 77.2, 216, 2459000.5, 2459000.6, 10, pass);
    free(line1);
    free(text);
    return 0;
}
