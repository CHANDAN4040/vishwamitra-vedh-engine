#include "internal.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "star_catalog.h"

typedef struct {
    const char *name;
    double ra, dec, pm_ra, pm_dec;
} catalogue_star;

/* Rounded J2000 coordinates and proper motions from SIMBAD Hipparcos
 * records. RA and declination in degrees, proper motion in mas/year. */
static const catalogue_star catalogue[] = {
    {"Sirius",    101.287155, -16.716116, -546.01, -1223.07},
    {"Spica",     201.298247, -11.161322,  -42.35,   -30.67},
    {"Regulus",   152.092962,  11.967209, -248.73,     5.59},
    {"Aldebaran",  68.980163,  16.509302,   62.78,  -189.36},
    {"Antares",   247.351915, -26.432002,  -10.16,   -23.21},
    {"Fomalhaut", 344.412694, -29.622236,  329.95,  -164.67},
    {"Polaris",    37.954561,  89.264109,   44.48,   -11.85},
};

/* ICRS unit vector to the mean ecliptic and equinox of date (radians):
 * frame rotation to the J2000 mean ecliptic, then ecliptic precession.
 * t is TT Julian centuries from J2000. */
void vv_precess_icrs(double t, double ux, double uy, double uz,
                     double *lambda_out, double *beta_out) {
    /* ICRS to the J2000 mean ecliptic, frame bias included (IAU 2006). */
    double e[3] = {ux, uy, uz};
    vv_icrf_to_j2000_ecliptic(e);
    double m[3][3], v[3];
    vv_precession_matrix(t, m);
    for (int i = 0; i < 3; ++i) v[i] = m[i][0] * e[0] + m[i][1] * e[1] + m[i][2] * e[2];
    *lambda_out = atan2(v[1], v[0]);
    *beta_out = asin(fmax(-1, fmin(1, v[2])));
}

/* Rotation matrix from the J2000 mean ecliptic to the mean ecliptic and
 * equinox of date (IAU 2006), built from the same angles. */
static void iau_matrix(double t, double m[3][3]) {
    const double arc = VV_RAD / 3600;
    const double eta = arc * t * (46.998973 + t * (-0.0334926 + t *
        (-0.00012559 + t * (0.000000113 - 0.0000000022 * t))));
    const double pole = arc * (629546.7936 + t * (-867.95758 + t * (0.157992 + t *
        (-0.0005371 + t * (-0.00004797 + 0.000000072 * t)))));
    const double general = arc * t * (5028.796195 + t * (1.1054348 + t *
        (0.00007964 + t * (-0.000023857 - 0.0000000383 * t))));
    /* Columns are the images of the J2000 ecliptic axes. */
    for (int k = 0; k < 3; ++k) {
        const double lambda0 = k == 0 ? 0 : k == 1 ? VV_PI / 2 : 0;
        const double beta0 = k == 2 ? VV_PI / 2 : 0;
        const double pa = cos(eta) * cos(beta0) * sin(pole - lambda0) - sin(eta) * sin(beta0);
        const double pb = cos(beta0) * cos(pole - lambda0);
        const double pc = cos(eta) * sin(beta0) + sin(eta) * cos(beta0) * sin(pole - lambda0);
        const double lambda = general + pole - atan2(pa, pb);
        /* atan2, not asin: for the ecliptic pole pc is within eta of 1, where
         * asin loses half the digits (3e-9 near J2000, 0.4 mas in positions). */
        const double beta = atan2(pc, sqrt(pa * pa + pb * pb));
        m[0][k] = cos(beta) * cos(lambda);
        m[1][k] = cos(beta) * sin(lambda);
        m[2][k] = sin(beta);
    }
}

/* IAU 2006 near the present, blended into the long-term model of
 * Vondrak et al. (2011) outside 1300-2700. */
void vv_precession_matrix_exact(double t, double m[3][3]) {
    iau_matrix(t, m);
    const double w = vv_longterm_weight(t);
    if (w == 0) return;
    double l[3][3];
    vv_longterm_precession(t, l);
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) m[i][j] += w * (l[i][j] - m[i][j]);
    /* Re-orthonormalise the columns (Gram-Schmidt). */
    for (int k = 0; k < 3; ++k) {
        for (int j = 0; j < k; ++j) {
            const double d = m[0][k] * m[0][j] + m[1][k] * m[1][j] + m[2][k] * m[2][j];
            for (int i = 0; i < 3; ++i) m[i][k] -= d * m[i][j];
        }
        const double n = sqrt(m[0][k] * m[0][k] + m[1][k] * m[1][k] + m[2][k] * m[2][k]);
        for (int i = 0; i < 3; ++i) m[i][k] /= n;
    }
}

