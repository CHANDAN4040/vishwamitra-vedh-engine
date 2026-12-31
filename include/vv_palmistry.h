#ifndef VV_PALMISTRY_H
#define VV_PALMISTRY_H
#include "vv_samudrik.h"
#include <string.h>

enum vv_pm_state { VV_PM_UNSET, VV_PM_HIDDEN, VV_PM_ABSENT, VV_PM_PRESENT };
enum vv_pm_language { VV_PM_EN, VV_PM_HI, VV_PM_SA };
enum vv_pm_topic {
    VV_PM_LIFE, VV_PM_HEAD, VV_PM_HEART, VV_PM_FATE, VV_PM_SUN,
    VV_PM_MARS_MOUNT, VV_PM_JUPITER_MOUNT, VV_PM_SATURN_MOUNT, VV_PM_SUN_MOUNT,
    VV_PM_MERCURY_MOUNT, VV_PM_MOON_MOUNT, VV_PM_VENUS_MOUNT,
    VV_PM_ISLAND, VV_PM_CROSS, VV_PM_STAR, VV_PM_SQUARE, VV_PM_FISH_PAIR,
    VV_PM_CONCH, VV_PM_DISC, VV_PM_TRIANGLE, VV_PM_FINGER_LENGTH, VV_PM_JOINTS,
    VV_PM_NAIL_LONG, VV_PM_NAIL_SHORT, VV_PM_NAIL_FLAT, VV_PM_FOREHEAD,
    VV_PM_EYES, VV_PM_NOSE, VV_PM_EARS, VV_PM_CHIN, VV_PM_DARK_SPOT,
    VV_PM_MOLE, VV_PM_BIRTHMARK, VV_PM_TRIDENT, VV_PM_HISTORY, VV_PM_COUNT
};

typedef struct {
    int topic, side, state;
    const char *location;
} vv_pm_observation;
typedef struct {
    int topic;
    const char *work, *edition, *chapter;
    int page, verse;
    const char *label[3];
    /* Equal nonempty question IDs identify comparable claims. */
    const char *question, *answer;
} vv_pm_entry;
typedef struct {
    unsigned schema, revision;
    const vv_pm_entry *entries;
    size_t count;
} vv_pm_catalog;

