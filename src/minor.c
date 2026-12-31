/* Minor bodies: asteroids and comets from element packs, and user
 * orbits, moved from their osculating elements by numerical integration
 * (DOP853) under the Sun, the planets, Pluto, the Moon and the largest
 * asteroids, with the Sun's relativistic term; or by a fixed Kepler orbit
 * (any conic) on request. */
#include "internal.h"

#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dop853.h"

#if !defined(_WIN32) && !defined(__wasi__)
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif


static const double gauss = 0.01720209895;

/* Osculating heliocentric elements in the J2000 ecliptic: perihelion
 * distance (AU), eccentricity (any conic), angles in degrees, time of
 * perihelion and osculation epoch as TT Julian days. */
typedef struct {
    double epoch, q, e, inclination, perihelion, node, tp;
} vv_orbit;

/* --- Element packs ---------------------------------------------------- */

/* "VVAST002", u32 count, u32 record size (96), u32 numbered count, u32
 * reserved; then the numbered records sorted by number, then the others
 * (unnumbered asteroids, comets). Record: u32 number (0 if none), u32
 * flags (1 comet), f32 H (or comet total magnitude), f32 G (or slope),
 * char name[24] (NUL-padded), f64 epoch, q, e, inclination, argument of
 * perihelion, node, time of perihelion. Little-endian. */
enum { HEADER = 24, RECORD = 96, MAX_PACKS = 8, PACK_SPAN = 10000000 };

static struct pack {
    const unsigned char *data;
    size_t bytes;
    uint32_t count, numbered;
    int owned;      /* 0 caller's, 1 malloc, 2 mmap */
} packs[MAX_PACKS];
static int pack_count;

static uint32_t u32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static double f64(const unsigned char *p) {
    uint64_t bits = 0;
    for (int i = 7; i >= 0; --i) bits = bits << 8 | p[i];
    double v;
    memcpy(&v, &bits, sizeof v);
    return v;
}

static float f32(const unsigned char *p) {
    const uint32_t bits = u32(p);
    float v;
    memcpy(&v, &bits, sizeof v);
    return v;
}

static VV_THREAD_LOCAL struct cache_entry {
    int body, count;
    unsigned generation;
    double tt, gm[6], state[6 * 6];
} cache[8];
static VV_THREAD_LOCAL int cache_next;
static unsigned generation = 1;     /* bumped whenever elements change */
static int earth_j2_enabled;

void vv_invalidate_orbit_cache(void) {
    ++generation;
}

VV_EXPORT int vv_set_earth_j2(int enabled) {
    if (enabled != 0 && enabled != 1) return VV_INVALID;
    if (enabled != earth_j2_enabled) {
        earth_j2_enabled = enabled;
        vv_invalidate_orbit_cache();
    }
    return VV_OK;
}

static void free_pack(const unsigned char *data, size_t size, int owned) {
#if !defined(_WIN32) && !defined(__wasi__)
    if (owned == 2) munmap((void *)data, size);
#else
    (void)size;
#endif
    if (owned == 1) free((void *)data);
}

static void release_packs(void) {
    for (int i = 0; i < pack_count; ++i) free_pack(packs[i].data, packs[i].bytes, packs[i].owned);
    pack_count = 0;
    ++generation;
}

static int attach(const unsigned char *data, size_t size, int owned) {
    if (pack_count == MAX_PACKS || size < HEADER || memcmp(data, "VVAST002", 8) != 0 ||
        u32(data + 12) != RECORD || (size - HEADER) / RECORD < u32(data + 8) ||
        u32(data + 16) > u32(data + 8) || u32(data + 8) >= PACK_SPAN)
        return VV_INVALID;
    packs[pack_count++] = (struct pack){data, size, u32(data + 8), u32(data + 16), owned};
    ++generation;
    return VV_OK;
}

static int open_pack(const char *path) {
    if (!path) return VV_INVALID;
#if !defined(_WIN32) && !defined(__wasi__)
    const int fd = open(path, O_RDONLY);
    if (fd < 0) return VV_INVALID;
    struct stat st;
    if (fstat(fd, &st) != 0 || st.st_size <= 0) { close(fd); return VV_INVALID; }
    void *map = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (map == MAP_FAILED) return VV_INVALID;
    const int status = attach(map, (size_t)st.st_size, 2);
    if (status) munmap(map, (size_t)st.st_size);
    return status;
#else
    FILE *file = fopen(path, "rb");
    if (!file) return VV_INVALID;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return VV_INVALID; }
    const long size = ftell(file);
    if (size <= 0 || fseek(file, 0, SEEK_SET) != 0) { fclose(file); return VV_INVALID; }
    unsigned char *buffer = malloc((size_t)size);
    if (!buffer || fread(buffer, 1, (size_t)size, file) != (size_t)size) {
        free(buffer);
        fclose(file);
        return VV_INVALID;
    }
    fclose(file);
    const int status = attach(buffer, (size_t)size, 1);
    if (status) free(buffer);
    return status;
#endif
}

VV_EXPORT int vv_load_asteroids(const char *path) {
    if (!path) return VV_INVALID;
    struct pack old[MAX_PACKS];
    const int old_count = pack_count;
    memcpy(old, packs, sizeof old);
    pack_count = 0;
    const int status = open_pack(path);
    if (status) {
        memcpy(packs, old, sizeof old);
        pack_count = old_count;
        return status;
    }
    for (int i = 0; i < old_count; ++i) free_pack(old[i].data, old[i].bytes, old[i].owned);
    return VV_OK;
}

VV_EXPORT int vv_load_asteroids_memory(const void *data, size_t size) {
    if (!data) return VV_INVALID;
    if (size < HEADER || memcmp(data, "VVAST002", 8) != 0) return VV_INVALID;
    release_packs();
    return attach((const unsigned char *)data, size, 0);
}

VV_EXPORT int vv_add_asteroids(const char *path) { return open_pack(path); }

VV_EXPORT int vv_add_asteroids_memory(const void *data, size_t size) {
    if (!data) return VV_INVALID;
    return attach((const unsigned char *)data, size, 0);
}

VV_EXPORT void vv_unload_asteroids(void) { release_packs(); }

VV_EXPORT int vv_asteroid_count(void) {
    long total = 0;
    for (int i = 0; i < pack_count; ++i) total += packs[i].count;
    return (int)total;
}

static const unsigned char *record_at(int pack, uint32_t index) {
    return packs[pack].data + HEADER + (size_t)index * RECORD;
}

/* The record of a body id: VV_AST_OFFSET + number, or VV_MINOR_OFFSET +
 * pack * 10,000,000 + record index (from vv_find_minor). */
static const unsigned char *record_of(int body) {
    if (body >= VV_MINOR_OFFSET) {
        const int pack = (body - VV_MINOR_OFFSET) / PACK_SPAN;
        const uint32_t index = (uint32_t)((body - VV_MINOR_OFFSET) % PACK_SPAN);
        return pack < pack_count && index < packs[pack].count ? record_at(pack, index) : NULL;
    }
    if (body <= VV_AST_OFFSET) return NULL;
    const uint32_t number = (uint32_t)(body - VV_AST_OFFSET);
    for (int k = 0; k < pack_count; ++k) {
        uint32_t lo = 0, hi = packs[k].numbered;
        while (lo < hi) {
            const uint32_t mid = lo + (hi - lo) / 2;
            const uint32_t n = u32(record_at(k, mid));
            if (n == number) return record_at(k, mid);
            if (n < number) lo = mid + 1; else hi = mid;
        }
    }
    return NULL;
}

static void orbit_of_record(const unsigned char *r, vv_orbit *o) {
    o->epoch = f64(r + 40);
    o->q = f64(r + 48);
    o->e = f64(r + 56);
    o->inclination = f64(r + 64);
    o->perihelion = f64(r + 72);
    o->node = f64(r + 80);
    o->tp = f64(r + 88);
}

VV_EXPORT int vv_minor_info(int body, double out[9]) {
    const unsigned char *r = record_of(body);
    if (!r || !out) return VV_INVALID;
    vv_orbit o;
    orbit_of_record(r, &o);
    out[0] = o.epoch;
    out[1] = o.q;
    out[2] = o.e;
    out[3] = o.inclination;
    out[4] = o.perihelion;
    out[5] = o.node;
    out[6] = o.tp;
    out[7] = f32(r + 8);
    out[8] = f32(r + 12);
    return VV_OK;
}

VV_EXPORT int vv_asteroid_info(int number, double out[9]) {
    if (!out) return VV_INVALID;
    double m[9];
    if (number < 1 || number >= VV_MINOR_OFFSET - VV_AST_OFFSET ||
        vv_minor_info(VV_AST_OFFSET + number, m) || m[2] >= 1) return VV_INVALID;
    const double a = m[1] / (1 - m[2]);
    const double n = gauss / sqrt(a * a * a) / VV_RAD;    /* degrees per day */
    out[0] = m[0];
    out[1] = a;
    for (int i = 2; i < 6; ++i) out[i] = m[i];
    out[6] = fmod(fmod(n * (m[0] - m[6]), 360) + 360, 360);
    out[7] = m[7];
    out[8] = m[8];
    return VV_OK;
}

VV_EXPORT int vv_minor_name(int body, const char **name) {
    static VV_THREAD_LOCAL char buffer[25];
    const unsigned char *r = record_of(body);
    if (!r || !name) return VV_INVALID;
    memcpy(buffer, r + 16, 24);
    buffer[24] = '\0';
    *name = buffer;
    return VV_OK;
}

VV_EXPORT int vv_asteroid_name(int number, const char **name) {
    if (number < 1 || number >= VV_MINOR_OFFSET - VV_AST_OFFSET) return VV_INVALID;
    return vv_minor_name(VV_AST_OFFSET + number, name);
}

