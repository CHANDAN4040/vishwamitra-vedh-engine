#include "vv_palmistry.h"
#include <stdio.h>
#define TEST(x) do { if (!(x)) { fprintf(stderr,"failure at %d\n",__LINE__); return 1; } } while(0)
int main(void) {
    vv_pm_catalog c = vv_pm_default();
    vv_pm_observation a = {VV_PM_LIFE,VV_SM_LEFT,VV_PM_PRESENT,"palm"};
    vv_pm_observation b = a;
    const vv_pm_entry *e;
    int diff;
    size_t total = 0;
    for (int i=0; i<VV_PM_COUNT; ++i) {
        a.topic = i;
        size_t k = 0, matches = 0;
        enum vv_sm_status s;
        while ((s=vv_pm_next(&c,&a,&k,&e)) == VV_SM_OK) {
            TEST(e->topic == i && (e->page || e->verse));
            for (int j=0; j<3; ++j) TEST(e->label[j] && *e->label[j]);
            ++matches;
        }
        TEST(s == VV_SM_NO_REFERENCE && !e);
        TEST(matches == (i == VV_PM_HISTORY || i == VV_PM_FINGER_LENGTH ? 2u : 1u));
        total += matches;
        for (int state=0; state<VV_PM_PRESENT; ++state) {
            a.state = state;
            k = 0;
            TEST(vv_pm_next(&c,&a,&k,&e) == (state == VV_PM_ABSENT ?
                 VV_SM_NO_REFERENCE : VV_SM_MISSING) && !k && !e);
        }
        a.state = VV_PM_PRESENT;
    }
    TEST(total == c.count);
    size_t cursor = 0;
    const vv_pm_entry *other;
    TEST(vv_pm_next(&c,&a,&cursor,&e) == VV_SM_OK);
    TEST(vv_pm_next(&c,&a,&cursor,&other) == VV_SM_OK);
    TEST(vv_pm_disagree(e,other) && vv_pm_disagree(other,e));
    a = b;
    b.side = VV_SM_RIGHT;
    TEST(vv_pm_compare(&a,&b,&diff) == VV_SM_OK && !diff);
    b.state = VV_PM_ABSENT;
    TEST(vv_pm_compare(&a,&b,&diff) == VV_SM_OK && diff);
    b.side = VV_SM_LEFT;
    TEST(vv_pm_compare(&a,&b,&diff) == VV_SM_CONFLICT);
    b.state = VV_PM_HIDDEN;
    TEST(vv_pm_compare(&a,&b,&diff) == VV_SM_MISSING);
    b.location = "thumb";
    TEST(vv_pm_compare(&a,&b,&diff) == VV_SM_INVALID);
    vv_pm_entry x = c.entries[0], y = x;
    x.topic = y.topic = a.topic;
    x.question = y.question = "fixture";
    x.answer = "A"; y.answer = "B";
    TEST(vv_pm_disagree(&x,&y));
    y.question = NULL;
    TEST(!vv_pm_disagree(&x,&y));
    size_t k = 0;
    c.schema = 2;
    TEST(vv_pm_next(&c,&a,&k,&e) == VV_SM_INVALID);
    c.schema = 1; c.revision = 2; c.count = 1; c.entries = &x;
    TEST(vv_pm_next(&c,&a,&k,&e) == VV_SM_OK && e == &x);
    k = 0; x.page = 0;
    TEST(vv_pm_next(&c,&a,&k,&e) == VV_SM_INVALID && !e);
    double chart[17] = {90}, houses[9] = {1,2,3,4,5,6,7,8,1};
    vv_sm_reference ref = {"fixture","test",1,4,2,0};
    vv_pm_chart_match comparison;
    TEST(vv_pm_compare_chart(chart,houses,&ref,&comparison) == VV_SM_OK);
    TEST(comparison.same_sign && comparison.grahas_in_palm_sign == 257);
    chart[0] = 359.99;
    TEST(vv_pm_compare_chart(chart,houses,&ref,&comparison) == VV_SM_OK);
    TEST(!comparison.same_sign && comparison.grahas_in_palm_sign == 16);
    chart[0] = 360;
    TEST(vv_pm_compare_chart(chart,houses,&ref,&comparison) == VV_SM_INVALID);
    chart[0] = 0;
    houses[8] = 1.5;
    TEST(vv_pm_compare_chart(chart,houses,&ref,&comparison) == VV_SM_INVALID);
    TEST(!comparison.grahas_in_palm_sign);
    printf("%zu catalog entries checked\n",total);
    return 0;
}