static inline vv_pm_catalog vv_pm_default(void) {
#define VV_PM_C(t,c,p,e,h,s) {VV_PM_##t,"Palmistry for All","Cheiro, 1916",c,p,0,{e,h,s},NULL,NULL}
#define VV_PM_B(t,c,v,e,h,s) {VV_PM_##t,"Brihat Samhita","N. Chidambaram Iyer, 1884 (Wisdomlib)",c,0,v,{e,h,s},NULL,NULL}
    static const vv_pm_entry entries[] = {
        {VV_PM_TRIDENT,"Indian Palmistry","1895","Figure 10",32,0,
         {"Trident","त्रिशूल","त्रिशूलम्"},NULL,NULL},
        {VV_PM_MOLE,"The Interpretation of Dreams and Moles","Edinburgh, Booksellers (Wikisource scan)",
         "A Treatise on Moles",9,0,{"Mole","तिल","तिलकः"},NULL,NULL},
        {VV_PM_BIRTHMARK,"Diversions of a Naturalist","Lankester, 1915","XL",396,0,
         {"Birthmark (critique)","जन्मचिह्न (समीक्षा)","जन्मचिह्नम् (समीक्षा)"},NULL,NULL},
        {VV_PM_HISTORY,"Indian Palmistry","1895","Figure 10",32,0,
         {"Palm divination","हस्तफल","हस्तफलम्"},"palm.forecasting","traditional.claim"},
        {VV_PM_HISTORY,"Diversions of a Naturalist","Lankester, 1915","XXXVII",374,0,
         {"Palm divination (critique)","हस्तफल (समीक्षा)","हस्तफलम् (समीक्षा)"},
         "palm.forecasting","evidence.rejected"},
        VV_PM_C(LIFE,"I.III",36,"Life line","जीवन रेखा","जीवनरेखा"),
        VV_PM_C(HEAD,"I.II",8,"Head line","मस्तिष्क रेखा","मस्तिष्करेखा"),
        VV_PM_C(HEART,"I.VII",67,"Heart line","हृदय रेखा","हृदयरेखा"),
        VV_PM_C(FATE,"I.V",47,"Fate line","भाग्य रेखा","भाग्यरेखा"),
        VV_PM_C(SUN,"I.VI",61,"Sun line","सूर्य रेखा","सूर्यरेखा"),
        VV_PM_C(MARS_MOUNT,"II.VI",144,"Mars mount","मंगल पर्वत","मङ्गलपर्वतः"),
        VV_PM_C(JUPITER_MOUNT,"II.VII",150,"Jupiter mount","गुरु पर्वत","गुरुपर्वतः"),
        VV_PM_C(SATURN_MOUNT,"II.VIII",154,"Saturn mount","शनि पर्वत","शनिपर्वतः"),
        VV_PM_C(SUN_MOUNT,"II.IX",158,"Sun mount","सूर्य पर्वत","सूर्यपर्वतः"),
        VV_PM_C(MERCURY_MOUNT,"II.X",162,"Mercury mount","बुध पर्वत","बुधपर्वतः"),
        VV_PM_C(MOON_MOUNT,"II.XI",168,"Moon mount","चंद्र पर्वत","चन्द्रपर्वतः"),
        VV_PM_C(VENUS_MOUNT,"II.XII",173,"Venus mount","शुक्र पर्वत","शुक्रपर्वतः"),
        VV_PM_C(ISLAND,"I.XV",101,"Island","द्वीप","द्वीपः"),
        VV_PM_C(CROSS,"I.XVI",104,"Cross","क्रॉस","परस्परच्छेदः"),
        VV_PM_C(STAR,"I.XVI",104,"Star","तारा","तारका"),
        VV_PM_C(SQUARE,"I.XVI",104,"Square","वर्ग","चतुरस्रम्"),
        VV_PM_B(FISH_PAIR,"68",44,"Two fish at palm centre","हथेली के मध्य दो मछलियाँ","करतलमध्ये मत्स्यद्वयम्"),
        VV_PM_B(CONCH,"68",45,"Conch","शंख","शङ्खः"),
        VV_PM_B(DISC,"68",47,"Disc","चक्र","चक्रम्"),
        VV_PM_B(TRIANGLE,"68",46,"Triangle","त्रिकोण","त्रिकोणम्"),
        VV_PM_C(FINGER_LENGTH,"II.III",133,"Finger length","अंगुली की लंबाई","अङ्गुलिदैर्घ्यम्"),
        VV_PM_B(FINGER_LENGTH,"68",36,"Finger length","अंगुली की लंबाई","अङ्गुलिदैर्घ्यम्"),
        VV_PM_C(JOINTS,"II.III",135,"Finger joints","पोर","अङ्गुलिपर्वाणि"),
        VV_PM_C(NAIL_LONG,"II.IV",136,"Long nails","लंबे नाखून","दीर्घनखाः"),
        VV_PM_C(NAIL_SHORT,"II.IV",137,"Short nails","छोटे नाखून","ह्रस्वनखाः"),
        VV_PM_C(NAIL_FLAT,"II.IV",138,"Flat nails","चपटे नाखून","सपाटनखाः"),
        VV_PM_B(FOREHEAD,"68",71,"Forehead","माथा","ललाटम्"),
        VV_PM_B(EYES,"68",64,"Eyes","आँखें","नेत्रे"),
        VV_PM_B(NOSE,"68",61,"Nose","नाक","नासिका"),
        VV_PM_B(EARS,"68",58,"Ears","कान","कर्णौ"),
        VV_PM_B(CHIN,"68",51,"Chin","ठुड्डी","चिबुकम्"),
        VV_PM_B(DARK_SPOT,"52",10,"Dark spot","गहरा धब्बा","कृष्णबिन्दुः")
    };
#undef VV_PM_C
#undef VV_PM_B
    const vv_pm_catalog catalog = {1, 2, entries, sizeof entries / sizeof entries[0]};
    return catalog;
}

