/* The coefficient data packs: loaded from files or callers' buffers, or
 * compiled into the library (VV_EMBED_DATA). Format, little-endian:
 * "VVDATA01", u32 channel count, u32 reserved, then per channel a 48-byte
 * NUL-padded name and u64 offset and size from the start of the pack, then
 * the channel blobs (start and stride as f64, record count and terms as
 * u32, then i32 Chebyshev coefficients).
 *
 * Bit 0 of the reserved word marks an integrity trailer as the last 48
 * bytes: "VVSUM001", u64 length covered (the bytes before the trailer) and
 * the SHA-256 of those bytes. Earlier engines ignore both, so sealed packs stay loadable by them. A flagged
 * pack without its trailer (truncated) is rejected at load; the digest
 * itself is checked by vv_data_verify, or at load under vv_set_data_check. */
#if !defined(_WIN32) && !defined(__wasi__) && !defined(__EMSCRIPTEN__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "internal.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "channels.h"

#if defined(_WIN32)
#include <windows.h>
#elif !defined(__wasi__)
#include <fcntl.h>
#if defined(VV_GUARDED_UNIT)
#include <pthread.h>
#endif
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#if defined(VV_EMBED_DATA)
extern const unsigned char vv_embedded_pack[];
extern const size_t vv_embedded_pack_size;
#endif

/* Several packs may be loaded at once (for example the 1550-2650 core
 * and DE441 extension packs); each channel then has one blob per pack and
 * vv_curve picks the one covering the date. */
enum { MAX_PACKS = 64 };
static struct pack {
    const unsigned char *data;
    size_t size;
    int owned;      /* 0 caller's, 1 malloc, 2 mmap */
    int checked;    /* 1 when an integrity trailer is present */
} packs[MAX_PACKS];
static int data_check = VV_DATA_CHECK_NONE;
static int pack_count;
static const unsigned char *channel_blobs[CH_COUNT][MAX_PACKS];
static int blob_count[CH_COUNT];
static int tried_default;

static uint64_t read_u64(const unsigned char *p) {
    uint64_t v = 0;
    for (int i = 7; i >= 0; --i) v = v << 8 | p[i];
    return v;
}

