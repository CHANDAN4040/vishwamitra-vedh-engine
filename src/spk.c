/* Native NAIF DAF/SPK state evaluation. Kernel layout and interpolation
 * conventions follow the DAF and SPK Required Reading documents. */
#if !defined(_WIN32) && !defined(__ANDROID__)
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#endif

#include "internal.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __ANDROID__
#include <unistd.h>
#endif

enum { DAF_RECORD = 1024, DAF_WORD = 8, SPK_SUMMARY = 40, SPK_BATCH = 64 };

typedef struct {
    FILE *file;
    const unsigned char *bytes;
    uint64_t size;
    int big_endian;
} spk_source;

typedef struct {
    int target, center, frame, type;
    uint64_t first_word, last_word;
    const spk_source *source;
} spk_segment;

typedef struct {
    spk_segment *segments;
    size_t count, capacity;
} spk_index;

typedef struct {
    int body;
    const spk_segment *edge;
} spk_link;

#if !defined(__wasi__) && !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
#ifdef _WIN32
#define spk_seek _fseeki64
#define spk_tell _ftelli64
#else
#define spk_seek fseeko
#define spk_tell ftello
#endif
#endif

static int read_at(const spk_source *src, uint64_t offset, void *buffer, size_t size) {
    if (offset > src->size || size > src->size - offset) return 0;
    if (src->bytes) {
        memcpy(buffer, src->bytes + (size_t)offset, size);
        return 1;
    }
#if defined(__wasi__) || defined(__EMSCRIPTEN__)
    return 0;
#elif defined(__ANDROID__)
    /* The Android API 21 stdio interface lacks the large-file seekers.
     * Descriptor I/O supports 64-bit offsets on the same ABI. */
    return pread64(fileno(src->file), buffer, size, (off64_t)offset) == (ssize_t)size;
#else
    return !spk_seek(src->file, (int64_t)offset, SEEK_SET) &&
           fread(buffer, 1, size, src->file) == size;
#endif
}

static uint32_t spk_u32(const spk_source *src, const unsigned char *raw) {
    uint32_t bits = 0;
    for (int i = 0; i < 4; ++i) bits = (bits << 8) | raw[src->big_endian ? i : 3 - i];
    return bits;
}

static int spk_id(const spk_source *src, const unsigned char *raw) {
    const uint32_t bits = spk_u32(src, raw);
    const int64_t signed_id = bits <= INT32_MAX ? bits : (int64_t)bits - INT64_C(4294967296);
    return (int)signed_id;
}