static inline int vv_pm_valid(const vv_pm_observation *o) {
    return o && o->topic >= 0 && o->topic < VV_PM_COUNT &&
        o->side >= (o->topic < VV_PM_FOREHEAD || o->topic == VV_PM_TRIDENT ?
                   VV_SM_LEFT : VV_SM_UNSPECIFIED) && o->side <= VV_SM_RIGHT &&
        o->state >= VV_PM_UNSET && o->state <= VV_PM_PRESENT &&
        o->location && *o->location;
}

/* Iterate with cursor initially zero. No allocations or implicit interpretation. */
static inline enum vv_sm_status vv_pm_next(const vv_pm_catalog *c,
        const vv_pm_observation *o, size_t *cursor, const vv_pm_entry **out) {
    if (!out) return VV_SM_INVALID;
    *out = NULL;
    if (!vv_pm_valid(o) || !cursor || !c || c->schema != 1 || !c->revision ||
        !c->entries || *cursor > c->count) return VV_SM_INVALID;
    if (o->state < VV_PM_ABSENT) return VV_SM_MISSING;
    if (o->state == VV_PM_ABSENT) return VV_SM_NO_REFERENCE;
    while (*cursor < c->count) {
        const vv_pm_entry *e = c->entries + *cursor;
        if (e->topic == o->topic) {
            if (!e->work || !*e->work || !e->edition || !*e->edition ||
                !e->chapter || !*e->chapter || e->page < 0 || e->verse < 0 ||
                (!e->page && !e->verse)) return VV_SM_INVALID;
            *out = e;
            ++*cursor;
            return VV_SM_OK;
        }
        ++*cursor;
    }
    return VV_SM_NO_REFERENCE;
}

static inline int vv_pm_disagree(const vv_pm_entry *a, const vv_pm_entry *b) {
    return a && b && a->topic == b->topic && a->question && *a->question &&
        b->question && !strcmp(a->question,b->question) &&
        a->answer && *a->answer && b->answer && *b->answer &&
        strcmp(a->answer,b->answer) != 0;
}

static inline enum vv_sm_status vv_pm_compare(const vv_pm_observation *a,
        const vv_pm_observation *b, int *different) {
    if (!different) return VV_SM_INVALID;
    *different = 0;
    if (!vv_pm_valid(a) || !vv_pm_valid(b) || a->topic != b->topic ||
        strcmp(a->location,b->location) || !a->side || !b->side)
        return VV_SM_INVALID;
    if (a->state < VV_PM_ABSENT || b->state < VV_PM_ABSENT) return VV_SM_MISSING;
    if (a->side == b->side) return a->state == b->state ? VV_SM_INVALID : VV_SM_CONFLICT;
    *different = a->state != b->state;
    return VV_SM_OK;
}

/* Use a successful vv_chart_ex result and the corresponding nine whole-sign
 * natal houses returned by vv_lal_kitab_chart for the same birth data. */
typedef struct {
    int natal_sign, palm_sign, same_sign;
    unsigned grahas_in_palm_sign;
} vv_pm_chart_match;

static inline enum vv_sm_status vv_pm_compare_chart(const double chart[17],
        const double houses[9], const vv_sm_reference *ref, vv_pm_chart_match *out) {
    const vv_pm_chart_match empty = {0,0,0,0};
    if (!out) return VV_SM_INVALID;
    *out = empty;
    if (!chart || !houses || !ref || !ref->work) return VV_SM_MISSING;
    if (!(chart[0] >= 0 && chart[0] < 360) ||
        ref->rising_sign < 1 || ref->rising_sign > 12) return VV_SM_INVALID;
    int natal = 1 + (int)(chart[0]/30);
    unsigned mask = 0;
    for (int i=0;i<9;++i) {
        if (!(houses[i]>=1 && houses[i]<=12) || (int)houses[i]!=houses[i])
            return VV_SM_INVALID;
        int sign = 1 + (natal + (int)houses[i] - 2) % 12;
        if (sign == ref->rising_sign) mask |= 1u << i;
    }
    out->natal_sign = natal;
    out->palm_sign = ref->rising_sign;
    out->same_sign = natal == ref->rising_sign;
    out->grahas_in_palm_sign = mask;
    return VV_SM_OK;
}
#endif