/* Case-insensitive match: 2 for the whole name, 1 for the part before or
 * after a '/' ("1P" or "Halley" for "1P/Halley"), 0 for none. */
static int name_match(const unsigned char *field, const char *name, size_t length) {
    size_t n = 0;
    while (n < 24 && field[n]) ++n;
    const unsigned char *slash = memchr(field, '/', n);
    const size_t cut = slash ? (size_t)(slash - field) : n;
    const size_t starts[3] = {0, 0, cut + 1}, ends[3] = {n, cut, n};
    for (int k = 0; k < (slash ? 3 : 1); ++k) {
        if (ends[k] - starts[k] != length) continue;
        size_t i = 0;
        while (i < length && tolower((unsigned char)name[i]) == tolower(field[starts[k] + i])) ++i;
        if (i == length) return k == 0 ? 2 : 1;
    }
    return 0;
}

/* Whole-name matches win; among partial ones the first in pack order. */
VV_EXPORT int vv_find_minor(const char *name, int *body) {
    if (!name || !body || !*name) return VV_INVALID;
    const size_t length = strlen(name);
    if (length > 24) return VV_NO_EVENT;
    int found = 0;
    for (int k = 0; k < pack_count; ++k)
        for (uint32_t i = 0; i < packs[k].count; ++i) {
            const unsigned char *r = record_at(k, i);
            const int match = name_match(r + 16, name, length);
            if (match > found) {
                const uint32_t number = u32(r);
                /* A number too large for the numbered range (a damaged
                 * pack) is addressed by its record instead. */
                *body = number && number < VV_MINOR_OFFSET - VV_AST_OFFSET
                            ? VV_AST_OFFSET + (int)number
                            : VV_MINOR_OFFSET + k * PACK_SPAN + (int)i;
                found = match;
                if (match == 2) return VV_OK;
            }
        }
    return found ? VV_OK : VV_NO_EVENT;
}

VV_EXPORT int vv_find_asteroid(const char *name, int *number) {
    int body;
    const int status = vv_find_minor(name, &body);
    if (status) return status;
    if (body >= VV_MINOR_OFFSET) return VV_NO_EVENT;
    *number = body - VV_AST_OFFSET;
    return VV_OK;
}

/* --- User orbits ------------------------------------------------------ */

enum { USER_UNSET, USER_ELEMENTS, USER_STATE };
static struct {
    int type, perturbed;
    vv_orbit orbit;
    double state[6];
} user_orbits[VV_USER_ORBIT_COUNT];

static int valid_orbit(const vv_orbit *o) {
    return isfinite(o->epoch) && isfinite(o->q) && o->q > 0 && isfinite(o->e) && o->e >= 0 &&
           isfinite(o->inclination) && isfinite(o->perihelion) && isfinite(o->node) &&
           isfinite(o->tp);
}

VV_EXPORT int vv_set_user_comet(int slot, double epoch, double q, double e, double inclination,
                                double perihelion, double node, double tp, int perturbed) {
    const vv_orbit o = {epoch, q, e, inclination, perihelion, node, tp};
    if (slot < 0 || slot >= VV_USER_ORBIT_COUNT || !valid_orbit(&o)) return VV_INVALID;
    user_orbits[slot].type = USER_ELEMENTS;
    user_orbits[slot].perturbed = perturbed != 0;
    user_orbits[slot].orbit = o;
    ++generation;
    return VV_OK;
}

VV_EXPORT int vv_set_user_orbit(int slot, double epoch, double a, double e, double inclination,
                                double perihelion, double node, double mean_anomaly,
                                int perturbed) {
    if (!isfinite(a) || a <= 0 || !isfinite(e) || e < 0 || e >= 1 || !isfinite(mean_anomaly))
        return VV_INVALID;
    const double n = gauss / sqrt(a * a * a);
    return vv_set_user_comet(slot, epoch, a * (1 - e), e, inclination, perihelion, node,
                             epoch - mean_anomaly * VV_RAD / n, perturbed);
}

VV_EXPORT int vv_set_user_barycentric_state(int slot, double epoch, double x, double y,
                                           double z, double vx, double vy, double vz) {
    const double state[6] = {x, y, z, vx, vy, vz};
    if (slot < 0 || slot >= VV_USER_ORBIT_COUNT || !isfinite(epoch)) return VV_INVALID;
    for (int i = 0; i < 6; ++i)
        if (!isfinite(state[i])) return VV_INVALID;
    user_orbits[slot].type = USER_STATE;
    user_orbits[slot].perturbed = 1;
    user_orbits[slot].orbit = (vv_orbit){.epoch = epoch};
    memcpy(user_orbits[slot].state, state, sizeof state);
    vv_icrf_to_j2000_ecliptic(user_orbits[slot].state);
    vv_icrf_to_j2000_ecliptic(user_orbits[slot].state + 3);
    ++generation;
    return VV_OK;
}

VV_EXPORT int vv_clear_user_orbit(int slot) {
    if (slot < 0 || slot >= VV_USER_ORBIT_COUNT) return VV_INVALID;
    user_orbits[slot].type = USER_UNSET;
    ++generation;
    return VV_OK;
}

/* --- Orbit mechanics -------------------------------------------------- */

/* Heliocentric J2000 ecliptic state (AU, AU/day) on a fixed conic at tt. */
static void kepler_state(const vv_orbit *o, double tt, double state[6]) {
    const double q = o->q, e = o->e, dt = tt - o->tp;
    double x, y, vx, vy;
    if (fabs(e - 1) < 1e-10) {
        /* Parabola (Barker): s = tan(true anomaly / 2). */
        const double w = 1.5 * gauss * dt / sqrt(2 * q * q * q);
        const double z = cbrt(w + sqrt(w * w + 1));
        const double s = z - 1 / z;
        const double rate = gauss / (sqrt(2 * q * q * q) * (1 + s * s));
        x = q * (1 - s * s);
        y = 2 * q * s;
        vx = -2 * q * s * rate;
        vy = 2 * q * rate;
    } else if (e < 1) {
        const double a = q / (1 - e), n = gauss / sqrt(a * a * a);
        const double mean = remainder(n * dt, 2 * VV_PI);
        double ecc = e < 0.8 ? mean : (mean < 0 ? -VV_PI : VV_PI);
        for (int i = 0; i < 100; ++i) {
            const double step = (ecc - e * sin(ecc) - mean) / (1 - e * cos(ecc));
            ecc -= step;
            if (fabs(step) < 1e-15) break;
        }
        const double ce = cos(ecc), se = sin(ecc), root = sqrt(1 - e * e);
        const double rate = n / (1 - e * ce);
        x = a * (ce - e);
        y = a * root * se;
        vx = -a * se * rate;
        vy = a * root * ce * rate;
    } else {
        const double a = q / (e - 1), n = gauss / sqrt(a * a * a);
        const double mean = n * dt;
        double h = asinh(mean / e);
        for (int i = 0; i < 100; ++i) {
            const double step = (e * sinh(h) - h - mean) / (e * cosh(h) - 1);
            h -= step;
            if (fabs(step) < 1e-15 * fmax(1, fabs(h))) break;
        }
        const double ch = cosh(h), sh = sinh(h), root = sqrt(e * e - 1);
        const double rate = n / (e * ch - 1);
        x = a * (e - ch);
        y = a * root * sh;
        vx = -a * sh * rate;
        vy = a * root * ch * rate;
    }
    const double w = o->perihelion * VV_RAD, node = o->node * VV_RAD, inc = o->inclination * VV_RAD;
    const double co = cos(node), so = sin(node), ci = cos(inc), si = sin(inc);
    const double cw = cos(w), sw = sin(w);
    const double p[3] = {co * cw - so * sw * ci, so * cw + co * sw * ci, sw * si};
    const double qv[3] = {-co * sw - so * cw * ci, -so * sw + co * cw * ci, cw * si};
    for (int i = 0; i < 3; ++i) {
        state[i] = p[i] * x + qv[i] * y;
        state[3 + i] = p[i] * vx + qv[i] * vy;
    }
}

/* The largest asteroids, integrated alongside any other minor body as
 * perturbers when the loaded pack holds them: number and GM in units of
 * the Sun's (DE440). */
static const struct { int number; double mass; } big_asteroids[] = {
    {1, 4.7191e-10}, {2, 1.0297e-10}, {4, 1.3027e-10}, {10, 4.355e-11}, {704, 1.65e-11},
};
enum { BIG = sizeof big_asteroids / sizeof big_asteroids[0], MAX_OBJECTS = 1 + BIG };

static const double c_au_day = 173.1446326742403;

typedef struct {
    int count;              /* objects: [0] the target, then perturbers */
    double gm[MAX_OBJECTS]; /* AU^3/day^2, 0 for a massless target */
    int status;
    double ng[3];           /* the target's A1, A2, A3 (AU/day^2) */
    double lag;             /* days; positive delays peak activity */
    double law[5];          /* its g(r): alpha, r0, m, n, k */
    double pole_day, pole_start[3], pole_end[3];
    int pole_cached;
} system_state;

/* Non-gravitational accelerations (Marsden, Sekanina and Yeomans 1973):
 * A1, A2, A3 (AU/day^2, as JPL's small-body database gives them) along the
 * radial, transverse and normal directions, scaled by g(r) = alpha
 * (r/r0)^-m (1 + (r/r0)^n)^-k: by default the water-ice law (alpha =
 * 0.1112620426, r0 = 2.808 AU, m = 2.15, n = 5.093, k = 4.6142), or as
 * given (JPL's ALN, R0, NM, NN, NK; Yarkovsky drift uses 1, 1, 2, 5.093,
 * 0, that is 1/r^2). Up to 16 bodies, with optional time lag. */
