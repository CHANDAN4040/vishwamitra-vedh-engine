/* Numerology against examples worked by hand and published ones. */
#include "vv_numerology.h"
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { ++failures; \
    fprintf(stderr, "line %d: %s\n", __LINE__, #x); } } while (0)

static const vv_num_options PLAIN = {VV_NUM_CHALDEAN, 0, 0}, MASTER = {VV_NUM_CHALDEAN, 0, 1},
    PARTS = {VV_NUM_CHALDEAN, 1, 0}, PARTS_MASTER = {VV_NUM_CHALDEAN, 1, 1},
    PYTH = {VV_NUM_PYTHAGOREAN, 0, 0}, PYTH_WORDS = {VV_NUM_PYTHAGOREAN, 1, 0},
    PYTH_MASTER = {VV_NUM_PYTHAGOREAN, 0, 1}, PYTH_WORDS_MASTER = {VV_NUM_PYTHAGOREAN, 1, 1};

static int birth(int y, int m, int d, const vv_num_options *o) {
    vv_num_result r;
    return vv_num_birth(y, m, d, o, NULL, 0, &r) ? -1 : r.number;
}
static int destiny(int y, int m, int d, const vv_num_options *o, int compound) {
    vv_num_result r;
    if (vv_num_destiny(y, m, d, o, NULL, 0, &r)) return -1;
    CHECK(r.compound == (unsigned long long)compound);
    return r.number;
}
static int name(const char *s, const vv_num_options *o, int compound) {
    vv_num_result r;
    if (vv_num_name(s, strlen(s), o, NULL, 0, &r)) return -1;
    CHECK(r.compound == (unsigned long long)compound);
    return r.number;
}

static void dates(void) {
    vv_num_result r;
    int d;
    CHECK(birth(2001, 1, 7, NULL) == 7 && birth(2001, 1, 25, NULL) == 7);
    CHECK(birth(2001, 1, 29, &PLAIN) == 2 && birth(2001, 1, 29, &MASTER) == 11);
    CHECK(birth(2001, 1, 22, &PLAIN) == 4 && birth(2001, 1, 22, &MASTER) == 22);
    CHECK(birth(2001, 1, 31, &MASTER) == 4);
    for (d = 1; d <= 31; ++d) CHECK(birth(2001, 1, d, NULL) == (d - 1) % 9 + 1);
    /* 29 Feb 2000: 2+9+2+2 = 15, 6. In parts 29>11>2, 2, 2: 6. */
    CHECK(destiny(2000, 2, 29, NULL, 15) == 6);
    CHECK(destiny(2000, 2, 29, &PARTS, 6) == 6);
    CHECK(destiny(2000, 2, 29, &PARTS_MASTER, 15) == 6); /* 11+2+2 */
    /* Published: 11 Mar 1989 is 2+3+9 = 14, 5; 22 Nov 1911 is 22+11+3 = 36, 9. */
    CHECK(destiny(1989, 3, 11, &PARTS, 14) == 5);
    CHECK(destiny(1911, 11, 22, &PARTS_MASTER, 36) == 9);
    /* Published: 29 Nov 1975 is 11+11+22 = 44, 8. */
    CHECK(destiny(1975, 11, 29, &PARTS_MASTER, 44) == 8);
    /* The methods part ways: 9 Jan 1990 is 29>11 in one sum, 9+1+1 = 11 in
     * parts; 1 Jan 1980 is 20>2 in one sum but 1+1+9 = 11 in parts. */
    CHECK(destiny(1990, 1, 9, &MASTER, 29) == 11 && destiny(1990, 1, 9, &PARTS_MASTER, 11) == 11);
    CHECK(destiny(1980, 1, 1, &MASTER, 20) == 2 && destiny(1980, 1, 1, &PARTS_MASTER, 11) == 11);
    /* 5 Jan 1989: 5+1+27 = 33; in parts 5+1+9 = 15. */
    CHECK(destiny(1989, 1, 5, NULL, 33) == 6 && destiny(1989, 1, 5, &MASTER, 33) == 33);
    CHECK(destiny(1989, 1, 5, &PARTS_MASTER, 15) == 6);
    CHECK(destiny(1, 1, 1, NULL, 3) == 3 && destiny(9999, 9, 9, NULL, 54) == 9);
    CHECK(destiny(9999, 12, 31, NULL, 43) == 7);

    CHECK(vv_num_date_valid(2000, 2, 29) && vv_num_date_valid(2024, 2, 29));
    CHECK(!vv_num_date_valid(1900, 2, 29) && !vv_num_date_valid(2023, 2, 29));
    CHECK(!vv_num_date_valid(2024, 2, 30) && !vv_num_date_valid(2024, 4, 31));
    CHECK(!vv_num_date_valid(2024, 0, 1) && !vv_num_date_valid(2024, 13, 1));
    CHECK(!vv_num_date_valid(2024, 1, 0) && !vv_num_date_valid(2024, 1, 32));
    CHECK(!vv_num_date_valid(0, 1, 1) && !vv_num_date_valid(-4, 2, 29));
    CHECK(!vv_num_date_valid(10000, 1, 1) && !vv_num_date_valid(2024, -1, -1));
    CHECK(vv_num_birth(2023, 2, 29, NULL, NULL, 0, &r) == VV_NUM_BAD_DATE && !r.number);
    CHECK(vv_num_destiny(2023, 4, 31, NULL, NULL, 0, &r) == VV_NUM_BAD_DATE && !r.number);
}

static void letters(void) {
    /* Rows of each table as printed, by value. */
    static const char *const chaldean[] = {"AIJQY", "BKR", "CGLS", "DMT", "EHNX", "UVW", "OZ",
                                           "FP", ""};
    static const char *const pythagorean[] = {"AJS", "BKT", "CLU", "DMV", "ENW", "FOX", "GPY",
                                              "HQZ", "IR"};
    int v, seen = 0, c;
    const char *p;
    for (v = 0; v < 9; ++v) {
        for (p = chaldean[v]; *p; ++p, ++seen) CHECK(vv_num_letter(VV_NUM_CHALDEAN, *p) == v + 1);
        for (p = pythagorean[v]; *p; ++p, ++seen)
            CHECK(vv_num_letter(VV_NUM_PYTHAGOREAN, *p) == v + 1);
    }
    CHECK(seen == 52);
    for (seen = 0, c = -128; c < 128; ++c) seen += vv_num_letter(VV_NUM_CHALDEAN, (char)c) != 0;
    CHECK(seen == 52); /* A-Z and a-z, nothing else */
    CHECK(vv_num_letter(2, 'A') == 0);
}

static enum vv_num_status refused(const char *s, size_t at) {
    vv_num_result r;
    enum vv_num_status status = vv_num_name(s, strlen(s), NULL, NULL, 0, &r);
    CHECK(!r.number && r.bad_at == at);
    return status;
}

static void names(void) {
    vv_num_result r;
    /* Published Chaldean: Simran Mehta 16+19 = 35, 8; Taylor 18, 9; Alison 20, 2. */
    CHECK(name("Simran Mehta", NULL, 35) == 8);
    CHECK(name("Taylor", NULL, 18) == 9 && name("Alison", NULL, 20) == 2);
    CHECK(name("Simran Mehta", &PARTS, 8) == 8); /* 16>7 and 19>10>1 */
    /* By hand, Pythagorean: Ada 6, Lovelace 3+6+4+5+3+1+3+5 = 30. */
    CHECK(name("Ada Lovelace", &PYTH, 36) == 9 && name("Ada Lovelace", &PYTH_WORDS, 9) == 9);
    /* II B: 18>9 and 2 make 11 by words, 20 in one sum. */
    CHECK(name("II B", &PYTH_MASTER, 20) == 2 && name("II B", &PYTH_WORDS_MASTER, 11) == 11);
    CHECK(name("BI BI", &PYTH_WORDS_MASTER, 22) == 22 && name("BI BI", &PYTH_WORDS, 4) == 4);
    /* Case, spacing and the three marks do not change a name. */
    CHECK(name("  simran\t MEHTA ", NULL, 35) == 8 && name("Sim-ran M.e'hta.", &PARTS, 8) == 8);
    CHECK(name("J.R. Tata", &PYTH_WORDS, 7) == 7); /* JR 10>1, TATA 6 */
    CHECK(name("A", NULL, 1) == 1);

    CHECK(refused("", 0) == VV_NUM_EMPTY_NAME && refused(" \t-'. ", 0) == VV_NUM_EMPTY_NAME);
    CHECK(refused("राम", 0) == VV_NUM_BAD_LETTER && refused("Ram राम", 4) == VV_NUM_BAD_LETTER);
    CHECK(refused("Ren\xc3\xa9", 3) == VV_NUM_BAD_LETTER && refused("Agent 7", 6) == VV_NUM_BAD_LETTER);
    CHECK(refused("A,B", 1) == VV_NUM_BAD_LETTER && refused("A\nB", 1) == VV_NUM_BAD_LETTER);
    CHECK(vv_num_name("A\0B", 3, NULL, NULL, 0, &r) == VV_NUM_BAD_LETTER && r.bad_at == 1);
    CHECK(!vv_num_name("ABC", 1, NULL, NULL, 0, &r) && r.number == 1); /* length is obeyed */
    CHECK(vv_num_name(NULL, 0, NULL, NULL, 0, &r) == VV_NUM_EMPTY_NAME);
    CHECK(vv_num_name(NULL, 1, NULL, NULL, 0, &r) == VV_NUM_INVALID);
}

static int same(const vv_num_step *s, int kind, size_t at, int value, int total) {
    return s->kind == kind && s->at == at && s->value == (unsigned long long)value &&
           s->total == (unsigned long long)total;
}

static void working(void) {
    vv_num_step s[32];
    vv_num_result r;
    size_t i;
    int y, m, d, k;
    CHECK(!vv_num_birth(2001, 1, 29, NULL, s, 32, &r) && r.step_count == 2);
    CHECK(same(s, VV_NUM_REDUCE, 0, 29, 11) && same(s + 1, VV_NUM_REDUCE, 0, 11, 2));
    CHECK(!vv_num_birth(2001, 1, 5, NULL, s, 32, &r) && r.step_count == 0 && r.compound == 5);
    CHECK(!vv_num_destiny(2000, 2, 29, NULL, s, 32, &r) && r.step_count == 8);
    CHECK(same(s, VV_NUM_ADD_DIGIT, 0, 2, 2) && same(s + 1, VV_NUM_ADD_DIGIT, 0, 9, 11));
    CHECK(same(s + 2, VV_NUM_ADD_DIGIT, 0, 2, 13) && same(s + 6, VV_NUM_ADD_DIGIT, 0, 0, 15));
    CHECK(same(s + 7, VV_NUM_REDUCE, 0, 15, 6));
    CHECK(!vv_num_destiny(2000, 2, 29, &PARTS, s, 32, &r) && r.step_count == 6);
    /* 29>11, 11>2, +2; +2; 2000>2, +2 */
    CHECK(same(s + 2, VV_NUM_ADD_PART, 0, 2, 2) && same(s + 3, VV_NUM_ADD_PART, 0, 2, 4));
    CHECK(same(s + 4, VV_NUM_REDUCE, 0, 2000, 2) && same(s + 5, VV_NUM_ADD_PART, 0, 2, 6));
    CHECK(!vv_num_name("Om  Ra", 6, &PARTS, s, 32, &r) && r.step_count == 7);
    /* O7 M4 = 11 > 2; R2 A1 = 3; 2+3 = 5 */
    CHECK(same(s, VV_NUM_ADD_LETTER, 0, 7, 7) && same(s + 1, VV_NUM_ADD_LETTER, 1, 4, 11));
    CHECK(same(s + 2, VV_NUM_REDUCE, 0, 11, 2) && same(s + 3, VV_NUM_ADD_PART, 0, 2, 2));
    CHECK(same(s + 4, VV_NUM_ADD_LETTER, 4, 2, 2) && same(s + 5, VV_NUM_ADD_LETTER, 5, 1, 3));
    CHECK(same(s + 6, VV_NUM_ADD_PART, 0, 3, 5) && r.number == 5);
    /* A short buffer keeps the first steps and still counts them all. */
    memset(s, 0, sizeof s);
    CHECK(!vv_num_destiny(2000, 2, 29, NULL, s, 3, &r) && r.step_count == 8 && r.number == 6);
    CHECK(s[2].kind == VV_NUM_ADD_DIGIT && s[3].kind == 0);
    /* Every date: the working ends at the answer, and without masters all
     * routes agree with the remainder by nine. */
    for (y = 1896; y <= 2104; ++y) for (m = 1; m <= 12; ++m) for (d = 1; d <= 31; ++d) {
        if (!vv_num_date_valid(y, m, d)) continue;
        for (k = 0; k < 4; ++k) {
            vv_num_options o = {0, 0, 0};
            o.reduce_parts = k & 1;
            o.keep_masters = k >> 1;
            CHECK(!vv_num_destiny(y, m, d, &o, s, 32, &r) && r.step_count <= 32);
            i = r.step_count;
            CHECK(i && s[i - 1].total == (unsigned long long)r.number);
            CHECK((r.number - 1) % 9 == (d + m + y - 1) % 9);
            CHECK(r.number <= 9 || (k > 1 && (r.number == 11 || r.number == 22 || r.number == 33)));
        }
    }
}

static void options(void) {
    vv_num_options o = {2, 0, 0};
    vv_num_result r;
    CHECK(vv_num_name("A", 1, &o, NULL, 0, &r) == VV_NUM_INVALID);
    o = PLAIN;
    o.reduce_parts = 2;
    CHECK(vv_num_destiny(2000, 1, 1, &o, NULL, 0, &r) == VV_NUM_INVALID);
    o = PLAIN;
    o.keep_masters = -1;
    CHECK(vv_num_birth(2000, 1, 1, &o, NULL, 0, &r) == VV_NUM_INVALID);
    CHECK(vv_num_birth(2000, 1, 1, NULL, NULL, 0, NULL) == VV_NUM_INVALID);
}

int main(void) {
    dates();
    letters();
    names();
    working();
    options();
    if (!failures) puts("numerology: ok");
    return failures != 0;
}
