/* Vastu plan geometry: directions and places only.
 *
 * Everything here is measured from the plan. No traditional rule (which room
 * belongs where, pada or entrance grading) is stored or applied, and no
 * result is a prediction. See docs/VASTU.md. */
#ifndef VV_VASTU_H
#define VV_VASTU_H
#include <math.h>
#include <stddef.h>

/* Eight sectors of 45 degrees, clockwise, each centred on its direction. */
enum vv_vastu_direction {
    VV_VASTU_NONE, VV_VASTU_N, VV_VASTU_NE, VV_VASTU_E, VV_VASTU_SE,
    VV_VASTU_S, VV_VASTU_SW, VV_VASTU_W, VV_VASTU_NW, VV_VASTU_CENTRE
};
enum vv_vastu_north { VV_VASTU_NORTH_NONE, VV_VASTU_NORTH_TRUE, VV_VASTU_NORTH_MAGNETIC };
enum vv_vastu_status {
    VV_VASTU_OK,
    VV_VASTU_INVALID,       /* null pointer, non-finite or out-of-range input */
    VV_VASTU_NORTH_UNKNOWN, /* plan_bearing and distance are set, direction is not */
    VV_VASTU_BAD_OUTLINE,   /* under 3 corners, no area, repeated or crossing walls */
    VV_VASTU_NOT_ON_WALL
};

/* Zero-initialise, then set what is known. Lengths use the plan's own unit. */
typedef struct {
    double centre_x, centre_y;
    int y_down;                    /* 0: y grows up the page; 1: down (pixels) */
    int north;                     /* enum vv_vastu_north; 0 means unknown */
    double north_deg;              /* north arrow, clockwise from the top of the page */
    double declination_deg;        /* magnetic north only; east positive */
    double centre_radius;          /* this near the centre counts as the centre */
    double boundary_tolerance_deg; /* 0 to 22.5; for example the compass error */
    double metres_per_unit;        /* 0 means the scale is unknown */
} vv_vastu_plan;

typedef struct { double x, y; } vv_vastu_point;

typedef struct {
    int direction;       /* enum vv_vastu_direction */
    int alternate;       /* neighbour across a boundary within tolerance, else 0 */
    double bearing;      /* 0 <= b < 360, clockwise from true north; NaN if none */
    double plan_bearing; /* the same from the top of the page; NaN at the centre */
    double margin_deg;   /* to the nearest sector boundary; NaN if no bearing */
    double distance;     /* from the centre, plan units */
    double metres;       /* NaN when the scale is unknown */
} vv_vastu_place;

typedef struct {
    vv_vastu_place position; /* the middle of the opening, seen from the centre */
    vv_vastu_place facing;   /* outward normal of its wall; no distance */
    size_t wall;             /* 1-based; wall i runs from corner i to the next */
} vv_vastu_entrance;

#define VV_VASTU_SNAP_DEG 1e-9 /* absorbs rounding on an exact boundary */

static inline double vv_vastu_normalise(double degrees) {
    double d = fmod(degrees, 360.0);
    if (d < 0) d += 360.0;
    /* A tiny negative angle rounds to 360; adding 0 removes a negative zero. */
    return d >= 360.0 ? 0.0 : d + 0.0;
}

static inline vv_vastu_place vv_vastu_no_place(void) {
    vv_vastu_place p = {0, 0, NAN, NAN, NAN, NAN, NAN};
    return p;
}

/* Sector of a true bearing. An exact boundary (22.5, 67.5, ...) belongs to
 * the clockwise sector, and the other one is reported as the alternate. */
static inline enum vv_vastu_status vv_vastu_from_bearing(double bearing, double tolerance_deg,
                                                         vv_vastu_place *out) {
    double turned, offset;
    int sector;
    if (!out) return VV_VASTU_INVALID;
    *out = vv_vastu_no_place();
    if (!isfinite(bearing) || !(tolerance_deg >= 0 && tolerance_deg <= 22.5))
        return VV_VASTU_INVALID;
    out->bearing = vv_vastu_normalise(bearing);
    turned = vv_vastu_normalise(out->bearing + 22.5);
    sector = (int)(turned / 45.0);
    offset = turned - 45.0 * sector;
    if (45.0 - offset <= VV_VASTU_SNAP_DEG) {
        sector = (sector + 1) % 8;
        offset = 0;
    }
    out->direction = sector + 1;
    out->margin_deg = offset < 45.0 - offset ? offset : 45.0 - offset;
    if (out->margin_deg <= tolerance_deg || out->margin_deg <= VV_VASTU_SNAP_DEG)
        out->alternate = (offset < 22.5 ? sector + 7 : sector + 1) % 8 + 1;
    return VV_VASTU_OK;
}