enum { NONGRAV_MAX = 16 };
static const double water_ice[5] = {0.1112620426, 2.808, 2.15, 5.093, 4.6142};
static struct { int body; double a[3], law[5], lag; } nongrav[NONGRAV_MAX];

static void nongrav_of(int body, double a[3], double law[5], double *lag) {
    *lag = 0;
    a[0] = a[1] = a[2] = 0;
    for (int k = 0; k < 5; ++k) law[k] = water_ice[k];
    for (int i = 0; i < NONGRAV_MAX; ++i)
        if (nongrav[i].body == body && body != 0) {
            for (int k = 0; k < 3; ++k) a[k] = nongrav[i].a[k];
            for (int k = 0; k < 5; ++k) law[k] = nongrav[i].law[k];
            *lag = nongrav[i].lag;
            return;
        }
}

VV_EXPORT int vv_set_nongrav(int body, double a1, double a2, double a3) {
    return vv_set_nongrav_law(body, a1, a2, a3, water_ice[0], water_ice[1], water_ice[2],
                              water_ice[3], water_ice[4]);
}

VV_EXPORT int vv_set_nongrav_law(int body, double a1, double a2, double a3, double alpha,
                                 double r0, double m, double n, double k) {
    const double law[5] = {alpha, r0, m, n, k};
    if (!isfinite(a1) || !isfinite(a2) || !isfinite(a3) || body < VV_USER_ORBIT) return VV_INVALID;
    for (int i = 0; i < 5; ++i)
        if (!isfinite(law[i])) return VV_INVALID;
    if (r0 <= 0) return VV_INVALID;
    int free_slot = -1;
    for (int i = 0; i < NONGRAV_MAX; ++i) {
        if (nongrav[i].body == body) { free_slot = i; break; }
        if (nongrav[i].body == 0 && free_slot < 0) free_slot = i;
    }
    const int clear = a1 == 0 && a2 == 0 && a3 == 0;
    if (free_slot < 0) return clear ? VV_OK : VV_INVALID;
    if (clear || nongrav[free_slot].body != body) nongrav[free_slot].lag = 0;
    nongrav[free_slot].body = clear ? 0 : body;
    nongrav[free_slot].a[0] = a1;
    nongrav[free_slot].a[1] = a2;
    nongrav[free_slot].a[2] = a3;
    for (int i = 0; i < 5; ++i) nongrav[free_slot].law[i] = law[i];
    ++generation;
    return VV_OK;
}

VV_EXPORT int vv_set_nongrav_lag(int body, double days) {
    if (body < VV_USER_ORBIT || !isfinite(days)) return VV_INVALID;
    for (int i = 0; i < NONGRAV_MAX; ++i)
        if (nongrav[i].body == body) {
            if (nongrav[i].lag != days) {
                nongrav[i].lag = days;
                ++generation;
            }
            return VV_OK;
        }
    return days == 0 ? VV_OK : VV_INVALID;
}

/* Radius at t - DT on the instantaneous heliocentric two-body conic.
 * Only the sublimation law uses this radius; the RTN frame is at t. */
static double delayed_radius(const double r[3], const double v[3], double radius,
                             double mu, double lag) {
    const double momentum[3] = {r[1] * v[2] - r[2] * v[1],
                                 r[2] * v[0] - r[0] * v[2],
                                 r[0] * v[1] - r[1] * v[0]};
    const double p = (momentum[0] * momentum[0] + momentum[1] * momentum[1] +
                      momentum[2] * momentum[2]) / mu;
    const double rv = r[0] * v[0] + r[1] * v[1] + r[2] * v[2];
    const double ec = p / radius - 1;
    const double es = rv / radius * sqrt(p / mu);
    const double e = hypot(ec, es), q = p / (1 + e);
    if (!(q > 0) || !isfinite(e)) return NAN;
    double elapsed;
    if (fabs(e - 1) < 1e-10) {
        const double s = tan(atan2(es, ec) / 2);
        elapsed = sqrt(2 * q * q * q) * (s + s * s * s / 3) / gauss;
    } else if (e < 1) {
        const double a = q / (1 - e);
        const double E = atan2(sqrt(1 - e * e) * es, e * e + ec);
        elapsed = (E - e * sin(E)) * sqrt(a * a * a) / gauss;
    } else {
        const double a = q / (e - 1);
        const double h = asinh(rv / (e * sqrt(mu * a)));
        elapsed = (e * sinh(h) - h) * sqrt(a * a * a) / gauss;
    }
    const vv_orbit orbit = {.q = q, .e = e, .tp = -elapsed};
    double delayed[6];
    kepler_state(&orbit, -lag * sqrt(mu) / gauss, delayed);
    return hypot(hypot(delayed[0], delayed[1]), delayed[2]);
}

enum { INSIDE_SOLAR_PHOTOSPHERE = 1 };

/* Earth J2 depends on the slowly changing celestial pole. Interpolate
 * daily CIP samples and renormalize on the unit sphere. */
static void earth_pole_at(double tt, double pole[3]) {
    vv_cip(VV_J2000, tt - VV_J2000, pole);
    pole[0] *= VV_RAD / 3600;
    pole[1] *= VV_RAD / 3600;
    pole[2] = sqrt(1 - pole[0] * pole[0] - pole[1] * pole[1]);
    vv_icrf_to_j2000_ecliptic(pole);
}

static void earth_pole(system_state *sys, double tt, double pole[3]) {
    const double day = floor(tt), fraction = tt - day;
    if (!sys->pole_cached || sys->pole_day != day) {
        if (sys->pole_cached && sys->pole_day + 1 == day)
            memcpy(sys->pole_start, sys->pole_end, sizeof sys->pole_start);
        else
            earth_pole_at(day, sys->pole_start);
        earth_pole_at(day + 1, sys->pole_end);
        sys->pole_day = day;
        sys->pole_cached = 1;
    }
    for (int i = 0; i < 3; ++i)
        pole[i] = sys->pole_start[i] + fraction * (sys->pole_end[i] - sys->pole_start[i]);
    const double norm = sqrt(pole[0] * pole[0] + pole[1] * pole[1] + pole[2] * pole[2]);
    for (int i = 0; i < 3; ++i) pole[i] /= norm;
}

/* Accelerations on every object from the Sun, planets, Pluto, Moon, the
 * other objects, and the Sun's relativistic (Schwarzschild) term. */
static void derivative(system_state *sys, double t, const double *y, double *dy) {
    double pos[VV_PERTURBERS][3], gm[VV_PERTURBERS];
    const int n = sys->count;
    if (vv_perturbers_j2000(t, pos, gm)) {
        sys->status = VV_INVALID;
        for (int i = 0; i < 6 * n; ++i) dy[i] = 0;
        return;
    }
    double pole[3];
    if (earth_j2_enabled) earth_pole(sys, t, pole);
    for (int o = 0; o < n; ++o) {
        const double *r = y + 6 * o;
        double acc[3] = {0, 0, 0};
        for (int k = 0; k < VV_PERTURBERS; ++k) {
            const double d[3] = {r[0] - pos[k][0], r[1] - pos[k][1], r[2] - pos[k][2]};
            const double r2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
            const double f = gm[k] / (r2 * sqrt(r2));
            for (int i = 0; i < 3; ++i) acc[i] -= f * d[i];
            if (earth_j2_enabled && k == 1) {
                /* Exterior quadrupole about the pole of date, with GGM02C
                 * constants from JPL D-32296, distances in AU. */
                const double req = 6378.1363 / VV_AU_KM, j2 = 1.082626335439e-3;
                if (r2 <= req * req) {
                    sys->status = VV_INVALID;
                    for (int i = 0; i < 6 * n; ++i) dy[i] = 0;
                    return;
                }
                const double z = d[0] * pole[0] + d[1] * pole[1] + d[2] * pole[2];
                const double weight = 1.5 * j2 * (req * req / r2) * f;
                const double radial = 5 * z * z / r2 - 1;
                for (int i = 0; i < 3; ++i) acc[i] += weight * (radial * d[i] - 2 * z * pole[i]);
            }
        }
        for (int q = 0; q < n; ++q) {
            if (q == o || sys->gm[q] == 0) continue;
            const double *s = y + 6 * q;
            const double d[3] = {r[0] - s[0], r[1] - s[1], r[2] - s[2]};
            const double r2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
            const double f = sys->gm[q] / (r2 * sqrt(r2));
            for (int i = 0; i < 3; ++i) acc[i] -= f * d[i];
        }
        /* Post-Newtonian term of the Sun, heliocentric (IERS 2010 eq. 10.12
         * without the frame terms); the Sun's own motion is negligible. */
        const double h[3] = {r[0] - pos[0][0], r[1] - pos[0][1], r[2] - pos[0][2]};
        const double *v = r + 3;
        const double hr = sqrt(h[0] * h[0] + h[1] * h[1] + h[2] * h[2]);
        if (!(hr > 695700.0 / VV_AU_KM) || !isfinite(hr)) {
            /* The exterior gravity and sublimation laws end at the photosphere. */
            sys->status = isfinite(hr) ? INSIDE_SOLAR_PHOTOSPHERE : VV_INVALID;
            for (int i = 0; i < 6 * n; ++i) dy[i] = 0;
            return;
        }
        const double v2 = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
        const double rv = h[0] * v[0] + h[1] * v[1] + h[2] * v[2];
        const double k = gm[0] / (c_au_day * c_au_day * hr * hr * hr);
        for (int i = 0; i < 3; ++i)
            acc[i] += k * ((4 * gm[0] / hr - v2) * h[i] + 4 * rv * v[i]);
        if (o == 0 && (sys->ng[0] != 0 || sys->ng[1] != 0 || sys->ng[2] != 0)) {
            /* Radial, transverse and normal unit vectors of the heliocentric
             * orbit (the Sun's barycentric velocity, metres a second, is
             * neglected beside the comet's). */
            double thermal_radius = hr;
            if (sys->lag != 0) {
                double sun_v[3];
                if (vv_sun_barycentric_rate_j2000(t, sun_v)) {
                    sys->status = VV_INVALID;
                    for (int i = 0; i < 6 * n; ++i) dy[i] = 0;
                    return;
                }
                for (int i = 0; i < 3; ++i) sun_v[i] = v[i] - sun_v[i];
                thermal_radius = delayed_radius(h, sun_v, hr, gm[0], sys->lag);
                if (!(thermal_radius > 0) || !isfinite(thermal_radius)) {
                    sys->status = VV_INVALID;
                    for (int i = 0; i < 6 * n; ++i) dy[i] = 0;
                    return;
                }
            }
            const double *w = sys->law, x = thermal_radius / w[1];
            const double g = w[0] * pow(x, -w[2]) * pow(1 + pow(x, w[3]), -w[4]);
            double n[3] = {h[1] * v[2] - h[2] * v[1], h[2] * v[0] - h[0] * v[2],
                           h[0] * v[1] - h[1] * v[0]};
            const double nn = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            for (int i = 0; i < 3; ++i) n[i] /= nn;
            const double rh[3] = {h[0] / hr, h[1] / hr, h[2] / hr};
            const double t[3] = {n[1] * rh[2] - n[2] * rh[1], n[2] * rh[0] - n[0] * rh[2],
                                 n[0] * rh[1] - n[1] * rh[0]};
            for (int i = 0; i < 3; ++i)
                acc[i] += g * (sys->ng[0] * rh[i] + sys->ng[1] * t[i] + sys->ng[2] * n[i]);
        }
        for (int i = 0; i < 3; ++i) {
            dy[6 * o + i] = v[i];
            dy[6 * o + 3 + i] = acc[i];
        }
    }
}