static uint32_t read_u32le(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static double read_f64le(const unsigned char *p) {
    const uint64_t bits = read_u64(p);
    double v;
    memcpy(&v, &bits, sizeof v);
    return v;
}

static void free_pack(const unsigned char *data, size_t size, int owned) {
    if (owned == 1) free((void *)data);
#if defined(_WIN32)
    if (owned == 2) UnmapViewOfFile(data);
    (void)size;
#elif !defined(__wasi__)
    if (owned == 2) munmap((void *)data, size);
#else
    (void)size;
#endif
}

enum { TRAILER = 48 };

/* 1 with a trailer, 0 without one, -1 when flagged and missing. */
static int trailer(const unsigned char *data, size_t size) {
    if (!(read_u32le(data + 12) & 1)) return 0;
    if (size < 16 + TRAILER) return -1;
    const unsigned char *t = data + size - TRAILER;
    return memcmp(t, "VVSUM001", 8) == 0 && read_u64(t + 8) == size - TRAILER ? 1 : -1;
}

static int digest_matches(const unsigned char *data, size_t size) {
    unsigned char digest[32];
    vv_sha256(data, size - TRAILER, digest);
    return memcmp(digest, data + size - TRAILER + 16, 32) == 0;
}

static void release(void) {
    for (int i = 0; i < pack_count; ++i) free_pack(packs[i].data, packs[i].size, packs[i].owned);
    pack_count = 0;
    memset(blob_count, 0, sizeof(blob_count));
}

/* Validate and index the entire pack before changing the active data. */
static int attach(const unsigned char *data, size_t size, int owned, int replace) {
    if (!data || size < 16 || memcmp(data, "VVDATA01", 8) != 0) return VV_INVALID;
    if (!replace && pack_count == MAX_PACKS) return VV_INVALID;
    const int sealed = trailer(data, size);
    if (sealed < 0 || (sealed == 0 && data_check == VV_DATA_CHECK_REQUIRED)) return VV_INVALID;
    if (sealed) size -= TRAILER;    /* channels must lie before the trailer */
    const uint32_t count = read_u32le(data + 8);
    const uint64_t directory_end = 16 + (uint64_t)count * 64;
    if (!count || count > 100000 || directory_end > size) return VV_INVALID;
    const unsigned char *found[CH_COUNT] = {0};
    for (uint32_t i = 0; i < count; ++i) {
        const unsigned char *entry = data + 16 + (size_t)i * 64;
        char name[49];
        memcpy(name, entry, 48);
        name[48] = 0;
        const uint64_t offset = read_u64(entry + 48), length = read_u64(entry + 56);
        if (offset < directory_end || offset > size || length > size - offset || length < 24)
            return VV_INVALID;
        const unsigned char *blob = data + offset;
        const uint64_t records = read_u32le(blob + 16), terms = read_u32le(blob + 20);
        const double start = read_f64le(blob), interval = read_f64le(blob + 8);
        if (!records || !terms || !isfinite(start) || !(interval > 0) ||
            !isfinite(start + interval * records) || records * terms > (length - 24) / 4)
            return VV_INVALID;
        for (int c = 0; c < CH_COUNT; ++c)
            if (strcmp(name, vv_channel_names[c]) == 0) found[c] = blob;
    }
    /* Cartesian Earth coordinates are one set from one kernel and grid. */
    const unsigned char *earth = found[CH_neo_earth_x_coarse];
    for (int c = CH_neo_earth_x_coarse; c <= CH_neo_earth_z_residual; ++c) {
        const unsigned char *part = found[c];
        if ((earth != NULL) != (part != NULL) || (earth && memcmp(earth, part, 24)))
            return VV_INVALID;
    }
    /* Each optional Cartesian triplet must resolve to a single grid. */
    for (int c = CH_inner_earth_x; c <= CH_inner_mars_x; c += 3) {
        for (int i = 1; i < 3; ++i) {
            if ((found[c] != NULL) != (found[c+i] != NULL) ||
                (found[c] && memcmp(found[c], found[c+i], 24))) return VV_INVALID;
        }
    }
    /* Coarse XYZ and its correction must cover identical records. */
    for (int c = CH_prec_earth_x; c <= CH_prec_moon_x; c += 6) {
        for (int i = 1; i < 6; ++i) {
            const unsigned char *part = found[c + i];
            if ((found[c] != NULL) != (part != NULL) ||
                (part && memcmp(found[c], part, 24))) return VV_INVALID;
        }
    }
    if (sealed && data_check != VV_DATA_CHECK_NONE && !digest_matches(data, size + TRAILER))
        return VV_INVALID;
    if (replace) release();
    packs[pack_count++] = (struct pack){data, size + (sealed ? TRAILER : 0), owned, sealed};
    for (int c = 0; c < CH_COUNT; ++c)
        if (found[c]) channel_blobs[c][blob_count[c]++] = found[c];
    return VV_OK;
}

static int open_pack(const char *path, int replace) {
    if (!path) return VV_INVALID;
#if defined(_WIN32)
    /* A read-only view: pages load on first use and are shared between
     * processes, as with mmap. */
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return VV_INVALID;
    LARGE_INTEGER length;
    if (!GetFileSizeEx(file, &length) || length.QuadPart <= 0 ||
        (unsigned long long)length.QuadPart > (size_t)-1) {
        CloseHandle(file);
        return VV_INVALID;
    }
    HANDLE mapping = CreateFileMappingA(file, NULL, PAGE_READONLY, 0, 0, NULL);
    CloseHandle(file);
    if (!mapping) return VV_INVALID;
    const unsigned char *view = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
    CloseHandle(mapping);    /* the view keeps the mapping open */
    if (!view) return VV_INVALID;
    const int status = attach(view, (size_t)length.QuadPart, 2, replace);
    if (status) UnmapViewOfFile(view);
    return status;
#elif !defined(__wasi__)
    const int fd = open(path, O_RDONLY);
    if (fd < 0) return VV_INVALID;
    struct stat st;
    if (fstat(fd, &st) != 0 || st.st_size <= 0) { close(fd); return VV_INVALID; }
    void *map = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (map == MAP_FAILED) return VV_INVALID;
    const int status = attach(map, (size_t)st.st_size, 2, replace);
    if (status) munmap(map, (size_t)st.st_size);
    return status;
#else
    FILE *file = fopen(path, "rb");
    if (!file) return VV_INVALID;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return VV_INVALID; }
    const long size = ftell(file);
    rewind(file);
    unsigned char *buffer = size > 0 ? malloc((size_t)size) : NULL;
    const int ok = buffer && fread(buffer, 1, (size_t)size, file) == (size_t)size;
    fclose(file);
    if (!ok) { free(buffer); return VV_INVALID; }
    const int status = attach(buffer, (size_t)size, 1, replace);
    if (status) free(buffer);
    return status;
#endif
}

