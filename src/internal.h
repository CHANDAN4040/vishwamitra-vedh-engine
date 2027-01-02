#ifndef VV_INTERNAL_H
#define VV_INTERNAL_H

#if !defined(__wasi__) && !defined(__EMSCRIPTEN__) && !defined(VV_PUBLIC_ENTRY)
#define VV_GUARDED_UNIT
#include "data_guard.inc"
#else
#define VV_BUILDING 1
#endif
#include "vishwamitra_vedh.h"

#if defined(_WIN32)
#define VV_PUBLIC __declspec(dllexport)
#elif defined(__GNUC__)
#define VV_PUBLIC __attribute__((visibility("default"), used))
#else
#define VV_PUBLIC
#endif
#if defined(VV_GUARDED_UNIT) && defined(__GNUC__)
#define VV_EXPORT __attribute__((visibility("hidden")))
#elif defined(VV_GUARDED_UNIT)
#define VV_EXPORT
#else
#define VV_EXPORT VV_PUBLIC
#endif

#define VV_J2000 2451545.0
#define VV_RAD 0.017453292519943295769
#define VV_AU_KM 149597870.7
#define VV_PI 3.14159265358979323846

#include "channels.h"

/* Per-thread storage; WebAssembly builds are single-threaded. */
#if defined(__wasi__) || defined(__EMSCRIPTEN__)
#define VV_THREAD_LOCAL
#elif defined(_MSC_VER)
#define VV_THREAD_LOCAL __declspec(thread)
#elif defined(__GNUC__)
#define VV_THREAD_LOCAL __thread
#else
#define VV_THREAD_LOCAL _Thread_local
#endif

/* Per-thread settings (src/ephemeris.c): NaN or -1 when the thread uses
 * the process-wide value. */
int vv_thread_delta_t_model(void);
/* Fallback ephemeris (src/fallback.c) for dates without data. */
int vv_fallback_enabled(void);
void vv_analytic_planet(double tt, int body, double *lon, double *lat, double *distance);
void vv_adjust_analytic_moon(double tt, double *lon, double *lat);
void vv_analytic_moon(double tdb, double *lon, double *lat, double *distance);
int vv_fallback_geocentric(double tt, int body, double *lon, double *lat, double *dist);

double vv_curve(int channel, double jd, double scale);
void vv_curve3(const int channel[3], double tt, const double scale[3], double out[3]);
void vv_curve3_with_rate(const int channel[3], double tt, const double scale[3],
                         double out[3], double rate[3]);
int vv_channel_loaded(int channel);
double vv_curve_with_rate(int channel, double jd, double scale, double *rate);
const unsigned char *vv_channel_data(int channel, double jd);
double vv_wrap(double degree);
int vv_kalachakra_amsa(int pada);
double vv_sree_lagna(double asc, double moon);
/* Naisargika relationship of Sun ... Saturn in the order Su Mo Ma Me Ju Ve
 * Sa: 1 friend, 0 neutral, -1 enemy (chakra.c). */
extern const int vv_natural_relation[7][7];
/* Tajika relation of planets a and b (0 Sun ... 6 Saturn in traditional
 * order) from sidereal longitudes and absolute daily motions: 1 Ithasala,
 * 2 Isharaf, 0 none (tajik.c). */
int vv_tajik_relation(const double L[7], const double v[7], int a, int b);
double vv_signed_angle(double degree);
double vv_terrestrial(double jd);
double vv_tdb_minus_tt(double tt);
double vv_tdb_lookup_offset(double tt);
double vv_obliquity(double tt);
double vv_local_sidereal_time(double jd, double lon);
double vv_apparent_sidereal_time(double jd, double lon);
void vv_nutation_deg(double tt, double *dpsi, double *deps);
void vv_precess_icrs(double t, double ux, double uy, double uz,
                     double *lambda_out, double *beta_out);