/* Integrate the system's barycentric states from t0 to t1 with DOP853,
 * adaptive steps for a relative error of 1e-12 per step. */
static int integrate(system_state *sys, double t0, double *y, double t1) {
    /* Both ends inside the loaded planets, checked before stepping: a date
     * far outside once integrated for centuries before failing at the
     * data's edge (minutes under the sanitizers, per call). */
    double first, last;
    if (vv_data_range(&first, &last) || !(t0 >= first && t0 <= last) || !(t1 >= first && t1 <= last))
        return VV_INVALID;
    const double rtol = 1e-12, atol = 1e-14;
    const int dim = 6 * sys->count;
    double t = t0, h = t1 > t0 ? 1.0 : -1.0;
    double k[DOP_STAGES + 1][6 * MAX_OBJECTS], f[6 * MAX_OBJECTS];
    double ys[6 * MAX_OBJECTS], ynew[6 * MAX_OBJECTS], fnew[6 * MAX_OBJECTS];
    sys->status = VV_OK;
    derivative(sys, t, y, f);
    if (sys->status) return VV_INVALID;
    for (long steps = 0; sys->status == VV_OK && t != t1; ++steps) {
        if (steps > 2000000) return VV_INVALID;
        if ((h > 0 && t + h > t1) || (h < 0 && t + h < t1)) h = t1 - t;
        for (int i = 0; i < dim; ++i) k[0][i] = f[i];
        for (int s = 1; s < DOP_STAGES; ++s) {
            for (int i = 0; i < dim; ++i) {
                double sum = 0;
                for (int j = 0; j < s; ++j) sum += dop_a[s][j] * k[j][i];
                ys[i] = y[i] + h * sum;
            }
            derivative(sys, t + dop_c[s] * h, ys, k[s]);
            if (sys->status) break;
        }
        if (!sys->status) {
            for (int i = 0; i < dim; ++i) {
                double sum = 0;
                for (int j = 0; j < DOP_STAGES; ++j) sum += dop_b[j] * k[j][i];
                ynew[i] = y[i] + h * sum;
            }
            derivative(sys, t + h, ynew, fnew);
        }
        if (sys->status == INSIDE_SOLAR_PHOTOSPHERE) {
            /* Retry a trial stage that crossed the photosphere with a smaller step. */
            h *= 0.2;
            if (fabs(h) < 1e-8) return VV_INVALID;
            sys->status = VV_OK;
            continue;
        }
        if (sys->status) return VV_INVALID;
        for (int i = 0; i < dim; ++i) k[DOP_STAGES][i] = fnew[i];
        /* Error control on the target alone; perturbers need less. */
        double e5 = 0, e3 = 0;
        for (int i = 0; i < 6; ++i) {
            const double scale = atol + rtol * fmax(fabs(y[i]), fabs(ynew[i]));
            double s5 = 0, s3 = 0;
            for (int j = 0; j <= DOP_STAGES; ++j) {
                s5 += dop_e5[j] * k[j][i];
                s3 += dop_e3[j] * k[j][i];
            }
            e5 += (s5 / scale) * (s5 / scale);
            e3 += (s3 / scale) * (s3 / scale);
        }
        const double denominator = e5 + 0.01 * e3;
        if (!isfinite(denominator)) return VV_INVALID;
        const double error = denominator > 0 ? fabs(h) * e5 / sqrt(denominator * 6) : 0;
        if (error <= 1) {
            t += h;
            for (int i = 0; i < dim; ++i) {
                y[i] = ynew[i];
                f[i] = fnew[i];
            }
            h *= error == 0 ? 10 : fmin(10, 0.9 * pow(error, -1.0 / 8));
        } else {
            h *= fmax(0.2, 0.9 * pow(error, -1.0 / 8));
        }
        if (fabs(h) < 1e-8) return VV_INVALID;
    }
    return sys->status;
}

/* Barycentric state of the Sun (velocity by central difference). */
static int sun_state(double tt, double state[6]) {
    double pos[VV_PERTURBERS][3], before[VV_PERTURBERS][3], after[VV_PERTURBERS][3];
    const double h = 0.5;
    if (vv_perturbers_j2000(tt, pos, NULL) || vv_perturbers_j2000(tt - h, before, NULL) ||
        vv_perturbers_j2000(tt + h, after, NULL))
        return VV_INVALID;
    for (int i = 0; i < 3; ++i) {
        state[i] = pos[0][i];
        state[3 + i] = (after[0][i] - before[0][i]) / (2 * h);
    }
    return VV_OK;
}

static int elements_of(int body, vv_orbit *orbit, int *perturbed, const double **state) {
    *state = NULL;
    if (body > VV_AST_OFFSET) {
        const unsigned char *r = record_of(body);
        if (!r) return VV_INVALID;
        orbit_of_record(r, orbit);
        *perturbed = 1;
        return valid_orbit(orbit) ? VV_OK : VV_INVALID;
    }
    const int slot = body - VV_USER_ORBIT;
    if (slot < 0 || slot >= VV_USER_ORBIT_COUNT || user_orbits[slot].type == USER_UNSET) return VV_INVALID;
    *orbit = user_orbits[slot].orbit;
    *perturbed = user_orbits[slot].perturbed;
    if (user_orbits[slot].type == USER_STATE) *state = user_orbits[slot].state;
    return VV_OK;
}

/* Barycentric state of an orbit at its epoch. */
static int initial_state(const vv_orbit *o, double y[6]) {
    double sun[6];
    kepler_state(o, o->epoch, y);
    if (sun_state(o->epoch, sun)) return VV_INVALID;
    for (int i = 0; i < 6; ++i) y[i] += sun[i];
    return VV_OK;
}

/* Set up the system for a body: the body, then each big asteroid the
 * packs hold (other than itself), all at the body's epoch. */
static int start_system(int body, const vv_orbit *orbit, const double *state,
                        system_state *sys, double *y) {
    sys->count = 1;
    sys->gm[0] = 0;
    sys->pole_cached = 0;
    nongrav_of(body, sys->ng, sys->law, &sys->lag);
    if (state) memcpy(y, state, 6 * sizeof(double));
    else if (initial_state(orbit, y)) return VV_INVALID;
    for (int b = 0; b < BIG; ++b) {
        const int id = VV_AST_OFFSET + big_asteroids[b].number;
        const unsigned char *r = id == body ? NULL : record_of(id);
        if (!r) continue;
        vv_orbit o;
        orbit_of_record(r, &o);
        double *z = y + 6 * sys->count;
        if (!valid_orbit(&o) || initial_state(&o, z)) continue;
        if (o.epoch != orbit->epoch) {
            system_state alone = {.count = 1};
            if (integrate(&alone, o.epoch, z, orbit->epoch)) continue;
        }
        sys->gm[sys->count++] = gauss * gauss * big_asteroids[b].mass;
    }
    return VV_OK;
}

