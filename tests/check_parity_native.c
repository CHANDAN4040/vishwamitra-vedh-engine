/* The binding parity cases (tests/binding_parity.tsv) computed through the
 * C API directly, so every platform the engine is built on (64- and 32-bit,
 * little- and big-endian, every compiler in CI) must give the values the
 * Python, JavaScript, Java and Dart bindings are held to.
 *
 *     vv_parity_native PACK.vvd tests/binding_parity.tsv */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vishwamitra_vedh.h"

#if defined(_MSC_VER)
#define strtok_r strtok_s
#endif

static const char *const omm =
    "{\"EPOCH\":\"2008-09-20T12:25:40.104192\",\"MEAN_MOTION\":15.72125391,"
    "\"ECCENTRICITY\":0.0006703,\"INCLINATION\":51.6416,\"RA_OF_ASC_NODE\":247.4627,"
    "\"ARG_OF_PERICENTER\":130.536,\"MEAN_ANOMALY\":325.0288,\"BSTAR\":-1.1606e-05}";

enum { MAX = 400 };
struct row { const char *key; int n; double v[MAX]; };

static int compute(struct row rows[7]) {
    const double jd = 2451545.0;
    double day, span[3], after[3], series[400], days[372];
    int status = vv_julday(2024, 4, 8, 0, VV_GREGORIAN_CALENDAR, &day);
    status |= vv_panchang_span(2460744.58, VV_LIMB_TITHI, VV_LAHIRI, span);
    status |= vv_panchang_span(span[2], VV_LIMB_TITHI, VV_LAHIRI, after);
    status |= vv_longitude_series(VV_MOON, VV_LAHIRI, jd, .25, 4, series);
    status |= vv_hindu_days(jd, 28.6139, 77.209, VV_LAHIRI, 2, days);
    int i = 0, flags;
    rows[i] = (struct row){"mars_state", 6, {0}};
    status |= vv_calc(jd, VV_MARS, VV_FLG_TRUEPOS | VV_FLG_ICRF | VV_FLG_XYZ | VV_FLG_SPEED,
                      VV_TROPICAL, rows[i++].v);
    rows[i] = (struct row){"tithi_boundary", 4, {span[0], span[2], after[0], after[1]}};
    ++i;
    rows[i] = (struct row){"local_eclipse", 5, {0}};
    status |= vv_next_event_at_site(VV_SOLAR_ECLIPSE, VV_MOON, day, day + 1, 32.78306, -96.80667,
                                    131, 0, rows[i++].v);
    rows[i] = (struct row){"positions_batch", 36, {0}};
    status |= vv_positions(jd, VV_LAHIRI, 1, rows[i++].v);
    rows[i] = (struct row){"longitude_series", 4, {0}};
    memcpy(rows[i++].v, series, sizeof(double) * 4);
    rows[i] = (struct row){"hindu_days", 24, {0}};
    memcpy(rows[i++].v, days, sizeof(double) * 24);
    rows[i] = (struct row){"satellite_omm", 12, {0}};
    status |= vv_sat_observe(omm, 2454730.1, 28.6139, 77.209, 216, 1010, 10, 1, rows[i++].v, &flags);
    return status;
}

static int little_endian(void) {
    const unsigned int one = 1;
    return *(const unsigned char *)&one == 1;
}

int main(int argc, char **argv) {
    if (argc != 3 || vv_load_data(argv[1]) != VV_OK) {
        fprintf(stderr, "usage: vv_parity_native PACK.vvd binding_parity.tsv\n");
        return 2;
    }
    static struct row rows[7];
    if (compute(rows)) {
        fprintf(stderr, "a parity case failed to compute\n");
        return 1;
    }
    FILE *file = fopen(argv[2], "r");
    if (!file) return 2;
    static char line[65536];
    int checked = 0, failed = 0;
    double worst = 0;
    while (fgets(line, sizeof line, file)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        char *save = NULL, *key = strtok_r(line, "\t\n", &save);
        const double tolerance = strtod(strtok_r(NULL, "\t\n", &save), NULL);
        const struct row *r = NULL;
        for (int i = 0; i < 7; ++i)
            if (strcmp(rows[i].key, key) == 0) r = &rows[i];
        if (!r) {
            fprintf(stderr, "unknown case %s\n", key);
            return 1;
        }
        int n = 0;
        for (char *t; (t = strtok_r(NULL, "\t\n", &save)); ++n) {
            const double want = strtod(t, NULL), d = fabs(r->v[n] - want);
            if (n >= r->n || !(d <= tolerance)) {
                fprintf(stderr, "%s[%d]: %.17g, expected %.17g (tolerance %g)\n", key, n, r->v[n],
                        want, tolerance);
                failed = 1;
            }
            if (d / tolerance > worst) worst = d / tolerance;
        }
        if (n != r->n) {
            fprintf(stderr, "%s: %d values, expected %d\n", key, n, r->n);
            failed = 1;
        }
        ++checked;
    }
    fclose(file);
    if (checked != 7) failed = 1;
    if (!failed)
        printf("native parity: %d cases within tolerance (worst %.2g of it), %zu-bit, %s-endian\n",
               checked, worst, sizeof(void *) * 8, little_endian() ? "little" : "big");
    return failed;
}
