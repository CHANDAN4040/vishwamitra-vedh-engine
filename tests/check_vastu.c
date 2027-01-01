/* Vastu plan geometry against hand-worked plans and independent sampling. */
#include "vv_vastu.h"
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { ++failures; \
    fprintf(stderr, "line %d: %s\n", __LINE__, #x); } } while (0)
#define NEAR(a, b, e) CHECK(fabs((a) - (b)) <= (e))

static const double RAD = 3.14159265358979323846 / 180.0;
static vv_vastu_point pt(double x, double y) { vv_vastu_point p; p.x = x; p.y = y; return p; }
static vv_vastu_plan true_north(double north_deg) {
    vv_vastu_plan p;
    memset(&p, 0, sizeof p);
    p.north = VV_VASTU_NORTH_TRUE;
    p.north_deg = north_deg;
    return p;
}
static int dir(const vv_vastu_plan *p, double x, double y) {
    vv_vastu_place r;
    return vv_vastu_locate(p, pt(x, y), &r) == VV_VASTU_OK ? r.direction : -1;
}

static void bearings(void) {
    vv_vastu_place r, q;
    int k;
    for (k = 0; k < 8; ++k) {
        CHECK(!vv_vastu_from_bearing(45.0 * k, 0, &r));
        CHECK(r.direction == k + 1 && !r.alternate);
        NEAR(r.margin_deg, 22.5, 1e-9);
        /* Exactly on a boundary: the clockwise sector, the other as alternate. */
        CHECK(!vv_vastu_from_bearing(45.0 * k + 22.5, 0, &r));
        CHECK(r.direction == (k + 1) % 8 + 1 && r.alternate == k + 1);
        CHECK(!vv_vastu_from_bearing(45.0 * k + 22.5 - 1e-11, 0, &r));
        CHECK(r.direction == (k + 1) % 8 + 1 && r.alternate == k + 1);
        /* Just off it: no alternate unless the tolerance covers it. */
        CHECK(!vv_vastu_from_bearing(45.0 * k + 22.4, 0, &r));
        CHECK(r.direction == k + 1 && !r.alternate);
        CHECK(!vv_vastu_from_bearing(45.0 * k + 22.4, 0.5, &r));
        CHECK(r.direction == k + 1 && r.alternate == (k + 1) % 8 + 1);
        CHECK(!vv_vastu_from_bearing(45.0 * k + 22.6, 0.5, &r));
        CHECK(r.direction == (k + 1) % 8 + 1 && r.alternate == k + 1);
    }
    /* 0, 360, -360, a negative zero and a tiny negative are one direction. */
    CHECK(!vv_vastu_from_bearing(0, 0, &r));
    CHECK(!vv_vastu_from_bearing(360, 0, &q));
    CHECK(r.bearing == 0 && q.bearing == 0 && q.direction == VV_VASTU_N);
    CHECK(!vv_vastu_from_bearing(-360, 0, &q) && q.bearing == 0 && !signbit(q.bearing));
    CHECK(!vv_vastu_from_bearing(-0.0, 0, &q) && q.bearing == 0 && !signbit(q.bearing));
    CHECK(!vv_vastu_from_bearing(-1e-20, 0, &q) && q.bearing == 0 && q.direction == VV_VASTU_N);
    CHECK(!vv_vastu_from_bearing(359.999, 0, &q) && q.direction == VV_VASTU_N);
    CHECK(!vv_vastu_from_bearing(725, 0, &q) && q.direction == VV_VASTU_N);
    NEAR(q.bearing, 5, 1e-12);
    CHECK(vv_vastu_from_bearing(NAN, 0, &q) == VV_VASTU_INVALID && !q.direction);
    CHECK(vv_vastu_from_bearing(INFINITY, 0, &q) == VV_VASTU_INVALID);
    CHECK(vv_vastu_from_bearing(0, -1, &q) == VV_VASTU_INVALID);
    CHECK(vv_vastu_from_bearing(0, 23, &q) == VV_VASTU_INVALID);
    CHECK(vv_vastu_from_bearing(0, NAN, &q) == VV_VASTU_INVALID);
    CHECK(vv_vastu_from_bearing(0, 0, NULL) == VV_VASTU_INVALID);
}

static void points(void) {
    vv_vastu_plan p = true_north(0);
    vv_vastu_place r;
    int turn, k;
    CHECK(dir(&p, 0, 5) == VV_VASTU_N && dir(&p, 5, 5) == VV_VASTU_NE);
    CHECK(dir(&p, 5, 0) == VV_VASTU_E && dir(&p, 5, -5) == VV_VASTU_SE);
    CHECK(dir(&p, 0, -5) == VV_VASTU_S && dir(&p, -5, -5) == VV_VASTU_SW);
    CHECK(dir(&p, -5, 0) == VV_VASTU_W && dir(&p, -5, 5) == VV_VASTU_NW);
    p.y_down = 1; /* pixels: a smaller y is higher on the page */
    CHECK(dir(&p, 0, -5) == VV_VASTU_N && dir(&p, 5, 5) == VV_VASTU_SE);
    /* North arrow pointing right: the top of the page is west. */
    p = true_north(90);
    CHECK(dir(&p, 5, 0) == VV_VASTU_N && dir(&p, 0, 5) == VV_VASTU_W);
    CHECK(dir(&p, 0, -5) == VV_VASTU_E && dir(&p, -5, 0) == VV_VASTU_S);
    /* Turning the whole sheet with its arrow never changes the answer. */
    for (turn = -360; turn <= 360; turn += 7) {
        p = true_north(turn);
        for (k = 0; k < 360; k += 5) {
            double a = (k + turn) * RAD;
            CHECK(!vv_vastu_locate(&p, pt(3 * sin(a), 3 * cos(a)), &r));
            CHECK(r.direction == (int)((k + 22.5) / 45) % 8 + 1);
            CHECK(fabs(remainder(r.bearing - k, 360)) < 1e-9);
        }
    }
    /* Compass north 10 degrees east of true north adds 10 to every bearing. */
    p = true_north(0);
    p.north = VV_VASTU_NORTH_MAGNETIC;
    p.declination_deg = 10;
    CHECK(!vv_vastu_locate(&p, pt(0, 1), &r));
    NEAR(r.bearing, 10, 1e-9);
    NEAR(r.plan_bearing, 0, 1e-9);
    p.north = VV_VASTU_NORTH_TRUE; /* a declination needs a magnetic north */
    CHECK(vv_vastu_locate(&p, pt(0, 1), &r) == VV_VASTU_INVALID);

    /* The centre, its radius and the scale. */
    p = true_north(30);
    p.centre_x = 4;
    p.centre_y = 3;
    CHECK(!vv_vastu_locate(&p, pt(4, 3), &r));
    CHECK(r.direction == VV_VASTU_CENTRE && r.distance == 0);
    CHECK(isnan(r.bearing) && isnan(r.plan_bearing) && isnan(r.metres));
    CHECK(dir(&p, 4, 3.001) == VV_VASTU_NW);
    p.centre_radius = 0.5;
    p.metres_per_unit = 0.3048;
    CHECK(dir(&p, 4, 3.5) == VV_VASTU_CENTRE && dir(&p, 4, 3.6) == VV_VASTU_NW);
    CHECK(!vv_vastu_locate(&p, pt(7, 7), &r));
    NEAR(r.distance, 5, 1e-12);
    NEAR(r.metres, 1.524, 1e-12);

    /* Unknown north: no direction is guessed, the centre is still known. */
    p.north = VV_VASTU_NORTH_NONE;
    CHECK(vv_vastu_locate(&p, pt(7, 3), &r) == VV_VASTU_NORTH_UNKNOWN);
    CHECK(!r.direction && !r.alternate && isnan(r.bearing));
    NEAR(r.plan_bearing, 90, 1e-9);
    NEAR(r.distance, 3, 1e-12);
    CHECK(!vv_vastu_locate(&p, pt(4, 3), &r) && r.direction == VV_VASTU_CENTRE);

    CHECK(vv_vastu_locate(NULL, pt(0, 0), &r) == VV_VASTU_INVALID);
    CHECK(vv_vastu_locate(&p, pt(0, 0), NULL) == VV_VASTU_INVALID);
    CHECK(vv_vastu_locate(&p, pt(NAN, 0), &r) == VV_VASTU_INVALID && !r.direction);
    p = true_north(361);
    CHECK(dir(&p, 1, 1) == -1);
    p = true_north(NAN);
    CHECK(dir(&p, 1, 1) == -1);
    p = true_north(0);
    p.north = 3;
    CHECK(dir(&p, 1, 1) == -1);
    p = true_north(0);
    p.centre_radius = -1;
    CHECK(dir(&p, 1, 1) == -1);
    p = true_north(0);
    p.centre_x = -1e308;
    CHECK(dir(&p, 1e308, 1) == -1); /* the difference overflows */
}

/* L-shaped: a 10 x 4 block with a 4 x 6 block on its left end. */
static const vv_vastu_point L_PLAN[] = {{0, 0}, {10, 0}, {10, 4}, {4, 4}, {4, 10}, {0, 10}};

static void outlines(void) {
    static const vv_vastu_point square[] = {{1, 1}, {5, 1}, {5, 3}, {1, 3}, {1, 1}};
    static const vv_vastu_point bow[] = {{0, 0}, {4, 4}, {4, 0}, {0, 4}};
    static const vv_vastu_point flat[] = {{0, 0}, {1, 1}, {2, 2}};
    static const vv_vastu_point repeat[] = {{0, 0}, {4, 0}, {4, 0}, {0, 4}};
    static const vv_vastu_point spike[] = {{0, 0}, {4, 0}, {4, 4}, {4, 2}, {0, 4}};
    static const vv_vastu_point pinch[] = {{0, 0}, {4, 0}, {4, 4}, {2, 0}, {0, 4}};
    static const vv_vastu_point bad[] = {{0, 0}, {NAN, 0}, {4, 4}};
    vv_vastu_point c, far[6], reversed[6];
    double area;
    int i;
    CHECK(!vv_vastu_centroid(square, 4, &c, &area) && c.x == 3 && c.y == 2 && area == 8);
    CHECK(!vv_vastu_centroid(square, 5, &c, NULL) && c.x == 3 && c.y == 2); /* closed */
    /* By hand: (40*(5,2) + 24*(2,7)) / 64. */
    CHECK(!vv_vastu_centroid(L_PLAN, 6, &c, &area) && area == 64);
    NEAR(c.x, 3.875, 1e-12);
    NEAR(c.y, 3.875, 1e-12);
    for (i = 0; i < 6; ++i) {
        reversed[i] = L_PLAN[5 - i];
        far[i] = pt(L_PLAN[i].x + 5e5, L_PLAN[i].y + 3e6); /* survey coordinates */
    }
    CHECK(!vv_vastu_centroid(reversed, 6, &c, &area) && area == 64);
    NEAR(c.x, 3.875, 1e-12);
    CHECK(!vv_vastu_centroid(far, 6, &c, NULL));
    NEAR(c.x, 5e5 + 3.875, 1e-8);
    NEAR(c.y, 3e6 + 3.875, 1e-8);
    CHECK(!vv_vastu_box_centre(L_PLAN, 6, &c) && c.x == 5 && c.y == 5);
    CHECK(vv_vastu_centroid(bow, 4, &c, &area) == VV_VASTU_BAD_OUTLINE);
    CHECK(isnan(c.x) && isnan(area));
    CHECK(vv_vastu_centroid(flat, 3, &c, NULL) == VV_VASTU_BAD_OUTLINE);
    CHECK(vv_vastu_centroid(repeat, 4, &c, NULL) == VV_VASTU_BAD_OUTLINE);
    CHECK(vv_vastu_centroid(spike, 5, &c, NULL) == VV_VASTU_BAD_OUTLINE);
    CHECK(vv_vastu_centroid(pinch, 5, &c, NULL) == VV_VASTU_BAD_OUTLINE);
    CHECK(vv_vastu_centroid(square, 2, &c, NULL) == VV_VASTU_BAD_OUTLINE);
    CHECK(vv_vastu_centroid(square, 0, &c, NULL) == VV_VASTU_BAD_OUTLINE);
    CHECK(vv_vastu_centroid(bad, 3, &c, NULL) == VV_VASTU_INVALID);
    CHECK(vv_vastu_centroid(NULL, 3, &c, NULL) == VV_VASTU_INVALID);
    CHECK(vv_vastu_box_centre(bow, 4, &c) == VV_VASTU_BAD_OUTLINE && isnan(c.x));
}

static int inside(const vv_vastu_point *c, size_t n, double x, double y) {
    size_t i, j;
    int in = 0;
    for (i = 0, j = n - 1; i < n; j = i++)
        if ((c[i].y > y) != (c[j].y > y) &&
            x < (c[j].x - c[i].x) * (y - c[i].y) / (c[j].y - c[i].y) + c[i].x) in = !in;
    return in;
}

static void shares(void) {
    static const vv_vastu_point square[] = {{-2, -2}, {2, -2}, {2, 2}, {-2, 2}};
    static const vv_vastu_point east[] = {{5, -1}, {6, -1}, {6, 1}, {5, 1}};
    static const double centres[][2] = {{3.875, 3.875}, {5, 5}, {-3, 12}, {4, 4}, {0, 0}};
    static const double norths[] = {0, 22.5, 33, 180, -77};
    vv_vastu_plan p = true_north(0);
    double s[8], sum;
    size_t a, b;
    int k, i, j, down;
    CHECK(!vv_vastu_room_shares(&p, square, 4, s));
    /* Central square: side sectors tan(22.5)/4 each, corner ones the rest. */
    for (k = 0; k < 8; ++k)
        NEAR(s[k], k % 2 ? 0.25 - tan(22.5 * RAD) / 4 : tan(22.5 * RAD) / 4, 1e-12);
    CHECK(!vv_vastu_room_shares(&p, east, 4, s));
    NEAR(s[2], 1, 1e-12);
    CHECK(s[0] == 0 && s[1] == 0 && s[3] == 0 && s[6] == 0);
    /* Concave room, centre inside, outside, on a corner; compared by sampling. */
    for (a = 0; a < 5; ++a) for (b = 0; b < 5; ++b) for (down = 0; down < 2; ++down) {
        double grid[8] = {0}, total = 0;
        p = true_north(norths[b]);
        p.centre_x = centres[a][0];
        p.centre_y = centres[a][1];
        p.y_down = down;
        if (down) {
            p.north = VV_VASTU_NORTH_MAGNETIC;
            p.declination_deg = 12;
        }
        CHECK(!vv_vastu_room_shares(&p, L_PLAN, 6, s));
        for (i = 0; i < 400; ++i) for (j = 0; j < 400; ++j) {
            double x = (i + 0.5) / 40, y = (j + 0.5) / 40;
            vv_vastu_place r;
            if (!inside(L_PLAN, 6, x, y)) continue;
            vv_vastu_locate(&p, pt(x, y), &r);
            if (r.direction >= 1 && r.direction <= 8) { ++grid[r.direction - 1]; ++total; }
        }
        for (sum = 0, k = 0; k < 8; ++k) {
            NEAR(s[k], grid[k] / total, 3e-3);
            sum += s[k];
        }
        NEAR(sum, 1, 1e-9);
    }
    p = true_north(0);
    p.north = VV_VASTU_NORTH_NONE;
    CHECK(vv_vastu_room_shares(&p, square, 4, s) == VV_VASTU_NORTH_UNKNOWN && s[0] == 0);
    CHECK(vv_vastu_room_shares(&p, square, 2, s) == VV_VASTU_BAD_OUTLINE);
    CHECK(vv_vastu_room_shares(NULL, square, 4, s) == VV_VASTU_INVALID);
    CHECK(vv_vastu_room_shares(&p, square, 4, NULL) == VV_VASTU_INVALID);
}

static void entrances(void) {
    vv_vastu_plan p = true_north(0);
    vv_vastu_point flipped[6], reversed[6];
    vv_vastu_entrance e;
    int i;
    p.centre_x = p.centre_y = 3.875;
    /* In the south wall near the east end: stands south-east, faces south. */
    CHECK(!vv_vastu_locate_entrance(&p, L_PLAN, 6, pt(8, 0), pt(9, 0), 0, &e));
    CHECK(e.wall == 1 && e.position.direction == VV_VASTU_SE && e.facing.direction == VV_VASTU_S);
    NEAR(e.facing.bearing, 180, 1e-9);
    CHECK(isnan(e.facing.distance));
    /* In the notch (wall 3) it faces north although the wall is inside the box. */
    CHECK(!vv_vastu_locate_entrance(&p, L_PLAN, 6, pt(6, 4), pt(7, 4), 0, &e));
    CHECK(e.wall == 3 && e.position.direction == VV_VASTU_E && e.facing.direction == VV_VASTU_N);
    CHECK(!vv_vastu_locate_entrance(&p, L_PLAN, 6, pt(4, 6), pt(4, 7), 0, &e));
    CHECK(e.wall == 4 && e.position.direction == VV_VASTU_N && e.facing.direction == VV_VASTU_E);
    /* Winding and the y axis do not change the answer. */
    for (i = 0; i < 6; ++i) {
        reversed[i] = L_PLAN[5 - i];
        flipped[i] = pt(L_PLAN[i].x, -L_PLAN[i].y);
    }
    CHECK(!vv_vastu_locate_entrance(&p, reversed, 6, pt(9, 0), pt(8, 0), 0, &e));
    CHECK(e.position.direction == VV_VASTU_SE && e.facing.direction == VV_VASTU_S);
    p.y_down = 1;
    p.centre_y = -3.875;
    CHECK(!vv_vastu_locate_entrance(&p, flipped, 6, pt(8, 0), pt(9, 0), 0, &e));
    CHECK(e.position.direction == VV_VASTU_SE && e.facing.direction == VV_VASTU_S);
    CHECK(!vv_vastu_locate_entrance(&p, flipped, 6, pt(4, -6), pt(4, -7), 0, &e));
    CHECK(e.position.direction == VV_VASTU_N && e.facing.direction == VV_VASTU_E);
    /* On a slanted wall with inexact coordinates, zero tolerance still works
     * (fused multiply-add leaves a residue of about 1e-16 here). */
    p = true_north(0);
    for (i = 1; i < 9; ++i) {
        vv_vastu_point slope[3], j1, j2;
        slope[0] = pt(0.1, 0.2);
        slope[1] = pt(7.3, 3.1);
        slope[2] = pt(0.1, 9.7);
        j1 = pt(0.1 + 7.2 * i / 10, 0.2 + 2.9 * i / 10);
        j2 = pt(0.1 + 7.2 * (i + 1) / 10, 0.2 + 2.9 * (i + 1) / 10);
        CHECK(!vv_vastu_locate_entrance(&p, slope, 3, j1, j2, 0, &e));
        CHECK(e.wall == 1 && e.facing.direction == VV_VASTU_S);
        NEAR(e.facing.bearing, atan2(7.2, 2.9) / RAD + 90, 1e-9);
    }
    /* Off the wall, around a corner, unknown north, bad input. */
    p = true_north(0);
    CHECK(vv_vastu_locate_entrance(&p, L_PLAN, 6, pt(8, .1), pt(9, .1), .05, &e) ==
          VV_VASTU_NOT_ON_WALL && !e.wall && !e.position.direction);
    CHECK(!vv_vastu_locate_entrance(&p, L_PLAN, 6, pt(8, .1), pt(9, .1), .2, &e));
    CHECK(vv_vastu_locate_entrance(&p, L_PLAN, 6, pt(9, 0), pt(10, 1), 0, &e) ==
          VV_VASTU_NOT_ON_WALL);
    CHECK(vv_vastu_locate_entrance(&p, L_PLAN, 6, pt(8, 0), pt(8, 0), 0, &e) == VV_VASTU_INVALID);
    CHECK(vv_vastu_locate_entrance(&p, L_PLAN, 6, pt(8, 0), pt(9, 0), -1, &e) == VV_VASTU_INVALID);
    CHECK(vv_vastu_locate_entrance(&p, L_PLAN, 2, pt(8, 0), pt(9, 0), 0, &e) ==
          VV_VASTU_BAD_OUTLINE);
    p.north = VV_VASTU_NORTH_NONE;
    CHECK(vv_vastu_locate_entrance(&p, L_PLAN, 6, pt(8, 0), pt(9, 0), 0, &e) ==
          VV_VASTU_NORTH_UNKNOWN);
    CHECK(e.wall == 1 && !e.position.direction && !e.facing.direction);
    NEAR(e.facing.plan_bearing, 180, 1e-9);
}

int main(void) {
    bearings();
    points();
    outlines();
    shares();
    entrances();
    CHECK(!strcmp(vv_vastu_direction_name(VV_VASTU_NE, 0), "north-east"));
    CHECK(!strcmp(vv_vastu_direction_name(VV_VASTU_SW, 1), "नैऋत्य"));
    CHECK(!vv_vastu_direction_name(-1, 0) && !vv_vastu_direction_name(10, 1));
    if (!failures) puts("vastu geometry: ok");
    return failures != 0;
}