static inline int vv_vastu_plan_valid(const vv_vastu_plan *p) {
    return p && isfinite(p->centre_x) && isfinite(p->centre_y) &&
        (p->y_down == 0 || p->y_down == 1) &&
        p->north >= VV_VASTU_NORTH_NONE && p->north <= VV_VASTU_NORTH_MAGNETIC &&
        isfinite(p->north_deg) && fabs(p->north_deg) <= 360 &&
        isfinite(p->declination_deg) && fabs(p->declination_deg) <= 180 &&
        (p->north == VV_VASTU_NORTH_MAGNETIC || p->declination_deg == 0) &&
        isfinite(p->centre_radius) && p->centre_radius >= 0 &&
        p->boundary_tolerance_deg >= 0 && p->boundary_tolerance_deg <= 22.5 &&
        isfinite(p->metres_per_unit) && p->metres_per_unit >= 0;
}

/* Direction of a page vector with y up. */
static inline enum vv_vastu_status vv_vastu_from_vector(const vv_vastu_plan *plan, double east,
                                                        double up, vv_vastu_place *out) {
    double page = vv_vastu_normalise(atan2(east, up) * (180.0 / 3.14159265358979323846));
    enum vv_vastu_status status = VV_VASTU_NORTH_UNKNOWN;
    *out = vv_vastu_no_place();
    if (plan->north)
        status = vv_vastu_from_bearing(page - plan->north_deg + plan->declination_deg,
                                       plan->boundary_tolerance_deg, out);
    out->plan_bearing = page;
    return status;
}

/* Place of one point (a door, a room's middle, a well) around the centre. */
static inline enum vv_vastu_status vv_vastu_locate(const vv_vastu_plan *plan, vv_vastu_point at,
                                                   vv_vastu_place *out) {
    enum vv_vastu_status status = VV_VASTU_OK;
    double dx, dy, distance;
    if (!out) return VV_VASTU_INVALID;
    *out = vv_vastu_no_place();
    if (!vv_vastu_plan_valid(plan) || !isfinite(at.x) || !isfinite(at.y))
        return VV_VASTU_INVALID;
    dx = at.x - plan->centre_x;
    dy = plan->y_down ? plan->centre_y - at.y : at.y - plan->centre_y;
    distance = hypot(dx, dy);
    if (!isfinite(distance)) return VV_VASTU_INVALID;
    if (distance <= plan->centre_radius)
        out->direction = VV_VASTU_CENTRE; /* needs no north */
    else
        status = vv_vastu_from_vector(plan, dx, dy, out);
    out->distance = distance;
    if (plan->metres_per_unit > 0) out->metres = distance * plan->metres_per_unit;
    return status;
}