int vv_minor_helio_j2000(double tt, int body, double position[3], double rate[3]) {
    vv_orbit orbit;
    int perturbed;
    const double *seed;
    if (!isfinite(tt) || elements_of(body, &orbit, &perturbed, &seed)) return VV_INVALID;
    if (!perturbed) {
        double state[6];
        kepler_state(&orbit, tt, state);
        if (position) memcpy(position, state, 3 * sizeof(double));
        if (rate) memcpy(rate, state + 3, 3 * sizeof(double));
        return VV_OK;
    }
    /* Start from the nearest cached state of this body, else the epoch. */
    struct cache_entry *best = NULL;
    for (int i = 0; i < 8; ++i)
        if (cache[i].body == body && cache[i].generation == generation &&
            (!best || fabs(cache[i].tt - tt) < fabs(best->tt - tt)))
            best = &cache[i];
    system_state sys;
    double t0, y[6 * MAX_OBJECTS];
    if (best && fabs(best->tt - tt) < fabs(orbit.epoch - tt)) {
        t0 = best->tt;
        /* Orbit cache entries do not store the day-specific J2 pole. */
        sys.pole_cached = 0;
        sys.count = best->count;
        memcpy(y, best->state, sizeof(double) * 6 * (size_t)best->count);
        memcpy(sys.gm, best->gm, sizeof(double) * (size_t)best->count);
        sys.status = VV_OK;
        nongrav_of(body, sys.ng, sys.law, &sys.lag);
    } else {
        t0 = orbit.epoch;
        if (start_system(body, &orbit, seed, &sys, y)) return VV_INVALID;
    }
    if (t0 != tt && integrate(&sys, t0, y, tt)) return VV_INVALID;
    struct cache_entry *slot = best && fabs(best->tt - tt) < 1 ? best : &cache[cache_next++ % 8];
    slot->body = body;
    slot->count = sys.count;
    memcpy(slot->gm, sys.gm, sizeof(double) * (size_t)sys.count);
    slot->generation = generation;
    slot->tt = tt;
    memcpy(slot->state, y, sizeof(double) * 6 * (size_t)sys.count);
    if (position) {
        double pos[VV_PERTURBERS][3];
        if (vv_perturbers_j2000(tt, pos, NULL)) return VV_INVALID;
        for (int i = 0; i < 3; ++i) position[i] = y[i] - pos[0][i];
    }
    if (rate) {
        double sun_rate[3];
        if (vv_sun_barycentric_rate_j2000(tt, sun_rate))
            return VV_INVALID;
        for (int i = 0; i < 3; ++i) rate[i] = y[i + 3] - sun_rate[i];
    }
    return VV_OK;
}

/* --- Orbit covariance --------------------------------------------------- */

/* Covariance of a body's cometary elements at their epoch, in JPL small-
 * body database order and units: e, q (AU), tp (TT Julian day), node,
 * argument of perihelion, inclination (degrees, J2000 ecliptic), then the
 * non-gravitational A1, A2, A3 (AU/day^2) and DT (days), where the solution estimates
 * them. */
enum { COVARIANCE_MAX = 16, COV_N = 10 };
static struct { int body; double c[COV_N][COV_N]; } covariances[COVARIANCE_MAX];

static int covariance_slot(int body, int create) {
    int free_slot = -1;
    for (int i = 0; i < COVARIANCE_MAX; ++i) {
        if (covariances[i].body == body) return i;
        if (covariances[i].body == 0 && free_slot < 0) free_slot = i;
    }
    if (!create || free_slot < 0) return -1;
    covariances[free_slot].body = body;
    memset(covariances[free_slot].c, 0, sizeof covariances[free_slot].c);
    return free_slot;
}

VV_EXPORT int vv_set_orbit_covariance(int body, int row, int column, double value) {
    if (body < VV_USER_ORBIT || row < 0 || row >= COV_N || column < 0 || column >= COV_N ||
        !isfinite(value))
        return VV_INVALID;
    const int slot = covariance_slot(body, 1);
    if (slot < 0) return VV_INVALID;
    covariances[slot].c[row][column] = covariances[slot].c[column][row] = value;
    return VV_OK;
}

VV_EXPORT int vv_clear_orbit_covariance(int body) {
    const int slot = covariance_slot(body, 0);
    if (slot >= 0) covariances[slot].body = 0;
    return VV_OK;
}

/* Heliocentric J2000 ecliptic state at tt of an orbit given by elements,
 * integrated as the body is (or on its fixed conic), without the cache. */
static int state_of_orbit(int body, const vv_orbit *o, int perturbed, const double dng[4],
                          double tt, double out[6]) {
    if (!perturbed) {
        kepler_state(o, tt, out);
        return VV_OK;
    }
    system_state sys;
    double y[6 * MAX_OBJECTS], sun[6];
    if (start_system(body, o, NULL, &sys, y)) return VV_INVALID;
    for (int k = 0; k < 3; ++k) sys.ng[k] += dng[k];
    sys.lag += dng[3];
    if (tt != o->epoch && integrate(&sys, o->epoch, y, tt)) return VV_INVALID;
    if (sun_state(tt, sun)) return VV_INVALID;
    for (int i = 0; i < 6; ++i) out[i] = y[i] - sun[i];
    return VV_OK;
}

VV_EXPORT int vv_orbit_covariance_at(int body, double tt, double out[21]) {
    vv_orbit orbit;
    int perturbed;
    const double *seed;
    const int slot = covariance_slot(body, 0);
    if (!out || !isfinite(tt) || slot < 0 || elements_of(body, &orbit, &perturbed, &seed) ||
        seed)
        return VV_INVALID;
    /* Jacobian of the state at tt with respect to the six elements, by
     * central differences; steps small against any real uncertainty. */
    /* Steps for A1-A3 (AU/day^2): large enough that the integrator's own
     * step-size noise does not show (1e-15 gave Apophis's 2029 sigma
     * 10-80 % high, varying by platform), small enough to stay linear. */
    static const double steps[COV_N] = {1e-7, 1e-7, 1e-4, 1e-5, 1e-5, 1e-5, 1e-13, 1e-13, 1e-13, 0.02};
    double (*c)[COV_N] = covariances[slot].c;
    double jac[6][COV_N];
    for (int k = 0; k < COV_N; ++k) {
        double plus[6], minus[6];
        int used = 0;
        for (int i = 0; i < COV_N; ++i) used |= c[k][i] != 0;
        if (!used || (k >= 6 && !perturbed)) {
            for (int i = 0; i < 6; ++i) jac[i][k] = 0;
            continue;
        }
        for (int sign = -1; sign <= 1; sign += 2) {
            vv_orbit o = orbit;
            double dng[4] = {0};
            if (k < 6) {
                double *field = k == 0 ? &o.e : k == 1 ? &o.q : k == 2 ? &o.tp
                              : k == 3 ? &o.node : k == 4 ? &o.perihelion : &o.inclination;
                *field += sign * steps[k];
            } else {
                dng[k - 6] = sign * steps[k];
            }
            if (!valid_orbit(&o) ||
                state_of_orbit(body, &o, perturbed, dng, tt, sign > 0 ? plus : minus))
                return VV_INVALID;
        }
        for (int i = 0; i < 6; ++i) jac[i][k] = (plus[i] - minus[i]) / (2 * steps[k]);
    }
    /* P = J C J^T, upper triangle row by row. */
    double jc[6][COV_N];
    for (int i = 0; i < 6; ++i)
        for (int j = 0; j < COV_N; ++j) {
            double sum = 0;
            for (int k = 0; k < COV_N; ++k) sum += jac[i][k] * c[k][j];
            jc[i][j] = sum;
        }
    int n = 0;
    for (int i = 0; i < 6; ++i)
        for (int j = i; j < 6; ++j) {
            double sum = 0;
            for (int k = 0; k < COV_N; ++k) sum += jc[i][k] * jac[j][k];
            out[n++] = sum;
        }
    for (int i = 0; i < 21; ++i)
        if (!isfinite(out[i])) return VV_INVALID;
    return VV_OK;
}

/* Gaussian clones from the supplied cometary element covariance. A
 * dimensionless Cholesky factor preserves very small A1-A3 uncertainties
 * alongside quantities in days and degrees. */
static int clone_factor(int body, double lower[COV_N][COV_N]) {
    const int slot = covariance_slot(body, 0);
    if (slot < 0) return VV_INVALID;
    const double (*c)[COV_N] = covariances[slot].c;
    double sigma[COV_N];
    for (int i = 0; i < COV_N; ++i) {
        if (c[i][i] < 0) return VV_INVALID;
        sigma[i] = sqrt(c[i][i]);
    }
    memset(lower, 0, sizeof(double) * COV_N * COV_N);
    for (int i = 0; i < COV_N; ++i)
        for (int j = 0; j <= i; ++j) {
            const double entry = c[i][j];
            if (entry != 0 && (sigma[i] == 0 || sigma[j] == 0)) return VV_INVALID;
            double x = entry == 0 ? 0 : entry / sigma[i] / sigma[j];
            if (fabs(x) > 1 + 1e-12) return VV_INVALID;
            for (int k = 0; k < j; ++k) x -= lower[i][k] * lower[j][k];
            if (i == j) {
                if (x < -1e-12) return VV_INVALID;
                lower[i][i] = sqrt(fmax(0, x));
            } else if (lower[j][j] > 1e-8) {
                lower[i][j] = x / lower[j][j];
            } else if (fabs(x) > 1e-12) return VV_INVALID;
        }
    for (int i = 0; i < COV_N; ++i)
        for (int j = 0; j <= i; ++j) lower[i][j] *= sigma[i];
    return VV_OK;
}

/* SplitMix64 for a deterministic statistical sample. */
static double clone_uniform(uint64_t *state) {
    uint64_t z = (*state += UINT64_C(0x9e3779b97f4a7c15));
    z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
    z ^= z >> 31;
    return ((double)(z >> 12) + 0.5) / 4503599627370496.0;
}

static int clone_elements(vv_orbit *orbit, double dng[4], double lower[COV_N][COV_N],
                          uint64_t *seed) {
    double z[COV_N], d[COV_N] = {0};
    for (int i = 0; i < COV_N; i += 2) {
        const double radius = sqrt(-2 * log(clone_uniform(seed)));
        const double angle = 2 * VV_PI * clone_uniform(seed);
        z[i] = radius * cos(angle);
        z[i + 1] = radius * sin(angle);
    }
    for (int i = 0; i < COV_N; ++i)
        for (int j = 0; j <= i; ++j) d[i] += lower[i][j] * z[j];
    orbit->e += d[0];
    orbit->q += d[1];
    orbit->tp += d[2];
    orbit->node += d[3];
    orbit->perihelion += d[4];
    orbit->inclination += d[5];
    memcpy(dng, d + 6, 4 * sizeof(double));
    return valid_orbit(orbit) ? VV_OK : VV_INVALID;
}

