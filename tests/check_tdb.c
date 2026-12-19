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
    /* The lookup offset: within 10 microseconds of the full series over
     * 1550-2650 and continuous across its daily nodes, in any order. */
    double worst = 0;
    for (double tt = 2287184.5; tt < 2688976.5; tt += 3.7) {
        const double d = fabs(vv_tdb_lookup_offset(tt) - vv_tdb_minus_tt(tt));
        if (!(d < 1e-5)) { printf("lookup offset %.3g s at %.1f\n", d, tt); return 4; }
        if (d > worst) worst = d;
    }
    for (double day = 2460000.5; day < 2460010.5; day += 1) {
        const double before = vv_tdb_lookup_offset(day - 1e-9), after = vv_tdb_lookup_offset(day);
        const double back = vv_tdb_lookup_offset(day - 1e-9);
        if (fabs(after - before) > 1e-12 || back != before) return 5;
    }
    if (vv_tdb_lookup_offset(NAN) != 0) return 6;
    printf("TDB correction checks passed; lookup offset within %.2g s\n", worst);
    return 0;
}
