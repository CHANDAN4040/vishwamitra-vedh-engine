/* Numerology arithmetic: birth, destiny and name numbers with their working.
 *
 * Only the sums are done here. No meaning, planet, colour or prediction is
 * attached to a number. See docs/NUMEROLOGY.md for the methods and sources. */
#ifndef VV_NUMEROLOGY_H
#define VV_NUMEROLOGY_H
#include <stddef.h>

enum vv_num_table { VV_NUM_CHALDEAN, VV_NUM_PYTHAGOREAN };
enum vv_num_status {
    VV_NUM_OK,
    VV_NUM_INVALID,    /* null pointer or unknown option */
    VV_NUM_BAD_DATE,   /* not a Gregorian date in years 1 to 9999 */
    VV_NUM_EMPTY_NAME, /* no letters */
    VV_NUM_BAD_LETTER  /* see bad_at; nothing is skipped or transliterated */
};

/* All zero is the default: Chaldean letters, one sum, always a single digit. */
typedef struct {
    int table;         /* enum vv_num_table */
    int reduce_parts;  /* 1: reduce day, month and year, or each word, before adding */
    int keep_masters;  /* 1: stop at 11, 22 or 33, also inside a part */
} vv_num_options;

enum vv_num_step_kind {
    VV_NUM_ADD_DIGIT = 1, /* value is a digit of the date */
    VV_NUM_ADD_LETTER,    /* value is the letter's number */
    VV_NUM_REDUCE,        /* value's digits were added, giving total */
    VV_NUM_ADD_PART       /* value is a reduced part */
};
typedef struct {
    int kind;                 /* enum vv_num_step_kind */
    size_t at;                /* letter: byte offset in the name; otherwise 0 */
    unsigned long long value;
    unsigned long long total; /* after this step; each part starts from 0 */
} vv_num_step;

typedef struct {
    int number;                   /* 1 to 9, or a kept 11, 22 or 33; 0 on failure */
    unsigned long long compound;  /* the last sum before its final reduction */
    size_t step_count;            /* steps in the full working, even if not all fitted */
    size_t bad_at;                /* VV_NUM_BAD_LETTER: byte offset of the character */
} vv_num_result;

typedef struct {
    vv_num_step *steps;
    size_t capacity, count;
} vv_num_log_;

static inline void vv_num_note_(vv_num_log_ *log, int kind, size_t at, unsigned long long value,
                                unsigned long long total) {
    if (log->steps && log->count < log->capacity) {
        vv_num_step step;
        step.kind = kind;
        step.at = at;
        step.value = value;
        step.total = total;
        log->steps[log->count] = step;
    }
    ++log->count;
}

static inline unsigned long long vv_num_reduce_(unsigned long long n, int keep_masters,
                                                vv_num_log_ *log) {
    while (n > 9 && !(keep_masters && (n == 11 || n == 22 || n == 33))) {
        unsigned long long from = n, sum = 0;
        for (; n; n /= 10) sum += n % 10;
        n = sum;
        vv_num_note_(log, VV_NUM_REDUCE, 0, from, n);
    }
    return n;
}

static inline int vv_num_begin_(const vv_num_options *in, vv_num_options *options,
                                vv_num_result *out) {
    const vv_num_options defaults = {0, 0, 0};
    const vv_num_result none = {0, 0, 0, 0};
    if (!out) return 0;
    *out = none;
    *options = in ? *in : defaults;
    return (options->table == VV_NUM_CHALDEAN || options->table == VV_NUM_PYTHAGOREAN) &&
           (options->reduce_parts == 0 || options->reduce_parts == 1) &&
           (options->keep_masters == 0 || options->keep_masters == 1);
}

static inline enum vv_num_status vv_num_finish_(unsigned long long sum, int keep_masters,
                                                vv_num_log_ *log, vv_num_result *out) {
    out->compound = sum;
    out->number = (int)vv_num_reduce_(sum, keep_masters, log);
    out->step_count = log->count;
    return VV_NUM_OK;
}

static inline int vv_num_date_valid(int year, int month, int day) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    return year >= 1 && year <= 9999 && month >= 1 && month <= 12 && day >= 1 &&
           day <= days[month - 1] + (month == 2 && leap);
}

/* Birth number (mulank): the day of the month, reduced. The whole date is
 * asked for so that a day such as 31 April is refused. `options` may be null
 * for the defaults; `steps` may be null, else it receives up to `capacity`. */