VV_EXPORT int vv_orbit_covariance_monte_carlo(int body, double tt, int samples, int seed,
                                              double out[27]) {
    vv_orbit nominal;
    int perturbed;
    const double *state;
    double lower[COV_N][COV_N];
    if (!out || !isfinite(tt) || samples < 2 || samples > 4096 ||
        elements_of(body, &nominal, &perturbed, &state) || state || clone_factor(body, lower))
        return VV_INVALID;
    uint64_t random = (uint32_t)seed;
    double mean[6] = {0}, sum[6][6] = {{0}};
    for (int n = 1; n <= samples; ++n) {
        vv_orbit orbit = nominal;
        double dng[4], state_at_tt[6], delta[6];
        if (clone_elements(&orbit, dng, lower, &random) ||
            state_of_orbit(body, &orbit, perturbed, dng, tt, state_at_tt))
            return VV_INVALID;
        for (int i = 0; i < 6; ++i) {
            if (!isfinite(state_at_tt[i])) return VV_INVALID;
            delta[i] = state_at_tt[i] - mean[i];
            mean[i] += delta[i] / n;
        }
        for (int i = 0; i < 6; ++i)
            for (int j = i; j < 6; ++j) sum[i][j] += delta[i] * (state_at_tt[j] - mean[j]);
    }
    double result[27];
    memcpy(result, mean, sizeof mean);
    for (int i = 0, k = 6; i < 6; ++i)
        for (int j = i; j < 6; ++j) {
            result[k] = sum[i][j] / (samples - 1);
            if (!isfinite(result[k++])) return VV_INVALID;
        }
    memcpy(out, result, sizeof result);
    return VV_OK;
}

/* --- Close approaches --------------------------------------------------- */

typedef struct {
    vv_orbit orbit;
    int perturbed;
    system_state system;
    double tt, state[6 * MAX_OBJECTS];
} approach_clone;

/* Each clone owns its integration state. The public nominal cache and
 * the stored element set are never changed by the Monte Carlo search. */
static int approach_clone_at(approach_clone *clone, double tt, double p[3], double v[3]) {
    if (!clone->perturbed) {
        double helio[6];
        kepler_state(&clone->orbit, tt, helio);
        memcpy(p, helio, 3 * sizeof(double));
        memcpy(v, helio + 3, 3 * sizeof(double));
        return VV_OK;
    }
    if (clone->tt != tt && integrate(&clone->system, clone->tt, clone->state, tt))
        return VV_INVALID;
    clone->tt = tt;
    double pos[VV_PERTURBERS][3], rate[3];
    if (vv_perturbers_j2000(tt, pos, NULL) || vv_sun_barycentric_rate_j2000(tt, rate))
        return VV_INVALID;
    for (int i = 0; i < 3; ++i) {
        p[i] = clone->state[i] - pos[0][i];
        v[i] = clone->state[i + 3] - rate[i];
    }
    return VV_OK;
}

/* Distance (AU) and its rate (AU/day) between a minor body and a target. */
static int approach_at(int body, int target, double tt, double *distance, double *rate,
                       double *speed, approach_clone *clone) {
    double p[3], v[3], a[3], b[3];
    const int status = clone ? approach_clone_at(clone, tt, p, v) : vv_minor_helio_j2000(tt, body, p, v);
    if (status || vv_encounter_state_j2000(tt, target, a, b)) return VV_INVALID;
    double d[3], w[3];
    for (int i = 0; i < 3; ++i) {
        d[i] = p[i] - a[i];
        w[i] = v[i] - b[i];
    }
    *distance = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    *rate = (d[0] * w[0] + d[1] * w[1] + d[2] * w[2]) / *distance;
    *speed = sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
    return isfinite(*distance) && isfinite(*rate) && isfinite(*speed) ? VV_OK : VV_INVALID;
}

static int find_approach(int body, int target, double start, double end, double out[3],
                         approach_clone *clone) {
    if (!out || !isfinite(start) || !isfinite(end) || end <= start ||
        !(target == VV_EARTH || (target >= VV_SUN && target <= VV_PLUTO)))
        return VV_INVALID;
    double t = start, d, r, v;
    if (approach_at(body, target, t, &d, &r, &v, clone)) return VV_INVALID;
    while (t < end) {
        /* Steps short against the time to the closest point and the orbit. */
        const double step = fmin(2.0, fmax(1.0 / 1440, 0.05 * d / fmax(v, 1e-9)));
        const double t2 = fmin(end, t + step);
        if (t2 <= t) return VV_INVALID;
        double d2, r2, v2;
        if (approach_at(body, target, t2, &d2, &r2, &v2, clone)) return VV_INVALID;
        if (r < 0 && r2 >= 0) {
            /* The range rate changes sign: bisect to a millisecond. */
            double lo = t, hi = t2;
            while (hi - lo > 1e-8) {
                const double mid = lo + (hi - lo) / 2;
                if (mid == lo || mid == hi) break;
                double dm, rm, vm;
                if (approach_at(body, target, mid, &dm, &rm, &vm, clone)) return VV_INVALID;
                if (rm < 0) lo = mid;
                else hi = mid;
            }
            const double tc = 0.5 * (lo + hi);
            if (approach_at(body, target, tc, &d, &r, &v, clone)) return VV_INVALID;
            out[0] = tc;
            out[1] = d;
            out[2] = v * VV_AU_KM / 86400;
            return VV_OK;
        }
        t = t2;
        d = d2;
        r = r2;
        v = v2;
    }
    return VV_NO_EVENT;
}

static double dot3(const double a[3], const double b[3]);

VV_EXPORT int vv_next_close_approach(int body, int target, double start, double end,
                                     double out[3]) {
    return find_approach(body, target, start, end, out, NULL);
}

static int compare_double(const void *a, const void *b) {
    const double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static double sample_quantile(const double *values, int n, double q) {
    const double x = q * (n - 1);
    const int lo = (int)x, hi = (int)ceil(x);
    return values[lo] + (values[hi] - values[lo]) * (x - lo);
}

VV_EXPORT int vv_close_approach_monte_carlo(int body, int target, double start, double end,
                                            int samples, int seed, double out[11]) {
    vv_orbit nominal;
    int perturbed;
    const double *state;
    double lower[COV_N][COV_N];
    if (!out || samples < 2 || samples > 4096 || !isfinite(start) || !isfinite(end) ||
        end <= start || !(target == VV_EARTH || (target >= VV_SUN && target <= VV_PLUTO)) ||
        elements_of(body, &nominal, &perturbed, &state) || state || clone_factor(body, lower))
        return VV_INVALID;
    double *values = malloc((size_t)samples * 3 * sizeof(double));
    if (!values) return VV_INVALID;
    uint64_t random = (uint32_t)seed;
    int encounters = 0;
    for (int n = 0; n < samples; ++n) {
        approach_clone clone = {.orbit = nominal, .tt = nominal.epoch, .perturbed = perturbed};
        double dng[4], observation[3];
        if (clone_elements(&clone.orbit, dng, lower, &random) ||
            (perturbed && start_system(body, &clone.orbit, NULL, &clone.system, clone.state))) {
            free(values);
            return VV_INVALID;
        }
        for (int i = 0; i < 3; ++i) clone.system.ng[i] += dng[i];
        clone.system.lag += dng[3];
        const int status = find_approach(body, target, start, end, observation, &clone);
        if (status == VV_NO_EVENT) continue;
        if (status || !isfinite(observation[0]) || !isfinite(observation[1]) ||
            !isfinite(observation[2])) {
            free(values);
            return VV_INVALID;
        }
        for (int i = 0; i < 3; ++i) values[i * samples + encounters] = observation[i];
        ++encounters;
    }
    out[0] = encounters;
    out[1] = samples;
    for (int i = 0; i < 3; ++i) {
        double *column = values + i * samples;
        qsort(column, (size_t)encounters, sizeof *column, compare_double);
        for (int j = 0; j < 3; ++j) {
            const double quantiles[3] = {0.05, 0.5, 0.95};
            out[2 + 3 * i + j] = encounters ? sample_quantile(column, encounters, quantiles[j]) : NAN;
        }
    }
    free(values);
    return VV_OK;
}

/* Least and greatest distance from the origin to the ellipse c + k (sqrt(l1)
 * cos t e1 + sqrt(l2) sin t e2): sampled, then golden-section polished. */
static void ellipse_extremes(const double c[2], const double e1[2], const double e2[2],
                             double a, double b, double *least, double *most) {
    double tmin = 0, tmax = 0, dmin = INFINITY, dmax = -1;
    const int n = 3600;
#define ELLIPSE_DIST(t) hypot(c[0] + a * cos(t) * e1[0] + b * sin(t) * e2[0], \
                              c[1] + a * cos(t) * e1[1] + b * sin(t) * e2[1])
    for (int i = 0; i < n; ++i) {
        const double t = 2 * VV_PI * i / n, d = ELLIPSE_DIST(t);
        if (d < dmin) { dmin = d; tmin = t; }
        if (d > dmax) { dmax = d; tmax = t; }
    }
    for (int sign = -1; sign <= 1; sign += 2) {
        double lo = (sign < 0 ? tmin : tmax) - 2 * VV_PI / n, hi = lo + 4 * VV_PI / n;
        const double g = 0.6180339887498949;
        for (int i = 0; i < 80; ++i) {
            const double m1 = hi - g * (hi - lo), m2 = lo + g * (hi - lo);
            const double d1 = sign * ELLIPSE_DIST(m1), d2 = sign * ELLIPSE_DIST(m2);
            if (d1 < d2) hi = m2;
            else lo = m1;
        }
        const double d = ELLIPSE_DIST(0.5 * (lo + hi));
        if (sign < 0) dmin = fmin(dmin, d);
        else dmax = fmax(dmax, d);
    }
#undef ELLIPSE_DIST
    *least = dmin;
    *most = dmax;
}

