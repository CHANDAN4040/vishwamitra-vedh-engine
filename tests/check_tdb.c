#include "internal.h"
#include <math.h>
#include <stdio.h>

int main(void) {
    /* Sanity checks, not independent SOFA reference validation. */
    if (!isnan(vv_tdb_minus_tt(NAN)) || !isnan(vv_tdb_minus_tt(INFINITY))) return 1;
    for (int day = 0; day < 366; ++day) {
        double dt = vv_tdb_minus_tt(VV_J2000 + day);
        if (!isfinite(dt) || fabs(dt) > 0.002) return 2;
    }
    double jan = vv_tdb_minus_tt(VV_J2000);
    double apr = vv_tdb_minus_tt(VV_J2000 + 92);
    double oct = vv_tdb_minus_tt(VV_J2000 + 275);
    if (fabs(jan) > 0.0002 || apr < 0.0014 || oct > -0.0014) return 3;
    puts("TDB correction sanity checks passed");
    return 0;
}