static inline enum vv_num_status vv_num_birth(int year, int month, int day,
                                              const vv_num_options *options, vv_num_step *steps,
                                              size_t capacity, vv_num_result *out) {
    vv_num_options o;
    vv_num_log_ log = {steps, capacity, 0};
    if (!vv_num_begin_(options, &o, out)) return VV_NUM_INVALID;
    if (!vv_num_date_valid(year, month, day)) return VV_NUM_BAD_DATE;
    return vv_num_finish_((unsigned long long)day, o.keep_masters, &log, out);
}

/* Destiny number (bhagyank): every digit of day, month and year in one sum,
 * or with reduce_parts the three reduced separately and then added. */
static inline enum vv_num_status vv_num_destiny(int year, int month, int day,
                                                const vv_num_options *options, vv_num_step *steps,
                                                size_t capacity, vv_num_result *out) {
    vv_num_options o;
    vv_num_log_ log = {steps, capacity, 0};
    unsigned long long sum = 0;
    int part[3], p;
    if (!vv_num_begin_(options, &o, out)) return VV_NUM_INVALID;
    if (!vv_num_date_valid(year, month, day)) return VV_NUM_BAD_DATE;
    part[0] = day;
    part[1] = month;
    part[2] = year;
    for (p = 0; p < 3; ++p) {
        if (o.reduce_parts) {
            unsigned long long n = vv_num_reduce_((unsigned long long)part[p], o.keep_masters, &log);
            sum += n;
            vv_num_note_(&log, VV_NUM_ADD_PART, 0, n, sum);
        } else {
            int scale = 1;
            while (part[p] / scale > 9) scale *= 10;
            for (; scale; scale /= 10) {
                int digit = part[p] / scale % 10;
                sum += (unsigned long long)digit;
                vv_num_note_(&log, VV_NUM_ADD_DIGIT, 0, (unsigned long long)digit, sum);
            }
        }
    }
    return vv_num_finish_(sum, o.keep_masters, &log, out);
}

/* Value of one letter A-Z or a-z; 0 for anything else. */
static inline int vv_num_letter(int table, char letter) {
    /* Spelled out so that it does not depend on the character set. */
    static const char upper[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    static const char lower[] = "abcdefghijklmnopqrstuvwxyz";
    static const char values[2][27] = {"12345835112345781234666517", "12345678912345678912345678"};
    int i;
    if (table != VV_NUM_CHALDEAN && table != VV_NUM_PYTHAGOREAN) return 0;
    for (i = 0; i < 26; ++i)
        if (letter == upper[i] || letter == lower[i]) return values[table][i] - '0';
    return 0;
}

/* Name number (namank) of `length` bytes. Letters A-Z count in either case.
 * Spaces and tabs separate words. Hyphen, apostrophe and full stop have no
 * value and do not separate. Anything else (digits, accents, Devanagari or
 * other scripts) is refused: spell the name in A-Z yourself. */
static inline enum vv_num_status vv_num_name(const char *name, size_t length,
                                             const vv_num_options *options, vv_num_step *steps,
                                             size_t capacity, vv_num_result *out) {
    vv_num_options o;
    vv_num_log_ log = {steps, capacity, 0};
    unsigned long long sum = 0, word = 0;
    size_t i;
    if (!vv_num_begin_(options, &o, out) || (!name && length)) return VV_NUM_INVALID;
    for (i = 0; i < length; ++i) {
        char c = name[i];
        if (!vv_num_letter(o.table, c) && c != ' ' && c != '\t' && c != '-' && c != '\'' &&
            c != '.') {
            out->bad_at = i;
            return VV_NUM_BAD_LETTER;
        }
    }
    for (i = 0; i <= length; ++i) {
        int value = i < length ? vv_num_letter(o.table, name[i]) : 0;
        if (value) {
            word += (unsigned long long)value;
            vv_num_note_(&log, VV_NUM_ADD_LETTER, i, (unsigned long long)value, word);
        } else if (o.reduce_parts && word && (i == length || name[i] == ' ' || name[i] == '\t')) {
            word = vv_num_reduce_(word, o.keep_masters, &log);
            sum += word;
            vv_num_note_(&log, VV_NUM_ADD_PART, 0, word, sum);
            word = 0;
        }
    }
    sum += word;
    if (!sum) return VV_NUM_EMPTY_NAME;
    return vv_num_finish_(sum, o.keep_masters, &log, out);
}
#endif
