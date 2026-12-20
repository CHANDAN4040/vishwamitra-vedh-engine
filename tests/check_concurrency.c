/* Concurrency: many threads run the same mixed workload at once (positions,
 * charts, panchang, Hindu days, festivals, eclipses at a site, satellites)
 * and must reproduce the serial results bit for bit, while each thread
 * also sets its own Delta T and user ayanamsa, which must not leak into
 * the others. Built normally for CTest and with -fsanitize=thread in CI
 * (the "sanitizers" job), which reports any data race on the way. */
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vishwamitra_vedh.h"

enum { THREADS = 8, ROUNDS = 3, SIZE = 36 + 17 + 12 + 124 + 8 + 5 + 12 };

static const char *const omm =
    "{\"EPOCH\":\"2008-09-20T12:25:40.104192\",\"MEAN_MOTION\":15.72125391,"
    "\"ECCENTRICITY\":0.0006703,\"INCLINATION\":51.6416,\"RA_OF_ASC_NODE\":247.4627,"
    "\"ARG_OF_PERICENTER\":130.536,\"MEAN_ANOMALY\":325.0288,\"BSTAR\":-1.1606e-05}";

/* One unit of work for case k; every result lands in out[SIZE]. */
static int work(int k, double out[SIZE]) {
    const double jd = 2451545.0 + 917.3 * k;
    double days[372] = {0};
    int flags, status = 0;
    memset(out, 0, sizeof(double) * SIZE);
    status |= vv_positions(jd, VV_LAHIRI, k & 1, out);
    status |= vv_chart_ex(jd, 28.6139, 77.209, VV_LAHIRI, 1, out + 36);
    status |= vv_panchang(jd, VV_LAHIRI, out + 53);
    status |= vv_hindu_days(jd, 28.6139, 77.209, VV_LAHIRI, 10, days);
    memcpy(out + 65, days, sizeof(double) * 124);
    status |= vv_festival(VV_FEST_DIWALI, 2000 + k, 28.6139, 77.209, 5.5, VV_LAHIRI, out + 189);
    const int eclipse = vv_next_event_at_site(VV_SOLAR_ECLIPSE, 0, jd, jd + 1500, 28.6139, 77.209,
                                              216, 0, out + 197);
    status |= eclipse == VV_NO_EVENT ? 0 : eclipse;
    status |= vv_sat_observe(omm, 2454730.1 + 0.01 * k, 28.6139, 77.209, 216, 1010, 10,
                             VV_SAT_LIGHT_TIME, out + 202, &flags);
    return status;
}

enum { CASES = 6 };
static double serial[CASES][SIZE];

static void *thread_main(void *arg) {
    const long id = (long)arg;
    /* Per-thread settings: a Delta T and a user ayanamsa of this thread's own. */
    double seconds, ayanamsa;
    vv_set_thread_delta_t(60.0 + id);
    vv_set_thread_user_ayanamsa(2451545.0, (double)id);
    for (int round = 0; round < ROUNDS; ++round) {
        if (vv_delta_t(2451545.0, &seconds) || seconds != 60.0 + id) return (void *)1;
        if (vv_get_ayanamsa(2451545.0, VV_USER_AYANAMSA, &ayanamsa) ||
            fabs(ayanamsa - (double)id) > 1e-6)   /* precession over Delta T */
            return (void *)2;
        vv_set_thread_delta_t(NAN);
        for (int k = 0; k < CASES; ++k) {
            const int c = (k + (int)id + round) % CASES;
            double out[SIZE];
            if (work(c, out) || memcmp(out, serial[c], sizeof out) != 0) return (void *)3;
        }
        vv_set_thread_delta_t(60.0 + id);
    }
    return NULL;
}

/* The very first calls, all at once, race to load the default pack. A
 * gate opened once every thread waits at it (macOS has no barriers). */
static pthread_mutex_t gate_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gate_open = PTHREAD_COND_INITIALIZER;
static int waiting;
static double first[THREADS][6];

static void *cold_main(void *arg) {
    const long id = (long)arg;
    pthread_mutex_lock(&gate_lock);
    if (++waiting == THREADS) pthread_cond_broadcast(&gate_open);
    while (waiting < THREADS) pthread_cond_wait(&gate_open, &gate_lock);
    pthread_mutex_unlock(&gate_lock);
    return vv_calc(2451545.0, VV_MOON, VV_FLG_SPEED, 0, first[id]) ? (void *)4 : NULL;
}

