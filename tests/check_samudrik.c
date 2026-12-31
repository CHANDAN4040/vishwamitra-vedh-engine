#include "vv_samudrik.h"
#include <stdio.h>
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
    return 0;
}