VV_EXPORT int vv_load_data_memory(const void *data, size_t size) {
    const int status = attach(data, size, 0, 1);
    if (status == VV_OK) {
        tried_default = 1;
        vv_invalidate_orbit_cache();
    }
    return status;
}

VV_EXPORT int vv_load_data(const char *path) {
    const int status = open_pack(path, 1);
    if (status == VV_OK) {
        tried_default = 1;
        vv_invalidate_orbit_cache();
    }
    return status;
}

VV_EXPORT int vv_add_data(const char *path) {
    if (!pack_count && !tried_default) vv_data_loaded();
    tried_default = 1;
    const int status = open_pack(path, 0);
    if (status == VV_OK) vv_invalidate_orbit_cache();
    return status;
}

VV_EXPORT int vv_add_data_memory(const void *data, size_t size) {
    if (!pack_count && !tried_default) vv_data_loaded();
    tried_default = 1;
    const int status = attach(data, size, 0, 0);
    if (status == VV_OK) vv_invalidate_orbit_cache();
    return status;
}

VV_EXPORT void vv_unload_data(void) {
    release();
    vv_invalidate_orbit_cache();
}

/* Without an explicit load: the embedded pack if built in, else the file
 * named by VISHWAMITRA_VEDH_DATA. */
static void load_default_once(void) {
#if defined(VV_EMBED_DATA)
    if (attach(vv_embedded_pack, vv_embedded_pack_size, 0, 0) == VV_OK) return;
#endif
    const char *path = getenv("VISHWAMITRA_VEDH_DATA");
    if (path && *path) open_pack(path, 0);
}

/* The default pack loads once even when several threads make their first
 * call together: one thread loads while the others wait for it. */
#if defined(_MSC_VER)
#include <windows.h>
static volatile LONG default_state;   /* 0 not started, 1 loading, 2 done */
#define STATE_LOAD() InterlockedCompareExchange(&default_state, 0, 0)
#define STATE_CLAIM() (InterlockedCompareExchange(&default_state, 1, 0) == 0)
#define STATE_DONE() InterlockedExchange(&default_state, 2)
#define PAUSE() Sleep(0)
#elif defined(__wasi__) || defined(__EMSCRIPTEN__)
static int default_state;
#define STATE_LOAD() default_state
#define STATE_CLAIM() (default_state == 0 ? (default_state = 1) : 0)
#define STATE_DONE() (default_state = 2)
#define PAUSE() ((void)0)
#else
static int default_state;
#define STATE_LOAD() __atomic_load_n(&default_state, __ATOMIC_ACQUIRE)
#define STATE_CLAIM() __extension__({ int expected = 0; \
    __atomic_compare_exchange_n(&default_state, &expected, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); })
#define STATE_DONE() __atomic_store_n(&default_state, 2, __ATOMIC_RELEASE)
#if defined(__x86_64__) || defined(__i386__)
#define PAUSE() __builtin_ia32_pause()
#else
#define PAUSE() ((void)0)
#endif
#endif

static void load_default(void) {
    if (STATE_LOAD() == 2) return;
    if (STATE_CLAIM()) {
        if (!pack_count && !tried_default) load_default_once();
        tried_default = 1;
        STATE_DONE();
        return;
    }
    while (STATE_LOAD() != 2) PAUSE();
}

VV_EXPORT int vv_data_loaded(void) {
    load_default();
    return pack_count > 0;
}

static int covers(const unsigned char *blob, double jd) {
    const double start = read_f64le(blob), interval = read_f64le(blob + 8);
    const double record = (jd - start) / interval;
    return record >= 0 && record < read_u32le(blob + 16);
}

int vv_channel_loaded(int channel) {
    /* Precision selection must wait for concurrent first-use loading. */
    load_default();
    return channel >= 0 && channel < CH_COUNT && blob_count[channel] != 0;
}

