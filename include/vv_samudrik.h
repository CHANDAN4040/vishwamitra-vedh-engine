/* Manual traditional references only. No scientific or predictive inference. */
#ifndef VV_SAMUDRIK_H
#define VV_SAMUDRIK_H
#include "vishwamitra_vedh.h"

enum vv_sm_kind { VV_SM_UNKNOWN, VV_SM_SIGN, VV_SM_GRAHA };
enum vv_sm_side { VV_SM_UNSPECIFIED, VV_SM_LEFT, VV_SM_RIGHT };
enum vv_sm_status {
    VV_SM_OK, VV_SM_MISSING, VV_SM_INVALID, VV_SM_MIXED_HANDS,
    VV_SM_CONFLICT, VV_SM_NO_REFERENCE
};

typedef struct {
    int kind, side, house, known, value;
} vv_sm_mark;

typedef struct {
    const char *work, *edition;
    int page;
    int rising_sign, lord_mask, subject_graha_mask;
} vv_sm_reference;

/* Row numbers start at 1. Zero means no applicable row. */
typedef struct {
    size_t sign_row, graha_row, error_row, related_row;
    const char *sign_rule, *graha_rule;
} vv_sm_trace;

/* One hand, one sign anchor and at most one optional graha anchor.
 * Identical repeated entries are idempotent. Output is cleared on failure. */
static inline enum vv_sm_status vv_sm_explain(const vv_sm_mark *marks, size_t count,
                                           int subject, vv_sm_reference *out, vv_sm_trace *trace) {
    vv_sm_trace local = {0, 0, 0, 0, 0, 0};
    if (!trace) trace = &local;
    *trace = local;
    const vv_sm_reference empty = {0, 0, 0, 0, 0, 0};
    const vv_sm_mark *slot[3] = {0, 0, 0};
    double result[3];
    if (!out) return VV_SM_INVALID;
    *out = empty;
    if (!count || !subject) return VV_SM_MISSING;
    if (!marks || subject < 1 || subject > 12) return VV_SM_INVALID;
    for (size_t i = 0; i < count; ++i) {
        const vv_sm_mark *m = &marks[i];
        trace->error_row = i + 1;
        if (!m->known || !m->kind || !m->side || !m->house) return VV_SM_MISSING;
        if (m->known != 1 || m->kind < VV_SM_SIGN || m->kind > VV_SM_GRAHA ||
            m->side < VV_SM_LEFT || m->side > VV_SM_RIGHT ||
            m->house < 1 || m->house > 12) return VV_SM_INVALID;
        if (m->kind == VV_SM_SIGN && (m->value < 1 || m->value > 12))
            return VV_SM_INVALID;
        if (m->side != marks[0].side) {
            trace->related_row = 1;
            return VV_SM_MIXED_HANDS;
        }
        const vv_sm_mark *prior = slot[m->kind];
        if (prior && (prior->house != m->house || prior->value != m->value))
        {
            trace->related_row = (size_t)(prior - marks) + 1;
            return VV_SM_CONFLICT;
        }
        if (!prior) slot[m->kind] = m;
    }
    const vv_sm_mark *s = slot[VV_SM_SIGN], *g = slot[VV_SM_GRAHA];
    trace->error_row = 0;
    if (!s) return VV_SM_MISSING;
    if (vv_lal_kitab_palm_effect_classes(s->house, s->value, g ? g->house : 0,
                                         g ? g->value : 0, subject, result) != VV_OK)
    {
        if (g) trace->error_row = (size_t)(g - marks) + 1;
        return VV_SM_INVALID;
    }
    if (g && g->house != subject) {
        trace->error_row = (size_t)(g - marks) + 1;
        return VV_SM_NO_REFERENCE;
    }
    trace->sign_row = (size_t)(s - marks) + 1;
    trace->sign_rule = "LK1952.155.rashiphal";
    if (g) {
        trace->graha_row = (size_t)(g - marks) + 1;
        trace->graha_rule = "LK1952.155.grahaphal";
    }
    out->work = "Lal Kitab";
    out->edition = "1952 (Pancholi Hindi transcription)";
    out->page = 155;
    out->rising_sign = (int)result[0];
    out->lord_mask = (int)result[1];
    out->subject_graha_mask = (int)result[2];
    return VV_SM_OK;
}

static inline enum vv_sm_status vv_sm_lookup(const vv_sm_mark *marks, size_t count,
                                           int subject, vv_sm_reference *out) {
    return vv_sm_explain(marks, count, subject, out, NULL);
}
#endif