/* The matrix at whole TT days, interpolated linearly between them: one
 * position needs it at up to nine nearby times (light time, aberration),
 * and it was 45 % of the time of an apparent planet. Over a day the
 * interpolation departs from the exact matrix by under 1e-13 radian
 * (2e-8 arcsec; the precession changes at 50" a year), and it is
 * continuous in t, as root searches need. Each thread keeps two days. */
void vv_precession_matrix(double t, double m[3][3]) {
    enum { SLOTS = 2 };
    static VV_THREAD_LOCAL struct {
        double key[SLOTS], lo[SLOTS][3][3], hi[SLOTS][3][3];
    } c = {{NAN, NAN}, {{{0}}}, {{{0}}}};
    const double u = t * 36525, k = floor(u);
    if (!(fabs(k) < 1e9)) {
        vv_precession_matrix_exact(t, m);
        return;
    }
    const int slot = (int)fmod(k, SLOTS) == 0 ? 0 : 1;
    if (c.key[slot] != k) {
        vv_precession_matrix_exact(k / 36525, c.lo[slot]);
        vv_precession_matrix_exact((k + 1) / 36525, c.hi[slot]);
        c.key[slot] = k;
    }
    const double f = u - k;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            m[i][j] = c.lo[slot][i][j] + f * (c.hi[slot][i][j] - c.lo[slot][i][j]);
}

/* Long-term correction to the IAU 2006 general precession in longitude
 * (degrees): the change in the longitude of date of the J2000 equinox. */
double vv_precession_longitude_correction(double t) {
    if (vv_longterm_weight(t) == 0) return 0;
    double a[3][3], b[3][3];
    iau_matrix(t, a);
    vv_precession_matrix_exact(t, b);
    return vv_signed_angle((atan2(b[1][0], b[0][0]) - atan2(a[1][0], a[0][0])) / VV_RAD);
}

/* Apparent place in the mean ecliptic of date of a geocentric ICRS
 * direction (x, y, z, any length), as SOFA's ICRS-to-apparent chain: light
 * deflection by the Sun (ld with the star at infinity), relativistic
 * aberration from the Earth's barycentric velocity (ab), then IAU 2006
 * precession to the ecliptic of date. */
static int star_apparent(double jd, double x, double y, double z, vv_position_result *out) {
    const double tt = vv_terrestrial(jd), t = (tt - VV_J2000) / 36525;
    const double norm = sqrt(x*x + y*y + z*z);
    if (!isfinite(norm) || norm == 0) return VV_INVALID;
    double p[3] = {x / norm, y / norm, z / norm};
    /* The Earth from the Sun (AU) and its barycentric velocity (AU/day),
     * from the ephemeris, in ICRS axes. */
    const double h = 0.01;
    double e[3], before[3], after[3], v[3];
    if (vv_centred_j2000(tt, VV_EARTH, 0, 0, e) || vv_centred_j2000(tt - h, VV_EARTH, 1, 0, before) ||
        vv_centred_j2000(tt + h, VV_EARTH, 1, 0, after))
        return VV_INVALID;
    for (int i = 0; i < 3; ++i) v[i] = (after[i] - before[i]) / (2 * h);
    vv_j2000_ecliptic_to_icrf(e);
    vv_j2000_ecliptic_to_icrf(v);
    const double em = sqrt(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]);
    const double eu[3] = {e[0] / em, e[1] / em, e[2] / em};
    const double q[3] = {p[0], p[1], p[2]};
    vv_deflect(p, q, eu, em);
    /* Aberration, special relativity included (SOFA ab). */
    static const double c = 173.1446326742403, srs = 1.97412574336e-8;   /* AU/day; AU */
    const double b[3] = {v[0] / c, v[1] / c, v[2] / c};
    const double bm1 = sqrt(1 - (b[0] * b[0] + b[1] * b[1] + b[2] * b[2]));
    const double pdv = p[0] * b[0] + p[1] * b[1] + p[2] * b[2];
    const double w1 = 1 + pdv / (1 + bm1), w2 = srs / em;
    double r[3], rn = 0;
    for (int i = 0; i < 3; ++i) {
        r[i] = p[i] * bm1 + w1 * b[i] + w2 * (b[i] - pdv * p[i]);
        rn += r[i] * r[i];
    }
    rn = sqrt(rn);
    double lambda, beta;
    vv_precess_icrs(t, r[0] / rn, r[1] / rn, r[2] / rn, &lambda, &beta);
    *out = (vv_position_result){vv_wrap(lambda / VV_RAD), beta / VV_RAD, 0};
    return VV_OK;
}