static double spk_double(const spk_source *src, const unsigned char *raw) {
    uint64_t bits = 0;
    for (int i = 0; i < DAF_WORD; ++i) bits = (bits << 8) | raw[src->big_endian ? i : DAF_WORD - 1 - i];
    double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

/* Read a bounded run of one-based DAF word addresses. */
static int spk_words(const spk_source *src, uint64_t address, size_t count, double *out) {
    unsigned char bytes[SPK_BATCH * DAF_WORD];
    if (address == 0 || count > SPK_BATCH ||
        !read_at(src, (address - 1) * DAF_WORD, bytes, count * DAF_WORD))
        return 0;
    for (size_t i = 0; i < count; ++i) {
        out[i] = spk_double(src, bytes + DAF_WORD * i);
        if (!isfinite(out[i])) return 0;
    }
    return 1;
}

static int to_word_count(double value, uint32_t limit, uint32_t *out) {
    if (!(value >= 0 && value <= limit) || value != floor(value)) return 0;
    *out = (uint32_t)value;
    return 1;
}

static int append_segment(spk_index *index, spk_segment segment) {
    if (index->count == index->capacity) {
        const size_t max_segments = SIZE_MAX / sizeof(segment);
        if (index->capacity >= max_segments / 2) return 0;
        const size_t count = index->capacity ? 2 * index->capacity : 16;
        spk_segment *entries = realloc(index->segments, count * sizeof(segment));
        if (!entries) return 0;
        index->segments = entries;
        index->capacity = count;
    }
    index->segments[index->count++] = segment;
    return 1;
}

static int index_kernel(spk_source *src, double et, spk_index *index) {
    static const unsigned char ftp[] = "FTPSTR:\r:\n:\r\n:\r\0:\201:\020\316:ENDFTP";
    unsigned char record[DAF_RECORD];
    if (sizeof(double) != DAF_WORD || src->size % DAF_RECORD ||
        !read_at(src, 0, record, sizeof(record)) || memcmp(record, "DAF/SPK ", 8) ||
        memcmp(record + 699, ftp, sizeof(ftp) - 1))
        return 0;
    if (!memcmp(record + 88, "BIG-IEEE", 8)) src->big_endian = 1;
    else if (memcmp(record + 88, "LTL-IEEE", 8)) return 0;
    if (spk_u32(src, record + 8) != 2 || spk_u32(src, record + 12) != 6) return 0;

    uint32_t current = spk_u32(src, record + 76), previous = 0;
    const uint32_t last = spk_u32(src, record + 80);
    const uint32_t free_word = spk_u32(src, record + 84);
    const uint32_t record_count = (uint32_t)(src->size / DAF_RECORD < INT32_MAX ?
                                           src->size / DAF_RECORD : INT32_MAX);
    if (current < 2 || last < 2 || free_word < 129 || free_word > INT32_MAX ||
        free_word - 1 > src->size / DAF_WORD)
        return 0;
    for (uint32_t visited = 0; current != 0; ++visited) {
        uint32_t next, back, count;
        /* Every summary is followed by a full name record. */
        if (visited >= record_count || current < 2 || current >= record_count ||
            !read_at(src, (uint64_t)(current - 1) * DAF_RECORD, record, sizeof(record)) ||
            !to_word_count(spk_double(src, record), record_count, &next) ||
            !to_word_count(spk_double(src, record + 8), record_count, &back) ||
            !to_word_count(spk_double(src, record + 16), 25, &count) || back != previous)
            return 0;
        for (uint32_t i = 0; i < count; ++i) {
            const unsigned char *entry = record + 24 + SPK_SUMMARY * i;
            const double start = spk_double(src, entry), end = spk_double(src, entry + 8);
            const spk_segment seg = {spk_id(src, entry + 16), spk_id(src, entry + 20),
                                     spk_id(src, entry + 24), spk_id(src, entry + 28),
                                     spk_u32(src, entry + 32), spk_u32(src, entry + 36), src};
            if (!isfinite(start) || !isfinite(end) || start > end || seg.first_word < 129 ||
                seg.last_word < seg.first_word || seg.last_word >= free_word)
                return 0;
            if (et >= start && et <= end && !append_segment(index, seg)) return 0;
        }
        previous = current;
        current = next;
    }
    return previous == last;
}

/* Clenshaw evaluation, with the first derivative propagated through the
 * same recurrence when requested. Read coefficients backwards in blocks. */
static int chebyshev(const spk_source *src, uint64_t first, uint32_t count, double t,
                     double *value, double *derivative) {
    double b1 = 0, b2 = 0, d1 = 0, d2 = 0;
    double words[SPK_BATCH];
    uint32_t remaining = count;
    while (remaining > 1) {
        const uint32_t take = remaining - 1 < SPK_BATCH ? remaining - 1 : SPK_BATCH;
        remaining -= take;
        if (!spk_words(src, first + remaining, take, words)) return 0;
        for (uint32_t i = take; i > 0; --i) {
            const double b = 2 * t * b1 - b2 + words[i - 1];
            const double d = derivative ? 2 * b1 + 2 * t * d1 - d2 : 0;
            b2 = b1;
            b1 = b;
            d2 = d1;
            d1 = d;
        }
    }
    if (!spk_words(src, first, 1, words)) return 0;
    *value = t * b1 - b2 + words[0];
    if (derivative) *derivative = b1 + t * d1 - d2;
    return 1;
}

static int evaluate_chebyshev(const spk_source *src, const spk_segment *seg, double et, double state[6]) {
    const int components = seg->type == 2 ? 3 : 6;
    const uint64_t length = seg->last_word - seg->first_word + 1;
    uint32_t record_size, records;
    double tail[4], interval[2];
    if (length < 4 || !spk_words(src, seg->last_word - 3, 4, tail) ||
        tail[1] <= 0 || !to_word_count(tail[2], INT32_MAX, &record_size) ||
        !to_word_count(tail[3], INT32_MAX, &records) || !records ||
        record_size < (uint32_t)(2 + components) || (record_size - 2) % (uint32_t)components ||
        (uint64_t)record_size * records + 4 != length)
        return 0;
    const double number = (et - tail[0]) / tail[1];
    if (!(number >= 0 && number <= records)) return 0;
    const uint32_t index = number == records ? records - 1 : (uint32_t)number;
    const uint64_t first = seg->first_word + (uint64_t)index * record_size;
    if (!spk_words(src, first, 2, interval) || interval[1] <= 0) return 0;
    const double t = (et - interval[0]) / interval[1];
    if (fabs(t) > 1.000000001) return 0;
    const uint32_t count = (record_size - 2) / (uint32_t)components;
    for (int axis = 0; axis < components; ++axis) {
        double *derivative = seg->type == 2 ? state + axis + 3 : NULL;
        if (!chebyshev(src, first + 2 + (uint64_t)axis * count, count, t, state + axis, derivative))
            return 0;
        if (derivative) *derivative /= interval[1];
    }
    return 1;
}

/* Extended modified difference arrays use an epoch directory followed by
 * the dimension and record count. Search the full epoch table directly. */
static int evaluate_mda(const spk_source *src, const spk_segment *seg, double et, double state[6]) {
    enum { MAX_DIM = 25, MAX_LINE = 4 * MAX_DIM + 11 };
    double trailer[2], line[MAX_LINE];
    uint32_t dimension, records;
    const uint64_t length = seg->last_word - seg->first_word + 1;
    if (length < 2 || !spk_words(src, seg->last_word - 1, 2, trailer) ||
        !to_word_count(trailer[0], MAX_DIM, &dimension) || !dimension ||
        !to_word_count(trailer[1], INT32_MAX, &records) || !records)
        return 0;
    const uint32_t stride = 4 * dimension + 11;
    const uint64_t epochs = seg->first_word + (uint64_t)stride * records;
    if ((uint64_t)(stride + 1) * records + records / 100 + 2 != length) return 0;
    uint32_t lo = 0, hi = records;
    while (lo < hi) {
        const uint32_t middle = lo + (hi - lo) / 2;
        double epoch;
        if (!spk_words(src, epochs + middle, 1, &epoch)) return 0;
        if (epoch < et) lo = middle + 1;
        else hi = middle;
    }
    if (lo == records) return 0;
    const uint64_t first = seg->first_word + (uint64_t)lo * stride;
    for (uint32_t done = 0; done < stride;) {
        const uint32_t take = stride - done < SPK_BATCH ? stride - done : SPK_BATCH;
        if (!spk_words(src, first + done, take, line + done)) return 0;
        done += take;
    }
    uint32_t integration, order[3];
    const double *order_words = line + 4 * dimension + 7;
    if (!to_word_count(*order_words, dimension + 2, &integration) || integration < 3) return 0;
    for (int axis = 0; axis < 3; ++axis)
        if (!to_word_count(order_words[axis + 1], dimension, &order[axis]) || order[axis] >= integration)
            return 0;

    const double delta = et - line[0];
    const int terms = (int)integration - 2;
    double f[MAX_DIM], g[MAX_DIM], weight[MAX_DIM + 2];
    double shifted = delta;
    for (int i = 0; i < terms; ++i) {
        const double step = line[i + 1];
        if (step == 0) return 0;
        f[i] = shifted / step;
        g[i] = delta / step;
        shifted = delta + step;
    }
    for (uint32_t i = 0; i < integration; ++i) weight[i] = 1.0 / (i + 1);
    for (int level = terms; level >= 1; --level)
        for (int i = 0; i <= terms - level; ++i) {
            const int k = i + level + 1;
            weight[k] = f[i] * weight[k - 1] - g[i] * weight[k];
        }
    for (int derivative = 0; derivative <= 1; ++derivative) {
        if (derivative)
            for (int i = 0; i < terms; ++i)
                weight[i + 1] = f[i] * weight[i] - g[i] * weight[i + 1];
        for (int axis = 0; axis < 3; ++axis) {
            const double pos = line[dimension + 1 + 2 * axis];
            const double vel = line[dimension + 2 + 2 * axis];
            const double *coeff = line + dimension + 7 + dimension * (uint32_t)axis;
            double sum = 0;
            for (uint32_t j = order[axis]; j > 0; --j)
                sum += coeff[j - 1] * weight[j - (uint32_t)derivative];
            state[3 * derivative + axis] = derivative ? vel + delta * sum :
                                                        pos + delta * (vel + delta * sum);
        }
    }
    return 1;
}

static const spk_segment *lookup(const spk_index *idx, int body) {
    /* The last segment covering a target at this epoch has priority. */
    for (size_t i = idx->count; i > 0; --i)
        if (idx->segments[i - 1].target == body) return idx->segments + i - 1;
    return NULL;
}

static size_t chain(const spk_index *idx, int body, spk_link *links, int *cyclic) {
    size_t len = 0;
    *cyclic = 0;
    while (len <= idx->count) {
        for (size_t i = 0; i < len; ++i)
            if (links[i].body == body) {
                *cyclic = 1;
                return len;
            }
        const spk_segment *edge = lookup(idx, body);
        links[len++] = (spk_link){body, edge};
        if (!edge) break;
        body = edge->center;
    }
    return len;
}

static int accumulate(const spk_link *links, size_t count,
                      double et, double sign, double state[6]) {
    for (size_t i = 0; i < count; ++i) {
        const spk_segment *seg = links[i].edge;
        double local[6];
        if (!seg || seg->frame != 1) return 0;
        if (seg->type == 2 || seg->type == 3) {
            if (!evaluate_chebyshev(seg->source, seg, et, local)) return 0;
        } else if (seg->type == 21) {
            if (!evaluate_mda(seg->source, seg, et, local)) return 0;
        } else return 0;
        for (int axis = 0; axis < 6; ++axis) {
            state[axis] += sign * local[axis];
            if (!isfinite(state[axis])) return 0;
        }
    }
    return 1;
}

static int resolve_state(const spk_index *idx, int target, int center,
                         double et, double out[6]) {
    if (target == center) {
        for (int i = 0; i < 6; ++i) out[i] = 0;
        return VV_OK;
    }
    if (idx->count >= SIZE_MAX / (2 * sizeof(spk_link))) return VV_INVALID;
    spk_link *paths = malloc(2 * (idx->count + 1) * sizeof(*paths));
    if (!paths) return VV_INVALID;
    spk_link *observer = paths + idx->count + 1;
    int target_cycle, observer_cycle;
    const size_t ntarget = chain(idx, target, paths, &target_cycle);
    const size_t nobserver = chain(idx, center, observer, &observer_cycle);
    int status = target_cycle || observer_cycle ? VV_INVALID : VV_NO_EVENT;
    for (size_t c = 0; c < nobserver; ++c)
        for (size_t t = 0; t < ntarget; ++t)
            if (observer[c].body == paths[t].body) {
                double state[6] = {0};
                status = VV_INVALID;
                if (accumulate(paths, t, et, 1, state) &&
                    accumulate(observer, c, et, -1, state)) {
                    memcpy(out, state, sizeof(state));
                    status = VV_OK;
                }
                free(paths);
                return status;
            }
    free(paths);
    return status;
}

static int read_states(spk_source *sources, size_t count, int target, int center,
                       double et, double out[6]) {
    spk_index index = {0};
    size_t i = 0;
    /* Index in input order so the reverse lookup selects later kernels first. */
    while (i < count && index_kernel(&sources[i], et, &index)) ++i;
    const int status = i == count ? resolve_state(&index, target, center, et, out)
                                  : VV_INVALID;
    free(index.segments);
    return status;
}

VV_EXPORT int vv_spk_state_files(const char *const *paths, size_t count, int target,
                                int center, double et, double out[6]) {
    if (!paths || !count || !out || !isfinite(et) ||
        count > SIZE_MAX / sizeof(spk_source)) return VV_INVALID;
#if defined(__wasi__) || defined(__EMSCRIPTEN__)
    (void)target;
    (void)center;
    return VV_INVALID;
#else
    spk_source single;
    spk_source *sources = count == 1 ? &single : malloc(count * sizeof(*sources));
    if (!sources) return VV_INVALID;

    size_t opened = 0;
    while (opened < count) {
        if (!paths[opened]) break;
        FILE *file = fopen(paths[opened], "rb");
        if (!file) break;
#ifdef __ANDROID__
        const int64_t size = lseek64(fileno(file), 0, SEEK_END);
#else
        const int64_t size = spk_seek(file, 0, SEEK_END) ? -1 : spk_tell(file);
#endif
        if (size <= 0) {
            fclose(file);
            break;
        }
        sources[opened++] = (spk_source){file, NULL, (uint64_t)size, 0};
    }

    const int status = opened == count ? read_states(sources, count, target, center, et, out)
                                       : VV_INVALID;
    for (size_t i = 0; i < opened; ++i) fclose(sources[i].file);
    if (sources != &single) free(sources);
    return status;
#endif
}

VV_EXPORT int vv_spk_state_buffers(const void *const *buffers, const size_t *sizes,
                                  size_t count, int target, int center, double et,
                                  double out[6]) {
    if (!buffers || !sizes || !count || !out || !isfinite(et) ||
        count > SIZE_MAX / sizeof(spk_source)) return VV_INVALID;
    spk_source single;
    spk_source *sources = count == 1 ? &single : malloc(count * sizeof(*sources));
    if (!sources) return VV_INVALID;

    size_t i = 0;
    while (i < count && buffers[i] && sizes[i]) {
        sources[i] = (spk_source){NULL, buffers[i], sizes[i], 0};
        ++i;
    }
    const int status = i == count ? read_states(sources, count, target, center, et, out)
                                  : VV_INVALID;
    if (sources != &single) free(sources);
    return status;
}

VV_EXPORT int vv_spk_state(const char *path, int target, int center, double et, double out[6]) {
    return vv_spk_state_files(&path, 1, target, center, et, out);
}

VV_EXPORT int vv_spk_state_memory(const void *data, size_t size, int target, int center,
                                 double et, double out[6]) {
    return vv_spk_state_buffers(&data, &size, 1, target, center, et, out);
}
