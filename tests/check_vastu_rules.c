/* Vastu rule table and door squares; expected values typed from the verses. */
#include "vv_vastu_rules.h"
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { ++failures; \
    fprintf(stderr, "line %d: %s\n", __LINE__, #x); } } while (0)
static vv_vastu_point pt(double x, double y) { vv_vastu_point p; p.x = x; p.y = y; return p; }

static const vv_vastu_rule *one(int text, int subject, int kind, int place) {
    size_t at = 0;
    const vv_vastu_rule *r = vv_vastu_rule_next(&at, text, subject, kind, place);
    CHECK(r != NULL);
    CHECK(vv_vastu_rule_next(&at, text, subject, kind, place) == NULL);
    return r;
}
static size_t count(int text, int subject, int kind, int place) {
    size_t at = 0, n = 0;
    while (vv_vastu_rule_next(&at, text, subject, kind, place)) ++n;
    return n;
}

static void table(void) {
    /* 52.70-73 in order: g good, b bad, - not graded. */
    static const char doors[] = "b-ggbbbb" "bbbgbbbb" "bbbggbbb" "bbgggbbb";
    static const int bad_side[] = {VV_VASTU_S, VV_VASTU_W, VV_VASTU_N, VV_VASTU_E};
    const vv_vastu_rule *r, *q;
    size_t i, j;
    int k;
    for (i = 0; (r = vv_vastu_rule_at(i)) != NULL; ++i) {
        CHECK(vv_vastu_source_of(r->text) != NULL);
        CHECK(r->chapter > 0 && r->verse_from > 0 && r->verse_from <= r->verse_to);
        CHECK(r->subject >= 1 && r->subject <= VV_VASTU_TREE_ASHVATTHA);
        CHECK(r->effect >= VV_VASTU_PRESCRIBED && r->effect <= VV_VASTU_UNGRADED);
        CHECK(r->place >= 1 && r->place <= (r->place_kind == VV_VASTU_AT_DIRECTION ? 8 :
              r->place_kind == VV_VASTU_AT_PADA ? 32 : VV_VASTU_INNER_MAHIDHARA));
        CHECK(r->hindi && *r->hindi && r->english && *r->english);
        for (j = 0; j < i; ++j) {
            q = vv_vastu_rule_at(j);
            CHECK(q->text != r->text || q->subject != r->subject ||
                  q->place_kind != r->place_kind || q->place != r->place);
        }
    }
    CHECK(i == 76); /* 56 + 16 + 4 */
    for (k = 1; k <= 32; ++k) {
        r = one(VV_VASTU_BRIHAT_SAMHITA, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, k);
        CHECK(r->chapter == 52 && r->verse_from == 70 + (k - 1) / 8);
        CHECK(r->effect == (doors[k - 1] == 'g' ? VV_VASTU_FAVOURABLE :
                            doors[k - 1] == 'b' ? VV_VASTU_UNFAVOURABLE : VV_VASTU_UNGRADED));
    }
    /* 52.116 and 52.117 */
    CHECK(one(1, VV_VASTU_SHRINE, 0, 0)->place == VV_VASTU_NE);
    CHECK(one(1, VV_VASTU_KITCHEN, 0, 0)->place == VV_VASTU_SE);
    CHECK(one(1, VV_VASTU_UTENSILS, 0, 0)->place == VV_VASTU_SW);
    CHECK(one(1, VV_VASTU_STORE, 0, 0)->place == VV_VASTU_NW);
    for (k = 1; k <= 8; ++k)
        CHECK(one(1, VV_VASTU_WATER, VV_VASTU_AT_DIRECTION, k)->effect ==
              (k <= VV_VASTU_NE ? VV_VASTU_FAVOURABLE : VV_VASTU_UNFAVOURABLE));
    /* 52.83: each tree is commended opposite the side where it is bad. */
    for (k = VV_VASTU_TREE_PLAKSHA; k <= VV_VASTU_TREE_ASHVATTHA; ++k) {
        size_t at = 0;
        r = vv_vastu_rule_next(&at, 1, k, 0, 0);
        q = vv_vastu_rule_next(&at, 1, k, 0, 0);
        CHECK(r && q && r->effect == VV_VASTU_UNFAVOURABLE && q->effect == VV_VASTU_FAVOURABLE);
        CHECK(r && q && (r->place + 3) % 8 + 1 == q->place);
        CHECK(r && r->place == bad_side[k - VV_VASTU_TREE_PLAKSHA]);
    }
    /* The main doors of the other two texts are good ones in the first. */
    CHECK(count(VV_VASTU_MAYAMATA, VV_VASTU_ENTRANCE, 0, 0) == 4);
    CHECK(count(VV_VASTU_MANASARA, 0, 0, 0) == 4);
    for (k = 4; k <= 28; k += 8) {
        CHECK(count(0, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, k) == 3);
        CHECK(doors[k - 1] == 'g');
    }
    r = one(VV_VASTU_MAYAMATA, VV_VASTU_HEARTH, 0, 0);
    CHECK(r->place == VV_VASTU_PADA_ANTARIKSHA && r->chapter == 27 && r->verse_from == 100);
    CHECK(one(VV_VASTU_MAYAMATA, VV_VASTU_MORTAR, 0, 0)->place == VV_VASTU_PADA_SATYA);
    CHECK(count(0, 0, 0, 3) == 0); /* a place without its kind */
    CHECK(count(4, 0, 0, 0) == 0 && !vv_vastu_rule_next(NULL, 0, 0, 0, 0));
    CHECK(vv_vastu_source_of(VV_VASTU_BRIHAT_SAMHITA)->original_checked == 1);
    CHECK(!vv_vastu_source_of(VV_VASTU_MAYAMATA)->original_checked);
    CHECK(!vv_vastu_source_of(0) && !vv_vastu_source_of(4));
    CHECK(!strcmp(vv_vastu_pada_name(VV_VASTU_PADA_BHALLATA), "Bhallata"));
    CHECK(!strcmp(vv_vastu_pada_name(VV_VASTU_PADA_DITI), "Diti"));
    CHECK(!vv_vastu_pada_name(0) && !vv_vastu_pada_name(33));
}

static void squares(void) {
    /* 9 x 18 building; walls listed clockwise from the north-east corner. */
    static const vv_vastu_point box[] = {{9, 18}, {9, 0}, {0, 0}, {0, 18}};
    static const int sides[] = {VV_VASTU_E, VV_VASTU_S, VV_VASTU_W, VV_VASTU_N};
    vv_vastu_point back[4], flip[4], turned[4];
    vv_vastu_plan p;
    vv_vastu_door_pada d;
    int w, s, i;
    double c = cos(0.35), z = sin(0.35);
    memset(&p, 0, sizeof p);
    p.north = VV_VASTU_NORTH_TRUE;
    for (i = 0; i < 4; ++i) {
        back[i] = box[3 - i];
        flip[i] = pt(box[i].x, -box[i].y);
        turned[i] = pt(box[i].x * c + box[i].y * z, box[i].y * c - box[i].x * z);
    }
    for (w = 0; w < 4; ++w) for (s = 1; s <= 9; ++s) {
        vv_vastu_point u = box[w], v = box[(w + 1) % 4], a, b;
        double f = (s - 0.8) / 9, g = (s - 0.2) / 9;
        int pada = (w * 8 + s - 1) % 32 + 1;
        a = pt(u.x + (v.x - u.x) * f, u.y + (v.y - u.y) * f);
        b = pt(u.x + (v.x - u.x) * g, u.y + (v.y - u.y) * g);
        p.north_deg = 0;
        p.y_down = 0;
        CHECK(!vv_vastu_locate_door_pada(&p, box, 4, a, b, 0, &d));
        CHECK(d.side == sides[w] && d.square == s && d.first == s && d.last == s);
        CHECK(d.pada == pada && d.has_rule == (s < 9));
        CHECK(!vv_vastu_locate_door_pada(&p, back, 4, b, a, 0, &d) && d.pada == pada);
        p.y_down = 1;
        CHECK(!vv_vastu_locate_door_pada(&p, flip, 4, pt(a.x, -a.y), pt(b.x, -b.y), 0, &d));
        CHECK(d.pada == pada && d.side == sides[w]);
        p.y_down = 0;
        p.north_deg = 0.35 * 180 / 3.14159265358979323846; /* sheet and arrow turned */
        CHECK(!vv_vastu_locate_door_pada(&p, turned, 4, pt(a.x * c + a.y * z, a.y * c - a.x * z),
                                        pt(b.x * c + b.y * z, b.y * c - b.x * z), 1e-9, &d));
        CHECK(d.pada == pada && d.side == sides[w]);
    }
    p.north_deg = 0;
    /* East wall, 2 units a square: exactly one square, then a wide door. */
    CHECK(!vv_vastu_locate_door_pada(&p, box, 4, pt(9, 12), pt(9, 10), 0, &d));
    CHECK(d.square == 4 && d.first == 4 && d.last == 4 && d.pada == VV_VASTU_PADA_INDRA);
    CHECK(!vv_vastu_locate_door_pada(&p, box, 4, pt(9, 13), pt(9, 9), 0, &d));
    CHECK(d.square == 4 && d.first == 3 && d.last == 5);
    CHECK(!vv_vastu_locate_door_pada(&p, box, 4, pt(9, 13), pt(9, 11), 0, &d));
    CHECK(d.square == 4 && d.first == 3 && d.last == 4); /* middle on a line */
    /* Refused: walls facing the corners, other shapes, unknown north. */
    p.north_deg = 45;
    CHECK(vv_vastu_locate_door_pada(&p, box, 4, pt(9, 12), pt(9, 10), 0, &d) ==
          VV_VASTU_BAD_OUTLINE && !d.pada);
    p.north_deg = 0;
    turned[0] = pt(12, 18);
    turned[1] = box[1];
    turned[2] = box[2];
    turned[3] = box[3];
    CHECK(vv_vastu_locate_door_pada(&p, turned, 4, pt(2, 0), pt(3, 0), 0, &d) ==
          VV_VASTU_BAD_OUTLINE);
    CHECK(vv_vastu_locate_door_pada(&p, box, 3, pt(9, 12), pt(9, 10), 0, &d) ==
          VV_VASTU_BAD_OUTLINE);
    p.north = VV_VASTU_NORTH_NONE;
    CHECK(vv_vastu_locate_door_pada(&p, box, 4, pt(9, 12), pt(9, 10), 0, &d) ==
          VV_VASTU_NORTH_UNKNOWN);
    CHECK(vv_vastu_locate_door_pada(&p, box, 4, pt(9, 12), pt(9, 10), 0, NULL) ==
          VV_VASTU_INVALID);
}

int main(void) {
    table();
    squares();
    if (!failures) puts("vastu rules: ok");
    return failures != 0;
}