VV_EXPORT int vv_close_approach_uncertainty(int body, int target, double start, double end,
                                            double out[12]) {
    double ca[3], cov[21];
    const int status = find_approach(body, target, start, end, ca, NULL);
    if (status) return status;
    const double tca = ca[0];
    if (vv_orbit_covariance_at(body, tca, cov)) return VV_INVALID;
    double S[6][6];
    for (int i = 0, k = 0; i < 6; ++i)
        for (int j = i; j < 6; ++j, ++k) S[i][j] = S[j][i] = cov[k];
    /* Relative acceleration from centred samples of the relative velocity. */
    double p[3], v[3], t[3], vt[3], a[3], b[3], va[3], vb[3], unused[3];
    const double lo = tca - 1e-3, hi = tca + 1e-3;
    if (vv_minor_helio_j2000(tca, body, p, v) || vv_encounter_state_j2000(tca, target, t, vt) ||
        vv_encounter_state_j2000(lo, target, unused, a) ||
        vv_encounter_state_j2000(hi, target, unused, b) ||
        vv_minor_helio_j2000(lo, body, NULL, va) || vv_minor_helio_j2000(hi, body, NULL, vb))
        return VV_INVALID;
    double d[3], w[3], acc[3];
    for (int i = 0; i < 3; ++i) {
        d[i] = p[i] - t[i];
        w[i] = v[i] - vt[i];
        acc[i] = ((vb[i] - b[i]) - (va[i] - a[i])) / (hi - lo);
    }
    const double dn = sqrt(dot3(d, d)), wn = sqrt(dot3(w, w));
    if (!(dn > 0) || !(wn > 0)) return VV_INVALID;
    /* Modified target plane: eta along the relative velocity, zeta against
     * the target's velocity projected on the plane, xi = eta x zeta. */
    double eta[3] = {w[0] / wn, w[1] / wn, w[2] / wn}, zeta[3], xi[3];
    const double along = dot3(vt, eta);
    for (int i = 0; i < 3; ++i) zeta[i] = -(vt[i] - along * eta[i]);
    double zn = sqrt(dot3(zeta, zeta));
    if (!(zn > 1e-12)) {
        /* The target is at rest or moves along eta: any perpendicular. */
        const double ref[3] = {fabs(eta[2]) < 0.9 ? 0 : 1, 0, fabs(eta[2]) < 0.9 ? 1 : 0};
        const double k = dot3(ref, eta);
        for (int i = 0; i < 3; ++i) zeta[i] = ref[i] - k * eta[i];
        zn = sqrt(dot3(zeta, zeta));
    }
    for (int i = 0; i < 3; ++i) zeta[i] /= zn;
    xi[0] = eta[1] * zeta[2] - eta[2] * zeta[1];
    xi[1] = eta[2] * zeta[0] - eta[0] * zeta[2];
    xi[2] = eta[0] * zeta[1] - eta[1] * zeta[0];
    const double rhat[3] = {d[0] / dn, d[1] / dn, d[2] / dn};
    /* Quadratic forms of the position covariance. */
#define QF(x, y) ((x)[0] * (S[0][0] * (y)[0] + S[0][1] * (y)[1] + S[0][2] * (y)[2]) + \
                  (x)[1] * (S[1][0] * (y)[0] + S[1][1] * (y)[1] + S[1][2] * (y)[2]) + \
                  (x)[2] * (S[2][0] * (y)[0] + S[2][1] * (y)[1] + S[2][2] * (y)[2]))
    const double cxx = QF(xi, xi), czz = QF(zeta, zeta), cxz = QF(xi, zeta);
    const double cdd = QF(rhat, rhat);
#undef QF
    /* The time of closest approach moves where d.w = 0 moves:
     * dt = -(w.dr + d.dv) / (|w|^2 + d.acc), with the full state covariance. */
    const double rate = dot3(w, w) + dot3(d, acc);
    if (!(rate > 0)) return VV_INVALID;
    double g[6];
    for (int i = 0; i < 3; ++i) { g[i] = w[i] / rate; g[3 + i] = d[i] / rate; }
    double ctt = 0;
    for (int i = 0; i < 6; ++i)
        for (int j = 0; j < 6; ++j) ctt += g[i] * S[i][j] * g[j];
    out[0] = tca;
    out[1] = ca[1];
    out[2] = ca[2];
    out[3] = sqrt(fmax(0, ctt)) * 86400;
    out[4] = sqrt(fmax(0, cdd));
    out[5] = dot3(d, xi);
    out[6] = dot3(d, zeta);
    out[7] = sqrt(fmax(0, cxx));
    out[8] = sqrt(fmax(0, czz));
    out[9] = out[7] > 0 && out[8] > 0 ? cxz / (out[7] * out[8]) : 0;
    /* The 3-sigma ellipse in the plane: principal axes of the 2x2. */
    const double tr = cxx + czz, det = cxx * czz - cxz * cxz;
    const double disc = sqrt(fmax(0, tr * tr / 4 - det));
    const double l1 = fmax(0, tr / 2 + disc), l2 = fmax(0, tr / 2 - disc);
    double e1[2] = {1, 0};
    if (fabs(cxz) > 0) {
        e1[0] = l1 - czz;
        e1[1] = cxz;
        const double en = hypot(e1[0], e1[1]);
        e1[0] /= en;
        e1[1] /= en;
    } else if (czz > cxx) {
        e1[0] = 0;
        e1[1] = 1;
    }
    const double e2[2] = {-e1[1], e1[0]};
    const double centre[2] = {out[5], out[6]};
    ellipse_extremes(centre, e1, e2, 3 * sqrt(l1), 3 * sqrt(l2), &out[10], &out[11]);
    /* The planet's centre inside the ellipse: the least distance is zero. */
    if (l2 > 0) {
        const double u = (centre[0] * e1[0] + centre[1] * e1[1]) / (3 * sqrt(l1));
        const double w2 = (centre[0] * e2[0] + centre[1] * e2[1]) / (3 * sqrt(l2));
        if (u * u + w2 * w2 <= 1) out[10] = 0;
    }
    for (int i = 0; i < 12; ++i)
        if (!isfinite(out[i])) return VV_INVALID;
    return VV_OK;
}

/* --- Minimum orbit intersection distance (MOID) -------------------------
 *
 * Two heliocentric Kepler orbits, each held as its semi-latus rectum p,
 * eccentricity e and the unit vectors P (to perihelion) and Q (90 degrees
 * ahead in the plane of motion). The squared distance between a point at
 * true anomaly f1 on one and f2 on the other is sampled on a grid; every
 * local minimum of the grid is polished by Newton's method on the
 * gradient (analytic first and second derivatives), and the least is the
 * MOID. A grid of 720 x 720 (0.5 degree) separates the at most four local
 * minima two conics can have (Gronchi 2002) except in near-degenerate
 * cases, where the minima merge and Newton finds the common one. */

typedef struct {
    double p, e, P[3], Q[3], fmax;   /* fmax: true anomaly limit (pi for ellipses) */
} conic;

static int conic_from_elements(double q, double e, double inclination, double node,
                               double perihelion, conic *c) {
    if (!(q > 0) || !(e >= 0) || !isfinite(inclination) || !isfinite(node) ||
        !isfinite(perihelion) || inclination < 0 || inclination > 180)
        return VV_INVALID;
    const double i = inclination * VV_RAD, o = node * VV_RAD, w = perihelion * VV_RAD;
    const double co = cos(o), so = sin(o), ci = cos(i), si = sin(i), cw = cos(w), sw = sin(w);
    c->P[0] = co * cw - so * sw * ci;
    c->P[1] = so * cw + co * sw * ci;
    c->P[2] = sw * si;
    c->Q[0] = -co * sw - so * cw * ci;
    c->Q[1] = -so * sw + co * cw * ci;
    c->Q[2] = cw * si;
    c->p = q * (1 + e);
    c->e = e;
    /* Hyperbolas and parabolas: stop short of the asymptote, where the
     * distance from the Sun passes 1000 times the perihelion distance. */
    c->fmax = e < 1 ? VV_PI : acos(fmax(-1, (c->p / (1000 * q) - 1) / e));
    return VV_OK;
}

/* The osculating conic of a heliocentric state (AU, AU/day) for mu. */
static int conic_from_state(const double r[3], const double v[3], double mu, conic *c) {
    const double h[3] = {r[1] * v[2] - r[2] * v[1], r[2] * v[0] - r[0] * v[2],
                         r[0] * v[1] - r[1] * v[0]};
    const double rn = sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
    const double h2 = h[0] * h[0] + h[1] * h[1] + h[2] * h[2], hn = sqrt(h2);
    if (!(rn > 0) || !(hn > 0)) return VV_INVALID;
    /* Eccentricity vector: v x h / mu - r / |r|. */
    double ev[3] = {(v[1] * h[2] - v[2] * h[1]) / mu - r[0] / rn,
                    (v[2] * h[0] - v[0] * h[2]) / mu - r[1] / rn,
                    (v[0] * h[1] - v[1] * h[0]) / mu - r[2] / rn};
    const double e = sqrt(ev[0] * ev[0] + ev[1] * ev[1] + ev[2] * ev[2]);
    double P[3];
    if (e > 1e-12) for (int k = 0; k < 3; ++k) P[k] = ev[k] / e;
    else for (int k = 0; k < 3; ++k) P[k] = r[k] / rn;   /* circular: any direction */
    const double W[3] = {h[0] / hn, h[1] / hn, h[2] / hn};
    c->Q[0] = W[1] * P[2] - W[2] * P[1];
    c->Q[1] = W[2] * P[0] - W[0] * P[2];
    c->Q[2] = W[0] * P[1] - W[1] * P[0];
    memcpy(c->P, P, sizeof P);
    c->e = e;
    c->p = h2 / mu;
    const double q = c->p / (1 + e);
    c->fmax = e < 1 ? VV_PI : acos(fmax(-1, (c->p / (1000 * q) - 1) / e));
    return VV_OK;
}