static inline double vv_vastu_cross(vv_vastu_point a, vv_vastu_point b, vv_vastu_point c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

static inline int vv_vastu_in_box(vv_vastu_point a, vv_vastu_point b, vv_vastu_point p) {
    return p.x >= fmin(a.x, b.x) && p.x <= fmax(a.x, b.x) &&
           p.y >= fmin(a.y, b.y) && p.y <= fmax(a.y, b.y);
}

static inline int vv_vastu_touch(vv_vastu_point a, vv_vastu_point b,
                                 vv_vastu_point c, vv_vastu_point d) {
    double p = vv_vastu_cross(a, b, c), q = vv_vastu_cross(a, b, d);
    double r = vv_vastu_cross(c, d, a), s = vv_vastu_cross(c, d, b);
    if (((p > 0 && q < 0) || (p < 0 && q > 0)) && ((r > 0 && s < 0) || (r < 0 && s > 0)))
        return 1;
    return (p == 0 && vv_vastu_in_box(a, b, c)) || (q == 0 && vv_vastu_in_box(a, b, d)) ||
           (r == 0 && vv_vastu_in_box(c, d, a)) || (s == 0 && vv_vastu_in_box(c, d, b));
}

/* Checks a simple outline (either winding; the first corner may be repeated
 * at the end) and gives its corner count, signed area and centroid. The time
 * grows with the square of the number of corners. */
static inline enum vv_vastu_status vv_vastu_outline(const vv_vastu_point *corner, size_t count,
                                                    size_t *used, double *signed_area,
                                                    vv_vastu_point *centroid) {
    double area = 0, mx = 0, my = 0, extent = 0;
    size_t i, j, n = count;
    if (!corner && count) return VV_VASTU_INVALID;
    for (i = 0; i < n; ++i)
        if (!isfinite(corner[i].x) || !isfinite(corner[i].y)) return VV_VASTU_INVALID;
    if (n > 1 && corner[0].x == corner[n - 1].x && corner[0].y == corner[n - 1].y) --n;
    if (n < 3) return VV_VASTU_BAD_OUTLINE;
    for (i = 0; i < n; ++i) {
        vv_vastu_point a = corner[i], b = corner[(i + 1) % n], c = corner[(i + 2) % n];
        double ax = a.x - corner[0].x, ay = a.y - corner[0].y;
        double bx = b.x - corner[0].x, by = b.y - corner[0].y;
        double cross = ax * by - ay * bx;
        if (a.x == b.x && a.y == b.y) return VV_VASTU_BAD_OUTLINE;
        if (vv_vastu_cross(a, b, c) == 0 &&
            (b.x - a.x) * (c.x - b.x) + (b.y - a.y) * (c.y - b.y) < 0)
            return VV_VASTU_BAD_OUTLINE; /* a wall that doubles back */
        for (j = i + 2; j < n; ++j)
            if (!(i == 0 && j == n - 1) &&
                vv_vastu_touch(a, b, corner[j], corner[(j + 1) % n]))
                return VV_VASTU_BAD_OUTLINE;
        area += cross;
        mx += (ax + bx) * cross;
        my += (ay + by) * cross;
        extent = fmax(extent, fmax(fabs(ax), fabs(ay)));
    }
    if (!isfinite(area) || !isfinite(mx) || !isfinite(my)) return VV_VASTU_INVALID;
    if (fabs(area) <= 1e-12 * extent * extent) return VV_VASTU_BAD_OUTLINE;
    if (used) *used = n;
    if (signed_area) *signed_area = area / 2;
    if (centroid) {
        centroid->x = corner[0].x + mx / (3 * area);
        centroid->y = corner[0].y + my / (3 * area);
    }
    return VV_VASTU_OK;
}

/* Area centroid of a building or room. For an L-shaped outline it can lie
 * outside the walls. `area` may be null. */
static inline enum vv_vastu_status vv_vastu_centroid(const vv_vastu_point *corner, size_t count,
                                                     vv_vastu_point *out, double *area) {
    vv_vastu_point centre = {NAN, NAN};
    double signed_area = NAN;
    enum vv_vastu_status status;
    if (!out) return VV_VASTU_INVALID;
    status = vv_vastu_outline(corner, count, NULL, &signed_area, &centre);
    *out = centre;
    if (area) *area = fabs(signed_area);
    return status;
}

/* Middle of the rectangle around the outline, with sides along the page. */
static inline enum vv_vastu_status vv_vastu_box_centre(const vv_vastu_point *corner, size_t count,
                                                       vv_vastu_point *out) {
    vv_vastu_point low, high;
    enum vv_vastu_status status;
    size_t i;
    if (!out) return VV_VASTU_INVALID;
    out->x = out->y = NAN;
    status = vv_vastu_outline(corner, count, NULL, NULL, NULL);
    if (status) return status;
    low = high = corner[0];
    for (i = 1; i < count; ++i) {
        low.x = fmin(low.x, corner[i].x);
        low.y = fmin(low.y, corner[i].y);
        high.x = fmax(high.x, corner[i].x);
        high.y = fmax(high.y, corner[i].y);
    }
    out->x = low.x + (high.x - low.x) / 2;
    out->y = low.y + (high.y - low.y) / 2;
    return VV_VASTU_OK;
}

/* Share of a room's area in each sector: share[0] is N, share[7] is NW, sum 1.
 * The sectors meet at the centre, so centre_radius is not used here. */
static inline enum vv_vastu_status vv_vastu_room_shares(const vv_vastu_plan *plan,
                                                        const vv_vastu_point *corner,
                                                        size_t count, double share[8]) {
    const double rad = 3.14159265358979323846 / 180.0;
    double area, turn, c, s, sum = 0;
    enum vv_vastu_status status;
    size_t i, n;
    int k;
    if (!share) return VV_VASTU_INVALID;
    for (k = 0; k < 8; ++k) share[k] = 0;
    if (!vv_vastu_plan_valid(plan)) return VV_VASTU_INVALID;
    status = vv_vastu_outline(corner, count, &n, &area, NULL);
    if (status) return status;
    if (!plan->north) return VV_VASTU_NORTH_UNKNOWN;
    turn = (plan->north_deg - plan->declination_deg) * rad;
    c = cos(turn);
    s = sin(turn);
    /* The signed triangles from the centre to each wall add up to the room.
     * Cut each where its wall crosses one of the four boundary lines. */
    for (i = 0; i < n; ++i) {
        vv_vastu_point end[2];
        double cut[6] = {0, 1, 1, 1, 1, 1}, dx, dy;
        int cuts = 1, e;
        for (e = 0; e < 2; ++e) {
            vv_vastu_point p = corner[(i + (size_t)e) % n];
            double x = p.x - plan->centre_x;
            double y = plan->y_down ? plan->centre_y - p.y : p.y - plan->centre_y;
            end[e].x = x * c - y * s; /* east */
            end[e].y = x * s + y * c; /* north */
        }
        dx = end[1].x - end[0].x;
        dy = end[1].y - end[0].y;
        for (k = 0; k < 4; ++k) {
            double lx = sin((22.5 + 45 * k) * rad), ly = cos((22.5 + 45 * k) * rad);
            double slope = dx * ly - dy * lx;
            double t = slope != 0 ? -(end[0].x * ly - end[0].y * lx) / slope : -1;
            int at;
            if (!(t > 0 && t < 1)) continue;
            for (at = cuts++; at > 1 && cut[at - 1] > t; --at) cut[at] = cut[at - 1];
            cut[at] = t;
        }
        cut[cuts] = 1;
        for (k = 0; k < cuts; ++k) {
            double ax = end[0].x + cut[k] * dx, ay = end[0].y + cut[k] * dy;
            double bx = end[0].x + cut[k + 1] * dx, by = end[0].y + cut[k + 1] * dy;
            vv_vastu_place middle;
            vv_vastu_from_bearing(atan2(ax + bx, ay + by) / rad, 0, &middle);
            if (middle.direction) share[middle.direction - 1] += ax * by - ay * bx;
        }
    }
    for (k = 0; k < 8; ++k) sum += share[k];
    for (k = 0; k < 8; ++k) {
        share[k] /= sum;
        if (!(share[k] > 1e-12)) share[k] = 0; /* rounding left by cancelled triangles */
    }
    return VV_VASTU_OK;
}

/* Entrance between jambs a and b on a wall of the building's outline. Its
 * position (seen from the centre) and the way it faces are separate answers.
 * Both jambs must lie within wall_tolerance (plan units) of one wall; a
 * billionth of the wall's length is added to absorb rounding. */
static inline enum vv_vastu_status vv_vastu_locate_entrance(
    const vv_vastu_plan *plan, const vv_vastu_point *corner, size_t count, vv_vastu_point a,
    vv_vastu_point b, double wall_tolerance, vv_vastu_entrance *out) {
    enum vv_vastu_status status, facing;
    vv_vastu_point middle;
    double area, best = INFINITY, ex = 0, ey = 0, side;
    size_t i, n;
    if (!out) return VV_VASTU_INVALID;
    out->position = out->facing = vv_vastu_no_place();
    out->wall = 0;
    if (!vv_vastu_plan_valid(plan) || !isfinite(a.x) || !isfinite(a.y) || !isfinite(b.x) ||
        !isfinite(b.y) || (a.x == b.x && a.y == b.y) ||
        !(isfinite(wall_tolerance) && wall_tolerance >= 0))
        return VV_VASTU_INVALID;
    status = vv_vastu_outline(corner, count, &n, &area, NULL);
    if (status) return status;
    for (i = 0; i < n; ++i) {
        vv_vastu_point p = corner[i], q = corner[(i + 1) % n];
        double wx = q.x - p.x, wy = q.y - p.y, length2 = wx * wx + wy * wy, worst = 0;
        int e;
        for (e = 0; e < 2; ++e) {
            vv_vastu_point jamb = e ? b : a;
            double t = ((jamb.x - p.x) * wx + (jamb.y - p.y) * wy) / length2;
            t = fmin(1, fmax(0, t));
            worst = fmax(worst, hypot(jamb.x - p.x - t * wx, jamb.y - p.y - t * wy));
        }
        if (worst <= wall_tolerance + 1e-9 * sqrt(length2) && worst < best) {
            best = worst;
            ex = wx;
            ey = wy;
            out->wall = i + 1;
        }
    }
    if (!out->wall) return VV_VASTU_NOT_ON_WALL;
    middle.x = a.x + (b.x - a.x) / 2;
    middle.y = a.y + (b.y - a.y) / 2;
    status = vv_vastu_locate(plan, middle, &out->position);
    /* (ey, -ex) points out of an outline of positive area. */
    side = area > 0 ? 1 : -1;
    facing = vv_vastu_from_vector(plan, side * ey, side * (plan->y_down ? ex : -ex), &out->facing);
    return status ? status : facing;
}

/* English name, or the Sanskrit-derived Hindi one; null when out of range. */
static inline const char *vv_vastu_direction_name(int direction, int hindi) {
    static const char *const names[2][10] = {
        {"unknown", "north", "north-east", "east", "south-east", "south", "south-west",
         "west", "north-west", "centre"},
        {"अज्ञात", "उत्तर", "ईशान", "पूर्व", "आग्नेय", "दक्षिण", "नैऋत्य", "पश्चिम",
         "वायव्य", "केंद्र"}};
    return direction < 0 || direction > 9 ? NULL : names[hindi != 0][direction];
}
#endif