VV_EXPORT int vv_star_position(double jd, double ra, double dec,
                                double pm_ra, double pm_dec, vv_position_result *out) {
    if (!out || !isfinite(jd) || !isfinite(ra) || !isfinite(dec) ||
        fabs(dec) > 90 || !isfinite(pm_ra) || !isfinite(pm_dec))
        return VV_INVALID;
    const double t = (vv_terrestrial(jd) - VV_J2000) / 36525;
    const double a = vv_wrap(ra) * VV_RAD, d = dec * VV_RAD;
    const double years_to_rad = (100 * t / 3600000) * VV_RAD;
    const double dx = pm_ra * years_to_rad, dy = pm_dec * years_to_rad;
    const double x = cos(d) * cos(a) - dx * sin(a) - dy * sin(d) * cos(a);
    const double y = cos(d) * sin(a) + dx * cos(a) - dy * sin(d) * sin(a);
    const double z = sin(d) + dy * cos(d);
    return star_apparent(jd, x, y, z, out);
}

/* Space motion as in SOFA's starpm: the star moves in a straight line
 * from its catalogue place at J2000 with its proper motion, parallax and
 * radial velocity; the Earth's barycentric position gives the annual
 * parallax. The distance in AU comes back in out->distance_au. */
VV_EXPORT int vv_star_position_full(double jd, double ra, double dec, double pm_ra,
                                    double pm_dec, double parallax, double radial_velocity,
                                    vv_position_result *out) {
    return vv_star_position_epoch(jd, ra, dec, pm_ra, pm_dec, parallax, radial_velocity,
                                  VV_J2000, out);
}

VV_EXPORT int vv_star_position_epoch(double jd, double ra, double dec, double pm_ra,
                                     double pm_dec, double parallax, double radial_velocity,
                                     double epoch, vv_position_result *out) {
    if (!out || !isfinite(jd) || !isfinite(ra) || !isfinite(dec) || fabs(dec) > 90 ||
        !isfinite(pm_ra) || !isfinite(pm_dec) || !isfinite(parallax) ||
        !isfinite(radial_velocity) || !isfinite(epoch))
        return VV_INVALID;
    /* Unknown or negative parallax: treat as 1 microarcsecond away, where
     * the annual parallax and the radial term vanish. */
    const double plx = parallax > 1e-3 ? parallax : 1e-3;
    const double mas = VV_RAD / 3600000;
    const double distance = 1 / (plx * mas);                   /* AU */
    const double a = vv_wrap(ra) * VV_RAD, d = dec * VV_RAD;
    const double ux = cos(d) * cos(a), uy = cos(d) * sin(a), uz = sin(d);
    /* Unit vectors east and north on the sky. */
    const double ex = -sin(a), ey = cos(a);
    const double nx = -sin(d) * cos(a), ny = -sin(d) * sin(a), nz = cos(d);
    const double year = 365.25;
    const double vt_e = pm_ra * mas * distance / year, vt_n = pm_dec * mas * distance / year;
    const double vr = parallax > 1e-3 ? radial_velocity * 86400 / VV_AU_KM : 0;
    const double vx_obs = vt_e * ex + vt_n * nx + vr * ux;
    const double vy_obs = vt_e * ey + vt_n * ny + vr * uy;
    const double vz_obs = vt_n * nz + vr * uz;
    /* Rigorous space motion as SOFA starpv and starpm: the catalogue's
     * motion is as observed; Doppler terms (special relativity) turn it into
     * the inertial velocity, and the star moves along it for the interval
     * between the two observations, corrected for the change in light time. */
    const double tt = vv_terrestrial(jd), c = 173.1446326742403;
    double vx = vx_obs, vy = vy_obs, vz = vz_obs, days = tt - epoch;
    if (parallax > 1e-3) {
        const double vsr = vx * ux + vy * uy + vz * uz;
        const double st[3] = {vx - vsr * ux, vy - vsr * uy, vz - vsr * uz};
        const double betsr = vsr / c, betst = sqrt(st[0] * st[0] + st[1] * st[1] + st[2] * st[2]) / c;
        double betr = betsr, bett = betst, d = 1, del = 0;
        for (int i = 0; i < 20; ++i) {
            d = 1 + betr;
            const double w = betr * betr + bett * bett;
            del = -w / (sqrt(1 - w) + 1);
            betr = d * betsr + del;
            bett = d * betst;
        }
        const double radial = c * (d * betsr + del);
        vx = d * st[0] + radial * ux;
        vy = d * st[1] + radial * uy;
        vz = d * st[2] + radial * uz;
        const double tl1 = distance / c;
        const double gx = distance * ux + vx * (days + tl1), gy = distance * uy + vy * (days + tl1);
        const double gz = distance * uz + vz * (days + tl1);
        const double r2 = gx * gx + gy * gy + gz * gz, rdv = gx * vx + gy * vy + gz * vz;
        const double v2 = vx * vx + vy * vy + vz * vz, c2mv2 = c * c - v2;
        const double tl2 = (-rdv + sqrt(rdv * rdv + c2mv2 * r2)) / c2mv2;
        days += tl1 - tl2;
    }
    double x = distance * ux + vx * days, y = distance * uy + vy * days;
    double z = distance * uz + vz * days;
    /* Earth relative to the barycentre, J2000 ecliptic to ICRS equator. */
    double earth[3];
    if (vv_centred_j2000(tt, VV_EARTH, 1, 0, earth)) return VV_INVALID;
    const double eps0 = 84381.406 / 3600 * VV_RAD;
    x -= earth[0];
    y -= earth[1] * cos(eps0) - earth[2] * sin(eps0);
    z -= earth[1] * sin(eps0) + earth[2] * cos(eps0);
    const int status = star_apparent(jd, x, y, z, out);
    if (!status) out->distance_au = parallax > 1e-3 ? sqrt(x * x + y * y + z * z) : 0;
    return status;
}