void vv_precession_matrix(double t, double m[3][3]);
void vv_precession_matrix_exact(double t, double m[3][3]);
void vv_icrf_to_j2000_ecliptic(double v[3]);
void vv_j2000_ecliptic_to_icrf(double v[3]);
int vv_jovian_moon_l12(double tt, int moon, double out[3]);
int vv_apparent_geocentric(double tt, int body, double *lon, double *lat, double *dist);
enum { VV_GEO_LIGHT_TIME = 1, VV_GEO_ABERRATION = 2 };   /* aberration: with deflection */
void vv_deflect(double p[3], const double q[3], const double e[3], double em);
int vv_geocentric_j2000(double tt, int body, int options, double out[3]);
int vv_centred_j2000(double tt, int body, int barycentric, int light_time, double out[3]);
int vv_precise_earth_j2000(double tt, double out[3], double rate[3]);
int vv_encounter_state_j2000(double tt, int target, double out[3], double rate[3]);
int vv_geometric_rate_j2000(double tt, int body, int flags, double out[3]);
int vv_sun_barycentric_rate_j2000(double tt, double out[3]);
int vv_moon_j2000(double tt, int mode, double out[3]);
double vv_true_node_at(double tt);
void vv_user_ayanamsa_epoch(double *t0, double *value);
void vv_true_frame(double jd, double lon, double *theta, double *eps, double *dpsi);
double vv_ascendant_angle(double theta, double latitude, double eps);
int vv_more_houses(double jd, int system, double theta, double lat, double eps,
                   double asc, double mc, double offset, double out[12]);


/* Sun, Earth, Mercury, Venus, Mars, Jupiter, Saturn, Uranus, Neptune,
 * Pluto, Moon (barycentric, J2000 ecliptic). */
#define VV_PERTURBERS 11
int vv_perturbers_j2000(double tt, double pos[VV_PERTURBERS][3], double gm[VV_PERTURBERS]);
/* Heliocentric J2000 ecliptic position (AU) and velocity (AU/day)
 * of a packed minor body or user orbit. Either output can be NULL. */
int vv_minor_helio_j2000(double tt, int body, double position[3], double rate[3]);
/* Long-term precession (src/longterm.c); t in Julian centuries from J2000. */
double vv_longterm_weight(double t);
void vv_longterm_precession(double t, double m[3][3]);
double vv_longterm_obliquity(double t);
double vv_precession_longitude_correction(double t);
/* The planet a moon of vv_planet_moon_position orbits (src/objects.c). */
int vv_planet_moon_parent(int moon);
/* Delta T from a loaded IERS table (src/eop.c); non-zero outside it. */
int vv_eop_delta_t(double jd, double *seconds);
int vv_eop_ut1_uncertainty(double jd, double *error, int *flags);
void vv_invalidate_orbit_cache(void);
void vv_sat_teme_to_itrs_with(double ut1_1, double ut1_2, double tt, double xp, double yp,
                              double lod, const double teme[6], double out[6]);
int vv_delta_t_overridden(void);
int vv_offline_delta_t(double jd, double *seconds, double *sigma, int *flags);
double vv_delta_t_uncertainty(double jd, int *flags);
extern const double vv_fit_max[10];
/* SHA-256 of size bytes (src/sha256.c). */
void vv_sha256(const void *data, size_t size, unsigned char digest[32]);

/* Precision modes (phase 15). */
void vv_nutation_2006a_deg(double tt, double *dpsi, double *deps);
int vv_delta_t_source(double jd);
void vv_model_begin(int strict_call, int *saved_strict, int *saved_used);
int vv_model_end(int saved_strict, int saved_used);
void vv_fallback_note_use(void);
int vv_analytic_earth_state(double tt, double e[3], double v[3]);
int vv_search_chart(double jd, double lat, double lon, int mode, int flags, double out[17]);

/* A dasha year length the engine accepts (days): 0 means 365.25; any other
 * value must lie in 300-400 (360 savana, 365.2422 tropical, 365.2564
 * sidereal ...). Far outside, the period arithmetic loses its units (a
 * year of 1e308 days once looped forever in vv_dasha). */
static inline int vv_year_days_ok(double days) { return days >= 300 && days <= 400; }

#endif