/* Position and its first two derivatives with respect to true anomaly. */
static void conic_point(const conic *c, double f, double r[3], double d1[3], double d2[3]) {
    const double cf = cos(f), sf = sin(f), k = 1 + c->e * cf;
    const double rho = c->p / k;
    const double drho = c->p * c->e * sf / (k * k);
    const double d2rho = c->p * c->e * (cf * k + 2 * c->e * sf * sf) / (k * k * k);
    for (int i = 0; i < 3; ++i) {
        const double u = cf * c->P[i] + sf * c->Q[i], du = -sf * c->P[i] + cf * c->Q[i];
        r[i] = rho * u;
        if (d1) d1[i] = drho * u + rho * du;
        if (d2) d2[i] = d2rho * u + 2 * drho * du - rho * u;
    }
}

static double dot3(const double a[3], const double b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static double squared_gap(const conic *a, const conic *b, double f1, double f2) {
    double r1[3], r2[3];
    conic_point(a, f1, r1, NULL, NULL);
    conic_point(b, f2, r2, NULL, NULL);
    const double d[3] = {r1[0] - r2[0], r1[1] - r2[1], r1[2] - r2[2]};
    return dot3(d, d);
}

static double clamp_anomaly(const conic *c, double f) {
    if (c->e < 1) return f;
    return fmax(-c->fmax, fmin(c->fmax, f));
}

/* Newton on the gradient of the squared distance, with backtracking. */
static double polish(const conic *a, const conic *b, double *f1, double *f2) {
    double g = squared_gap(a, b, *f1, *f2);
    for (int it = 0; it < 60; ++it) {
        double r1[3], t1[3], s1[3], r2[3], t2[3], s2[3];
        conic_point(a, *f1, r1, t1, s1);
        conic_point(b, *f2, r2, t2, s2);
        const double d[3] = {r1[0] - r2[0], r1[1] - r2[1], r1[2] - r2[2]};
        /* Half the gradient and half the Hessian of |d|^2. */
        const double g1 = dot3(d, t1), g2 = -dot3(d, t2);
        const double h11 = dot3(t1, t1) + dot3(d, s1), h22 = dot3(t2, t2) - dot3(d, s2);
        const double h12 = -dot3(t1, t2);
        const double det = h11 * h22 - h12 * h12;
        double x, y;
        if (det > 0 && h11 > 0) {
            x = -(h22 * g1 - h12 * g2) / det;
            y = -(h11 * g2 - h12 * g1) / det;
        } else {
            /* Not convex here: a gradient step scaled to the curvature. */
            const double scale = fmax(fabs(h11) + fabs(h12), fabs(h22) + fabs(h12));
            if (!(scale > 0)) break;
            x = -g1 / scale;
            y = -g2 / scale;
        }
        double step = 1, best = g, n1 = *f1, n2 = *f2;
        for (int k = 0; k < 30; ++k, step *= 0.5) {
            const double c1 = clamp_anomaly(a, *f1 + step * x), c2 = clamp_anomaly(b, *f2 + step * y);
            const double gn = squared_gap(a, b, c1, c2);
            if (gn <= best) { best = gn; n1 = c1; n2 = c2; break; }
        }
        const double moved = fabs(n1 - *f1) + fabs(n2 - *f2);
        *f1 = n1;
        *f2 = n2;
        g = best;
        if (moved < 1e-15) break;
    }
    return g;
}

enum { MOID_GRID = 720, MOID_MINIMA = 16 };

/* MOID of two conics: out[0] distance (AU), out[1], out[2] the true
 * anomalies (degrees) at the closest points, out[3] the number of distinct
 * local minima, out[4] the second least of them (AU; NaN when only one). */
static int moid(const conic *a, const conic *b, double out[5]) {
    const int n = MOID_GRID;
    float (*grid)[MOID_GRID] = malloc(sizeof(float[MOID_GRID][MOID_GRID]));
    if (!grid) return VV_INVALID;
    double fa[MOID_GRID], fb[MOID_GRID];
    for (int i = 0; i < n; ++i) {
        fa[i] = a->e < 1 ? i * 2 * VV_PI / n : -a->fmax + 2 * a->fmax * i / (n - 1);
        fb[i] = b->e < 1 ? i * 2 * VV_PI / n : -b->fmax + 2 * b->fmax * i / (n - 1);
    }
    double pb[MOID_GRID][3];
    for (int j = 0; j < n; ++j) conic_point(b, fb[j], pb[j], NULL, NULL);
    for (int i = 0; i < n; ++i) {
        double r[3];
        conic_point(a, fa[i], r, NULL, NULL);
        for (int j = 0; j < n; ++j) {
            const double dx = r[0] - pb[j][0], dy = r[1] - pb[j][1], dz = r[2] - pb[j][2];
            grid[i][j] = (float)(dx * dx + dy * dy + dz * dz);
        }
    }
    /* Local minima of the grid (periodic for ellipses). */
    double found[MOID_MINIMA][3];
    int count = 0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            const float v = grid[i][j];
            int minimum = 1;
            for (int di = -1; di <= 1 && minimum; ++di)
                for (int dj = -1; dj <= 1; ++dj) {
                    if (!di && !dj) continue;
                    int ii = i + di, jj = j + dj;
                    if (a->e < 1) ii = (ii + n) % n;
                    else if (ii < 0 || ii >= n) continue;
                    if (b->e < 1) jj = (jj + n) % n;
                    else if (jj < 0 || jj >= n) continue;
                    /* Ties: keep the first of equal cells only. */
                    if (grid[ii][jj] < v || (grid[ii][jj] == v && (ii < i || (ii == i && jj < j)))) {
                        minimum = 0;
                        break;
                    }
                }
            if (!minimum) continue;
            double f1 = fa[i], f2 = fb[j];
            const double g = polish(a, b, &f1, &f2);
            /* Merge minima that polish to the same point. */
            int same = -1;
            for (int k = 0; k < count; ++k) {
                const double d1 = fabs(remainder(found[k][1] - f1, 2 * VV_PI));
                const double d2 = fabs(remainder(found[k][2] - f2, 2 * VV_PI));
                if (d1 < 1e-6 && d2 < 1e-6) { same = k; break; }
            }
            if (same >= 0) {
                if (g < found[same][0]) { found[same][0] = g; found[same][1] = f1; found[same][2] = f2; }
                continue;
            }
            if (count < MOID_MINIMA) {
                found[count][0] = g;
                found[count][1] = f1;
                found[count][2] = f2;
                ++count;
            } else {
                int worst = 0;
                for (int k = 1; k < count; ++k)
                    if (found[k][0] > found[worst][0]) worst = k;
                if (g < found[worst][0]) {
                    found[worst][0] = g; found[worst][1] = f1; found[worst][2] = f2;
                }
            }
        }
    free(grid);
    if (!count) return VV_INVALID;
    int best = 0;
    for (int k = 1; k < count; ++k)
        if (found[k][0] < found[best][0]) best = k;
    double second = NAN;
    for (int k = 0; k < count; ++k)
        if (k != best && (isnan(second) || found[k][0] < second)) second = found[k][0];
    out[0] = sqrt(found[best][0]);
    out[1] = vv_wrap(found[best][1] / VV_RAD);
    out[2] = vv_wrap(found[best][2] / VV_RAD);
    if (a->e >= 1) out[1] = vv_signed_angle(out[1]);
    if (b->e >= 1) out[2] = vv_signed_angle(out[2]);
    out[3] = count;
    out[4] = isnan(second) ? NAN : sqrt(second);
    return VV_OK;
}

VV_EXPORT int vv_moid_elements(double q1, double e1, double i1, double node1, double peri1,
                               double q2, double e2, double i2, double node2, double peri2,
                               double out[5]) {
    conic a, b;
    if (!out || conic_from_elements(q1, e1, i1, node1, peri1, &a) ||
        conic_from_elements(q2, e2, i2, node2, peri2, &b))
        return VV_INVALID;
    return moid(&a, &b, out);
}

/* Osculating heliocentric conic using the Sun's GM alone, as JPL does
 * for MOID comparisons. */
static int planet_conic(int target, double tt, conic *c) {
    if (!(target == VV_EARTH || (target >= VV_MERCURY && target <= VV_PLUTO))) return VV_INVALID;
    double r[3], v[3];
    if (vv_encounter_state_j2000(tt, target, r, v)) return VV_INVALID;
    return conic_from_state(r, v, gauss * gauss, c);
}

VV_EXPORT int vv_moid(int body, int target, double tt, double out[5]) {
    conic a, b;
    double r[3], v[3];
    if (!out || !isfinite(tt) || vv_minor_helio_j2000(tt, body, r, v) ||
        conic_from_state(r, v, gauss * gauss, &a) || planet_conic(target, tt, &b))
        return VV_INVALID;
    return moid(&a, &b, out);
}