#define CATALOGUE_SIZE ((int)(sizeof(star_catalogue) / sizeof(star_catalogue[0])))

static int same_name(const char *a, const char *b) {
    for (; *a && *b; ++a, ++b)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return *a == *b;
}

/* "HR 2491" or "HIP 32349": the catalogue number, or 0. */
static int catalogue_number(const char *name, const char *prefix) {
    const size_t n = strlen(prefix);
    for (size_t i = 0; i < n; ++i)
        if (tolower((unsigned char)name[i]) != tolower((unsigned char)prefix[i])) return 0;
    name += n;
    while (*name == ' ') ++name;
    char *end;
    const long value = strtol(name, &end, 10);
    return *name && !*end && value > 0 && value < 10000000 ? (int)value : 0;
}

/* Index into the HYG catalogue by name (any case), HR or HIP number. */
static int find_star(const char *name) {
    const int hr = catalogue_number(name, "HR"), hip = catalogue_number(name, "HIP");
    for (int i = 0; i < CATALOGUE_SIZE; ++i) {
        const vv_catalogue_entry *s = &star_catalogue[i];
        if ((hr && s->hr == hr) || (hip && s->hip == hip) ||
            (!hr && !hip && s->name[0] && same_name(name, s->name)))
            return i;
    }
    return -1;
}

VV_EXPORT int vv_named_star_position(double jd, const char *name, vv_position_result *out) {
    if (!name || !out) return VV_INVALID;
    for (size_t i = 0; i < sizeof(catalogue) / sizeof(catalogue[0]); ++i) {
        const catalogue_star *star = &catalogue[i];
        if (strcmp(name, star->name) == 0)
            return vv_star_position(jd, star->ra, star->dec, star->pm_ra, star->pm_dec, out);
    }
    const int i = find_star(name);
    if (i < 0) return VV_INVALID;
    const vv_catalogue_entry *s = &star_catalogue[i];
    /* With HYG's parallax and radial velocity where known: full space
     * motion and annual parallax. distance_au stays 0, as before. */
    const int status = vv_star_position_full(jd, s->ra, s->dec, s->pm_ra, s->pm_dec,
                                             s->parallax, s->rv, out);
    if (status == VV_OK) out->distance_au = 0;
    return status;
}

VV_EXPORT int vv_star_catalogue_count(void) {
    return CATALOGUE_SIZE;
}

VV_EXPORT int vv_find_star(const char *name) {
    return name ? find_star(name) : -1;
}

VV_EXPORT int vv_star_catalogue_entry(int index, double out[5], int ids[2], const char **name) {
    if (index < 0 || index >= CATALOGUE_SIZE) return VV_INVALID;
    const vv_catalogue_entry *s = &star_catalogue[index];
    if (out) {
        out[0] = s->ra; out[1] = s->dec; out[2] = s->pm_ra; out[3] = s->pm_dec; out[4] = s->mag;
    }
    if (ids) { ids[0] = s->hr; ids[1] = s->hip; }
    if (name) *name = s->name;
    return VV_OK;
}

VV_EXPORT int vv_star_catalogue_motion(int index, double out[2]) {
    if (!out || index < 0 || index >= CATALOGUE_SIZE) return VV_INVALID;
    out[0] = star_catalogue[index].parallax;
    out[1] = star_catalogue[index].rv;
    return VV_OK;
}