static const double reload_jd = 2457419.75;
static double reload_reference[3][36];

static int load_test_eop(int alternate) {
    const double dut1 = alternate ? -0.46 : 0.48;
    char table[200];
    const int size = snprintf(table, sizeof table,
        "       57419.00 I -0.003225 0.000031  0.299494 0.000025  I%10.7f 0.0000042  1.3154\n"
        "       57420.00 I -0.003225 0.000031  0.299494 0.000025  I%10.7f 0.0000042  1.3154\n",
        dut1, dut1);
    return vv_load_eop_memory(table, (size_t)size);
}

static void *reload_reader(void *unused) {
    (void)unused;
    for (int round = 0; round < 500; ++round) {
        double result[36];
        if (vv_positions(reload_jd, VV_TROPICAL, 0, result)) return (void *)1;
        if (memcmp(result, reload_reference[0], sizeof result) &&
            memcmp(result, reload_reference[1], sizeof result) &&
            memcmp(result, reload_reference[2], sizeof result))
            return (void *)2;
    }
    return NULL;
}

static void *reload_writer(void *arg) {
    const char *pack = arg;
    for (int round = 0; round < 32; ++round) {
        if (vv_load_data(pack) || load_test_eop(round & 1)) return (void *)1;
        if (round % 3 == 0) vv_unload_eop();
    }
    return NULL;
}

static int check_reload(void) {
    const char *pack = getenv("VISHWAMITRA_VEDH_DATA");
    if (!pack || vv_positions(reload_jd, VV_TROPICAL, 0, reload_reference[0])) return 1;
    for (int i = 0; i < 2; ++i)
        if (load_test_eop(i) || vv_positions(reload_jd, VV_TROPICAL, 0, reload_reference[i + 1]))
            return 1;
    if (!memcmp(reload_reference[1], reload_reference[2], sizeof reload_reference[1]))
        return 1;
    pthread_t writer, readers[THREADS];
    if (pthread_create(&writer, NULL, reload_writer, (void *)pack)) return 1;
    int n = 0;
    while (n < THREADS && !pthread_create(&readers[n], NULL, reload_reader, NULL)) ++n;
    int failed = n != THREADS;
    for (int i = 0; i < n; ++i) {
        void *result;
        pthread_join(readers[i], &result);
        if (result) failed = 1;
    }
    void *result;
    pthread_join(writer, &result);
    vv_unload_eop();
    return failed || result != NULL;
}

int main(void) {
    pthread_t cold[THREADS];
    for (long i = 0; i < THREADS; ++i)
        if (pthread_create(&cold[i], NULL, cold_main, (void *)i)) return 1;
    for (int i = 0; i < THREADS; ++i) {
        void *result;
        pthread_join(cold[i], &result);
        if (result || memcmp(first[i], first[0], sizeof first[0]) != 0) {
            fprintf(stderr, "cold start: thread %d differs\n", i);
            return 1;
        }
    }
    for (int k = 0; k < CASES; ++k)
        if (work(k, serial[k])) {
            fprintf(stderr, "serial case %d failed\n", k);
            return 1;
        }
    pthread_t threads[THREADS];
    for (long i = 0; i < THREADS; ++i)
        if (pthread_create(&threads[i], NULL, thread_main, (void *)i)) return 1;
    int failed = 0;
    for (int i = 0; i < THREADS; ++i) {
        void *result;
        pthread_join(threads[i], &result);
        if (result) {
            fprintf(stderr, "thread %d: failure %ld\n", i, (long)result);
            failed = 1;
        }
    }
    double seconds;
    vv_delta_t(2451545.0, &seconds);
    if (fabs(seconds - 63.8) > 1) {   /* the main thread's own setting is untouched */
        fprintf(stderr, "Delta T leaked into the main thread: %g\n", seconds);
        failed = 1;
    }
    if (!failed && check_reload()) {
        fprintf(stderr, "concurrent pack or EOP replacement failed\n");
        failed = 1;
    }
    if (!failed) printf("%d threads x %d rounds reproduce the serial results, including data replacement\n", THREADS, ROUNDS);
    return failed;
}