const unsigned char *vv_channel_data(int channel, double jd) {
    load_default();
    if (channel < 0 || channel >= CH_COUNT) return NULL;
    for (int i = 0; i < blob_count[channel]; ++i)
        if (covers(channel_blobs[channel][i], jd)) return channel_blobs[channel][i];
    return NULL;
}

VV_EXPORT int vv_data_range(double *first, double *last) {
    if (!first || !last) return VV_INVALID;
    if (!vv_data_loaded() || blob_count[CH_moon] == 0) return VV_NO_EVENT;
    /* The span covered without gaps around the first pack's Moon channel. */
    const int n = blob_count[CH_moon];
    double lo = read_f64le(channel_blobs[CH_moon][0]);
    double hi = lo + read_f64le(channel_blobs[CH_moon][0] + 8) *
                         read_u32le(channel_blobs[CH_moon][0] + 16);
    for (int grown = 1; grown;) {
        grown = 0;
        for (int i = 0; i < n; ++i) {
            const unsigned char *b = channel_blobs[CH_moon][i];
            const double s = read_f64le(b), e = s + read_f64le(b + 8) * read_u32le(b + 16);
            if (s < lo && e >= lo) { lo = s; grown = 1; }
            if (e > hi && s <= hi) { hi = e; grown = 1; }
        }
    }
    *first = lo;
    *last = hi;
    return VV_OK;
}

VV_EXPORT int vv_set_data_check(int mode) {
    if (mode < VV_DATA_CHECK_NONE || mode > VV_DATA_CHECK_REQUIRED) return VV_INVALID;
    data_check = mode;
    return VV_OK;
}

VV_EXPORT int vv_data_pack_count(void) {
    load_default();
    return pack_count;
}

VV_EXPORT int vv_data_pack_info(int index, double out[6]) {
    if (!out || index < 0 || index >= vv_data_pack_count()) return VV_INVALID;
    const struct pack *p = &packs[index];
    const uint32_t count = read_u32le(p->data + 8);
    double first = INFINITY, last = -INFINITY;
    for (uint32_t i = 0; i < count; ++i) {
        const unsigned char *blob = p->data + read_u64(p->data + 16 + (size_t)i * 64 + 48);
        const double start = read_f64le(blob);
        const double end = start + read_f64le(blob + 8) * read_u32le(blob + 16);
        if (start < first) first = start;
        if (end > last) last = end;
    }
    out[0] = (double)p->size;
    out[1] = count;
    out[2] = first;
    out[3] = last;
    out[4] = p->checked;
    out[5] = p->owned;
    return VV_OK;
}

VV_EXPORT int vv_data_verify(int index) {
    if (index < 0 || index >= vv_data_pack_count()) return VV_INVALID;
    const struct pack *p = &packs[index];
    if (!p->checked) return VV_NO_EVENT;
    return digest_matches(p->data, p->size) ? VV_OK : VV_INVALID;
}

VV_EXPORT const char *vv_version(void) {
    return VV_VERSION_STRING;
}

/* Keep every public calculation on a single version of the process data.
 * Native writers wait for readers before releasing files or caller buffers.
 * Internal calls go straight to the implementation and never reacquire. */
#if defined(VV_GUARDED_UNIT)
#if defined(_WIN32)
static SRWLOCK data_lock = SRWLOCK_INIT;
static void data_read_lock(void) { AcquireSRWLockShared(&data_lock); }
static void data_read_unlock(void) { ReleaseSRWLockShared(&data_lock); }
static void data_write_lock(void) { AcquireSRWLockExclusive(&data_lock); }
static void data_write_unlock(void) { ReleaseSRWLockExclusive(&data_lock); }
#else
static pthread_rwlock_t data_lock = PTHREAD_RWLOCK_INITIALIZER;
static void data_read_lock(void) { pthread_rwlock_rdlock(&data_lock); }
static void data_read_unlock(void) { pthread_rwlock_unlock(&data_lock); }
static void data_write_lock(void) { pthread_rwlock_wrlock(&data_lock); }
static void data_write_unlock(void) { pthread_rwlock_unlock(&data_lock); }
#endif
#define VV_DEFINE_GUARDS
#include "data_guard.inc"
#endif
