#include "vv_samudrik.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "failed line %d\n", __LINE__); return 1; } } while (0)

int main(void) {
    vv_sm_mark m[] = {{VV_SM_SIGN, VV_SM_LEFT, 12, 1, 3},
                      {VV_SM_GRAHA, VV_SM_LEFT, 5, 1, VV_MOON}};
    vv_sm_reference r;
    CHECK(vv_sm_lookup(m, 2, 5, &r) == VV_SM_OK);
    CHECK(r.page == 155 && r.work && r.edition && r.rising_sign == 4 &&
          r.lord_mask == 2 && r.subject_graha_mask == 2);
    CHECK(vv_sm_lookup(m, 2, 4, &r) == VV_SM_NO_REFERENCE && !r.work);
    CHECK(vv_sm_lookup(m, 1, 4, &r) == VV_SM_OK && !r.subject_graha_mask);
    CHECK(vv_sm_lookup(m+1, 1, 5, &r) == VV_SM_MISSING && !r.page);
    m[1].value = VV_SUN;
    CHECK(vv_sm_lookup(m, 2, 5, &r) == VV_SM_OK && r.subject_graha_mask == 1);
    m[1].side = VV_SM_RIGHT;
    CHECK(vv_sm_lookup(m, 2, 5, &r) == VV_SM_MIXED_HANDS);
    m[1] = m[0];
    CHECK(vv_sm_lookup(m, 2, 5, &r) == VV_SM_OK);
    m[1].value++;
    CHECK(vv_sm_lookup(m, 2, 5, &r) == VV_SM_CONFLICT);
    m[0].known = 0;
    CHECK(vv_sm_lookup(m, 1, 5, &r) == VV_SM_MISSING);
    m[0].known = 1;
    m[0].value = 13;
    CHECK(vv_sm_lookup(m, 1, 5, &r) == VV_SM_INVALID);
    for (int h = 1; h <= 12; ++h) for (int sign = 1; sign <= 12; ++sign) {
        m[0].house = h;
        m[0].value = sign;
        CHECK(vv_sm_lookup(m, 1, h, &r) == VV_SM_OK);
        CHECK(r.rising_sign == 1 + (sign - h + 12) % 12);
    }
    vv_sm_trace trace;
    vv_sm_mark rows[] = {{VV_SM_GRAHA, VV_SM_RIGHT, 5, 1, VV_MOON},
                         {VV_SM_SIGN, VV_SM_RIGHT, 12, 1, 3},
                         {VV_SM_SIGN, VV_SM_RIGHT, 12, 1, 3}};
    CHECK(vv_sm_explain(rows, 3, 5, &r, &trace) == VV_SM_OK);
    CHECK(trace.sign_row == 2 && trace.graha_row == 1 && !trace.error_row);
    CHECK(trace.sign_rule && trace.graha_rule);
    CHECK(strcmp(trace.sign_rule, "LK1952.155.rashiphal") == 0);
    CHECK(strcmp(trace.graha_rule, "LK1952.155.grahaphal") == 0);
    CHECK(vv_sm_explain(rows, 3, 6, &r, &trace) == VV_SM_NO_REFERENCE);
    CHECK(trace.error_row == 1 && !trace.sign_rule && !trace.graha_rule && !r.page);
    rows[2].value = 4;
    CHECK(vv_sm_explain(rows, 3, 5, &r, &trace) == VV_SM_CONFLICT);
    CHECK(trace.error_row == 3 && trace.related_row == 2);
    rows[2].side = VV_SM_LEFT;
    CHECK(vv_sm_explain(rows, 3, 5, &r, &trace) == VV_SM_MIXED_HANDS);
    CHECK(trace.error_row == 3 && trace.related_row == 1);
    rows[0].value = -1;
    CHECK(vv_sm_explain(rows, 2, 5, &r, &trace) == VV_SM_INVALID);
    CHECK(trace.error_row == 1 && !trace.related_row);
    CHECK(vv_sm_explain(rows+1, 1, 5, &r, &trace) == VV_SM_OK);
    CHECK(trace.sign_row == 1 && !trace.graha_rule && !trace.error_row);
    CHECK(vv_sm_explain(NULL, 0, 5, &r, &trace) == VV_SM_MISSING);
    CHECK(!trace.sign_row && !trace.error_row && !r.page);
    return 0;
}
