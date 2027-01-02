#ifndef VISHWAMITRA_VEDH_H
#define VISHWAMITRA_VEDH_H

#include <stddef.h>

/* Exported from the Windows DLL when the library itself is compiled
 * (src/internal.h defines VV_BUILDING); plain declarations elsewhere. */
#if defined(_WIN32) && defined(VV_BUILDING)
#define VV_API __declspec(dllexport)
#else
#define VV_API
#endif

#if defined(__cplusplus)
extern "C" {
#endif

enum {
    VV_OK = 0,
    VV_INVALID = -1,
    VV_NO_EVENT = -2,
    VV_UNDEFINED_HOUSES = -3
};

/* Arguments are Julian day UT, latitude and east longitude in degrees.
 * Chart: ascendant, then longitude/speed pairs for Sun, Moon, Mercury,
 * Venus, Mars, Jupiter, Saturn and mean ascending lunar node.
 * Day: sunrise, sunset (0 if absent), sunrise Sun and Moon longitude.
 * KP: twelve Placidus cusps, then eight longitudes in chart order. */
VV_API int vv_chart(double jd, double lat, double lon, double out[17]);
VV_API int vv_day(double jd, double lat, double lon, double out[4]);
VV_API int vv_moonrise(double jd, double lat, double lon, double out[1]);
VV_API int vv_kp(double jd, double lat, double lon, double out[20]);

enum vv_body {
    VV_SUN, VV_MOON, VV_MERCURY, VV_VENUS, VV_MARS, VV_JUPITER,
    VV_SATURN, VV_URANUS, VV_NEPTUNE, VV_PLUTO, VV_BODY_COUNT
};

typedef struct {
    double longitude, latitude, distance_au;
} vv_position_result;

/* Apparent Earth-centred position in the mean ecliptic of date. */
VV_API int vv_position(double jd, int body, vv_position_result *out);
VV_API int vv_lunar_nodes(double jd, double *mean_north, double *true_north);

/* Search interval in Julian days UT, inclusive, with start <= end. Angle is
 * first body's longitude minus second body's longitude (0 conjunction,
 * 180 opposition, 0/90/180/270 for the Moon phases using Moon and Sun). */
VV_API int vv_next_alignment(int first, int second, double angle,
                      double start, double end, double *event);
VV_API int vv_next_season(double longitude, double start, double end, double *event);
VV_API int vv_next_lunar_apsis(int apogee, double start, double end,
                        double *event, double *distance_au);

enum vv_event_type { VV_SOLAR_ECLIPSE, VV_LUNAR_ECLIPSE, VV_SOLAR_TRANSIT };
enum vv_event_kind { VV_PARTIAL = 1, VV_TOTAL, VV_ANNULAR, VV_PENUMBRAL, VV_TRANSIT, VV_HYBRID };
typedef struct { double latitude, longitude; } vv_observer;
typedef struct {
    double start, peak, end;
    int kind;
    int visible;  /* -1 for a geocentric/global search. */
} vv_event_result;

/* NULL observer selects a global solar eclipse or geocentric transit.
 * An observer selects local solar contacts or supplies a visibility flag
 * for lunar eclipses and transits. Contacts are geometric, in UT. */
VV_API int vv_next_event(int type, int body, double start, double end,
                  const vv_observer *observer, vv_event_result *out);

/* Calculate contact phases around a peak from vv_next_event. The six output
 * slots are penumbral start/end, partial start/end and central start/end.
 * For solar events the penumbral slots are unused; a solar eclipse needs
 * an observer, while a planetary transit can use geocentric contacts.
 * A missing phase is NaN. The peak and contacts are in UT. */
VV_API int vv_event_contacts(int type, int body, double peak,
                      const vv_observer *observer, double out[6]);

/* Local eclipse or transit with a WGS84 ellipsoidal height in metres.
 * The angular horizon is measured in degrees from the local horizontal.
 * Visibility uses the Sun's or Moon's upper limb and 34 arcminutes of
 * standard refraction. Contact times use geometric spherical limbs.
 * out: first contact, peak, last contact (UT), event kind, visible (0 or 1). */
VV_API int vv_next_event_at_site(int type, int body, double start, double end,
                                double lat, double lon, double height, double horizon,
                                double out[5]);

/* Six contact slots as in vv_event_contacts, for the local event at
 * a WGS84 ellipsoidal height in metres. Lunar shadow contacts are geocentric. */
VV_API int vv_event_contacts_at_site(int type, int body, double peak, double lat,
                                    double lon, double height, double out[6]);

/* Local solar contacts around an eclipse peak (UT), with optional sampled
 * profiles. Lunar samples are radial offsets in metres from 1737.4 km at
 * equal position angles, from mean celestial north toward east. Supply a
 * silhouette for this observer and eclipse. Horizon samples are elevations
 * in degrees at equal azimuths, from true north clockwise. Each pointer may
 * be NULL with count zero, for a spherical Moon or level horizon. Otherwise
 * use 8 to 4096 samples without repeating the first at the end.
 * out[0..3] are C1, C2, C3 and C4 in UT; C2 and C3 are NaN for a partial
 * eclipse. out[4] is a four-bit mask of contacts above the local horizon,
 * using the solar upper limb and standard refraction. Contacts remain
 * geometric, including those below the horizon. */
VV_API int vv_solar_contacts_profile(double peak, double lat, double lon, double height,
                                    const double *limb, int limb_count,
                                    const double *horizon, int horizon_count, double out[5]);

/* The same contacts with a time series of lunar silhouettes. Use 2 to 1024
 * increasing UT Julian days within 12 hours of peak, with peak and every
 * requested contact bracketed by the epochs. Each consecutive row contains
 * limb_count radial offsets at the same position angles. Interpolation is
 * linear in time. An interval too short to bracket a contact is invalid. */
VV_API int vv_solar_contacts_profile_series(double peak, double lat, double lon, double height,
                                           const double *epochs, int epoch_count, const double *limb,
                                           int limb_count, const double *horizon, int horizon_count,
                                           double out[5]);

/* Sample isolated Baily's beads within a UT1 interval and refine detected
 * transition times. Valleys and their two defining ridges are identified
 * in the midpoint silhouette. A valley is isolated when both ridges are
 * dark and some interior ray exposes the solar photosphere. Step is in
 * seconds (0.01–5), with at most 20 million sample-angle evaluations.
 * Each output row holds start and end (UT1 Julian day, clipped to the
 * window) and the valley's position angle (degrees). Rows are in closing
 * order. Supply space for 3*capacity doubles. count returns the total,
 * even when capacity is smaller or zero (out may be NULL in that case).
 * Features shorter than the step or narrower than the angular grid
 * may be missed. The result describes geometric photospheric exposure. */
VV_API int vv_solar_beads_profile_series(double start, double end, double lat, double lon,
                                         double height, const double *epochs, int epoch_count,
                                         const double *limb, int limb_count, double step_seconds,
                                         double *out, int capacity, int *count);

/* Circumstances of a solar eclipse at a site, or of a lunar eclipse, at a
 * UT moment (for example the peak from vv_next_event). lat and lon (degrees)
 * name the site; a solar eclipse needs one, a lunar one takes NaN for none.
 * Solar: magnitude (fraction of the Sun's diameter covered), ratio of
 * the Moon's to the Sun's apparent diameter, obscuration (fraction of the
 * disc's area), separation of centres (degrees), Sun's altitude.
 * Lunar: umbral magnitude, penumbral magnitude, umbra radius and separation
 * of the Moon from the shadow axis (km, at the Moon), Moon's altitude at
 * the site (else NaN).
 * Both: out[5] Saros series, out[6] member number in the series (NaN for
 * series that began before 3000 BCE); out[7] is reserved.
 * Magnitudes are zero when there is no eclipse at that time. */
VV_API int vv_eclipse_attributes(int type, double jd, double lat, double lon, double out[8]);

/* Besselian elements of a solar eclipse at a TT Julian day (Explanatory
 * Supplement 1992, ch. 8): out[0] x, out[1] y (Earth equatorial radii, on
 * the fundamental plane, east and north), out[2] d (declination of the
 * shadow axis, degrees), out[3] l1 and out[4] l2 (radii of the penumbra
 * and umbra on the plane; l2 < 0 for a total eclipse), out[5] mu (the
 * axis's hour angle on the ephemeris meridian, degrees, as NASA tabulates
 * it: subtract 1.002738 * 15 * Delta T arcsec for Greenwich), out[6] tan
 * f1, out[7] tan f2, out[8] the UT of the instant (TT - Delta T). Lunar radii as NASA uses them, k1 =
 * 0.272488 and k2 = 0.272281; the Sun's 959.63" at 1 AU; apparent
 * positions with light deflection and aberration. */
VV_API int vv_besselian_elements(double tt, double out[9]);

/* The geometric solar shadow on the WGS84 ellipsoid at UT. Each of the
 * three outputs is latitude then east longitude: centerline, left margin,
 * right margin (facing the direction of travel). Unavailable margins are
 * NaN. Returns VV_TOTAL or VV_ANNULAR, or a negative status. */
VV_API int vv_solar_track_at(double jd, double out[6]);

/* Fraction of the solar disc obscured at each visible grid-cell center.
 * Cells run west to east and north to south in an equirectangular map.
 * Output size is columns * rows. Hidden or uneclipsed cells are zero. */
VV_API int vv_solar_coverage(double jd, int columns, int rows, double out[]);

/* Same grid as vv_solar_coverage. A cell is 1 where the Moon's upper
 * limb is above the standard horizon and 0 elsewhere. */
VV_API int vv_lunar_visibility(double jd, int columns, int rows, double out[]);

enum vv_ayanamsa {
    VV_TROPICAL, VV_LAHIRI, VV_KRISHNAMURTI, VV_RAMAN, VV_FAGAN,
    VV_USHASHASHI, VV_DJWHAL_KHUL, VV_YUKTESHWAR, VV_JN_BHASIN,
    VV_SURYASIDDHANTA, VV_SURYASIDDHANTA_MSUN, VV_ARYABHATA, VV_ARYABHATA_MSUN,
    VV_SS_REVATI, VV_SS_CITRA, VV_ARYABHATA_522, VV_LAHIRI_1940,
    VV_LAHIRI_VP285, VV_KRISHNAMURTI_VP291, VV_LAHIRI_ICRC, VV_DELUCE,
    VV_SASSANIAN, VV_HIPPARCHOS, VV_GALACTIC_CENTER_0SAG,
    /* Star-anchored ("true") ayanamsas: the star sits at a fixed sidereal
     * longitude of date (Spica 180°, zeta Piscium 359°50′, delta Cancri
     * 106°, lambda Scorpii 240°). */
    VV_TRUE_CITRA, VV_TRUE_REVATI, VV_TRUE_PUSHYA, VV_TRUE_MULA,
    /* Babylonian (Kugler 1-3, Huber, Mercier's eta Piscium, Britton),
     * Aldebaran at 15° Taurus, Mardyks' galactic alignment, Fiorenza's
     * galactic equator and the Moon-based ayanamsa of Vettius Valens:
     * all move with general precession. J2000, J1900 and B1950 measure
     * precession from that epoch's equinox. */
    VV_BABYL_KUGLER1, VV_BABYL_KUGLER2, VV_BABYL_KUGLER3, VV_BABYL_HUBER,
    VV_BABYL_ETPSC, VV_BABYL_BRITTON, VV_ALDEBARAN_15TAU,
    VV_GALALIGN_MARDYKS, VV_GALEQU_FIORENZA, VV_VALENS_MOON,
    VV_EPOCH_J2000, VV_EPOCH_J1900, VV_EPOCH_B1950,
    /* Galactic centre at 4°22'37" Sagittarius (Gil Brand), 0° Capricorn
     * (Cochrane), and at 6°40' Sagittarius projected along its hour circle
     * (Wilhelm). Ascending node of the galactic equator at 0° Sagittarius
     * (IAU 1958 pole, and the "true" pole) and at 6°40' Sagittarius (Mula).
     * True Sheoran: delta Cancri anchored like True Pushya. */
    VV_GALCENT_RGILBRAND, VV_GALCENT_COCHRANE, VV_GALCENT_MULA_WILHELM,
    VV_GALEQU_IAU1958, VV_GALEQU_TRUE, VV_GALEQU_MULA, VV_TRUE_SHEORAN,
    /* Defined by vv_set_user_ayanamsa. */
    VV_USER_AYANAMSA,
    VV_AYANAMSA_COUNT
};
enum vv_house_system {
    VV_WHOLE_SIGN, VV_EQUAL, VV_PLACIDUS, VV_PORPHYRY,
    VV_REGIOMONTANUS, VV_CAMPANUS,
    /* Sripati (Bhava Chalit) gives bhava sandhis: midpoints of the Porphyry
     * bhava madhyas. */
    VV_SRIPATI, VV_KOCH, VV_TOPOCENTRIC, VV_ALCABITIUS, VV_MORINUS,
    VV_MERIDIAN,
    /* Vehlow: equal houses with the Ascendant in the middle of house 1.
     * Equal MC: equal houses from MC + 90°. Equal Aries: 0° Aries of the
     * chosen zodiac. Carter poli-equatorial, Krusinski-Pisa-Goelzer,
     * Horizontal (azimuth), APC, Pullen sinusoidal delta and ratio, and
     * Sunshine (the Sun's semi-arcs trisected). */
    VV_VEHLOW, VV_EQUAL_MC, VV_EQUAL_ARIES, VV_CARTER, VV_KRUSINSKI,
    VV_HORIZONTAL, VV_APC, VV_PULLEN_SD, VV_PULLEN_SR, VV_SUNSHINE,
    VV_HOUSE_SYSTEM_COUNT
};
/* Delta T (TT - UT) in seconds at a UT Julian day. vv_set_delta_t fixes it
 * to a caller value (for example IERS observations); NaN restores the model. */
VV_API int vv_delta_t(double jd, double *seconds);
VV_API int vv_set_delta_t(double seconds);

/* IERS Earth orientation parameters from a finals2000A file (Bulletin A
 * columns, as published at https://datacenter.iers.org): polar motion x
 * and y (arcsec), UT1-UTC (s) and length of day (ms) at a UTC Julian day,
 * interpolated. While loaded, Delta T on the dates it covers is the
 * observed TT - UT1 = 32.184 + (TAI - UTC) - (UT1 - UTC) seconds, so
 * charts use the real Earth rotation; elsewhere the model applies.
 * Process-wide; vv_set_delta_t still takes precedence. */
VV_API int vv_load_eop(const char *path);
VV_API int vv_load_eop_memory(const char *text, size_t size);
VV_API void vv_unload_eop(void);
VV_API int vv_eop(double jd, double out[4]);
/* IERS 2010 ocean tides and subdaily libration, evaluated using the supplied
 * two-part TT and UT1 Julian days. The corrections to polar motion, UT1-UTC
 * and length of day are in arcseconds, seconds and milliseconds, as in vv_eop. */
VV_API int vv_eop_tidal_correction(double tt1, double tt2, double ut1, double ut2, double out[4]);
/* Opt into the above corrections after interpolation of loaded IERS rows.
 * 0 (default) preserves the tabulated/interpolated values, 1 adds the
 * corrections at dates covered by the table since 1972. Process-wide. */
VV_API int vv_set_eop_tides(int enabled);
/* As vv_eop with the celestial pole offsets dX and dY (arcsec; NaN where
 * the table has none, as in its predictions): out[6]. Values between
 * rows are four-point Lagrange interpolations (IERS Conventions 2010,
 * without the tidal terms), linear at the ends of the table. */
VV_API int vv_eop_full(double jd, double out[6]);
VV_API int vv_eop_range(double *first, double *last);

/* Default: offline USNO observations and forecasts with Espenak-Meeus
 * fallback. Alternatives: original Espenak-Meeus polynomials or
 * the Stephenson-Morrison-Hohenkerk splines (HMNAO Table S15, 2020) to
 * 2019 joined smoothly to their long-term parabola. Future values differ
 * between models by minutes; set an observed value with vv_set_delta_t
 * when one is known. Process-wide, like vv_set_delta_t. */
enum vv_delta_t_model { VV_DELTA_T_ESPENAK_MEEUS, VV_DELTA_T_SMH2016, VV_DELTA_T_OFFLINE };
VV_API int vv_set_delta_t_model(int model);

/* Threads. Each native call uses a consistent view of process-wide data.
 * Explicit loads, unloads and process-wide setters take effect between
 * calls. A thread can also keep settings of its own, which
 * take precedence for that thread only: a Delta T value (NaN to clear),
 * a Delta T model (-1 to clear) and the user ayanamsa (NaN to clear). */
VV_API int vv_set_thread_delta_t(double seconds);
VV_API int vv_set_thread_delta_t_model(int model);
VV_API int vv_set_thread_user_ayanamsa(double t0, double value_at_t0);

/* IAU 2000B nutation with IAU 2006 adjustments, in longitude and obliquity (degrees). */
VV_API int vv_nutation(double jd, double *dpsi, double *deps);

VV_API int vv_get_ayanamsa(double jd, int mode, double *degrees);

/* VV_USER_AYANAMSA: value (degrees) at the TT Julian day t0, moving with
 * IAU 2006 general precession. Process-wide. Default: 0 at J2000. */
VV_API int vv_set_user_ayanamsa(double t0, double value_at_t0);

/* Same layout as vv_chart, with any ayanamsa and the mean or true node. */
VV_API int vv_chart_ex(double jd, double lat, double lon, int mode, int true_node, double out[17]);
VV_API int vv_houses(double jd, double lat, double lon, int system, int mode, double out[12]);

/* Lal Kitab natal whole-sign conversion. Birth lagna is house 1.
 * Both input signs use Aries = 1 through Pisces = 12. The result is a
 * house number (1-12) and is written only on success. */
VV_API int vv_lal_kitab_house(int ascendant_sign, int planet_sign, int *house);

/* Lal Kitab natal houses for the nine grahas. Coordinates and UT Julian day
 * are as in vv_chart_ex. true_node: 0 for mean, 1 for true. Output order:
 * Sun, Moon, Mercury, Venus, Mars, Jupiter, Saturn, Rahu, Ketu. Each result
 * is a house number (1-12). Output is written only on success. */
VV_API int vv_lal_kitab_chart(double jd, double lat, double lon, int mode, int true_node,
                              double out[9]);

/* Birth weekday and time grahas from Lal Kitab (1952), pp. 41–42.
 * weekday is 0 Monday through 6 Sunday as in vv_day_of_week, using
 * the weekday that began at the last local sunrise. The caller
 * classifies the birth period and passes its graha (e.g. VV_RAHU for
 * established evening). Output: weekday graha, time graha, and the
 * weekday graha's reference house from the p. 42 table. */
VV_API int vv_lal_kitab_birth_rulers(int weekday, int time_graha, double out[3]);

/* Match the house-specific birth weekday upay (pp. 154–155).
 * Use the sunrise weekday and time graha as in vv_lal_kitab_birth_rulers.
 * affected_house is 1–12. Set time_effect_manda to 1 when the time
 * graha's effect in that house is assessed as manda, otherwise 0.
 * Return the weekday helper in a chart-order graha mask, or zero. */
VV_API int vv_lal_kitab_birth_upay(int weekday, int time_graha, int affected_house,
                                  int time_effect_manda, int *helper_grahas);

/* Historical upay reference, pp. 154–156: row in the printed graha
 * table (1–9), minimum and maximum occurrences (40 and 43), and days
 * between occurrences. Use family=0 for daily or family=1 for weekly. */
VV_API int vv_lal_kitab_upay_reference(int graha, int family, double out[4]);

/* Traditional helper-graha cases from Lal Kitab (1952), pp. 151–153. */
enum {
    VV_LK_UPAY_MANDA_RAHU = 0,
    VV_LK_UPAY_MANDA_KETU = 1,
    VV_LK_UPAY_PAPI_PAIR = 2,
    VV_LK_UPAY_MOON_VENUS = 3
};

/* Select the helper for the caller's applicable context. For PAPI_PAIR
 * supply Mars's house (1–12); for MOON_VENUS supply Mercury's house
 * (1–12). Both houses are validated in every context. rashiphal_grahas
 * limits the result to grahas the caller has classified as rashiphal.
 * Both masks use vv_lal_kitab_chart graha order. */
VV_API int vv_lal_kitab_upay_helper_mask(int context, int mars_house, int mercury_house,
                                         int rashiphal_grahas, int *helper_grahas);

/* Detect upay contexts from nine chart houses and caller-supplied
 * manda and rashiphal masks in chart order. Output: active context
 * bitmask (1 << VV_LK_UPAY_*), then the four helper masks in context
 * order. The Moon–Venus case is detected when the two share a house. */
VV_API int vv_lal_kitab_chart_upay(int sun, int moon, int mercury, int venus, int mars,
                                   int jupiter, int saturn, int rahu, int ketu,
                                   int manda_grahas, int rashiphal_grahas, double out[5]);

/* House-nine helper references from printed p. 153. Return the manda
 * occupants of house 9, followed by nine chart-order masks of their
 * respective friends that the caller has assessed as rashiphal. An
 * unafflicted graha has no helper entry. All masks use chart order. */
VV_API int vv_lal_kitab_ninth_house_upay(int sun, int moon, int mercury, int venus, int mars,
                                         int jupiter, int saturn, int rahu, int ketu,
                                         int manda_grahas, int rashiphal_grahas, double out[10]);

/* Zodiac signs of houses 1–12 from a caller-identified palm sign
 * mark at a fixed house, Lal Kitab (1952), p. 155. Output starts with
 * the sign of house 1. Houses and signs are numbered 1–12. */
VV_API int vv_lal_kitab_palm_sign_chart(int marked_house, int marked_sign, double out[12]);

/* Match the two palm-mark classes from printed p. 155. The sign mark
 * determines the ascendant and its rashiphal lord. An observed graha
 * marks grahaphal only for its own fixed house. Output is the ascendant
 * sign, its lord as a chart-order mask, and a chart-order grahaphal mask
 * for the supplied subject house. Use graha_mark_house=0 without a
 * graha mark. All other house and sign inputs are 1–12. */
VV_API int vv_lal_kitab_palm_effect_classes(int sign_mark_house, int marked_sign,
                                            int graha_mark_house, int marked_graha,
                                            int subject_house, double out[3]);

/* Property references in the house-wise table (printed p. 1004). */
enum {
    VV_LK_PROPERTY_DIRECTION = 0,
    VV_LK_PROPERTY_WALL = 1,
    VV_LK_PROPERTY_COURTYARD = 2
};

/* Return the property reference kind and its compass bearing (degrees
 * clockwise from north). The courtyard has bearing -1. */
VV_API int vv_lal_kitab_house_direction(int house, double out[2]);

/* Lal Kitab 35-year graha cycle, including its three intermediary
 * periods. Supply the first graha (VV_SUN through VV_SATURN, VV_RAHU or
 * VV_KETU) and whole months elapsed since that graha's period began.
 * Month zero is the beginning of the caller's selected starting period.
 * Output: main graha, intermediary graha, elapsed and total main months,
 * elapsed and total intermediary months. Output is written on success. */
VV_API int vv_lal_kitab_cycle(int first_graha, int elapsed_months, double out[6]);

/* Anchor a 35-year cycle to a known event (printed pp. 214–215).
 * Ages are whole months since birth. Set ends_period to 0 for an event
 * at the start of the named graha's period, or to 1 for its end.
 * Return the same six values as vv_lal_kitab_cycle at age_months. */
VV_API int vv_lal_kitab_cycle_from_event(int event_graha, int event_age_months,
                                         int ends_period, int age_months, double out[6]);

/* Lal Kitab annual house from the 1952 table. Year of life is 1 for
 * the birth-to-first-birthday interval and ranges from 1 to 120.
 * Natal and annual houses are numbered 1–12. */
VV_API int vv_lal_kitab_varshphal_house(int year_of_life, int natal_house, int *house);

/* Annual houses of all nine grahas, with natal inputs and output order
 * as in vv_lal_kitab_chart. A graha's annual house comes from the table
 * for year_of_life, not from a fresh ephemeris calculation. */
VV_API int vv_lal_kitab_varshphal(double jd, double lat, double lon, int mode, int true_node,
                                  int year_of_life, double out[9]);

/* Individual graha's effect house for the running year (1–120),
 * Lal Kitab (1952), p. 219. Divide the year by its natal house (1–12);
 * retain its natal house if the remainder is zero. The other grahas
 * are not moved. */
VV_API int vv_lal_kitab_individual_effect_house(int year_of_life, int natal_house, int *house);

/* Ordinary effect on a graha's associated living things, pp. 216–217.
 * Use divisors 12, 11 and 10 for natal houses 1, 2 and 3, and the
 * natal house number elsewhere. Retain the natal house when the
 * remainder is zero or its house is vacant. occupied_houses is a
 * natal house mask with house 1 at bit 0. */
VV_API int vv_lal_kitab_ordinary_effect_house(int year_of_life, int natal_house,
                                              int occupied_houses, int *house);

/* Children-related reference house for a running year (1–120),
 * Lal Kitab (1952), p. 217. occupied_houses is the natal mask,
 * including Ketu's natal house. Output is the house and a flag:
 * 0 for a natal reference, 1 for Ketu's annual placement. */
VV_API int vv_lal_kitab_children_effect_house(int year_of_life, int ketu_natal_house,
                                              int occupied_houses, double out[2]);

/* Month number associated with an annual placement. If the annual house
 * was occupied in the natal chart (flag 1), use its number in the
 * Vaisakh-based month sequence. Otherwise use the annual Sun's house
 * number in the sequence counted from the birthday. */
VV_API int vv_lal_kitab_varshphal_month(int annual_house, int natal_house_occupied,
                                        int annual_sun_house, int *month);

/* Rotate a numbered chart by assigning its anchor house to target_house.
 * Apply to every graha to derive a subchart. For a monthly chart, the
 * anchor is the annual Sun's house and the target is the month number. */
VV_API int vv_lal_kitab_rotate_house(int house, int anchor_house, int target_house,
                                     int *rotated_house);

/* Subcharts in the Varshphal chapter of Lal Kitab (1952), pp. 219–222. */
enum {
    VV_LK_SUBCHART_MONTH = 0,
    VV_LK_SUBCHART_DAY = 1,
    VV_LK_SUBCHART_HOUR = 2,
    VV_LK_SUBCHART_MINUTE = 3,
    VV_LK_SUBCHART_SECOND = 4,
    VV_LK_SUBCHART_NIGHT = 5,
    VV_LK_SUBCHART_DAYLIGHT = 6,
    VV_LK_SUBCHART_WEEK = 7,
    VV_LK_SUBCHART_DEGREE = 8
};

/* Rotate all nine houses in vv_lal_kitab_chart order. Supply the annual
 * chart for month, night or daylight; the preceding subchart for day,
 * hour, minute or second. Ordinals start at 1: month 1–12, day 1–31,
 * hour 1–24, minute or second 1–60. For night and daylight pass 2,
 * the fixed destination house. For week and degree, pass a destination
 * house (1–12) for Venus and the Moon respectively. Use the second chart
 * for degree as in the worked example. Output is written only on success. */
VV_API int vv_lal_kitab_subchart(int kind, int ordinal, int sun, int moon, int mercury,
                                 int venus, int mars, int jupiter, int saturn, int rahu,
                                 int ketu, double out[9]);

/* Lal Kitab rules of the 1952 edition. Graha sets are bitmasks with
 * bit 0 Sun, then Moon, Mercury, Venus, Mars, Jupiter, Saturn, Rahu and
 * bit 8 Ketu (the vv_lal_kitab_chart order). House sets are bitmasks
 * with house 1 in bit 0. Functions that read a chart take each graha's
 * house (1-12), natal or annual. */

/* Rin (debt) bits of vv_lal_kitab_analysis out[2], pp. 125-127: an enemy
 * of the graha sits in one of its houses. */
enum {
    VV_LK_RIN_PITRI = 1,         /* Jupiter 2/5/9/12: Venus, Mercury, Rahu */
    VV_LK_RIN_SELF = 2,          /* Sun 5: Venus or Saturn, Rahu, Ketu */
    VV_LK_RIN_MATRI = 4,         /* Moon 4: Ketu */
    VV_LK_RIN_STRI = 8,          /* Venus 2/7: Sun, Rahu, Moon */
    VV_LK_RIN_RELATIVES = 16,    /* Mars 1/8: Mercury, Ketu */
    VV_LK_RIN_SISTER = 32,       /* Mercury 3/6: Moon */
    VV_LK_RIN_ZALIMANA = 64,     /* Saturn 10/11: Sun, Moon, Mars */
    VV_LK_RIN_UNBORN = 128,      /* Rahu 12: Sun, Venus, Mars */
    VV_LK_RIN_DARGAHI = 256      /* Ketu 6: Moon, Mars */
};

/* Chart (teva) flags of vv_lal_kitab_analysis out[3], pp. 43-49, 226-227. */
enum {
    VV_LK_TEVA_BLIND = 1,        /* mutual enemies together in house 10 */
    VV_LK_TEVA_HALF_BLIND = 2,   /* Sun 4 and Saturn 7 (nuhrata) */
    VV_LK_TEVA_MINOR = 4,        /* houses 1/4/7/10 empty, or only papi or Mercury alone */
    VV_LK_TEVA_DHARMI = 8,       /* both of the next two conditions */
    VV_LK_TEVA_DHARMI_PAPA = 16, /* Rahu or Ketu in 4 or with the Moon */
    VV_LK_TEVA_DHARMI_SHANI = 32,/* Saturn in 11 or with Jupiter */
    VV_LK_TEVA_GURU_SHUKRA = 64  /* Jupiter and Venus together */
};

/* Masnui (artificial graha) bits of vv_lal_kitab_analysis out[5], p. 27:
 * the pair shares a house. */
enum {
    VV_LK_MASNUI_JUPITER = 1,       /* Sun + Venus */
    VV_LK_MASNUI_SUN = 2,           /* Mercury + Venus */
    VV_LK_MASNUI_MOON = 4,          /* Sun + Jupiter */
    VV_LK_MASNUI_VENUS = 8,         /* Rahu + Ketu */
    VV_LK_MASNUI_MARS_NEK = 16,     /* Sun + Mercury */
    VV_LK_MASNUI_MARS_BAD = 32,     /* Sun + Saturn */
    VV_LK_MASNUI_MERCURY = 64,      /* Jupiter + Rahu */
    VV_LK_MASNUI_SATURN_KETU = 128, /* Venus + Jupiter, Ketu-like Saturn */
    VV_LK_MASNUI_SATURN_RAHU = 256, /* Mars + Mercury, Rahu-like Saturn */
    VV_LK_MASNUI_RAHU_HIGH = 512,   /* Mars + Saturn, exalted Rahu */
    VV_LK_MASNUI_RAHU_LOW = 1024,   /* Sun + Saturn, debilitated Rahu */
    VV_LK_MASNUI_KETU_HIGH = 2048,  /* Venus + Saturn, exalted Ketu */
    VV_LK_MASNUI_KETU_LOW = 4096    /* Moon + Saturn, debilitated Ketu */
};

/* Natural relation of two grahas (VV_SUN..VV_SATURN, VV_RAHU, VV_KETU),
 * p. 31: 1 friend, 0 equal, -1 enemy, as seen from graha. */
VV_API int vv_lal_kitab_relation(int graha, int other, int *relation);

/* Fixed attributes of a house, p. 51, as graha bitmasks: lord, exalted,
 * debilitated, pakka ghar (permanent house) and the graha that awakens
 * the house when it sleeps. */
VV_API int vv_lal_kitab_house_info(int house, double out[5]);

/* Aspect (drishti) cast by a house, p. 102: up to two target houses (0
 * when absent) and the strength in percent. 1>7 and 4>10 are 100, 3>9,
 * 3>11 and 5>9 are 50, 6>12 and 8>2 are 25. Other houses cast none. */
VV_API int vv_lal_kitab_drishti(int house, double out[3]);

/* Graha-specific drishti. The first three values are the house's
 * normal targets and strength, as in vv_lal_kitab_drishti. The fourth
 * is the exceptional target (0 if absent): Mercury in 12 sees 6
 * (pp. 104, 106–107); Saturn in 6 sees 2 (pp. 616–617). The text
 * supplies no percentage for either exception. */
VV_API int vv_lal_kitab_graha_drishti(int graha, int house, double out[4]);

/* Houses explicitly named in Saturn's "eyes" rule (printed p. 597).
 * Returns a house mask with house 1 in bit 0; zero means the passage
 * gives no explicit targets for this placement. */
VV_API int vv_lal_kitab_saturn_eye_houses(int saturn_house, int *target_houses);

/* Conditional entries in Saturn's eye passage on printed p. 597. */
enum {
    VV_LK_SATURN_FIFTH_EMPTY_TENTH = 1,
    VV_LK_SATURN_FIFTH_JUPITER_KETU_TENTH = 2,
    VV_LK_SATURN_SIXTH_EMPTY_SECOND = 4,
    VV_LK_SATURN_SEVENTH_KAYAM_OR_AWAKE = 8,
    VV_LK_SATURN_EIGHTH_PAPI_OR_EMPTY_THIRD = 16,
    VV_LK_SATURN_NINTH_FRIEND_SECOND = 32,
    VV_LK_SATURN_ELEVENTH_PAP_THIRD_OR_FRIEND_FIRST = 64,
    VV_LK_SATURN_TWELFTH_FRIEND_OR_KAYAM = 128
};

/* Chart-order house inputs. Output is the explicit target-house mask
 * followed by the matching VV_LK_SATURN_* condition mask. */
VV_API int vv_lal_kitab_saturn_eye_conditions(int sun, int moon, int mercury, int venus,
                                              int mars, int jupiter, int saturn, int rahu,
                                              int ketu, double out[2]);

/* Grahas associated with Mercury's house in the Tote Ki 35 table
 * (printed pp. 1060–1061). Output is a graha mask in chart order,
 * then the Mars designation: 1 for nek, -1 for bad, 0 otherwise.
 * House 7 has two entries; house 9 is explicitly absent. */
VV_API int vv_lal_kitab_mercury_reference(int mercury_house, double out[2]);

/* Match the printed p. 51 placement table for the nine grahas.
 * Output in chart-order masks: grahaphal, rashiphal, wealth-specific
 * rashiphal, and neech (debilitation). Printed overlaps are retained.
 * The neech field describes the table dignity rather than a complete
 * contextual manda assessment. */
VV_API int vv_lal_kitab_effect_classes(int sun, int moon, int mercury, int venus, int mars,
                                       int jupiter, int saturn, int rahu, int ketu,
                                       double out[4]);

/* Apply the manda condition (pp. 122–124) to the placement rin mask
 * returned by vv_lal_kitab_analysis. manda_grahas is a graha bitmask in
 * chart order from Sun to Ketu. Each confirmed rin retains its
 * VV_LK_RIN_* bit only if its afflicted graha is in manda_grahas. */
VV_API int vv_lal_kitab_rin_confirmed(int placement_rin, int manda_grahas, int *confirmed_rin);

/* Chart analysis, pp. 27, 43-49, 97-98, 125-127 and 226-227. Output:
 * sleeping grahas, sleeping houses, rin bits, teva flags, kayam grahas
 * and masnui bits. A graha in its pakka ghar is always awake. In 1, 3,
 * 4, 5, 6 or 8 it sleeps when every house it aspects is empty; in 7, 11
 * or 12 when 1, 3 or 6 is empty; in 2 when 10 is empty; in 10 when 2 is
 * empty; in 9 when 2, 3 and 5 are empty. A house sleeps when it is empty
 * and no graha aspects it. A
 * graha is kayam when no enemy shares, owns, holds as pakka ghar or
 * aspects its house and it is not debilitated there. */
VV_API int vv_lal_kitab_analysis(int sun, int moon, int mercury, int venus, int mars,
                                 int jupiter, int saturn, int rahu, int ketu, double out[6]);

/* Source page of a two-graha reading, printed pp. 750–909. Supply
 * exactly two graha bits in vv_lal_kitab_chart order. */
VV_API int vv_lal_kitab_pair_page(int grahas, int *printed_page);

/* Selected placement headings for pairs among Mercury, Venus, Mars,
 * Saturn and the nodes, excluding the node pair (printed pp. 858–908).
 * Supply two chart-order bits and the two houses (1–12, either order).
 * Returns chapter page, shared house (0 if separated), first selected
 * heading page (0 if absent). This is a source locator, not a verdict. */
VV_API int vv_lal_kitab_pair_placement(int grahas, int first_house, int second_house,
                                       double out[3]);

/* Additional chart conditions, printed pp. 861–908. */
enum {
    VV_LK_PAIR_ME_MA_2_EMPTY_8 = 1,
    VV_LK_PAIR_ME_MA_3_VE_9 = 2,
    VV_LK_PAIR_MA_SA_10_MO_4 = 4,
    VV_LK_PAIR_ME_RA_2_3_5_6 = 8,
    VV_LK_PAIR_ME_RA_7_10_11 = 16,
    VV_LK_PAIR_ME_RA_1_4_8_9 = 32,
    VV_LK_PAIR_ME_RA_12 = 64,
    VV_LK_PAIR_VE_MA_10_OCC_2 = 128,
    VV_LK_PAIR_VE_ME_9_SUPPORT = 256,
    VV_LK_PAIR_VE_SA_4_SU_10 = 512,
    VV_LK_PAIR_VE_RA_3 = 1024,
    VV_LK_PAIR_VE_KE_1_MA_4 = 2048,
    VV_LK_PAIR_MA_RA_10_KE_4_SU_6 = 4096,
    VV_LK_PAIR_MA_KE_VE_SA = 8192,
    VV_LK_PAIR_ME_SA_4_MO_4 = 16384,
    VV_LK_PAIR_ME_KE_3_11 = 32768,
    VV_LK_PAIR_SA_RA_7_VE_4_8_9 = 65536,
    VV_LK_PAIR_SA_KE_8 = 131072
};

/* OR of matching VV_LK_PAIR_* criteria. Supply all nine houses (1–12)
 * in chart order. Extra occupants are allowed except in the empty house. */
VV_API int vv_lal_kitab_pair_context_flags(int sun, int moon, int mercury, int venus,
                                             int mars, int jupiter, int saturn, int rahu,
                                             int ketu, int *flags);

/* Rahu–Ketu chapter, pp. 914–915. For a caller-assessed adverse node
 * effect in a house, return the listed helper in chart-order bits.
 * Zero if not assessed adverse or if the house has no entry. */
VV_API int vv_lal_kitab_node_helper(int house, int adverse, int *helper);

/* Last running year in the Sun–Jupiter conjunction table (p. 751).
 * Houses are 1–12. A zero result means the grahas are in different
 * houses and the table does not apply. */
VV_API int vv_lal_kitab_sun_jupiter_year(int sun_house, int jupiter_house, int *last_year);

/* Page of a dedicated heading for three or more grahas (pp. 917–949).
 * Supply a chart-order graha mask. A valid group with no indexed
 * heading returns page 0. Masks with fewer than three bits are invalid. */
VV_API int vv_lal_kitab_group_page(int grahas, int *printed_page);

/* Named group match, printed pp. 917–949. The low two bits distinguish
 * exact occupancy from a subset. Other bits report selected premises. */
enum {
    VV_LK_MATCH_EXACT = 1,
    VV_LK_MATCH_SUBSET = 2,
    VV_LK_MATCH_JU_MA_ME_8_RA_11_KE_5 = 4,
    VV_LK_MATCH_JU_MA_KE_THROUGH_45 = 8,
    VV_LK_MATCH_MO_MA_KE_THROUGH_48 = 16,
    VV_LK_MATCH_MO_MA_KE_MANDA_7_OR_VE = 32,
    VV_LK_MATCH_ME_SA_RA_REFERENCE_7 = 64,
    VV_LK_MATCH_SU_MA_ME_SA_NASHT = 128,
    VV_LK_MATCH_SU_MA_ME_SA_KAYAM = 256,
    VV_LK_MATCH_MA_ME_SA_RA_ME_MANDA = 512,
    VV_LK_MATCH_JU_MO_VE_7_SU_MANDA = 1024,
    VV_LK_MATCH_JU_MO_VE_2_MA_NASHT = 2048,
    VV_LK_MATCH_JU_ME_SA_OUTSIDE_12_ME_MANDA = 4096,
    VV_LK_MATCH_MO_SA_RA_33_36 = 8192,
    VV_LK_MATCH_MO_SA_RA_39 = 16384,
    VV_LK_MATCH_JU_MO_ME_RA_THROUGH_42 = 32768
};

/* Three to five chart bits, year 1–120 and nine houses. Supply contextual
 * assessments as chart masks or a twelve-bit house mask (bit 0 = house 1).
 * Returns [chapter page, common house, extra occupant bits, match flags].
 * An unindexed group returns four zeros. Separated members retain only the page. */
VV_API int vv_lal_kitab_group_match(int grahas, int year_of_life, int sun, int moon, int mercury,
                                    int venus, int mars, int jupiter, int saturn, int rahu, int ketu,
                                    int manda_grahas, int manda_houses, int nasht_grahas,
                                    int kayam_grahas, double out[4]);

/* Exact reading reference for occupants of each house. Output contains
 * the printed pages for houses 1–12, zero for empty or unindexed houses.
 * Uses the individual, pair or group index according to occupancy. */
VV_API int vv_lal_kitab_chart_reading_pages(int sun, int moon, int mercury, int venus,
                                            int mars, int jupiter, int saturn, int rahu,
                                            int ketu, double out[12]);

/* Printed pp. 945–946, 949. Year 1–120. Returns the exact Jupiter,
 * Moon, Mercury, Rahu house, phase 1 through year 42 or 2 thereafter,
 * exact five-occupant house, and whether that five excludes Mercury
 * and contains exactly one node. Absent groups give zero fields. */
VV_API int vv_lal_kitab_group_context(int year_of_life, int sun, int moon, int mercury,
                                      int venus, int mars, int jupiter, int saturn, int rahu,
                                      int ketu, double out[4]);

/* Additional three-graha placement components, printed pp. 920–942.
 * A match checks only the specified houses, including with other occupants.
 * Flags are independent of vv_lal_kitab_triple_flags. */
enum {
    VV_LK_EXTRA_JU_SU_RA_5 = 1, /* 920 */
    VV_LK_EXTRA_JU_SU_KE_5 = 2, /* 920 */
    VV_LK_EXTRA_JU_MO_VE_7 = 4, /* 921 */
    VV_LK_EXTRA_JU_MO_ME_2_3_4 = 8, /* 921–922 */
    VV_LK_EXTRA_JU_MO_SA_2_9_11 = 16, /* 922 */
    VV_LK_EXTRA_JU_MO_RA_12 = 32, /* 922 */
    VV_LK_EXTRA_JU_SA_RA_2_12 = 64, /* 926–927 */
    VV_LK_EXTRA_SU_MO_VE_9 = 128, /* 928 */
    VV_LK_EXTRA_SU_MO_ME_WITH_JU_SA_RA_ANY_3 = 256, /* 928 */
    VV_LK_EXTRA_SU_MO_ME_1_7_10_2 = 512, /* 928 */
    VV_LK_EXTRA_SU_MO_RA_5 = 1024, /* 928 */
    VV_LK_EXTRA_SU_VE_ME_8 = 2048, /* 930 */
    VV_LK_EXTRA_SU_VE_ME_3_SA_12 = 4096, /* 930 */
    VV_LK_EXTRA_SU_VE_ME_9_10 = 8192, /* 930 */
    VV_LK_EXTRA_SU_VE_RA_1 = 16384, /* 931 */
    VV_LK_EXTRA_SU_VE_KE_1 = 32768, /* 931 */
    VV_LK_EXTRA_MO_MA_ME_1_4_5 = 65536, /* 936 */
    VV_LK_EXTRA_MO_MA_SA_11 = 131072, /* 936 */
    VV_LK_EXTRA_MO_MA_SA_3_4_8 = 262144, /* 936 */
    VV_LK_EXTRA_MO_ME_SA_4 = 524288, /* 937 */
    VV_LK_EXTRA_MO_SA_RA_12 = 1048576, /* 938 */
    VV_LK_EXTRA_VE_MA_ME_3 = 2097152, /* 938 */
    VV_LK_EXTRA_VE_ME_RA_7 = 4194304, /* 940 */
    VV_LK_EXTRA_VE_ME_KE_7 = 8388608, /* 940 */
    VV_LK_EXTRA_MA_ME_SA_6 = 16777216, /* 941 */
    VV_LK_EXTRA_MA_ME_SA_2_12 = 33554432, /* 941 */
    VV_LK_EXTRA_ME_RA_KE_1 = 67108864, /* 942 */
};
VV_API int vv_lal_kitab_extra_triple_flags(int sun, int moon, int mercury, int venus, int mars,
                                           int jupiter, int saturn, int rahu, int ketu, int *flags);

/* Explicit multi-graha house criteria in the 1952 text, pp. 918–943. */
enum {
    VV_LK_TRIPLE_JU_VE_ME_7 = 1,
    VV_LK_TRIPLE_JU_VE_SA_9 = 2,
    VV_LK_TRIPLE_JU_MA_SA_2 = 4,
    VV_LK_TRIPLE_JU_ME_SA_12 = 8,
    VV_LK_TRIPLE_JU_ME_RA_12 = 16,
    VV_LK_TRIPLE_JU_ME_KE_2 = 32,
    VV_LK_TRIPLE_SU_MA_SA_11 = 64,
    VV_LK_TRIPLE_SU_ME_SA_2_5_9_12 = 128,
    VV_LK_TRIPLE_SU_ME_SA_8_JU_2 = 256,
    VV_LK_TRIPLE_JU_SU_MA_8 = 512,
    VV_LK_TRIPLE_JU_SU_ME_5 = 1024,
    VV_LK_TRIPLE_JU_SU_ME_8_SA_2 = 2048,
    VV_LK_TRIPLE_JU_SU_SA_6 = 4096,
    VV_LK_TRIPLE_JU_ME_SA_7 = 8192,
    VV_LK_TRIPLE_MO_VE_ME_4 = 16384,
    VV_LK_TRIPLE_MO_VE_ME_5 = 32768,
    VV_LK_TRIPLE_SA_RA_KE_8 = 65536,
    VV_LK_TRIPLE_JU_SU_ME_2_VE_3 = 131072,
    VV_LK_TRIPLE_ME_RA_KE_1_SA_8 = 262144,
    VV_LK_TRIPLE_SU_MO_KE_5 = 524288
};

/* Report every matching criterion from nine chart-order houses. Other
 * occupants do not prevent a match. The output is a VV_LK_TRIPLE_* mask. */
VV_API int vv_lal_kitab_triple_flags(int sun, int moon, int mercury, int venus, int mars,
                                     int jupiter, int saturn, int rahu, int ketu, int *flags);

/* Placement criteria for four- and five-graha readings, pp. 945–949. */
enum {
    VV_LK_GROUP_JU_SU_VE_ME_3_EMPTY_11 = 1,
    VV_LK_GROUP_JU_MO_ME_SA_2 = 2,
    VV_LK_GROUP_JU_MO_ME_SA_6 = 4,
    VV_LK_GROUP_JU_ME_SA_RA_12 = 8,
    VV_LK_GROUP_SU_MO_MA_SA_SPLIT = 16,
    VV_LK_GROUP_SU_VE_ME_SA_4 = 32,
    VV_LK_GROUP_MO_VE_MA_SA_2 = 64,
    VV_LK_GROUP_VE_MA_ME_NODE_7 = 128,
    VV_LK_GROUP_PANCHAYAT_FIRST_SIX = 256,
    VV_LK_GROUP_PANCHAYAT_LAST_SIX = 512
};

/* Match the named exact groups in chart-order houses. The split
 * criterion is independent of the conjunctions. */
VV_API int vv_lal_kitab_large_group_flags(int sun, int moon, int mercury, int venus, int mars,
                                          int jupiter, int saturn, int rahu, int ketu, int *flags);

/* Named first-house Jupiter criteria (printed pp. 248–253). */
enum {
    VV_LK_JUPITER_FIRST_OCCUPIED_SEVENTH = 1,
    VV_LK_JUPITER_FIRST_EMPTY_SEVENTH = 2,
    VV_LK_JUPITER_FIRST_MARS_SEVENTH = 4,
    VV_LK_JUPITER_FIRST_SUN_NINTH = 8,
    VV_LK_JUPITER_FIRST_RAHU_8_12 = 16,
    VV_LK_JUPITER_FIRST_VENUS_13_15 = 32,
    VV_LK_JUPITER_FIRST_MERCURY_16_19 = 64,
    VV_LK_JUPITER_FIRST_MERCURY_LIMIT_20_21 = 128,
    VV_LK_JUPITER_FIRST_MANDA_SATURN_ANNUAL_SEVENTH = 256,
    VV_LK_JUPITER_FIRST_SATURN_NINTH = 512
};

/* Detect the selected Jupiter-in-1 placements and running-year windows.
 * Houses are natal, in chart order. Year is 1–120. saturn_manda is 0
 * or 1 according to the caller's assessment. Other Jupiter houses
 * return a zero flag mask. */
VV_API int vv_lal_kitab_jupiter_first_flags(int year_of_life, int sun, int moon, int mercury,
                                            int venus, int mars, int jupiter, int saturn,
                                            int rahu, int ketu, int saturn_manda, int *flags);

/* Selected conditions for natal Jupiter in house 2 (pp. 255–260). */
enum {
    VV_LK_JUPITER_SECOND_EMPTY_EIGHTH = 1,
    VV_LK_JUPITER_SECOND_YEAR_27 = 2,
    VV_LK_JUPITER_SECOND_YEARS_16_32 = 4,
    VV_LK_JUPITER_SECOND_LONE_KAYAM_CLEAR_NINTH = 8,
    VV_LK_JUPITER_SECOND_FOUR_HOUSES_OCCUPIED = 16,
    VV_LK_JUPITER_SECOND_EMPTY_EIGHTH_WITH_SIXTH = 32,
    VV_LK_JUPITER_SECOND_MOON_MARS_EIGHTH = 64,
    VV_LK_JUPITER_SECOND_SATURN_ANNUAL_SECOND = 128,
    VV_LK_JUPITER_SECOND_MANDA_SECOND_OR_EIGHTH = 256
};

/* Return matching second-house Jupiter criteria for a running year
 * and natal chart-order houses. Supply the caller's manda, uttam
 * and contextual kayam classifications as chart-order masks. */
VV_API int vv_lal_kitab_jupiter_second_flags(int year_of_life, int sun, int moon, int mercury,
                                             int venus, int mars, int jupiter, int saturn,
                                             int rahu, int ketu, int manda_grahas,
                                             int uttam_grahas, int kayam_grahas, int *flags);

/* Contextual inputs for the Jupiter-in-3 reading (pp. 263–265). */
enum {
    VV_LK_JUPITER_THIRD_INPUT_JUPITER_KAYAM = 1,
    VV_LK_JUPITER_THIRD_INPUT_MARS_NEK = 2,
    VV_LK_JUPITER_THIRD_INPUT_HOUSE_TWO_UTTAM = 4,
    VV_LK_JUPITER_THIRD_INPUT_MERCURY_MANDA = 8,
    VV_LK_JUPITER_THIRD_INPUT_MARS_BAD = 16,
    VV_LK_JUPITER_THIRD_INPUT_SATURN_NEK = 32
};

/* Returned Jupiter-in-3 conditions. */
enum {
    VV_LK_JUPITER_THIRD_KAYAM = 1,
    VV_LK_JUPITER_THIRD_KAYAM_ELEVENTH_OCCUPIED = 2,
    VV_LK_JUPITER_THIRD_KAYAM_NINTH_OCCUPIED = 4,
    VV_LK_JUPITER_THIRD_KAYAM_FRIEND_FIFTH = 8,
    VV_LK_JUPITER_THIRD_MARS_SECOND_OR_SATURN_NINTH = 16,
    VV_LK_JUPITER_THIRD_SATURN_SECOND = 32,
    VV_LK_JUPITER_THIRD_MERCURY_SEVENTH = 64,
    VV_LK_JUPITER_THIRD_MOON_TWELFTH = 128,
    VV_LK_JUPITER_THIRD_SATURN_FOURTH_MERCURY_MANDA = 256,
    VV_LK_JUPITER_THIRD_MARS_BAD = 512,
    VV_LK_JUPITER_THIRD_JUPITER_SLEEPING = 1024,
    VV_LK_JUPITER_THIRD_JUPITER_ANNUAL_RETURN = 2048,
    VV_LK_JUPITER_THIRD_SATURN_NEK = 4096,
    VV_LK_JUPITER_THIRD_SATURN_NINTH = 8192
};

/* Evaluate the p. 263–265 chart criteria for Jupiter in natal house 3.
 * Houses are in chart order. Context is a VV_LK_JUPITER_THIRD_INPUT_*
 * mask. Running year is 1–120. Other Jupiter houses return zero. */
VV_API int vv_lal_kitab_jupiter_third_flags(int year_of_life, int sun, int moon, int mercury,
                                            int venus, int mars, int jupiter, int saturn,
                                            int rahu, int ketu, int context, int *flags);

/* Additional contextual inputs for the Jupiter-in-4 reading. */
enum {
    VV_LK_JUPITER_FOURTH_INPUT_MOON_KAYAM = 1,
    VV_LK_JUPITER_FOURTH_INPUT_SATURN_PAPI = 2
};

/* Returned Jupiter-in-4 conditions from printed pp. 266–270. */
enum {
    VV_LK_JUPITER_FOURTH_REFERENCE_HOUSES_CLEAR = 1,
    VV_LK_JUPITER_FOURTH_MOON_FIRST_SATURN_TENTH = 2,
    VV_LK_JUPITER_FOURTH_SUN_OR_MARS_UTTAM = 4,
    VV_LK_JUPITER_FOURTH_MOON_SECOND = 8,
    VV_LK_JUPITER_FOURTH_JUPITER_SLEEPING = 16,
    VV_LK_JUPITER_FOURTH_MOON_SUPPORT = 32,
    VV_LK_JUPITER_FOURTH_MOON_KAYAM = 64,
    VV_LK_JUPITER_FOURTH_KETU_UTTAM = 128,
    VV_LK_JUPITER_FOURTH_MERCURY_UTTAM_OR_SUN_TENTH = 256,
    VV_LK_JUPITER_FOURTH_SATURN_SECOND_NINTH_TENTH = 512,
    VV_LK_JUPITER_FOURTH_RAHU_UTTAM = 1024,
    VV_LK_JUPITER_FOURTH_MERCURY_RETURN = 2048,
    VV_LK_JUPITER_FOURTH_SATURN_MANDA = 4096,
    VV_LK_JUPITER_FOURTH_ENEMY_TENTH = 8192,
    VV_LK_JUPITER_FOURTH_RAHU_MANDA = 16384,
    VV_LK_JUPITER_FOURTH_KETU_MANDA = 32768
};

/* Evaluate the chart criteria at running year 1–120. Supply chart-order
 * manda and uttam masks and the VV_LK_JUPITER_FOURTH_INPUT_* context
 * mask. Other Jupiter houses return zero. */
VV_API int vv_lal_kitab_jupiter_fourth_flags(int year_of_life, int sun, int moon, int mercury,
                                             int venus, int mars, int jupiter, int saturn,
                                             int rahu, int ketu, int manda_grahas,
                                             int uttam_grahas, int context, int *flags);

/* Textual context for the Jupiter-in-5 and Jupiter-in-6 readings. */
enum {
    VV_LK_JUPITER_MIDDLE_INPUT_SATURN_PAPI = 1,
    VV_LK_JUPITER_MIDDLE_INPUT_SECOND_DRISHTI_CLEAR = 2
};

/* Criteria from the fifth and sixth natal house chapters, pp. 271–277. */
enum {
    VV_LK_JUPITER_FIFTH_FRIEND_REFERENCE = 1,
    VV_LK_JUPITER_FIFTH_FRIEND_NINTH = 2,
    VV_LK_JUPITER_FIFTH_REFERENCE_CLEAR = 4,
    VV_LK_JUPITER_FIFTH_SATURN_NINTH = 8,
    VV_LK_JUPITER_FIFTH_SATURN_ANNUAL_NINTH = 16,
    VV_LK_JUPITER_FIFTH_SATURN_UTTAM = 32,
    VV_LK_JUPITER_FIFTH_MERCURY_UTTAM = 64,
    VV_LK_JUPITER_FIFTH_KETU_ELEVENTH = 128,
    VV_LK_JUPITER_FIFTH_KETU_MANDA = 256,
    VV_LK_JUPITER_FIFTH_KETU_OUTSIDE_FIFTH_NINTH = 512,
    VV_LK_JUPITER_FIFTH_RAHU_NINTH = 1024,
    VV_LK_JUPITER_FIFTH_RAHU_MANDA = 2048,
    VV_LK_JUPITER_SIXTH_REFERENCE_CLEAR = 4096,
    VV_LK_JUPITER_SIXTH_NO_ENEMIES_IN_2_5_9_12 = 8192,
    VV_LK_JUPITER_SIXTH_LONE_JUPITER_CLEAR_DRISHTI = 16384,
    VV_LK_JUPITER_SIXTH_MERCURY_UTTAM = 32768,
    VV_LK_JUPITER_SIXTH_KETU_UTTAM = 65536,
    VV_LK_JUPITER_SIXTH_MERCURY_MANDA = 131072,
    VV_LK_JUPITER_SIXTH_KETU_MANDA = 262144
};

/* Evaluate the chart placements at running year 1–120. Pass chart-order
 * manda and uttam masks and optional VV_LK_JUPITER_MIDDLE_INPUT_* bits.
 * The clear-drishti bit is the caller's assessment of the p. 276
 * second-house condition. Other Jupiter houses return zero. */
VV_API int vv_lal_kitab_jupiter_fifth_sixth_flags(int year_of_life, int sun, int moon, int mercury,
                                                  int venus, int mars, int jupiter, int saturn,
                                                  int rahu, int ketu, int manda_grahas,
                                                  int uttam_grahas, int context, int *flags);

/* Context for the Jupiter-in-7 and Jupiter-in-8 chapters. */
enum {
    VV_LK_JUPITER_7_8_INPUT_SATURN_PAPI = 1,
    VV_LK_JUPITER_7_8_INPUT_MARS_NEK = 2,
    VV_LK_JUPITER_7_8_INPUT_MARS_BAD = 4,
    VV_LK_JUPITER_7_8_INPUT_JUPITER_SURROUNDED_BY_ENEMIES = 8,
    VV_LK_JUPITER_7_8_INPUT_MARS_NEK_LINK_SECOND = 16
};

/* Seventh- and eighth-house criteria, printed pp. 278–286. */
enum {
    VV_LK_JUPITER_SEVENTH_SATURN_7_OR_9 = 1,
    VV_LK_JUPITER_SEVENTH_KETU_UTTAM = 2,
    VV_LK_JUPITER_SEVENTH_MERCURY_UTTAM = 4,
    VV_LK_JUPITER_SEVENTH_RAHU_UTTAM = 8,
    VV_LK_JUPITER_SEVENTH_SUN_FIRST = 16,
    VV_LK_JUPITER_SEVENTH_FRIEND_REFERENCE = 32,
    VV_LK_JUPITER_SEVENTH_FIRST_SECOND_EMPTY = 64,
    VV_LK_JUPITER_SEVENTH_SECOND_EMPTY = 128,
    VV_LK_JUPITER_SEVENTH_ENEMY_REFERENCE = 256,
    VV_LK_JUPITER_SEVENTH_VENUS_MANDA = 512,
    VV_LK_JUPITER_SEVENTH_SATURN_OR_MERCURY_2_6_12 = 1024,
    VV_LK_JUPITER_SEVENTH_MANDA_SATURN_OR_MERCURY_9_11 = 2048,
    VV_LK_JUPITER_SEVENTH_JUPITER_MANDA = 4096,
    VV_LK_JUPITER_EIGHTH_HOUSES_2_4_UTTAM = 8192,
    VV_LK_JUPITER_EIGHTH_MOON_REF_UTTAM = 16384,
    VV_LK_JUPITER_EIGHTH_VENUS_2_6_8 = 32768,
    VV_LK_JUPITER_EIGHTH_MERCURY_OUTSIDE_9 = 65536,
    VV_LK_JUPITER_EIGHTH_MARS_NEK_OR_LINK_SECOND = 131072,
    VV_LK_JUPITER_EIGHTH_SATURN_OR_MARS_4_7 = 262144,
    VV_LK_JUPITER_EIGHTH_JUPITER_MANDA_OR_SURROUNDED = 524288,
    VV_LK_JUPITER_EIGHTH_MARS_MANDA_OR_BAD = 1048576,
    VV_LK_JUPITER_EIGHTH_ENEMY_REFERENCE = 2097152,
    VV_LK_JUPITER_EIGHTH_MERCURY_MANDA = 4194304,
    VV_LK_JUPITER_EIGHTH_TWELFTH_EMPTY = 8388608,
    VV_LK_JUPITER_EIGHTH_RAHU_MANDA = 16777216,
    VV_LK_JUPITER_EIGHTH_KETU_MANDA = 33554432,
    VV_LK_JUPITER_EIGHTH_SATURN_SECOND = 67108864
};

/* Pass chart-order graha masks for manda and uttam, a house mask for
 * houses assessed as uttam, and VV_LK_JUPITER_7_8_INPUT_* bits.
 * Return independently matched criteria, or zero outside houses 7–8. */
VV_API int vv_lal_kitab_jupiter_seventh_eighth_flags(int sun, int moon, int mercury, int venus,
                                                      int mars, int jupiter, int saturn, int rahu,
                                                      int ketu, int manda_grahas, int uttam_grahas,
                                                      int uttam_houses, int context, int *flags);

/* Placement masks from the Jupiter chapters on printed pp. 286–303.
 * Each enum applies to its named natal house. */
enum {
    VV_LK_JUPITER_NINTH_REFERENCE_CLEAR = 1,
    VV_LK_JUPITER_NINTH_THIRD_FIFTH_EMPTY = 2,
    VV_LK_JUPITER_NINTH_FIRST_EMPTY = 4,
    VV_LK_JUPITER_NINTH_SUN_UTTAM = 8,
    VV_LK_JUPITER_NINTH_MERCURY_4_OR_5 = 16,
    VV_LK_JUPITER_NINTH_SUN_KAYAM = 32,
    VV_LK_JUPITER_NINTH_MALE_THIRD_OR_FIFTH = 64,
    VV_LK_JUPITER_NINTH_SATURN_FIFTH = 128,
    VV_LK_JUPITER_NINTH_MOON_VENUS_THIRD_FIFTH = 256
};

enum {
    VV_LK_JUPITER_TENTH_SATURN_ELEVENTH = 1,
    VV_LK_JUPITER_TENTH_REFERENCE_EMPTY = 2,
    VV_LK_JUPITER_TENTH_SECOND_EMPTY = 4,
    VV_LK_JUPITER_TENTH_SUN_FOURTH = 8,
    VV_LK_JUPITER_TENTH_SATURN_TENTH = 16,
    VV_LK_JUPITER_TENTH_VENUS_OR_MARS_FOURTH = 32,
    VV_LK_JUPITER_TENTH_SATURN_SECOND = 64,
    VV_LK_JUPITER_TENTH_SUN_3_OR_5_SATURN_9 = 128,
    VV_LK_JUPITER_TENTH_SUN_OR_MOON_SECOND = 256,
    VV_LK_JUPITER_TENTH_SUN_1_4_5 = 512,
    VV_LK_JUPITER_TENTH_SATURN_MANDA = 1024,
    VV_LK_JUPITER_TENTH_MERCURY_4_9_10 = 2048,
    VV_LK_JUPITER_TENTH_LUMINARY_2_OR_6_SATURN_UTTAM = 4096,
    VV_LK_JUPITER_TENTH_SATURN_11_KAYAM_LUMINARY = 8192
};

enum {
    VV_LK_JUPITER_ELEVENTH_THIRD_EMPTY = 1,
    VV_LK_JUPITER_ELEVENTH_FRIEND_THIRD = 2,
    VV_LK_JUPITER_ELEVENTH_FRIEND_FIFTH = 4,
    VV_LK_JUPITER_ELEVENTH_SUN_1_4_5 = 8,
    VV_LK_JUPITER_ELEVENTH_RAHU_NINTH = 16,
    VV_LK_JUPITER_ELEVENTH_MERCURY_UTTAM = 32,
    VV_LK_JUPITER_ELEVENTH_MOON_FIRST_OR_JUPITER_MANDA = 64,
    VV_LK_JUPITER_ELEVENTH_MERCURY_6_MOON_2 = 128,
    VV_LK_JUPITER_ELEVENTH_MARS_THIRD = 256,
    VV_LK_JUPITER_ELEVENTH_MERCURY_THIRD = 512
};

enum {
    VV_LK_JUPITER_TWELFTH_PAGE_299_YEAR = 1,
    VV_LK_JUPITER_TWELFTH_PAGE_301_YEAR = 2,
    VV_LK_JUPITER_TWELFTH_RAHU_SIXTH = 4,
    VV_LK_JUPITER_TWELFTH_RAHU_UTTAM = 8,
    VV_LK_JUPITER_TWELFTH_KETU_UTTAM = 16,
    VV_LK_JUPITER_TWELFTH_MERCURY_MANDA = 32,
    VV_LK_JUPITER_TWELFTH_REFERENCE_EMPTY = 64,
    VV_LK_JUPITER_TWELFTH_JUPITER_MANDA = 128,
    VV_LK_JUPITER_TWELFTH_RAHU_NEECH = 256,
    VV_LK_JUPITER_TWELFTH_PAPI_REFERENCE = 512
};

/* Pass running year 1–120, natal chart-order houses, and the caller's
 * manda, uttam and kayam graha masks. Interpret the output using the
 * enum for Jupiter's natal house. Other Jupiter houses return zero. */
VV_API int vv_lal_kitab_jupiter_ninth_twelfth_flags(int year_of_life, int sun, int moon, int mercury,
                                                    int venus, int mars, int jupiter, int saturn,
                                                    int rahu, int ketu, int manda_grahas,
                                                    int uttam_grahas, int kayam_grahas, int *flags);

/* Selected Sun Phaladesh premises from the 1952 readings. The output mask
 * is house-specific: interpret it using the enum for natal Sun. */

/* Printed pp. 318–319. */
enum {
    VV_LK_SUN_FIRST_MERCURY_SEVENTH = 1,
    VV_LK_SUN_FIRST_VENUS_SEVENTH = 2,
    VV_LK_SUN_FIRST_MARS_FIFTH = 4,
    VV_LK_SUN_FIRST_SATURN_EIGHTH = 8,
    VV_LK_SUN_FIRST_SEVENTH_EMPTY = 16,
    VV_LK_SUN_FIRST_MOON_2_SATURN_11 = 32
};

/* Printed pp. 320–322. */
enum {
    VV_LK_SUN_SECOND_EIGHTH_EMPTY = 1,
    VV_LK_SUN_SECOND_MOON_SIXTH = 2,
    VV_LK_SUN_SECOND_MERCURY_EIGHTH = 4,
    VV_LK_SUN_SECOND_RAHU_EIGHTH = 8,
    VV_LK_SUN_SECOND_KETU_EIGHTH = 16,
    VV_LK_SUN_SECOND_MERCURY_9_OR_10 = 32,
    VV_LK_SUN_SECOND_RAHU_NINTH = 64,
    VV_LK_SUN_SECOND_KETU_NINTH = 128,
    VV_LK_SUN_SECOND_MARS_NINTH = 256,
    VV_LK_SUN_SECOND_SATURN_10_OR_11 = 512,
    VV_LK_SUN_SECOND_SUN_ALONE = 1024,
    VV_LK_SUN_SECOND_MOON_EIGHTH = 2048,
    VV_LK_SUN_SECOND_MARS_1_MOON_12 = 4096,
    VV_LK_SUN_SECOND_MARS_EIGHTH = 8192
};

/* Printed pp. 324–325. */
enum {
    VV_LK_SUN_THIRD_MOON_UTTAM = 1,
    VV_LK_SUN_THIRD_MERCURY_COMPANION = 2,
    VV_LK_SUN_THIRD_MOON_MANDA = 4,
    VV_LK_SUN_THIRD_NINTH_MANDA = 8,
    VV_LK_SUN_THIRD_ELEVENTH_MANDA = 16,
    VV_LK_SUN_THIRD_MERCURY_OR_PAPI_MANDA = 32
};

/* Printed pp. 328–329. */
enum {
    VV_LK_SUN_FOURTH_JUPITER_TENTH = 1,
    VV_LK_SUN_FOURTH_VENUS_MOON_COMPANIONS = 2,
    VV_LK_SUN_FOURTH_MERCURY_COMPANION = 4,
    VV_LK_SUN_FOURTH_PAPI_MANDA = 8,
    VV_LK_SUN_FOURTH_SATURN_SEVENTH = 16,
    VV_LK_SUN_FOURTH_RAHU_MANDA_SATURN_1_JUPITER_10 = 32,
    VV_LK_SUN_FOURTH_MARS_TENTH = 64,
    VV_LK_SUN_FOURTH_MOON_1_OR_2_VENUS_5_SATURN_7 = 128
};

/* Printed pp. 332. */
enum {
    VV_LK_SUN_FIFTH_VENUS_2_OR_7 = 1,
    VV_LK_SUN_FIFTH_SATURN_ELEVENTH = 2,
    VV_LK_SUN_FIFTH_MOON_FOURTH = 4,
    VV_LK_SUN_FIFTH_JUPITER_UTTAM = 8,
    VV_LK_SUN_FIFTH_JUPITER_9_OR_12_MOON_4_SUN_KAYAM = 16
};

/* Printed pp. 333–337. */
enum {
    VV_LK_SUN_SIXTH_RAHU_OR_SATURN_FIRST = 1,
    VV_LK_SUN_SIXTH_KETU_1_OR_7 = 2,
    VV_LK_SUN_SIXTH_MARS_FOURTH = 4,
    VV_LK_SUN_SIXTH_SUN_ALONE = 8,
    VV_LK_SUN_SIXTH_SECOND_EMPTY_YEAR_22 = 16,
    VV_LK_SUN_SIXTH_MARS_TENTH = 32,
    VV_LK_SUN_SIXTH_MERCURY_TWELFTH = 64,
    VV_LK_SUN_SIXTH_RAHU_2_SATURN_8 = 128,
    VV_LK_SUN_SIXTH_MOON_12_RAHU_1 = 256,
    VV_LK_SUN_SIXTH_ANNUAL_KETU_1_OR_7 = 512
};

/* Printed pp. 338–343. */
enum {
    VV_LK_SUN_SEVENTH_FIRST_EMPTY = 1,
    VV_LK_SUN_SEVENTH_SUN_ALONE = 2,
    VV_LK_SUN_SEVENTH_VENUS_OR_PAPI_SECOND = 4,
    VV_LK_SUN_SEVENTH_MERCURY_NINTH = 8,
    VV_LK_SUN_SEVENTH_EIGHTH_OCCUPIED_ANNUAL_SECOND = 16,
    VV_LK_SUN_SEVENTH_SATURN_FIRST = 32
};

/* Printed pp. 345–346. */
enum {
    VV_LK_SUN_EIGHTH_FRIEND_FIRST = 1,
    VV_LK_SUN_EIGHTH_FRIEND_COMPANION = 2,
    VV_LK_SUN_EIGHTH_SUN_ALONE = 4,
    VV_LK_SUN_EIGHTH_VENUS_1_5_10 = 8,
    VV_LK_SUN_EIGHTH_JUPITER_MANDA = 16,
    VV_LK_SUN_EIGHTH_MERCURY_SECOND = 32
};

/* Printed pp. 348–349. */
enum {
    VV_LK_SUN_NINTH_MERCURY_3_OR_5 = 1,
    VV_LK_SUN_NINTH_RAHU_1_3_5 = 2
};

/* Printed pp. 351–352. */
enum {
    VV_LK_SUN_TENTH_SUN_ALONE = 1,
    VV_LK_SUN_TENTH_MOON_FOURTH = 2,
    VV_LK_SUN_TENTH_VENUS_4_SATURN_MANDA = 4,
    VV_LK_SUN_TENTH_PAPI_6_OR_7_THROUGH_34 = 8,
    VV_LK_SUN_TENTH_SATURN_MANDA = 16,
    VV_LK_SUN_TENTH_FOURTH_EMPTY = 32
};

/* Printed pp. 354–355. */
enum {
    VV_LK_SUN_ELEVENTH_SUN_ALONE = 1,
    VV_LK_SUN_ELEVENTH_MOON_8_SATURN_MANDA_MERCURY_3 = 2
};

/* Printed pp. 357–358. */
enum {
    VV_LK_SUN_TWELFTH_VENUS_MERCURY_COMPANIONS = 1,
    VV_LK_SUN_TWELFTH_SATURN_SIXTH = 2,
    VV_LK_SUN_TWELFTH_KETU_SECOND_AFTER_24 = 4,
    VV_LK_SUN_TWELFTH_SUN_ALONE = 8,
    VV_LK_SUN_TWELFTH_PAPI_FIRST = 16,
    VV_LK_SUN_TWELFTH_MOON_SIXTH = 32
};

/* Running year 1–120; natal chart-order houses 1–12. Graha masks use
 * bits 0–8 in chart order, and the manda house mask uses bits 0–11.
 * Contextual assessments are caller-supplied; zero means none supplied.
 * Return matched premises, not an automated narrative or forecast. */
VV_API int vv_lal_kitab_sun_house_flags(int year_of_life, int sun, int moon, int mercury,
                                      int venus, int mars, int jupiter, int saturn,
                                      int rahu, int ketu, int manda_grahas, int uttam_grahas,
                                      int kayam_grahas, int manda_houses, int *flags);

/* Selected Moon Phaladesh premises from the 1952 readings. Interpret
 * the output using the enum for the natal Moon house. */

/* Printed pp. 372–377. */
enum {
    VV_LK_MOON_FIRST_JUPITER_4_SATURN_10 = 1,
    VV_LK_MOON_FIRST_VENUS_SEVENTH = 2,
    VV_LK_MOON_FIRST_MERCURY_SEVENTH = 4,
    VV_LK_MOON_FIRST_SEVENTH_EMPTY_BEFORE_24 = 8,
    VV_LK_MOON_FIRST_EIGHTH_MANDA = 16,
    VV_LK_MOON_FIRST_ANNUAL_FIRST = 32,
    VV_LK_MOON_FIRST_VENUS_MERCURY_7 = 64,
    VV_LK_MOON_FIRST_MARS_MERCURY_7 = 128
};

/* Printed pp. 378–382. */
enum {
    VV_LK_MOON_SECOND_MERCURY_SIXTH = 1,
    VV_LK_MOON_SECOND_SUN_1_SATURN_11 = 2,
    VV_LK_MOON_SECOND_JUPITER_UTTAM = 4,
    VV_LK_MOON_SECOND_VENUS_UTTAM = 8,
    VV_LK_MOON_SECOND_KETU_TWELFTH = 16,
    VV_LK_MOON_SECOND_SUN_1_SATURN_10 = 32,
    VV_LK_MOON_SECOND_JUPITER_ELEVENTH = 64,
    VV_LK_MOON_SECOND_PAPI_9_10_12 = 128,
    VV_LK_MOON_SECOND_NAMED_ENEMY_FIRST = 256,
    VV_LK_MOON_SECOND_MERCURY_3_JUPITER_9 = 512,
    VV_LK_MOON_SECOND_ANNUAL_FIRST = 1024
};

/* Printed pp. 383–387. */
enum {
    VV_LK_MOON_THIRD_MERCURY_UTTAM_OR_MOON_KAYAM = 1,
    VV_LK_MOON_THIRD_MERCURY_MANDA_ANNUAL_FIRST_OR_11 = 2,
    VV_LK_MOON_THIRD_SUN_1_SATURN_11_MERCURY_5_JUPITER_9 = 4,
    VV_LK_MOON_THIRD_MARS_FOURTH = 8,
    VV_LK_MOON_THIRD_MERCURY_ELEVENTH = 16,
    VV_LK_MOON_THIRD_KETU_ELEVENTH = 32,
    VV_LK_MOON_THIRD_EIGHTH_MANDA_GRAHA_YEAR_8 = 64
};

/* Printed pp. 388–391. */
enum {
    VV_LK_MOON_FOURTH_MOON_ALONE = 1,
    VV_LK_MOON_FOURTH_JUPITER_SIXTH = 2,
    VV_LK_MOON_FOURTH_SATURN_9_OR_11 = 4,
    VV_LK_MOON_FOURTH_SUN_JUPITER_FIFTH = 8,
    VV_LK_MOON_FOURTH_JUPITER_2_OR_9_SUN_5 = 16,
    VV_LK_MOON_FOURTH_RAHU_TENTH = 32,
    VV_LK_MOON_FOURTH_TWO_COMPANIONS = 64,
    VV_LK_MOON_FOURTH_JUPITER_TENTH = 128
};

/* Printed pp. 392–395. */
enum {
    VV_LK_MOON_FIFTH_SUN_TENTH = 1,
    VV_LK_MOON_FIFTH_SUN_ELEVENTH = 2,
    VV_LK_MOON_FIFTH_MERCURY_7_OR_11 = 4,
    VV_LK_MOON_FIFTH_NINTH_EMPTY = 8,
    VV_LK_MOON_FIFTH_MOON_MANDA = 16
};

/* Printed pp. 397–398. */
enum {
    VV_LK_MOON_SIXTH_JUPITER_SECOND = 1,
    VV_LK_MOON_SIXTH_MERCURY_2_OR_12 = 2,
    VV_LK_MOON_SIXTH_SUN_TWELFTH = 4,
    VV_LK_MOON_SIXTH_MARS_4_OR_8_MERCURY_6 = 8,
    VV_LK_MOON_SIXTH_MARS_6_OR_12_MERCURY_8 = 16
};

/* Printed pp. 401–402. */
enum {
    VV_LK_MOON_SEVENTH_MERCURY_UTTAM = 1,
    VV_LK_MOON_SEVENTH_EIGHTH_EMPTY = 2,
    VV_LK_MOON_SEVENTH_SATURN_THIRD = 4,
    VV_LK_MOON_SEVENTH_JUPITER_SEVENTH = 8,
    VV_LK_MOON_SEVENTH_MOON_MANDA = 16,
    VV_LK_MOON_SEVENTH_VENUS_1_MERCURY_1 = 32
};

/* Printed pp. 403–406. */
enum {
    VV_LK_MOON_EIGHTH_SUN_OR_VENUS_UTTAM = 1,
    VV_LK_MOON_EIGHTH_MERCURY_SATURN_MANDA = 2,
    VV_LK_MOON_EIGHTH_JUPITER_FOURTH = 4,
    VV_LK_MOON_EIGHTH_JUPITER_SATURN_SECOND = 8,
    VV_LK_MOON_EIGHTH_MERCURY_UTTAM = 16,
    VV_LK_MOON_EIGHTH_MERCURY_2_JUPITER_9_OR_12 = 32,
    VV_LK_MOON_EIGHTH_SECOND_EMPTY = 64,
    VV_LK_MOON_EIGHTH_MERCURY_4_OR_12 = 128,
    VV_LK_MOON_EIGHTH_RAHU_TWELFTH = 256,
    VV_LK_MOON_EIGHTH_JUPITER_OR_SUN_MANDA = 512,
    VV_LK_MOON_EIGHTH_SECOND_MANDA = 1024
};

/* Printed pp. 407–409. */
enum {
    VV_LK_MOON_NINTH_FRIEND_FIFTH = 1,
    VV_LK_MOON_NINTH_PAPI_THIRD_OR_COMPANION = 2,
    VV_LK_MOON_NINTH_FOURTH_OCCUPIED = 4,
    VV_LK_MOON_NINTH_MERCURY_FIFTH = 8,
    VV_LK_MOON_NINTH_VENUS_THIRD = 16
};

/* Printed pp. 410–414. */
enum {
    VV_LK_MOON_TENTH_SUN_OUTSIDE_1_7_10 = 1,
    VV_LK_MOON_TENTH_SUN_SEVENTH = 2,
    VV_LK_MOON_TENTH_SATURN_1_OR_4 = 4,
    VV_LK_MOON_TENTH_SATURN_THIRD = 8,
    VV_LK_MOON_TENTH_THIRD_MANDA = 16,
    VV_LK_MOON_TENTH_ENEMY_THIRD = 32,
    VV_LK_MOON_TENTH_PAPI_4_VENUS_7 = 64,
    VV_LK_MOON_TENTH_PAPI_2_OR_3 = 128,
    VV_LK_MOON_TENTH_PAPI_MERCURY_VENUS_5_OR_8 = 256,
    VV_LK_MOON_TENTH_SATURN_4_OR_VENUS_1 = 512,
    VV_LK_MOON_TENTH_KETU_4_JUPITER_5_RAHU_2_OR_10_SUN_6_ME_8 = 1024,
    VV_LK_MOON_TENTH_SECOND_EMPTY = 2048
};

/* Printed pp. 415–417. */
enum {
    VV_LK_MOON_ELEVENTH_SUN_MERCURY_FOURTH = 1,
    VV_LK_MOON_ELEVENTH_MERCURY_FIFTH = 2,
    VV_LK_MOON_ELEVENTH_ANNUAL_SECOND = 4,
    VV_LK_MOON_ELEVENTH_SATURN_THIRD = 8
};

/* Printed pp. 418–422. */
enum {
    VV_LK_MOON_TWELFTH_PAPI_MERCURY_VENUS_2_OR_12 = 1,
    VV_LK_MOON_TWELFTH_MARS_FOURTH = 2,
    VV_LK_MOON_TWELFTH_MERCURY_FOURTH = 4,
    VV_LK_MOON_TWELFTH_SUN_MERCURY_THIRD = 8,
    VV_LK_MOON_TWELFTH_JUPITER_UTTAM = 16
};

/* Running year 1–120, chart-order natal houses 1–12, graha masks in
 * bits 0–8 and manda houses in bits 0–11. Returns selected premises,
 * not an automated narrative or forecast. */
VV_API int vv_lal_kitab_moon_house_flags(int year_of_life, int sun, int moon, int mercury,
                                       int venus, int mars, int jupiter, int saturn,
                                       int rahu, int ketu, int manda_grahas, int uttam_grahas,
                                       int kayam_grahas, int manda_houses, int *flags);

/* Selected Venus Phaladesh premises from the 1952 readings. Interpret
 * the result using the enum for the natal Venus house. */

/* Printed pp. 433–437. */
enum {
    VV_LK_VENUS_FIRST_SATURN_MANDA = 1,
    VV_LK_VENUS_FIRST_SATURN_UTTAM = 2,
    VV_LK_VENUS_FIRST_SEVEN_TEN_CLEAR_OF_OTHERS = 4,
    VV_LK_VENUS_FIRST_MARS_6_7_12 = 8,
    VV_LK_VENUS_FIRST_MERCURY_3_OR_6 = 16,
    VV_LK_VENUS_FIRST_RAHU_SEVENTH = 32,
    VV_LK_VENUS_FIRST_ENEMY_1_OR_7_MERCURY_MANDA_OUTSIDE_3 = 64
};

/* Printed pp. 441–441. */
enum {
    VV_LK_VENUS_SECOND_SATURN_2_OR_9 = 1,
    VV_LK_VENUS_SECOND_SATURN_NINTH = 2,
    VV_LK_VENUS_SECOND_JUPITER_6_OR_12 = 4,
    VV_LK_VENUS_SECOND_PAPI_COMPANION = 8
};

/* Printed pp. 443–445. */
enum {
    VV_LK_VENUS_THIRD_KETU_UTTAM = 1,
    VV_LK_VENUS_THIRD_SATURN_NINTH = 2,
    VV_LK_VENUS_THIRD_FRIEND_OR_MARS_2_OR_7_MERCURY_UTTAM = 4,
    VV_LK_VENUS_THIRD_MOON_UTTAM_EIGHTH_NOT_MARKED_MANDA = 8,
    VV_LK_VENUS_THIRD_JUPITER_NINTH = 16,
    VV_LK_VENUS_THIRD_MERCURY_ELEVENTH = 32,
    VV_LK_VENUS_THIRD_ENEMY_9_OR_11 = 64,
    VV_LK_VENUS_THIRD_MARS_MERCURY_MANDA = 128
};

/* Printed pp. 448–449. */
enum {
    VV_LK_VENUS_FOURTH_ALONE_EMPTY_2_7 = 1,
    VV_LK_VENUS_FOURTH_SATURN_COMPANION = 2,
    VV_LK_VENUS_FOURTH_MOON_COMPANION = 4,
    VV_LK_VENUS_FOURTH_SATURN_MANDA = 8,
    VV_LK_VENUS_FOURTH_VENUS_MOON_MANDA = 16,
    VV_LK_VENUS_FOURTH_JUPITER_FIRST = 32,
    VV_LK_VENUS_FOURTH_MERCURY_6_OR_MANDA_OR_MOON_MANDA = 64
};

/* Printed pp. 451–452. */
enum {
    VV_LK_VENUS_FIFTH_SUN_1_MARS_3 = 1,
    VV_LK_VENUS_FIFTH_VENUS_MANDA = 2,
    VV_LK_VENUS_FIFTH_ENEMY_1_OR_7 = 4,
    VV_LK_VENUS_FIFTH_MOON_MANDA = 8
};

/* Printed pp. 456–459. */
enum {
    VV_LK_VENUS_SIXTH_ENEMY_2_OR_8 = 1,
    VV_LK_VENUS_SIXTH_HOUSE_2_OR_8_MANDA = 2,
    VV_LK_VENUS_SIXTH_MOON_KAYAM_OR_UTTAM = 4,
    VV_LK_VENUS_SIXTH_MARS_COMPANION = 8,
    VV_LK_VENUS_SIXTH_SUN_OR_JUPITER_2_OR_6_OCCUPIED_12 = 16,
    VV_LK_VENUS_SIXTH_SECOND_EMPTY = 32,
    VV_LK_VENUS_SIXTH_KETU_COMPANION_JUPITER_12 = 64,
    VV_LK_VENUS_SIXTH_RAHU_SECOND = 128,
    VV_LK_VENUS_SIXTH_MERCURY_EIGHTH = 256,
    VV_LK_VENUS_SIXTH_SATURN_MANDA = 512,
    VV_LK_VENUS_SIXTH_KETU_COMPANION_OR_MANDA = 1024
};

/* Printed pp. 461–466. */
enum {
    VV_LK_VENUS_SEVENTH_VENUS_ALONE = 1,
    VV_LK_VENUS_SEVENTH_ANNUAL_FIRST = 2,
    VV_LK_VENUS_SEVENTH_SATURN_ELEVENTH = 4,
    VV_LK_VENUS_SEVENTH_MERCURY_2_4_6 = 8,
    VV_LK_VENUS_SEVENTH_ALONE_MOON_ALONE_4 = 16,
    VV_LK_VENUS_SEVENTH_JUPITER_COMPANION_OR_MANDA = 32,
    VV_LK_VENUS_SEVENTH_MOON_FIRST = 64,
    VV_LK_VENUS_SEVENTH_SUN_4_MOON_1_SATURN_7 = 128,
    VV_LK_VENUS_SEVENTH_SUN_OR_MERCURY_EIGHTH = 256,
    VV_LK_VENUS_SEVENTH_RAHU_COMPANION_OR_MANDA = 512,
    VV_LK_VENUS_SEVENTH_FIRST_EMPTY = 1024,
    VV_LK_VENUS_SEVENTH_EIGHTH_EMPTY = 2048
};

/* Printed pp. 467–469. */
enum {
    VV_LK_VENUS_EIGHTH_SECOND_OCCUPIED = 1,
    VV_LK_VENUS_EIGHTH_ANNUAL_TWELFTH = 2,
    VV_LK_VENUS_EIGHTH_MOON_OR_MARS_OR_MERCURY_KAYAM = 4,
    VV_LK_VENUS_EIGHTH_SECOND_EMPTY = 8,
    VV_LK_VENUS_EIGHTH_ENEMY_COMPANION = 16,
    VV_LK_VENUS_EIGHTH_VENUS_MANDA = 32
};

/* Printed pp. 470–472. */
enum {
    VV_LK_VENUS_NINTH_MOON_OR_JUPITER_MANDA = 1,
    VV_LK_VENUS_NINTH_ENEMY_FOURTH = 2,
    VV_LK_VENUS_NINTH_FOURTH_ANNUAL_FIRST_ENEMY_OR_MANDA = 4,
    VV_LK_VENUS_NINTH_MOON_SEVENTH_OR_MANDA = 8,
    VV_LK_VENUS_NINTH_FIRST_EMPTY = 16,
    VV_LK_VENUS_NINTH_JUPITER_COMPANION_OR_MANDA = 32
};

/* Printed pp. 474–475. */
enum {
    VV_LK_VENUS_TENTH_SATURN_COMPANION_OR_FIRST = 1,
    VV_LK_VENUS_TENTH_FOURTH_EMPTY = 2,
    VV_LK_VENUS_TENTH_SATURN_UTTAM = 4,
    VV_LK_VENUS_TENTH_SATURN_9_OR_11_WITHOUT_ENEMY = 8,
    VV_LK_VENUS_TENTH_FIRST_OR_FIFTH_OCCUPIED = 16,
    VV_LK_VENUS_TENTH_MOON_ALONE_2_4_7 = 32,
    VV_LK_VENUS_TENTH_ANNUAL_FIRST_OR_SEVENTH = 64,
    VV_LK_VENUS_TENTH_SATURN_ANNUAL_RETURN = 128
};

/* Printed pp. 477–478. */
enum {
    VV_LK_VENUS_ELEVENTH_MERCURY_OR_MOON_KAYAM = 1,
    VV_LK_VENUS_ELEVENTH_RAHU_TWELFTH = 2,
    VV_LK_VENUS_ELEVENTH_MERCURY_3_OR_COMPANION = 4,
    VV_LK_VENUS_ELEVENTH_THIRD_EMPTY = 8
};

/* Printed pp. 480–481. */
enum {
    VV_LK_VENUS_TWELFTH_JUPITER_SATURN_COMPANIONS = 1,
    VV_LK_VENUS_TWELFTH_MERCURY_2_OR_6_KAYAM = 2,
    VV_LK_VENUS_TWELFTH_SECOND_OR_SEVENTH_EMPTY = 4,
    VV_LK_VENUS_TWELFTH_SECOND_OR_SEVENTH_MANDA = 8,
    VV_LK_VENUS_TWELFTH_MERCURY_MANDA = 16,
    VV_LK_VENUS_TWELFTH_RAHU_2_6_7_12 = 32
};

/* Running year 1–120, chart-order natal houses 1–12, contextual graha
 * masks in bits 0–8 and manda-house mask in bits 0–11. Matches selected
 * structural premises only, not narrative predictions or remedies. */
VV_API int vv_lal_kitab_venus_house_flags(int year_of_life, int sun, int moon, int mercury,
                                        int venus, int mars, int jupiter, int saturn,
                                        int rahu, int ketu, int manda_grahas, int uttam_grahas,
                                        int kayam_grahas, int manda_houses, int *flags);

/* Selected Mercury placement premises, printed pp. 544–588. Each bit mask is
 * house-specific; no prediction or remedy is inferred. */
/* Printed pp. 544–547. */
enum {
    VV_LK_MERCURY_FIRST_SEVENTH_OCCUPIED = 1,
    VV_LK_MERCURY_FIRST_SATURN_SEVENTH = 2,
    VV_LK_MERCURY_FIRST_VENUS_SEVENTH = 4,
    VV_LK_MERCURY_FIRST_MARS_TWELFTH = 8,
    VV_LK_MERCURY_FIRST_ALONE_SEVENTH_EMPTY = 16,
    VV_LK_MERCURY_FIRST_MOON_SEVENTH = 32,
    VV_LK_MERCURY_FIRST_MERCURY_MANDA = 64
};

/* Printed pp. 548–551. */
enum {
    VV_LK_MERCURY_SECOND_RAHU_8_OR_9 = 1,
    VV_LK_MERCURY_SECOND_MARS_8_OR_9 = 2,
    VV_LK_MERCURY_SECOND_MERCURY_ALONE = 4,
    VV_LK_MERCURY_SECOND_SIXTH_EIGHTH_EMPTY = 8,
    VV_LK_MERCURY_SECOND_MOON_8_OR_12 = 16,
    VV_LK_MERCURY_SECOND_KETU_8_OR_9 = 32,
    VV_LK_MERCURY_SECOND_JUPITER_9_OR_12 = 64,
    VV_LK_MERCURY_SECOND_MARS_ALONE_6_OR_WITH_JUPITER = 128,
    VV_LK_MERCURY_SECOND_SUN_EIGHTH = 256,
    VV_LK_MERCURY_SECOND_SATURN_SIXTH = 512,
    VV_LK_MERCURY_SECOND_JUPITER_EIGHTH = 1024,
    VV_LK_MERCURY_SECOND_SATURN_TWELFTH = 2048
};

/* Printed pp. 551–555. */
enum {
    VV_LK_MERCURY_THIRD_MARS_FIRST = 1,
    VV_LK_MERCURY_THIRD_JUPITER_9_OR_11 = 2,
    VV_LK_MERCURY_THIRD_VENUS_SEVENTH = 4,
    VV_LK_MERCURY_THIRD_SUN_ELEVENTH = 8,
    VV_LK_MERCURY_THIRD_NINTH_ELEVENTH_EMPTY = 16,
    VV_LK_MERCURY_THIRD_VENUS_KAYAM = 32,
    VV_LK_MERCURY_THIRD_VENUS_FOURTH = 64,
    VV_LK_MERCURY_THIRD_MOON_EIGHTH = 128,
    VV_LK_MERCURY_THIRD_PAPI_6_OR_7 = 256
};

/* Printed pp. 556–559. */
enum {
    VV_LK_MERCURY_FOURTH_MERCURY_ALONE = 1,
    VV_LK_MERCURY_FOURTH_MOON_SECOND = 2,
    VV_LK_MERCURY_FOURTH_MOON_3_OR_6 = 4,
    VV_LK_MERCURY_FOURTH_SECOND_EMPTY = 8,
    VV_LK_MERCURY_FOURTH_JUPITER_UTTAM = 16,
    VV_LK_MERCURY_FOURTH_RAHU_OR_KETU_MANDA = 32,
    VV_LK_MERCURY_FOURTH_MOON_SIXTH_MANDA = 64
};

/* Printed pp. 560–561. */
enum {
    VV_LK_MERCURY_FIFTH_MOON_OR_JUPITER_3_OR_9 = 1,
    VV_LK_MERCURY_FIFTH_SUN_3_OR_9 = 2,
    VV_LK_MERCURY_FIFTH_NINTH_EMPTY = 4,
    VV_LK_MERCURY_FIFTH_SUN_MOON_JUPITER_3_OR_9 = 8,
    VV_LK_MERCURY_FIFTH_MOON_1_2_4 = 16,
    VV_LK_MERCURY_FIFTH_MOON_6_OR_12_MANDA = 32,
    VV_LK_MERCURY_FIFTH_JUPITER_MOON_MANDA = 64
};

/* Printed pp. 562–564. */
enum {
    VV_LK_MERCURY_SIXTH_MERCURY_ALONE = 1,
    VV_LK_MERCURY_SIXTH_TWELFTH_EMPTY = 2,
    VV_LK_MERCURY_SIXTH_SATURN_9_OR_11 = 4,
    VV_LK_MERCURY_SIXTH_JUPITER_SUN_OR_SATURN_FIRST = 8,
    VV_LK_MERCURY_SIXTH_JUPITER_KAYAM = 16,
    VV_LK_MERCURY_SIXTH_MARS_4_OR_8 = 32,
    VV_LK_MERCURY_SIXTH_VENUS_4_KETU_MANDA = 64,
    VV_LK_MERCURY_SIXTH_MOON_2_JUPITER_2_OR_11 = 128
};

/* Printed pp. 564–566. */
enum {
    VV_LK_MERCURY_SEVENTH_FIRST_EMPTY = 1,
    VV_LK_MERCURY_SEVENTH_FIRST_OCCUPIED = 2,
    VV_LK_MERCURY_SEVENTH_MARS_1_7_8 = 4,
    VV_LK_MERCURY_SEVENTH_MOON_COMPANION = 8,
    VV_LK_MERCURY_SEVENTH_MOON_FIRST = 16,
    VV_LK_MERCURY_SEVENTH_SATURN_THIRD = 32,
    VV_LK_MERCURY_SEVENTH_KETU_1_OR_8 = 64,
    VV_LK_MERCURY_SEVENTH_JUPITER_NINTH = 128
};

/* Printed pp. 567–571. */
enum {
    VV_LK_MERCURY_EIGHTH_SUN_OR_MOON_OR_FOURTH_UTTAM = 1,
    VV_LK_MERCURY_EIGHTH_MARS_8_OR_12 = 2,
    VV_LK_MERCURY_EIGHTH_MERCURY_ALONE = 4,
    VV_LK_MERCURY_EIGHTH_SECOND_EMPTY = 8,
    VV_LK_MERCURY_EIGHTH_SECOND_OCCUPIED = 16,
    VV_LK_MERCURY_EIGHTH_JUPITER_SECOND = 32,
    VV_LK_MERCURY_EIGHTH_MOON_SECOND = 64,
    VV_LK_MERCURY_EIGHTH_ANNUAL_EIGHTH = 128,
    VV_LK_MERCURY_EIGHTH_SIXTH_MANDA = 256,
    VV_LK_MERCURY_EIGHTH_MALE_GRAHA_SIXTH = 512,
    VV_LK_MERCURY_EIGHTH_TWELFTH_EMPTY = 1024
};

/* Printed pp. 572–575. */
enum {
    VV_LK_MERCURY_NINTH_ELEVENTH_EMPTY = 1,
    VV_LK_MERCURY_NINTH_MARS_OR_SUN_COMPANION = 2,
    VV_LK_MERCURY_NINTH_ELEVENTH_NO_MOON_KETU = 4,
    VV_LK_MERCURY_NINTH_JUPITER_ALONE_6_8_10_11 = 8,
    VV_LK_MERCURY_NINTH_MOON_OR_JUPITER_3_6_7 = 16,
    VV_LK_MERCURY_NINTH_FIRST_EMPTY = 32,
    VV_LK_MERCURY_NINTH_MERCURY_ALONE = 64,
    VV_LK_MERCURY_NINTH_ANNUAL_ELEVENTH = 128
};

/* Printed pp. 576–578. */
enum {
    VV_LK_MERCURY_TENTH_MOON_1_3_4_5 = 1,
    VV_LK_MERCURY_TENTH_SECOND_EMPTY = 2,
    VV_LK_MERCURY_TENTH_SATURN_UTTAM = 4,
    VV_LK_MERCURY_TENTH_SATURN_MANDA = 8,
    VV_LK_MERCURY_TENTH_SECOND_UTTAM = 16,
    VV_LK_MERCURY_TENTH_EIGHTH_MANDA = 32
};

/* Printed pp. 578–580. */
enum {
    VV_LK_MERCURY_ELEVENTH_JUPITER_OR_MOON_COMPANION = 1,
    VV_LK_MERCURY_ELEVENTH_SECOND_EMPTY = 2,
    VV_LK_MERCURY_ELEVENTH_ANNUAL_FIRST_THIRD_MANDA = 4
};

/* Printed pp. 581–588. */
enum {
    VV_LK_MERCURY_TWELFTH_SUN_OR_SATURN_COMPANION = 1,
    VV_LK_MERCURY_TWELFTH_JUPITER_2_OR_12 = 2,
    VV_LK_MERCURY_TWELFTH_JUPITER_SATURN_SEVENTH = 4,
    VV_LK_MERCURY_TWELFTH_SUN_OR_MARS_SIXTH = 8,
    VV_LK_MERCURY_TWELFTH_JUPITER_SIXTH = 16,
    VV_LK_MERCURY_TWELFTH_MARS_SIXTH = 32,
    VV_LK_MERCURY_TWELFTH_RAHU_OR_KETU_SIXTH = 64,
    VV_LK_MERCURY_TWELFTH_SECOND_EMPTY = 128,
    VV_LK_MERCURY_TWELFTH_RAHU_8_OR_12 = 256,
    VV_LK_MERCURY_TWELFTH_MOON_SIXTH = 512,
    VV_LK_MERCURY_TWELFTH_SATURN_SIXTH = 1024,
    VV_LK_MERCURY_TWELFTH_MOON_SECOND = 2048,
    VV_LK_MERCURY_TWELFTH_RAHU_SECOND = 4096,
    VV_LK_MERCURY_TWELFTH_SUN_SIXTH = 8192,
    VV_LK_MERCURY_TWELFTH_MOON_5_SATURN_9 = 16384
};

/* Year 1–120; houses 1–12, graha masks bits 0–8, house masks bits 0–11.
 * Contextual conditions are supplied independently by the caller. */
VV_API int vv_lal_kitab_mercury_house_flags(int year_of_life, int sun, int moon, int mercury,
    int venus, int mars, int jupiter, int saturn, int rahu, int ketu,
    int manda_grahas, int uttam_grahas, int kayam_grahas,
    int manda_houses, int uttam_houses, int *flags);
/* Printed pp. 541–542. Output: weighted integer sum (numerator over 9),
 * remainder modulo 9, chart-order reference graha bit mask. At zero,
 * return all house-5 occupants (no printed tie-break); if empty, Sun. */
VV_API int vv_lal_kitab_mercury_nature(int sun, int moon, int mercury, int venus, int mars,
    int jupiter, int saturn, int rahu, int ketu, double out[3]);

/* Selected Saturn house premises, printed pp. 599–644; house-specific flags. */
/* Printed pp. 599–602. */
enum {
    VV_LK_SATURN_FIRST_MERCURY_SEVENTH = 1,
    VV_LK_SATURN_FIRST_RAHU_OR_KETU_4_OR_10_MARS_6_TO_12 = 2,
    VV_LK_SATURN_FIRST_RAHU_KETU_MANDA = 4,
    VV_LK_SATURN_FIRST_SEVENTH_EMPTY = 8,
    VV_LK_SATURN_FIRST_MERCURY_MANDA = 16,
    VV_LK_SATURN_FIRST_SUN_SEVENTH = 32,
    VV_LK_SATURN_FIRST_SUN_10_OR_11 = 64,
    VV_LK_SATURN_FIRST_MARS_MANDA = 128
};

/* Printed pp. 602–606. */
enum {
    VV_LK_SATURN_SECOND_SATURN_KAYAM = 1,
    VV_LK_SATURN_SECOND_OCCUPIED_8_10_12 = 2,
    VV_LK_SATURN_SECOND_MOON_UTTAM = 4,
    VV_LK_SATURN_SECOND_JUPITER_FOURTH = 8,
    VV_LK_SATURN_SECOND_KETU_8_OR_9 = 16,
    VV_LK_SATURN_SECOND_MARS_EIGHTH = 32,
    VV_LK_SATURN_SECOND_MERCURY_EIGHTH = 64,
    VV_LK_SATURN_SECOND_JUPITER_TENTH = 128,
    VV_LK_SATURN_SECOND_SUN_TENTH = 256,
    VV_LK_SATURN_SECOND_JUPITER_ELEVENTH = 512,
    VV_LK_SATURN_SECOND_SUN_TWELFTH = 1024,
    VV_LK_SATURN_SECOND_MERCURY_TWELFTH = 2048,
    VV_LK_SATURN_SECOND_RAHU_8_OR_12_SATURN_MANDA = 4096,
    VV_LK_SATURN_SECOND_SUN_ELEVENTH = 8192,
    VV_LK_SATURN_SECOND_MARS_MANDA = 16384,
    VV_LK_SATURN_SECOND_RAHU_NINTH = 32768,
    VV_LK_SATURN_SECOND_MARS_NINTH = 65536,
    VV_LK_SATURN_SECOND_MERCURY_NINTH = 131072,
    VV_LK_SATURN_SECOND_JUPITER_EIGHTH = 262144,
    VV_LK_SATURN_SECOND_SUN_MERCURY_JUPITER_EIGHTH = 524288,
    VV_LK_SATURN_SECOND_SUN_EIGHTH = 1048576
};

/* Printed pp. 606–608. */
enum {
    VV_LK_SATURN_THIRD_KETU_3_OR_10 = 1,
    VV_LK_SATURN_THIRD_MARS_MANDA = 2,
    VV_LK_SATURN_THIRD_SUN_1_3_5 = 4,
    VV_LK_SATURN_THIRD_MOON_TENTH = 8,
    VV_LK_SATURN_THIRD_ENEMY_COMPANION = 16
};

/* Printed pp. 609–611. */
enum {
    VV_LK_SATURN_FOURTH_MOON_2_OR_3 = 1,
    VV_LK_SATURN_FOURTH_JUPITER_THIRD = 2,
    VV_LK_SATURN_FOURTH_MOON_4_OR_10 = 4
};

/* Printed pp. 612–615. */
enum {
    VV_LK_SATURN_FIFTH_KETU_UTTAM = 1,
    VV_LK_SATURN_FIFTH_RAHU_UTTAM = 2,
    VV_LK_SATURN_FIFTH_VENUS_7_OR_12 = 4,
    VV_LK_SATURN_FIFTH_SUN_OR_MOON_5_9_10 = 8,
    VV_LK_SATURN_FIFTH_MARS_OR_JUPITER_7_OR_10 = 16,
    VV_LK_SATURN_FIFTH_ELEVENTH_EMPTY = 32,
    VV_LK_SATURN_FIFTH_JUPITER_NINTH = 64,
    VV_LK_SATURN_FIFTH_KETU_FOURTH = 128,
    VV_LK_SATURN_FIFTH_ANNUAL_SUN_MOON_OR_MARS_SEVENTH = 256,
    VV_LK_SATURN_FIFTH_ANNUAL_SATURN_FIFTH = 512,
    VV_LK_SATURN_FIFTH_RAHU_OR_KETU_TENTH = 1024,
    VV_LK_SATURN_FIFTH_MARS_MERCURY_SAME_HOUSE = 2048,
    VV_LK_SATURN_FIFTH_TENTH_EMPTY = 4096,
    VV_LK_SATURN_FIFTH_ANNUAL_SUN_OR_SATURN_FIRST = 8192
};

/* Printed pp. 616–620. */
enum {
    VV_LK_SATURN_SIXTH_SECOND_OCCUPIED = 1,
    VV_LK_SATURN_SIXTH_RAHU_EIGHTH = 2,
    VV_LK_SATURN_SIXTH_RAHU_NATAL_OR_ANNUAL_3_OR_6 = 4,
    VV_LK_SATURN_SIXTH_KETU_TENTH_OR_UTTAM = 8,
    VV_LK_SATURN_SIXTH_SUN_TWELFTH = 16,
    VV_LK_SATURN_SIXTH_ANNUAL_SATURN_SIXTH = 32,
    VV_LK_SATURN_SIXTH_SECOND_EMPTY = 64
};

/* Printed pp. 620–624. */
enum {
    VV_LK_SATURN_SEVENTH_FRIEND_3_5_7_11 = 1,
    VV_LK_SATURN_SEVENTH_MARS_UTTAM = 2,
    VV_LK_SATURN_SEVENTH_MERCURY_ELEVENTH = 4,
    VV_LK_SATURN_SEVENTH_MARS_VENUS_COMPANIONS = 8,
    VV_LK_SATURN_SEVENTH_ANNUAL_SUN_MOON_OR_MARS_SEVENTH = 16,
    VV_LK_SATURN_SEVENTH_MARS_MOON_VENUS_MANDA = 32,
    VV_LK_SATURN_SEVENTH_JUPITER_MANDA = 64,
    VV_LK_SATURN_SEVENTH_MARS_MERCURY_OR_JUPITER_VENUS_PAIR = 128,
    VV_LK_SATURN_SEVENTH_MOON_MANDA = 256,
    VV_LK_SATURN_SEVENTH_MERCURY_OR_ENEMY_3_5_7_10 = 512,
    VV_LK_SATURN_SEVENTH_VENUS_COMPANION = 1024,
    VV_LK_SATURN_SEVENTH_FIRST_EMPTY = 2048,
    VV_LK_SATURN_SEVENTH_MERCURY_FIRST = 4096,
    VV_LK_SATURN_SEVENTH_ANNUAL_MERCURY_SEVENTH = 8192,
    VV_LK_SATURN_SEVENTH_SUN_FOURTH = 16384,
    VV_LK_SATURN_SEVENTH_MARS_MANDA = 32768
};

/* Printed pp. 625–627. */
enum {
    VV_LK_SATURN_EIGHTH_SATURN_ALONE = 1,
    VV_LK_SATURN_EIGHTH_ENEMY_COMPANION = 2,
    VV_LK_SATURN_EIGHTH_TWELFTH_EMPTY = 4,
    VV_LK_SATURN_EIGHTH_KETU_BEFORE_RAHU = 8
};

/* Printed pp. 628–632. */
enum {
    VV_LK_SATURN_NINTH_MERCURY_SIXTH_OR_VENUS_SEVENTH = 1,
    VV_LK_SATURN_NINTH_ENEMY_THIRD = 2,
    VV_LK_SATURN_NINTH_SECOND_EMPTY = 4,
    VV_LK_SATURN_NINTH_JUPITER_FIFTH = 8,
    VV_LK_SATURN_NINTH_MOON_FOURTH = 16,
    VV_LK_SATURN_NINTH_SUN_FIFTH = 32,
    VV_LK_SATURN_NINTH_JUPITER_TWELFTH = 64,
    VV_LK_SATURN_NINTH_KETU_FIFTH = 128,
    VV_LK_SATURN_NINTH_MARS_FOURTH = 256
};

/* Printed pp. 633–636. */
enum {
    VV_LK_SATURN_TENTH_SATURN_ALONE = 1,
    VV_LK_SATURN_TENTH_MOON_FIRST_JUPITER_FOURTH = 2,
    VV_LK_SATURN_TENTH_ANNUAL_MERCURY_SEVENTH = 4,
    VV_LK_SATURN_TENTH_SECOND_EMPTY = 8,
    VV_LK_SATURN_TENTH_ENEMY_OR_MANDA_COMPANION = 16,
    VV_LK_SATURN_TENTH_FOURTH_MANDA = 32
};

/* Printed pp. 637–640. */
enum {
    VV_LK_SATURN_ELEVENTH_MERCURY_THIRD = 1,
    VV_LK_SATURN_ELEVENTH_JUPITER_COMPANION = 2,
    VV_LK_SATURN_ELEVENTH_JUPITER_MANDA_THIRD_EMPTY = 4,
    VV_LK_SATURN_ELEVENTH_SUN_MARS_TENTH_MOON_SIXTH = 8,
    VV_LK_SATURN_ELEVENTH_SUN_FIRST_MOON_SECOND = 16,
    VV_LK_SATURN_ELEVENTH_VENUS_SEVENTH = 32,
    VV_LK_SATURN_ELEVENTH_ANNUAL_SATURN_FIRST = 64,
    VV_LK_SATURN_ELEVENTH_MERCURY_THIRD_JUPITER_NINTH = 128
};

/* Printed pp. 641–644. */
enum {
    VV_LK_SATURN_TWELFTH_SECOND_NO_ENEMY = 1,
    VV_LK_SATURN_TWELFTH_RAHU_3_OR_6_KETU_9_OR_12_MARS_6_TO_12 = 2,
    VV_LK_SATURN_TWELFTH_RAHU_COMPANION = 4,
    VV_LK_SATURN_TWELFTH_SUN_SIXTH = 8,
    VV_LK_SATURN_TWELFTH_MOON_RAHU_COMPANIONS = 16,
    VV_LK_SATURN_TWELFTH_MERCURY_MANDA = 32
};

/* Running year 1–120; houses 1–12; caller-assessed graha masks bits 0–8,
 * manda house bits 0–11. Returns structural premises, not predictions. */
VV_API int vv_lal_kitab_saturn_house_flags(int year_of_life, int sun, int moon, int mercury,
    int venus, int mars, int jupiter, int saturn, int rahu, int ketu,
    int manda_grahas, int uttam_grahas, int kayam_grahas,
    int manda_houses, int *flags);

/* Selected Rahu house premises, printed pp. 651–693; house-specific flags. */
/* Printed pp. 651–655. */
enum {
    VV_LK_RAHU_FIRST_SUN_MERCURY_THIRD = 1,
    VV_LK_RAHU_FIRST_MERCURY_VENUS_UTTAM = 2,
    VV_LK_RAHU_FIRST_MARS_TWELFTH = 4,
    VV_LK_RAHU_FIRST_VENUS_SEVENTH = 8,
    VV_LK_RAHU_FIRST_SUN_NINTH = 16,
    VV_LK_RAHU_FIRST_SUN_HOUSE_MANDA = 32
};

/* Printed pp. 656–660. */
enum {
    VV_LK_RAHU_SECOND_SATURN_UTTAM = 1,
    VV_LK_RAHU_SECOND_JUPITER_UTTAM = 2,
    VV_LK_RAHU_SECOND_ANNUAL_SATURN_FIRST_JUPITER_UTTAM = 4,
    VV_LK_RAHU_SECOND_SATURN_MANDA = 8
};

/* Printed pp. 660–662. */
enum {
    VV_LK_RAHU_THIRD_RAHU_ALONE = 1,
    VV_LK_RAHU_THIRD_MARS_COMPANION = 2,
    VV_LK_RAHU_THIRD_ENEMY_COMPANION = 4,
    VV_LK_RAHU_THIRD_OTHER_THAN_MARS_IN_3_OR_12 = 8,
    VV_LK_RAHU_THIRD_SUN_MERCURY_COMPANIONS = 16
};

/* Printed pp. 663–666. */
enum {
    VV_LK_RAHU_FOURTH_ALONE_OR_ONLY_MOON = 1,
    VV_LK_RAHU_FOURTH_MOON_UTTAM_OR_FIRST = 2,
    VV_LK_RAHU_FOURTH_MOON_FIRST_MERCURY_TENTH = 4,
    VV_LK_RAHU_FOURTH_VENUS_UTTAM = 8,
    VV_LK_RAHU_FOURTH_SUN_OR_MARS_SECOND = 16,
    VV_LK_RAHU_FOURTH_KETU_UTTAM = 32,
    VV_LK_RAHU_FOURTH_MOON_OR_MALE_TENTH_OR_MOON_COMPANION = 64
};

/* Printed pp. 666–669. */
enum {
    VV_LK_RAHU_FIFTH_MOON_COMPANION_OR_SUN_1_5_11 = 1,
    VV_LK_RAHU_FIFTH_SUN_MOON_OR_MARS_4_6_12 = 2,
    VV_LK_RAHU_FIFTH_JUPITER_COMPANION = 4
};

/* Printed pp. 670–672. */
enum {
    VV_LK_RAHU_SIXTH_RAHU_ALONE = 1,
    VV_LK_RAHU_SIXTH_MARS_ELEVENTH = 2,
    VV_LK_RAHU_SIXTH_MERCURY_TWELFTH_SUN_SECOND = 4
};

/* Printed pp. 673–676. */
enum {
    VV_LK_RAHU_SEVENTH_MERCURY_VENUS_2_OR_11 = 1,
    VV_LK_RAHU_SEVENTH_MERCURY_SATURN_OR_KETU_ELEVENTH = 2,
    VV_LK_RAHU_SEVENTH_MARS_SATURN_CONJUNCTION = 4,
    VV_LK_RAHU_SEVENTH_MARS_OR_SATURN_FIFTH = 8,
    VV_LK_RAHU_SEVENTH_ANNUAL_RAHU_SEVENTH = 16
};

/* Printed pp. 677–679. */
enum {
    VV_LK_RAHU_EIGHTH_MARS_TWELFTH_UTTAM = 1,
    VV_LK_RAHU_EIGHTH_MARS_UTTAM_OR_ANNUAL_1_OR_8 = 2,
    VV_LK_RAHU_EIGHTH_SATURN_UTTAM_OR_ANNUAL_EIGHTH = 4,
    VV_LK_RAHU_EIGHTH_ANNUAL_RAHU_EIGHTH = 8,
    VV_LK_RAHU_EIGHTH_MARS_OR_MERCURY_MANDA_MARS_NOT_12 = 16,
    VV_LK_RAHU_EIGHTH_SATURN_2_OR_3 = 32,
    VV_LK_RAHU_EIGHTH_SATURN_SIXTH = 64
};

/* Printed pp. 680–682. */
enum {
    VV_LK_RAHU_NINTH_JUPITER_5_OR_11 = 1,
    VV_LK_RAHU_NINTH_FOURTH_OCCUPIED_ANNUAL_FIRST = 2,
    VV_LK_RAHU_NINTH_FIRST_EMPTY = 4,
    VV_LK_RAHU_NINTH_SATURN_FIFTH = 8
};

/* Printed pp. 683–685. */
enum {
    VV_LK_RAHU_TENTH_SATURN_UTTAM = 1,
    VV_LK_RAHU_TENTH_SATURN_MANDA = 2,
    VV_LK_RAHU_TENTH_MARS_MANDA = 4,
    VV_LK_RAHU_TENTH_MARS_UTTAM = 8,
    VV_LK_RAHU_TENTH_MOON_ALONE_FOURTH = 16,
    VV_LK_RAHU_TENTH_SECOND_EMPTY = 32
};

/* Printed pp. 686–689. */
enum {
    VV_LK_RAHU_ELEVENTH_SATURN_3_OR_5 = 1,
    VV_LK_RAHU_ELEVENTH_SECOND_OCCUPIED = 2,
    VV_LK_RAHU_ELEVENTH_JUPITER_3_OR_11 = 4,
    VV_LK_RAHU_ELEVENTH_MARS_THIRD = 8,
    VV_LK_RAHU_ELEVENTH_KETU_FIFTH = 16
};

/* Printed pp. 690–693. */
enum {
    VV_LK_RAHU_TWELFTH_MARS_COMPANION = 1,
    VV_LK_RAHU_TWELFTH_SATURN_UTTAM = 2,
    VV_LK_RAHU_TWELFTH_VENUS_ELEVENTH = 4,
    VV_LK_RAHU_TWELFTH_SATURN_MANDA = 8,
    VV_LK_RAHU_TWELFTH_SUN_OR_VENUS_COMPANION = 16
};

/* Running year 1–120; houses 1–12; caller-assessed graha masks bits 0–8,
 * manda house bits 0–11. Returns structural premises, not predictions. */
VV_API int vv_lal_kitab_rahu_house_flags(int year_of_life, int sun, int moon, int mercury,
    int venus, int mars, int jupiter, int saturn, int rahu, int ketu,
    int manda_grahas, int uttam_grahas,
    int manda_houses, int *flags);

/* Selected Ketu house premises, printed pp. 701–748; house-specific flags. */
/* Printed pp. 701–703. */
enum {
    VV_LK_KETU_FIRST_MARS_TWELFTH = 1,
    VV_LK_KETU_FIRST_SUN_6_OR_7 = 2,
    VV_LK_KETU_FIRST_ANNUAL_KETU_FIRST = 4,
    VV_LK_KETU_FIRST_SIXTH_SEVENTH_EMPTY = 8,
    VV_LK_KETU_FIRST_SECOND_SEVENTH_EMPTY = 16,
    VV_LK_KETU_FIRST_SUN_SEVENTH = 32
};

/* Printed pp. 704–706. */
enum {
    VV_LK_KETU_SECOND_KETU_ALONE_EIGHTH_CLEAR_OF_NON_RAHU = 1,
    VV_LK_KETU_SECOND_SUN_TWELFTH = 2,
    VV_LK_KETU_SECOND_EIGHTH_NON_RAHU_OCCUPIED = 4,
    VV_LK_KETU_SECOND_FIRST_OCCUPIED = 8
};

/* Printed pp. 706–709. */
enum {
    VV_LK_KETU_THIRD_MARS_TWELFTH = 1,
    VV_LK_KETU_THIRD_MOON_OR_MARS_EIGHTH = 2,
    VV_LK_KETU_THIRD_MOON_OR_MARS_3_OR_4 = 4
};

/* Printed pp. 709–711. */
enum {
    VV_LK_KETU_FOURTH_JUPITER_UTTAM = 1,
    VV_LK_KETU_FOURTH_MOON_MARS_CLEAR_OF_3_OR_4 = 2,
    VV_LK_KETU_FOURTH_MOON_OR_MARS_3_OR_4 = 4
};

/* Printed pp. 712–714. */
enum {
    VV_LK_KETU_FIFTH_JUPITER_SUN_OR_MOON_4_6_12 = 1,
    VV_LK_KETU_FIFTH_SATURN_NINTH = 2,
    VV_LK_KETU_FIFTH_VENUS_FOURTH = 4,
    VV_LK_KETU_FIFTH_JUPITER_MANDA = 8,
    VV_LK_KETU_FIFTH_MOON_OR_MARS_3_OR_4 = 16,
    VV_LK_KETU_FIFTH_SATURN_5_OR_9_MOON_MARS_3_OR_4 = 32
};

/* Printed pp. 715–724. */
enum {
    VV_LK_KETU_SIXTH_KETU_ALONE = 1,
    VV_LK_KETU_SIXTH_MERCURY_COMPANION = 2,
    VV_LK_KETU_SIXTH_JUPITER_UTTAM = 4,
    VV_LK_KETU_SIXTH_VENUS_UTTAM_OR_KAYAM = 8,
    VV_LK_KETU_SIXTH_JUPITER_MARS_NOT_6_AND_JUPITER_MARS_MERCURY_NOT_12 = 16,
    VV_LK_KETU_SIXTH_JUPITER_MANDA = 32,
    VV_LK_KETU_SIXTH_MOON_SECOND = 64,
    VV_LK_KETU_SIXTH_OTHER_THAN_MERCURY_COMPANION = 128,
    VV_LK_KETU_SIXTH_JUPITER_OR_VENUS_MANDA = 256,
    VV_LK_KETU_SIXTH_VENUS_COMPANION = 512
};

/* Printed pp. 724–726. */
enum {
    VV_LK_KETU_SEVENTH_ANNUAL_KETU_FIRST = 1,
    VV_LK_KETU_SEVENTH_MERCURY_MANDA = 2,
    VV_LK_KETU_SEVENTH_MERCURY_COMPANION = 4
};

/* Printed pp. 727–731. */
enum {
    VV_LK_KETU_EIGHTH_MERCURY_UTTAM = 1,
    VV_LK_KETU_EIGHTH_VENUS_UTTAM = 2,
    VV_LK_KETU_EIGHTH_JUPITER_1_OR_2_OR_MOON_2 = 4,
    VV_LK_KETU_EIGHTH_SECOND_CLEAR_OF_NON_RAHU = 8,
    VV_LK_KETU_EIGHTH_OTHER_COMPANION = 16,
    VV_LK_KETU_EIGHTH_JUPITER_MANDA = 32,
    VV_LK_KETU_EIGHTH_JUPITER_OR_MARS_6_OR_12 = 64,
    VV_LK_KETU_EIGHTH_MARS_FOURTH = 128,
    VV_LK_KETU_EIGHTH_SATURN_OR_MARS_SEVENTH = 256,
    VV_LK_KETU_EIGHTH_MARS_TWELFTH_SATURN_FIRST = 512
};

/* Printed pp. 732–738. */
enum {
    VV_LK_KETU_NINTH_SEVENTH_OCCUPIED = 1,
    VV_LK_KETU_NINTH_MOON_UTTAM = 2,
    VV_LK_KETU_NINTH_JUPITER_OR_RAHU_UTTAM = 4
};

/* Printed pp. 738–740. */
enum {
    VV_LK_KETU_TENTH_SATURN_UTTAM = 1,
    VV_LK_KETU_TENTH_SATURN_MANDA = 2,
    VV_LK_KETU_TENTH_MARS_COMPANION = 4,
    VV_LK_KETU_TENTH_SATURN_ALONE_SIXTH = 8,
    VV_LK_KETU_TENTH_SATURN_FOURTH = 16
};

/* Printed pp. 741–743. */
enum {
    VV_LK_KETU_ELEVENTH_MERCURY_THIRD = 1,
    VV_LK_KETU_ELEVENTH_SATURN_THIRD = 2,
    VV_LK_KETU_ELEVENTH_ANNUAL_KETU_FIRST = 4,
    VV_LK_KETU_ELEVENTH_SATURN_MANDA = 8,
    VV_LK_KETU_ELEVENTH_RAHU_FIFTH = 16
};

/* Printed pp. 744–748. */
enum {
    VV_LK_KETU_TWELFTH_KETU_KAYAM = 1,
    VV_LK_KETU_TWELFTH_SIXTH_CLEAR_OF_NON_RAHU = 2,
    VV_LK_KETU_TWELFTH_RAHU_MARS_SIXTH = 4,
    VV_LK_KETU_TWELFTH_RAHU_MOON_SIXTH = 8,
    VV_LK_KETU_TWELFTH_RAHU_SUN_SIXTH = 16,
    VV_LK_KETU_TWELFTH_RAHU_VENUS_SIXTH = 32,
    VV_LK_KETU_TWELFTH_RAHU_MERCURY_SIXTH = 64,
    VV_LK_KETU_TWELFTH_MOON_SECOND = 128,
    VV_LK_KETU_TWELFTH_MARS_OR_VENUS_SECOND = 256
};

/* Running year 1–120; houses 1–12; caller-assessed graha masks bits 0–8,
 * returns structural premises, not predictions. */
VV_API int vv_lal_kitab_ketu_house_flags(int year_of_life, int sun, int moon, int mercury,
    int venus, int mars, int jupiter, int saturn, int rahu, int ketu,
    int manda_grahas, int uttam_grahas, int kayam_grahas,
    int *flags);

/* Initial selected printed Mars house premises, pp. 491–529. Flags are
 * specific to Mars’s house; they do not constitute a complete reading. */
enum {
    VV_LK_MARS_FIRST_MERCURY_3_SECOND_EMPTY = 1,
    VV_LK_MARS_FIRST_MERCURY_3_7_9_11_EMPTY = 2,
    VV_LK_MARS_FIRST_SUN_MOON_2_12 = 4,
    VV_LK_MARS_FIRST_MERCURY_7_SUN_MOON_JUPITER_COMPANION = 8
};

enum {
    VV_LK_MARS_SECOND_MARS_KAYAM = 1,
    VV_LK_MARS_SECOND_MERCURY_COMPANION = 2,
    VV_LK_MARS_SECOND_KETU_COMPANION = 4,
    VV_LK_MARS_SECOND_SUN_JUPITER_SATURN_OR_MERCURY_8_9_10_12 = 8
};

enum {
    VV_LK_MARS_THIRD_JUPITER_NINTH = 1,
    VV_LK_MARS_THIRD_SATURN_NINTH = 2,
    VV_LK_MARS_THIRD_MERCURY_3_JUPITER_11 = 4,
    VV_LK_MARS_THIRD_JUPITER_ELEVENTH = 8,
    VV_LK_MARS_THIRD_MERCURY_OR_SATURN_3_9_11 = 16,
    VV_LK_MARS_THIRD_SATURN_ELEVENTH = 32,
    VV_LK_MARS_THIRD_JUPITER_9_SUN_7_MOON_11 = 64,
    VV_LK_MARS_THIRD_MERCURY_7_SATURN_3 = 128,
    VV_LK_MARS_THIRD_SUN_MOON_OR_JUPITER_7_9_11 = 256
};

enum {
    VV_LK_MARS_FOURTH_SUN_SIXTH = 1,
    VV_LK_MARS_FOURTH_SUN_ALONE_7_10_12 = 2,
    VV_LK_MARS_FOURTH_SUN_KETU_5_9 = 4,
    VV_LK_MARS_FOURTH_SUN_RAHU_6_12 = 8,
    VV_LK_MARS_FOURTH_SUN_VENUS_SEVENTH = 16,
    VV_LK_MARS_FOURTH_SUN_SATURN_TENTH = 32,
    VV_LK_MARS_FOURTH_SUN_MERCURY_TWELFTH = 64,
    VV_LK_MARS_FOURTH_NO_SUN_MOON_JUPITER_3_4_8 = 128,
    VV_LK_MARS_FOURTH_SUN_MOON_OR_JUPITER_3_4_8_9 = 256
};

enum {
    VV_LK_MARS_FIFTH_TENTH_EMPTY = 1,
    VV_LK_MARS_FIFTH_NINTH_OCCUPIED_TENTH_EMPTY_MARS_NOT_MANDA = 2,
    VV_LK_MARS_FIFTH_MERCURY_KETU_9_10 = 4
};

enum {
    VV_LK_MARS_SIXTH_MERCURY_TWELFTH = 1,
    VV_LK_MARS_SIXTH_JUPITER_SUN_OR_MERCURY_MANDA = 2,
    VV_LK_MARS_SIXTH_KETU_MANDA = 4,
    VV_LK_MARS_SIXTH_MERCURY_EIGHTH = 8,
    VV_LK_MARS_SIXTH_MERCURY_FOURTH = 16,
    VV_LK_MARS_SIXTH_KETU_8_SATURN_5 = 32,
    VV_LK_MARS_SIXTH_AWAKE_AND_KAYAM = 64,
    VV_LK_MARS_SIXTH_SATURN_MERCURY_KETU_SEVENTH = 128
};

enum {
    VV_LK_MARS_SEVENTH_MERCURY_MANDA = 1,
    VV_LK_MARS_SEVENTH_MERCURY_1_7_8 = 2,
    VV_LK_MARS_SEVENTH_JUPITER_OR_VENUS_FIRST = 4,
    VV_LK_MARS_SEVENTH_MERCURY_6_SATURN_7 = 8
};

enum {
    VV_LK_MARS_EIGHTH_SECOND_EMPTY = 1,
    VV_LK_MARS_EIGHTH_MERCURY_KETU_SECOND = 2,
    VV_LK_MARS_EIGHTH_MOON_OR_JUPITER_SECOND = 4,
    VV_LK_MARS_EIGHTH_MOON_1_3_4_8 = 8,
    VV_LK_MARS_EIGHTH_MERCURY_MANDA = 16,
    VV_LK_MARS_EIGHTH_LONE_MARS_SECOND_OCCUPIED = 32,
    VV_LK_MARS_EIGHTH_MERCURY_SIXTH = 64,
    VV_LK_MARS_EIGHTH_NO_SUN_MOON_JUPITER_1_3_4_8 = 128,
    VV_LK_MARS_EIGHTH_MERCURY_OUTSIDE_6_8 = 256
};

enum {
    VV_LK_MARS_NINTH_MOON_OR_VENUS_COMPANION = 1,
    VV_LK_MARS_NINTH_LONE_MARS = 2,
    VV_LK_MARS_NINTH_MERCURY_MANDA = 4,
    VV_LK_MARS_NINTH_MOON_OR_VENUS_ASPECT = 8
};

enum {
    VV_LK_MARS_TENTH_MOON_FOURTH = 1,
    VV_LK_MARS_TENTH_SATURN_THIRD = 2,
    VV_LK_MARS_TENTH_FIFTH_EMPTY = 4,
    VV_LK_MARS_TENTH_SATURN_COMPANION = 8,
    VV_LK_MARS_TENTH_VENUS_MOON_OR_PAPI_SECOND = 16,
    VV_LK_MARS_TENTH_SUN_4_OR_MOON_6 = 32,
    VV_LK_MARS_TENTH_SATURN_FOURTH = 64,
    VV_LK_MARS_TENTH_FIFTH_OCCUPIED = 128,
    VV_LK_MARS_TENTH_SUN_SIXTH = 256,
    VV_LK_MARS_TENTH_LONE_MARS = 512,
    VV_LK_MARS_TENTH_LONE_NO_ORDINARY_ASPECT = 1024,
    VV_LK_MARS_TENTH_SUN_MOON_JUPITER_3_6 = 2048
};

enum {
    VV_LK_MARS_ELEVENTH_JUPITER_TWELFTH = 1,
    VV_LK_MARS_ELEVENTH_JUPITER_1_TO_10 = 2,
    VV_LK_MARS_ELEVENTH_JUPITER_ELEVENTH = 4,
    VV_LK_MARS_ELEVENTH_THIRD_EMPTY = 8
};

enum {
    VV_LK_MARS_TWELFTH_JUPITER_SECOND = 1,
    VV_LK_MARS_TWELFTH_KETU_THIRD = 2,
    VV_LK_MARS_TWELFTH_JUPITER_COMPANION = 4,
    VV_LK_MARS_TWELFTH_MERCURY_3_8_9_12 = 8,
    VV_LK_MARS_TWELFTH_SUN_3_11 = 16,
    VV_LK_MARS_TWELFTH_MERCURY_4_8 = 32,
    VV_LK_MARS_TWELFTH_JUPITER_VENUS_KETU_1_3_8_11 = 64,
    VV_LK_MARS_TWELFTH_KETU_FIRST = 128
};

/* Chart-order houses 1–12; caller-assessed graha masks bits 0–8. */
VV_API int vv_lal_kitab_mars_house_flags(int sun, int moon, int mercury, int venus, int mars, int jupiter, int saturn, int rahu, int ketu, int manda_grahas, int kayam_grahas, int *flags);

/* Additional Mars premises with explicit caller assessments (pp. 510–511,
 * 526–527). Graha masks use chart-order bits 0–8; house masks use bits
 * 0–11 for houses 1–12. Returns zero for other Mars houses. */
enum {
    VV_LK_MARS_ASSESSED_SIXTH_VENUS_UTTAM = 1,
    VV_LK_MARS_ASSESSED_SIXTH_JUPITER_SUN_OR_MERCURY_UTTAM = 2,
    VV_LK_MARS_ASSESSED_SIXTH_JUPITER_SUN_MERCURY_UTTAM = 4,
    VV_LK_MARS_ASSESSED_ELEVENTH_MERCURY_SATURN_UTTAM = 8,
    VV_LK_MARS_ASSESSED_ELEVENTH_THIRD_MANDA = 16
};
VV_API int vv_lal_kitab_mars_assessed_house_flags(int mars_house, int uttam_grahas,
                                                 int manda_houses, int *flags);

/* Fifth-house Mars alternative drishti table (Lal Kitab 1952, pp. 506–507).
 * Returns [mode, target house or zero]. This is a reference lookup, not a
 * determination that the adverse-effect condition applies. */
enum {
    VV_LK_MARS5_DRISHTI_UNCHANGED = 0,
    VV_LK_MARS5_DRISHTI_REDIRECT = 1,
    VV_LK_MARS5_DRISHTI_BENEFIC = 2
};
VV_API int vv_lal_kitab_mars5_drishti_reference(int from_house, double out[2]);

/* Selected conjunction premises from the 1952 transcription, pp. 755–800.
 * Flag values are local to the selected companion, not global. */
enum {
    VV_LK_JUPITER_MOON_MOON_UTTAM = 1, /* p. 756 */
    VV_LK_JUPITER_MOON_BEFORE_MERCURY = 2, /* p. 756 */
    VV_LK_JUPITER_MOON_LATE_EARLY_FRIEND = 4, /* p. 756 */
    VV_LK_JUPITER_MOON_EARLY_LATE_FRIEND = 8, /* p. 756 */
    VV_LK_JUPITER_MOON_SATURN_UTTAM = 16, /* p. 756 */
    VV_LK_JUPITER_MOON_ELEVENTH_THIRD_EMPTY = 32, /* p. 759 */
    VV_LK_JUPITER_MOON_AFTER_MERCURY = 64, /* p. 760 */
    VV_LK_JUPITER_MOON_SATURN_MANDA = 128, /* p. 761 */
    VV_LK_JUPITER_MOON_ELEVENTH_THIRD_MERCURY_VENUS_RAHU = 256 /* p. 762 */
};

enum {
    VV_LK_JUPITER_VENUS_SEVENTH_MARS_FOURTH = 1, /* p. 768 */
    VV_LK_JUPITER_VENUS_ELEVENTH_THIRD_EMPTY = 2 /* p. 768 */
};

enum {
    VV_LK_JUPITER_MARS_MARS_UTTAM = 1, /* p. 769 */
    VV_LK_JUPITER_MARS_SECOND_TO_FIFTH = 2, /* p. 769 */
    VV_LK_JUPITER_MARS_TENTH_FOURTH_SIXTH_EMPTY = 4 /* p. 772 */
};

enum {
    VV_LK_JUPITER_MERCURY_ANNUAL_PAIR_5_10_11 = 1, /* p. 776 */
    VV_LK_JUPITER_MERCURY_ANNUAL_SATURN_OR_SUN_2_5_9_12 = 2, /* p. 776 */
    VV_LK_JUPITER_MERCURY_SECOND_OR_SIXTH = 4, /* p. 776 */
    VV_LK_JUPITER_MERCURY_EIGHTH_SECOND_EMPTY = 8, /* p. 778 */
    VV_LK_JUPITER_MERCURY_ELEVENTH_THIRD_MANDA_ANNUAL_FIRST = 16 /* p. 778 */
};

enum {
    VV_LK_JUPITER_SATURN_JUPITER_MANDA_SATURN_KAYAM = 1, /* p. 781 */
    VV_LK_JUPITER_SATURN_BOTH_UTTAM = 2, /* p. 781 */
    VV_LK_JUPITER_SATURN_SIXTH_SECOND_NODE_SATURN_KAYAM = 4, /* p. 783 */
    VV_LK_JUPITER_SATURN_ELEVENTH_THIRD_EMPTY = 8, /* p. 786 */
    VV_LK_JUPITER_SATURN_FIRST_SATURN_MANDA = 16, /* p. 788 */
    VV_LK_JUPITER_SATURN_SECOND_ANNUAL_SECOND = 32, /* p. 788 */
    VV_LK_JUPITER_SATURN_SIXTH_JUPITER_KAYAM_SECOND_MANDA = 64, /* p. 788 */
    VV_LK_JUPITER_SATURN_TENTH_SUN_FOURTH = 128 /* p. 789 */
};

enum {
    VV_LK_JUPITER_RAHU_FIRST_SIX = 1, /* p. 794 */
    VV_LK_JUPITER_RAHU_LAST_SIX = 2, /* p. 794 */
    VV_LK_JUPITER_RAHU_TWELFTH_SATURN_MANDA = 4, /* p. 795 */
    VV_LK_JUPITER_RAHU_SECOND_EIGHTH_MANDA_GRAHA = 8 /* p. 797 */
};

enum {
    VV_LK_JUPITER_KETU_SECOND_EIGHTH_EMPTY = 1, /* p. 799 */
    VV_LK_JUPITER_KETU_FOURTH_KETU_MANDA = 2, /* p. 799 */
    VV_LK_JUPITER_KETU_SIXTH_SECOND_EMPTY = 4, /* p. 799 */
    VV_LK_JUPITER_KETU_SEVENTH_EIGHTH_TWELFTH = 8 /* p. 799 */
};

/* companion is one chart-order graha bit (Moon, Mercury, Venus, Mars,
 * Saturn, Rahu or Ketu). Sun uses vv_lal_kitab_sun_jupiter_reading.
 * Inputs: year 1–120, nine natal houses 1–12, caller-assessed graha/house
 * masks. Return [shared house, premise flags], or [0,0] if separated.
 * Flags are selected structural premises only, not complete readings. */
VV_API int vv_lal_kitab_jupiter_pair_flags(int companion, int year_of_life,
                                            int sun, int moon, int mercury, int venus,
                                            int mars, int jupiter, int saturn, int rahu, int ketu,
                                            int manda_grahas, int uttam_grahas, int kayam_grahas,
                                            int manda_houses, double out[2]);

/* Selected conditions in the Sun–Jupiter reading (printed pp. 750–754). */
enum {
    VV_LK_SUN_JUPITER_MERCURY_COMPANION = 1,
    VV_LK_SUN_JUPITER_ASPECTS_MOON = 2,
    VV_LK_SUN_JUPITER_FIFTH_MOON_FOURTH = 4,
    VV_LK_SUN_JUPITER_SATURN_CONDITION = 8
};

/* Sun–Jupiter shared house, table year endpoint, and condition mask.
 * All house inputs are 1–12. A separated pair returns three zeros. */
VV_API int vv_lal_kitab_sun_jupiter_reading(int sun_house, int jupiter_house, int moon_house,
                                            int mercury_house, int saturn_house, double out[3]);

/* Selected Sun conjunction premises from printed pp. 804–832.
 * Bits are local to the companion, not global. */
enum {
    VV_LK_SUN_PAIR_VENUS_FRIEND_COMPANION = 1, /* p. 804 */
    VV_LK_SUN_PAIR_VENUS_TENTH_FOURTH_EMPTY = 2, /* p. 806 */
    VV_LK_SUN_PAIR_VENUS_TENTH_FOURTH_OCCUPIED = 4, /* p. 806 */
    VV_LK_SUN_PAIR_VENUS_YEAR_22_OR_25_REFERENCE = 8 /* p. 807 */
};

enum {
    VV_LK_SUN_PAIR_MARS_MARS_UTTAM = 1, /* p. 809 */
    VV_LK_SUN_PAIR_MARS_FIRST_OR_SECOND = 2, /* p. 809 */
    VV_LK_SUN_PAIR_MARS_TENTH_SATURN_11_MOON_6 = 4, /* p. 809 */
    VV_LK_SUN_PAIR_MARS_FIRST_SECOND_MARS_BAD = 8, /* p. 810 */
    VV_LK_SUN_PAIR_MARS_NINTH_TENTH_MARS_BAD = 16 /* p. 810 */
};

enum {
    VV_LK_SUN_PAIR_MERCURY_SATURN_ASPECTS_PAIR = 1, /* p. 811 */
    VV_LK_SUN_PAIR_MERCURY_SATURN_3_4_5 = 2, /* p. 813 */
    VV_LK_SUN_PAIR_MERCURY_FIRST_SATURN_MANDA = 4, /* p. 814 */
    VV_LK_SUN_PAIR_MERCURY_FIFTH_SATURN_NINTH = 8, /* p. 815 */
    VV_LK_SUN_PAIR_MERCURY_SIXTH_SECOND_EMPTY = 16, /* p. 815 */
    VV_LK_SUN_PAIR_MERCURY_SIXTH_SUN_KAYAM_MERCURY_MANDA = 32, /* p. 815 */
    VV_LK_SUN_PAIR_MERCURY_SEVENTH_VENUS_KAYAM = 64, /* p. 815 */
    VV_LK_SUN_PAIR_MERCURY_EIGHTH_SECOND_EMPTY = 128, /* p. 816 */
    VV_LK_SUN_PAIR_MERCURY_TENTH_FIRST_SECOND_EMPTY = 256, /* p. 817 */
    VV_LK_SUN_PAIR_MERCURY_PAIR_ASPECTS_SATURN = 512, /* p. 818 */
    VV_LK_SUN_PAIR_MERCURY_SIXTH_MERCURY_KAYAM_SUN_MANDA = 1024, /* p. 818 */
    VV_LK_SUN_PAIR_MERCURY_SEVENTH_VENUS_MANDA = 2048, /* p. 818 */
    VV_LK_SUN_PAIR_MERCURY_EIGHTH_MARS_BAD = 4096, /* p. 819 */
    VV_LK_SUN_PAIR_MERCURY_NINTH_MERCURY_MANDA_17_34 = 8192 /* p. 819 */
};

enum {
    VV_LK_SUN_PAIR_SATURN_FRIEND_COMPANION = 1, /* p. 820 */
    VV_LK_SUN_PAIR_SATURN_MERCURY_COMPANION = 2, /* p. 820 */
    VV_LK_SUN_PAIR_SATURN_FIRST_OR_MARS_ASPECT = 4, /* p. 822 */
    VV_LK_SUN_PAIR_SATURN_SIXTH_MERCURY_MOON_KAYAM = 8, /* p. 823 */
    VV_LK_SUN_PAIR_SATURN_FIRST_ANNUAL_SUN_NEECH = 16, /* p. 824 */
    VV_LK_SUN_PAIR_SATURN_FIFTH_SATURN_MANDA = 32, /* p. 825 */
    VV_LK_SUN_PAIR_SATURN_SIXTH_MERCURY_MOON_UTTAM = 64, /* p. 825 */
    VV_LK_SUN_PAIR_SATURN_SIXTH_SUN_MANDA_SATURN_KAYAM = 128, /* p. 825 */
    VV_LK_SUN_PAIR_SATURN_SEVENTH_MERCURY_FIFTH_MOON_EARLY = 256, /* p. 826 */
    VV_LK_SUN_PAIR_SATURN_EIGHTH_RAHU_11_JUPITER_12 = 512, /* p. 826 */
    VV_LK_SUN_PAIR_SATURN_TENTH_MERCURY_EIGHTH = 1024 /* p. 826 */
};

enum {
    VV_LK_SUN_PAIR_RAHU_FRIEND_COMPANION = 1, /* p. 827 */
    VV_LK_SUN_PAIR_RAHU_VENUS_MERCURY_CONJUNCTION = 2, /* p. 828 */
    VV_LK_SUN_PAIR_RAHU_NINTH_OR_TWELFTH = 4, /* p. 829 */
    VV_LK_SUN_PAIR_RAHU_MARS_MANDA = 8, /* p. 829 */
    VV_LK_SUN_PAIR_RAHU_FIRST_SATURN_OR_MARS_5_9 = 16, /* p. 830 */
    VV_LK_SUN_PAIR_RAHU_FIFTH_MOON_FOURTH = 32, /* p. 830 */
    VV_LK_SUN_PAIR_RAHU_TENTH_OR_ELEVENTH = 64, /* p. 830 */
    VV_LK_SUN_PAIR_RAHU_SATURN_MANDA = 128 /* p. 830 */
};

enum {
    VV_LK_SUN_PAIR_KETU_FRIEND_COMPANION = 1, /* p. 831 */
    VV_LK_SUN_PAIR_KETU_SECOND = 2 /* p. 832 */
};

/* Single chart-order companion bit (Mercury, Venus, Mars, Saturn, Rahu,
 * or Ketu), year 1–120, nine natal houses 1–12, caller-assessed masks,
 * and explicit Mars-bad assessment (0 or 1, distinct from manda).
 * Return [shared house, premise flags], or [0,0] if separated. These
 * are selected textual conditions, not complete or predictive readings.
 * Sun–Jupiter and Sun–Moon have separate APIs. */
VV_API int vv_lal_kitab_sun_pair_flags(int companion, int year_of_life,
                                       int sun, int moon, int mercury, int venus,
                                       int mars, int jupiter, int saturn, int rahu, int ketu,
                                       int manda_grahas, int uttam_grahas, int kayam_grahas,
                                       int mars_bad, double out[2]);

/* Sun–Moon conjunction criteria from printed pp. 801–804. */
enum {
    VV_LK_SUN_MOON_FIRST_SIX = 1,
    VV_LK_SUN_MOON_FOURTH_TENTH_VACANT = 2,
    VV_LK_SUN_MOON_FOURTH_SATURN_TENTH = 4,
    VV_LK_SUN_MOON_SIXTH_NO_PAPI = 8,
    VV_LK_SUN_MOON_SIXTH_SECOND_VACANT = 16,
    VV_LK_SUN_MOON_SIXTH_SECOND_PAP = 32,
    VV_LK_SUN_MOON_HOSTILE_ROOTS = 64
};

/* Return the conjunction house, the printed 40-year endpoint, and the
 * matched flags. All inputs are chart-order houses (1–12).
 * A separated pair returns three zeros. */
VV_API int vv_lal_kitab_sun_moon_reading(int sun, int moon, int mercury, int venus, int mars,
                                         int jupiter, int saturn, int rahu, int ketu, double out[3]);

/* Selected Moon conjunction chapter premises, printed pp. 833–857.
 * Bit values are local to each companion. */
enum {
    VV_LK_MOON_PAIR_VENUS_FOURTH_SATURN_TENTH = 1, /* p. 834 */
    VV_LK_MOON_PAIR_VENUS_FOURTH_SUN_TENTH = 2, /* p. 834 */
    VV_LK_MOON_PAIR_VENUS_FOURTH_SUN_FIFTH = 4, /* p. 834 */
    VV_LK_MOON_PAIR_VENUS_FOURTH_TENTH_EMPTY = 8, /* p. 835 */
    VV_LK_MOON_PAIR_VENUS_FOURTH_SUN_THIRD = 16, /* p. 835 */
    VV_LK_MOON_PAIR_VENUS_SEVENTH_SUN_FIRST = 32 /* p. 835 */
};

enum {
    VV_LK_MOON_PAIR_MARS_MOON_UTTAM = 1, /* p. 837 */
    VV_LK_MOON_PAIR_MARS_MARS_UTTAM = 2, /* p. 837 */
    VV_LK_MOON_PAIR_MARS_MARS_BAD_ASSESSED = 4, /* p. 838 */
    VV_LK_MOON_PAIR_MARS_THIRD_FOURTH_EIGHTH = 8, /* p. 838 */
    VV_LK_MOON_PAIR_MARS_JUPITER_MUTUAL_DIRECTION = 16, /* p. 838 */
    VV_LK_MOON_PAIR_MARS_SUN_MUTUAL_DIRECTION = 32, /* p. 838 */
    VV_LK_MOON_PAIR_MARS_VENUS_MUTUAL_DIRECTION = 64, /* p. 838 */
    VV_LK_MOON_PAIR_MARS_MERCURY_MUTUAL_DIRECTION = 128, /* p. 838 */
    VV_LK_MOON_PAIR_MARS_SATURN_OUTSIDE_10_11 = 256, /* p. 839 */
    VV_LK_MOON_PAIR_MARS_KETU_MUTUAL_DIRECTION = 512, /* p. 839 */
    VV_LK_MOON_PAIR_MARS_FOURTH_MERCURY_SATURN_SAME_4_OR_10 = 1024, /* p. 840 */
    VV_LK_MOON_PAIR_MARS_TENTH_FOURTH_ENEMY = 2048, /* p. 840 */
    VV_LK_MOON_PAIR_MARS_ELEVENTH_SATURN_UTTAM = 4096, /* p. 840 */
    VV_LK_MOON_PAIR_MARS_SEVENTH_SATURN_FIRST = 8192 /* p. 841 */
};

enum {
    VV_LK_MOON_PAIR_MERCURY_MERCURY_UTTAM = 1, /* p. 842 */
    VV_LK_MOON_PAIR_MERCURY_EXACTLY_ONE_MANDA = 2, /* p. 843 */
    VV_LK_MOON_PAIR_MERCURY_OUTSIDE_4_7_NO_LINKED_OTHER = 4, /* p. 843 */
    VV_LK_MOON_PAIR_MERCURY_JUPITER_SUN_SATURN_ASPECTS_PAIR = 8, /* p. 843 */
    VV_LK_MOON_PAIR_MERCURY_SIXTH_MARS_4_OR_8 = 16, /* p. 843 */
    VV_LK_MOON_PAIR_MERCURY_MERCURY_MANDA = 32, /* p. 844 */
    VV_LK_MOON_PAIR_MERCURY_MARS_BAD_ASPECTS_PAIR = 64, /* p. 844 */
    VV_LK_MOON_PAIR_MERCURY_THIRD_SIXTH_NO_MERCURY_FRIEND = 128, /* p. 844 */
    VV_LK_MOON_PAIR_MERCURY_TENTH_EIGHTH_MANDA_HOUSE = 256 /* p. 846 */
};

enum {
    VV_LK_MOON_PAIR_SATURN_SUN_MANDA = 1, /* p. 847 */
    VV_LK_MOON_PAIR_SATURN_SATURN_UTTAM = 2, /* p. 847 */
    VV_LK_MOON_PAIR_SATURN_MOON_UTTAM = 4, /* p. 847 */
    VV_LK_MOON_PAIR_SATURN_FOURTH_MERCURY_FOURTH = 8, /* p. 848 */
    VV_LK_MOON_PAIR_SATURN_FIRST_MOON_ENEMY = 16, /* p. 849 */
    VV_LK_MOON_PAIR_SATURN_THIRD_KETU_MANDA = 32, /* p. 850 */
    VV_LK_MOON_PAIR_SATURN_FOURTH_SUN_1_7_10 = 64, /* p. 850 */
    VV_LK_MOON_PAIR_SATURN_FOURTH_TENTH_MOON_ENEMY = 128 /* p. 851 */
};

enum {
    VV_LK_MOON_PAIR_RAHU_FIRST_SIX = 1, /* p. 854 */
    VV_LK_MOON_PAIR_RAHU_LAST_SIX = 2, /* p. 854 */
    VV_LK_MOON_PAIR_RAHU_SATURN_UTTAM = 4, /* p. 854 */
    VV_LK_MOON_PAIR_RAHU_SEVENTH_SUN_ELEVENTH = 8, /* p. 854 */
    VV_LK_MOON_PAIR_RAHU_ELEVENTH_MERCURY_JUPITER_SECOND = 16 /* p. 855 */
};

enum {
    VV_LK_MOON_PAIR_KETU_MOON_NEECH = 1, /* p. 856 */
    VV_LK_MOON_PAIR_KETU_SIXTH = 2, /* p. 856 */
    VV_LK_MOON_PAIR_KETU_MERCURY_UTTAM = 4, /* p. 857 */
    VV_LK_MOON_PAIR_KETU_MALE_GRAHAS_UTTAM = 8, /* p. 857 */
    VV_LK_MOON_PAIR_KETU_MARS_COMPANION_OR_ASPECT = 16, /* p. 856 */
    VV_LK_MOON_PAIR_KETU_YEAR_28_MARS_COMPANION_OR_ASPECT = 32, /* p. 857 */
    VV_LK_MOON_PAIR_KETU_FIRST_OR_EIGHTH = 64, /* p. 857 */
    VV_LK_MOON_PAIR_KETU_SECOND = 128 /* p. 857 */
};

/* Single chart-order companion bit (Mercury, Venus, Mars, Saturn, Rahu,
 * Ketu); year 1–120; nine natal houses 1–12; assessed manda/uttam graha
 * and manda house masks; Mars-bad assessment separately (0 or 1).
 * Return [shared house, flags] or [0,0] if separated. The flags are
 * independent textual premises, not complete readings or predictions. */
VV_API int vv_lal_kitab_moon_pair_flags(int companion, int year_of_life,
                                        int sun, int moon, int mercury, int venus,
                                        int mars, int jupiter, int saturn, int rahu, int ketu,
                                        int manda_grahas, int uttam_grahas, int manda_houses,
                                        int mars_bad, double out[2]);

/* Printed starting page for a single graha's house-specific Phaladesh
 * reading in the 1952 Pancholi transcription. House 1–12. Add seven
 * to obtain the PDF viewer's one-based page number. */
VV_API int vv_lal_kitab_phaladesh_page(int graha, int house, int *printed_page);

/* Placement flags from the Mars chapter, printed pp. 483–486. */
enum {
    VV_LK_MARS_NEK_PAIR = 1,
    VV_LK_MARS_BAD_PAIR = 2,
    VV_LK_MARS_NAMED_COMPANIONS = 4,
    VV_LK_MARS_TENTH = 8
};

/* Detect the Sun–Mercury and Sun–Saturn pairs, the printed companion
 * combinations in Mars's house, and the Mars-in-10 condition. Return
 * every matched flag even when the chart supplies conflicting signs. */
VV_API int vv_lal_kitab_mars_flags(int sun, int moon, int mercury, int venus, int mars,
                                   int jupiter, int saturn, int rahu, int ketu, int *flags);

/* Additional Mars conditions from printed pp. 485, 499 and 502. */
enum {
    VV_LK_MARS_CONTEXT_MOON_348 = 1,
    VV_LK_MARS_CONTEXT_VENUS_348 = 2,
    VV_LK_MARS_CONTEXT_LONE_MARS_MERCURY_KETU_348 = 4,
    VV_LK_MARS_CONTEXT_MARS_TO_SATURN = 8,
    VV_LK_MARS_CONTEXT_SATURN_TO_MARS = 16
};

/* Report named placement and directional aspect conditions. The flags
 * can coexist with the base conditions of vv_lal_kitab_mars_flags. */
VV_API int vv_lal_kitab_mars_context_flags(int sun, int moon, int mercury, int venus,
                                           int mars, int jupiter, int saturn, int rahu,
                                           int ketu, int *flags);

/* State effects of an afflicted Sun–Saturn conjunction (printed p. 43). */
enum {
    VV_LK_SUN_SATURN_SUN_NEECH = 1,
    VV_LK_SUN_SATURN_SATURN_NEECH = 2,
    VV_LK_SUN_SATURN_MARS_BAD = 4,
    VV_LK_SUN_SATURN_RAHU_MANDA = 8
};

/* Supply the running year (1–120), natal houses (1–12), and the chart-order
 * mask of grahas assessed as manda. Return the effects of this passage. */
VV_API int vv_lal_kitab_sun_saturn_state(int year_of_life, int sun_house, int saturn_house,
                                        int manda_grahas, int *flags);

/* Pair bits for the savings conditions on printed p. 1113. */
enum {
    VV_LK_SAVINGS_JUPITER_SUN = 1,
    VV_LK_SAVINGS_SUN_MERCURY = 2,
    VV_LK_SAVINGS_JUPITER_SATURN = 4,
    VV_LK_SAVINGS_MERCURY_SATURN = 8
};

/* Detect the four alternatives for those pairs: sharing a house assessed
 * as nek, being assessed as companions, occupying separate houses while
 * both kayam, and occupying separate houses with a friend in each.
 * Supply the house mask for nek houses and a VV_LK_SAVINGS_* mask for
 * the companion assessment. Return the four pair masks in this order. */
VV_API int vv_lal_kitab_wealth_savings_pairs(int sun, int moon, int mercury, int venus,
                                             int mars, int jupiter, int saturn, int rahu,
                                             int ketu, int nek_houses, int companion_pairs,
                                             double out[4]);

/* Printed p. 1116. Caller-supplied disjoint favourable and adverse
 * chart masks must classify all nine grahas. Returns their counts,
 * difference, traditional mean and mean divided by twelve. */
VV_API int vv_lal_kitab_wealth_average(int favourable, int adverse, double out[5]);

enum {
    VV_LK_PLACEMENT_RAHU_1_7_YEAR_21 = 1,
    VV_LK_PLACEMENT_RAHU_VENUS_YEAR_21 = 2,
    VV_LK_PLACEMENT_SUN_VENUS_YEARS_22_25 = 4,
    VV_LK_PLACEMENT_SUN_VENUS_YEAR_22_OR_25 = 8,
    VV_LK_PLACEMENT_SUN_MERCURY_RAHU = 16,
    VV_LK_PLACEMENT_MERCURY_8 = 32,
    VV_LK_PLACEMENT_FOURTH_FROM_VENUS = 64,
    VV_LK_PLACEMENT_EIGHTH_FROM_VENUS = 128,
    VV_LK_PLACEMENT_VENUS_ALONE_2_4_7 = 256,
    VV_LK_PLACEMENT_MERCURY_ALONE_1_5_9_12 = 512,
    VV_LK_PLACEMENT_SUN_1_EMPTY_7 = 1024
};
/* Natal placement components of printed pp. 1081–1086. Running
 * year 1–120. The last two bits use Sun, Mars or Saturn. */
VV_API int vv_lal_kitab_marriage_placements(int year_of_life, int sun, int moon,
                                            int mercury, int venus, int mars, int jupiter,
                                            int saturn, int rahu, int ketu, int *flags);

/* Traditional wealth-reading references (printed pp. 1111, 1113–1114).
 * Return occupant masks for houses 11, 12, 9, 2 and 5, then the
 * separate-kayam pair mask (Jupiter/Sun, Sun/Mercury, Jupiter/Saturn,
 * Mercury/Saturn) and isolated-conjunction mask (Mercury/Jupiter,
 * Venus/Jupiter, Saturn/Sun). First pair in each mask is bit 0. */
VV_API int vv_lal_kitab_wealth_references(int sun, int moon, int mercury, int venus,
                                          int mars, int jupiter, int saturn, int rahu,
                                          int ketu, double out[7]);

/* Marriage passage flags from Lal Kitab (1952), printed p. 1079. */
enum {
    VV_LK_MARRIAGE_VENUS4_AGE = 1,
    VV_LK_MARRIAGE_VENUS4_OBSTRUCTION = 2,
    VV_LK_MARRIAGE_SATURN6_CAUTION = 4
};

/* Evaluate the listed Venus-4 years, the Sun/Moon/Rahu obstruction,
 * and the lone Saturn-6 caution in years 18–19. Supply the running
 * year (1–120) and natal houses in vv_lal_kitab_chart order. The
 * output identifies matches to the printed criteria. */
VV_API int vv_lal_kitab_marriage_flags(int year_of_life, int sun, int moon, int mercury,
                                       int venus, int mars, int jupiter, int saturn,
                                       int rahu, int ketu, int *flags);

/* Additional annual marriage criteria on printed pp. 1079–1080 and 1084. */
enum {
    VV_LK_MARRIAGE_ANNUAL_VENUS_RETURN = 1,
    VV_LK_MARRIAGE_ANNUAL_MERCURY_RETURN = 2,
    VV_LK_MARRIAGE_ANNUAL_FIRST_SEVENTH = 4,
    VV_LK_MARRIAGE_ANNUAL_MERCURY_CAUTION = 8,
    VV_LK_MARRIAGE_ANNUAL_NODE_CAUTION = 16,
    VV_LK_MARRIAGE_ANNUAL_MOON_FIRST_CAUTION = 32,
    VV_LK_MARRIAGE_ANNUAL_RAHU_SEVENTH_CAUTION = 64,
    VV_LK_MARRIAGE_ANNUAL_SUN_6_SATURN_12 = 128
};

/* Evaluate the additional criteria for the supplied natal houses and
 * running year 1–120. Report every matched condition independently. */
VV_API int vv_lal_kitab_marriage_annual_flags(int year_of_life, int sun, int moon, int mercury,
                                              int venus, int mars, int jupiter, int saturn,
                                              int rahu, int ketu, int *flags);

/* Independent matches to the two marriage tables on printed p. 1080. */
enum {
    VV_LK_MARRIAGE_TABLE_VENUS_SATURN = 1,
    VV_LK_MARRIAGE_TABLE_MERCURY_SATURN = 2,
    VV_LK_MARRIAGE_TABLE_VENUS_SUPPORT = 4,
    VV_LK_MARRIAGE_TABLE_MERCURY_SUPPORT = 8,
    VV_LK_MARRIAGE_TABLE_MOON_CAUTION = 16
};

/* All houses are annual Varshphal placements (1–12).
 * The result is a VV_LK_MARRIAGE_TABLE_* mask. */
VV_API int vv_lal_kitab_marriage_table_flags(int moon_house, int mercury_house, int venus_house,
                                             int mars_house, int jupiter_house, int saturn_house,
                                             int *flags);

/* Lal Kitab rajayoga placement patterns, printed p. 983. out[0] and
 * out[1] are row masks for the upper and lower tables, respectively
 * (row 1 is bit 0). Includes all 26 rows from original Urdu p. 976, including lower
 * row 6 which constrains the remaining six grahas to A-marked houses. */
VV_API int vv_lal_kitab_rajayoga(int sun, int moon, int mercury, int venus, int mars,
                                 int jupiter, int saturn, int rahu, int ketu, double out[2]);

/* Return four printed p. 983 row masks: matches for the upper and lower
 * tables, then the unresolved rows for those tables. Row 1 is bit 0.
 * A resolved row outside the match mask did not match the chart. */
VV_API int vv_lal_kitab_rajayoga_status(int sun, int moon, int mercury, int venus, int mars,
                                        int jupiter, int saturn, int rahu, int ketu, double out[4]);

/* Deceptive (dhokha) grahas of a year of life (1-120), pp. 148-149, as a
 * graha bitmask. Uses the natal chart. */
VV_API int vv_lal_kitab_dhokha(int sun, int moon, int mercury, int venus, int mars,
                               int jupiter, int saturn, int rahu, int ketu,
                               int year_of_life, double out[1]);

/* Both dhokha tests on pp. 148–149 for running year 1–120. Return the
 * table mask, the mask of natal house-10 grahas returning to house 10
 * in the Varshphal, and their intersection, in chart order. */
VV_API int vv_lal_kitab_dhokha_detail(int sun, int moon, int mercury, int venus, int mars,
                                      int jupiter, int saturn, int rahu, int ketu,
                                      int year_of_life, double out[3]);

/* For a minor (nabalig) chart, the house that governs fortune in years
 * of life 1-12, p. 49. */
VV_API int vv_lal_kitab_minor_house(int year_of_life, int *house);

/* The 36 Gauquelin sector boundaries, sector 1 at the Ascendant, counted
 * clockwise (towards the MC). */
VV_API int vv_gauquelin_sectors(double jd, double lat, double lon, int mode, double out[36]);

/* Ascendant, MC, ARMC (degrees, not shifted by the ayanamsa), Vertex,
 * equatorial ascendant, co-ascendant (Koch), co-ascendant (Munkasey) and
 * polar ascendant (Munkasey). */
VV_API int vv_angles(double jd, double lat, double lon, int mode, double out[8]);

/* House position of a point of tropical mean-of-date ecliptic longitude and
 * latitude: 1.0 at the start of house 1 to 12.999. Placidus, Regiomontanus,
 * Campanus, Horizontal, Meridian and Carter use the point's place in the
 * sky (latitude included); the other systems interpolate the longitude
 * between the cusps. */
VV_API int vv_house_position(double jd, double lat, double lon, int system, double ecl_lon,
                      double ecl_lat, double *pos);

/* Gauquelin sector (1.0 to 36.999) of a point from the Placidus semi-arcs:
 * pass ecl_lat = 0 to ignore the latitude (Gauquelin's method 1). */
VV_API int vv_gauquelin_sector(double jd, double lat, double lon, double ecl_lon, double ecl_lat,
                        double *sector);

/* Gauquelin sector of a body from its rising and setting times (Swiss
 * Ephemeris methods 2-5): 2 disc centre without refraction, 3 disc centre
 * with refraction, 4 upper limb without refraction, 5 upper limb with
 * refraction. VV_NO_EVENT for a body that does not rise or set. */
VV_API int vv_gauquelin_sector_rise(double jd, double lat, double lon, int body, int method,
                                    double *sector);

/* Catalogue coordinates are ICRS at J2000; proper motion is milliarcseconds
 * per year (right ascension already multiplied by cos(declination)). */
VV_API int vv_star_position(double jd, double ra, double dec, double pm_ra_cos_dec,
                     double pm_dec, vv_position_result *out);
/* With parallax (mas) and radial velocity (km/s): rigorous space motion
 * from J2000 and the annual parallax from the Earth's barycentric
 * position, as Swiss Ephemeris does with its catalogue; out->distance_au
 * is the distance (0 when the parallax is unknown, passed as 0). */
VV_API int vv_star_position_full(double jd, double ra, double dec, double pm_ra_cos_dec,
                                 double pm_dec, double parallax, double radial_velocity,
                                 vv_position_result *out);
/* The same for a catalogue at another epoch (TT Julian day): Gaia DR3 and
 * DR2 give ICRS places at J2016.0 and J2015.5 (JD 2457389.0 and
 * 2457206.375), Hipparcos at J1991.25. */
VV_API int vv_star_position_epoch(double jd, double ra, double dec, double pm_ra_cos_dec,
                                  double pm_dec, double parallax, double radial_velocity,
                                  double epoch, vv_position_result *out);
/* Optional Gaia DR3 catalogue built by tools/make_gaia_pack.py. Source IDs
 * are decimal strings so clients can preserve every bit. out is ICRS RA,
 * Dec (degrees), pmRA*cos(Dec), pmDec (mas/year), parallax (mas), radial
 * velocity (km/s), and G magnitude. Missing optional values are NaN.
 * Returns VV_NO_EVENT if a valid pack does not contain the requested ID. */
VV_API int vv_gaia_catalogue_row(const char *path, const char *source_id, double out[7]);
/* Propagate a Gaia DR3 record from J2016.0. Both proper motions are required.
 * Unknown parallaxes and radial velocities are treated as zero for this
 * calculation; use vv_gaia_catalogue_row to distinguish missing values. */
VV_API int vv_gaia_star_position(double jd, const char *path, const char *source_id,
                                vv_position_result *out);
/* Linear propagation of formal astrometric covariance through the apparent
 * star calculation above. Input is the upper triangle in row order of the
 * 5x5 covariance for alpha*cos(dec), dec, parallax, pmRA*cos(dec), pmDec in
 * mas and mas/year. Supply 15 doubles. Output is east variance, east/north
 * covariance and north variance (mas^2) in the resulting ecliptic tangent
 * plane. Radial velocity is fixed. Requires a positive measured parallax
 * greater than 0.001 mas, and an input away from the celestial poles. */
VV_API int vv_star_covariance_epoch(double jd, double ra, double dec, double pm_ra, double pm_dec,
                                   double parallax, double radial_velocity, double epoch,
                                   const double *covariance, double out[3]);
/* By name: the seven bundled stars, then the catalogue of 5,070 stars to
 * magnitude 6 (HYG v4.1, with parallax and radial velocity) by name in any case ("Sirius"; Bayer/Flamsteed
 * names such as "Bet Ori" where HYG has no proper name), "HR 2491" or
 * "HIP 32349". */
VV_API int vv_named_star_position(double jd, const char *name, vv_position_result *out);

/* The catalogue: entries sorted by magnitude; out is right ascension,
 * declination (J2000, degrees), proper motion in RA * cos(dec) and in Dec
 * (mas/yr) and visual magnitude; ids are HR and HIP (0 when none); name
 * may be empty. vv_find_star returns an index or -1. */
VV_API int vv_star_catalogue_count(void);
VV_API int vv_find_star(const char *name);
VV_API int vv_star_catalogue_entry(int index, double out[5], int ids[2], const char **name);
/* The catalogue entry's parallax (mas, 0 where HYG gives no distance) and
 * radial velocity (km/s), which vv_named_star_position applies. */
VV_API int vv_star_catalogue_motion(int index, double out[2]);

enum vv_jovian_moon { VV_IO, VV_EUROPA, VV_GANYMEDE, VV_CALLISTO };
enum vv_asteroid {
    VV_CERES, VV_PALLAS, VV_JUNO, VV_VESTA, VV_CHIRON,
    VV_ASTRAEA, VV_IRIS, VV_FLORA, VV_HYGIEA, VV_PSYCHE,
    VV_EROS, VV_HAUMEA, VV_ERIS, VV_ASTEROID_COUNT
};

/* Geometric Jupiter-centred J2000/ICRF Cartesian vector, in kilometres.
 * Fitted to JUP365 from 2020 to 2039; elsewhere in the planetary range the
 * L1.2 theory (Lainey, Duriez and Vienne), good to a few hundred km. */
VV_API int vv_jovian_moon_position(double jd, int moon, double out[3]);

/* Moons of Mars, Saturn, Uranus and Neptune: geometric planet-centred
 * J2000/ICRF vector in kilometres, from the optional moons pack
 * (tools/generate_planet_moons.py, JPL MAR097, SAT441, URA111 and NEP097/NEP101
 * fits) loaded with vv_add_data; VV_INVALID without it or outside its
 * span. In vv_calc these and the Galilean moons are bodies
 * VV_PLANET_MOON_BODY + index (Io 0 to Callisto 3, then Phobos 4 ...). */
enum vv_planet_moon {
    VV_PHOBOS, VV_DEIMOS, VV_MIMAS, VV_ENCELADUS, VV_TETHYS, VV_DIONE, VV_RHEA, VV_TITAN,
    VV_HYPERION, VV_IAPETUS, VV_PHOEBE, VV_MIRANDA, VV_ARIEL, VV_UMBRIEL, VV_TITANIA,
    VV_OBERON, VV_TRITON, VV_NEREID, VV_PLANET_MOON_COUNT
};
VV_API int vv_planet_moon_position(double jd, int moon, double out[3]);

/* Apparent Earth-centred position in the mean ecliptic of date. */
VV_API int vv_asteroid_position(double jd, int asteroid, vv_position_result *out);

/* --- Observer, sky and phenomena ------------------------------------- */

/* Apparent geocentric right ascension and declination (degrees) in the true
 * equator and equinox of date, and distance in AU. */
VV_API int vv_equatorial(double jd, int body, double out[3]);

/* Topocentric azimuth (from north through east) and altitude in degrees.
 * A non-zero refract adds standard atmospheric refraction to the altitude. */
VV_API int vv_horizontal(double jd, double lat, double lon, int body, int refract, double out[2]);

/* Topocentric (parallax-corrected) position in the mean ecliptic of date. */
VV_API int vv_topocentric_position(double jd, double lat, double lon, int body,
                            vv_position_result *out);

enum vv_rise_event { VV_RISE, VV_SET, VV_UPPER_TRANSIT, VV_LOWER_TRANSIT };
enum vv_rise_flags { VV_DISC_CENTER = 1, VV_NO_REFRACTION = 2 };

/* Next rise, set or meridian transit after jd (searching 1.2 days). By
 * default rise/set refers to the upper limb with 34' standard refraction
 * at a sea-level horizon of the given altitude (0 for the true horizon).
 * Transit times ignore the horizon and flags. Returns VV_NO_EVENT when the
 * body stays above or below that horizon. */
VV_API int vv_rise_transit(double jd, double lat, double lon, int body, int event,
                    double horizon, int flags, double *out);
VV_API int vv_star_rise_transit(double jd, double lat, double lon, double ra, double dec,
                         double pm_ra, double pm_dec, int event, double horizon,
                         int flags, double *out);

/* Morning (dusk = 0) or evening twilight: depth 1 civil (-6°), 2 nautical
 * (-12°), 3 astronomical (-18°), Sun's centre without refraction. */
VV_API int vv_twilight(double jd, double lat, double lon, int depth, int dusk, double *out);

enum vv_station_kind { VV_STATION_RETROGRADE = 1, VV_STATION_DIRECT = 2 };

/* Next station of Mercury through Pluto: the moment the apparent geocentric
 * longitude stops and turns (retrograde begins or direct motion resumes). */
VV_API int vv_next_station(int body, double start, double end, double *event, int *kind);

/* Phase angle (deg), illuminated fraction, elongation from the Sun (deg),
 * apparent diameter (arcsec) and visual magnitude (planets: Mallama and
 * Hilton 2018, as in the Astronomical Almanac and Swiss Ephemeris). */
VV_API int vv_phenomena(double jd, int body, double out[5]);

/* The next mutual occultation or transit of two planets (Mercury to Pluto)
 * whose closest approach falls in [start, end] UT: geocentric first contact,
 * closest approach, last contact (UT; NaN when the discs touch only as
 * seen from part of the Earth), separation of the centres at closest
 * approach (arcsec), the body in front (the nearer one), and 1 if the discs
 * overlap as seen from the Earth's centre or 2 if only from somewhere on
 * its surface (within the difference of their horizontal parallaxes). */
VV_API int vv_next_planet_occultation(int first, int second, double start, double end,
                                      double out[6]);

/* Meteor showers of the IMO working list (Meteor Shower Calendar 2026,
 * Table 5; 37 showers, the Antihelion source left out), by index from 0.
 * vv_find_meteor_shower takes the name ("Perseids") or IAU code ("PER") and
 * returns an index or -1. Info: activity begin, peak and end as J2000 solar
 * longitudes, radiant right ascension and declination at the peak (J2000),
 * velocity (km/s), population index r, ZHR (0 when variable) and IAU
 * number. */
VV_API int vv_meteor_shower_count(void);
VV_API int vv_find_meteor_shower(const char *name);
VV_API int vv_meteor_shower_info(int index, double out[9], const char **name);
/* The next peak after start (UT): when the Sun reaches the peak's J2000
 * longitude. */
VV_API int vv_next_meteor_shower_peak(int index, double start, double *peak);
/* The radiant from a site at UT jd: azimuth, altitude (no refraction),
 * 1 if the shower is active, expected hourly rate under a limiting
 * magnitude 6.5 sky (ZHR x sin altitude, 0 below the horizon or outside
 * activity), and the Sun's distance from the peak in solar longitude
 * (degrees). Radiant drift is not applied. */
VV_API int vv_meteor_radiant(int index, double jd, double lat, double lon, double out[5]);

/* Mean lunar apogee (Black Moon Lilith), tropical mean ecliptic of date. */
VV_API int vv_lunar_apogee(double jd, double *mean_apogee);

/* Osculating lunar apogee ("true" Lilith): longitude, latitude (mean
 * ecliptic of date) and apogee distance in AU. */
VV_API int vv_osculating_apogee(double jd, vv_position_result *out);

/* Interpolated natural lunar apsis (apogee 1, perigee 0) at UT JD.
 * Shape-preserving cubic through nearby actual lunar distance extrema.
 * Geocentric ecliptic longitude/latitude (degrees) and distance (AU),
 * following vv_position's lunar frame. VV_NO_EVENT without bracketing
 * extrema or near the ephemeris boundary. */
VV_API int vv_interpolated_lunar_apsis(double jd, int apogee, double out[3]);

/* Next lunar occultation of a body (not the Moon) or a star that is visible
 * somewhere on Earth: out[0] the UT Julian day of geocentric closest
 * approach, out[1] that separation in degrees. */
VV_API int vv_next_occultation(int body, double start, double end, double out[2]);
VV_API int vv_next_star_occultation(double ra, double dec, double pm_ra, double pm_dec,
                             double start, double end, double out[2]);

/* Next occultation whose local maximum falls within [start, end] (UT
 * Julian days). Latitude and east longitude are degrees, height is metres.
 * Times out[0..4] are first contact, second contact, maximum, third contact,
 * last contact. Inner contacts are NaN for grazing events and point stars.
 * out[5] is the apparent centre separation at maximum (degrees). out[6..8]
 * are the target's geometric altitudes at first contact, maximum and last
 * contact (degrees). out[9] combines bits 1, 2 and 4 for those times above
 * the geometric horizon. Contacts use a spherical lunar limb. An event
 * can be returned even if it occurs entirely below the horizon. */
VV_API int vv_next_local_occultation(int body, double lat, double lon, double height,
                                     double start, double end, double out[10]);
VV_API int vv_next_local_star_occultation(double ra, double dec, double pm_ra, double pm_dec,
                                          double lat, double lon, double height,
                                          double start, double end, double out[10]);

/* Same local occultation geometry, with a geometric horizon in degrees
 * from the local horizontal for the three target-centre visibility bits. */
VV_API int vv_next_local_occultation_at_horizon(int body, double lat, double lon, double height,
                                              double horizon, double start, double end,
                                              double out[10]);
VV_API int vv_next_local_star_occultation_at_horizon(double ra, double dec, double pm_ra,
                                                   double pm_dec, double lat, double lon,
                                                   double height, double horizon,
                                                   double start, double end, double out[10]);


/* Heliacal rising (setting = 0: first morning the body is seen) or
 * heliacal setting (setting = 1: last evening it is seen) of Mercury to
 * Pluto, or of a star given by its J2000 position, proper motion (mas/yr)
 * and visual magnitude. Each morning (evening) is searched around sunrise
 * (sunset) with Schaefer's naked-eye visibility model (see
 * vv_limiting_magnitude) for an observer at height metres, temperature
 * °C and relative humidity %. Returns the first moment the body is seen
 * that morning (evening). Planets are searched from their conjunction with
 * the Sun (the inferior one for Mercury and Venus): the first morning seen
 * after it, the last evening seen before it. */
VV_API int vv_heliacal_event(int body, double lat, double lon, double height,
                             double temperature, double humidity, double start, double end,
                             int setting, double *event);
VV_API int vv_star_heliacal_event(double ra, double dec, double pm_ra, double pm_dec,
                                  double magnitude, double lat, double lon, double height,
                                  double temperature, double humidity, double start,
                                  double end, int setting, double *event);
/* The same at sea level, 15 °C and 40% humidity (Mercury to Saturn). */
VV_API int vv_next_heliacal(int body, double lat, double lon, double start, double end,
                     int setting, double *event);
VV_API int vv_next_star_heliacal(double ra, double dec, double pm_ra, double pm_dec,
                          double magnitude, double lat, double lon, double start,
                          double end, int setting, double *event);

/* Naked-eye limiting magnitude at a point of the sky (azimuth from north,
 * apparent altitude, degrees) for a 36-year-old observer with normal
 * sight: Schaefer's model of extinction, sky brightness (night sky,
 * twilight, daylight, moonlight) and the eye's threshold, calibrated to
 * Swiss Ephemeris (median 0.03 mag with the Sun 0-12° below the horizon). */
VV_API int vv_limiting_magnitude(double jd, double lat, double lon, double height,
                                 double temperature, double humidity, double azimuth,
                                 double altitude, double *magnitude);

/* First evening (morning = 0) or last morning (morning = 1) on which the
 * lunar crescent is seen, by Yallop's (1997) q at the best time (sunset +
 * 4/9 of the lag, or sunrise - 4/9 of it). A crescent counts when q
 * exceeds threshold: +0.216 easily visible, -0.014 visible in perfect
 * conditions, -0.160 may need optical aid, -0.232 needs optical aid.
 * out[0] is that best time, out[1] its q. */
VV_API int vv_next_moon_crescent(double lat, double lon, double start, double end, int morning,
                          double threshold, double out[2]);

/* --- Heliocentric, barycentric and orbital ---------------------------- */

/* Earth, for the heliocentric and orbital functions only. */
enum { VV_EARTH = 10 };

/* Heliocentric position of Mercury to Pluto or VV_EARTH, as seen from the
 * Sun (light time applied unless geometric is non-zero), in the mean
 * ecliptic of date. */
VV_API int vv_heliocentric_position(double jd, int body, int geometric, vv_position_result *out);

/* Geometric position relative to the solar system barycentre of the Sun,
 * Mercury to Pluto or VV_EARTH. */
VV_API int vv_barycentric_position(double jd, int body, vv_position_result *out);

/* Osculating heliocentric elements in the J2000 ecliptic and equinox
 * (as Swiss Ephemeris returns them): semi-major axis (AU), eccentricity, inclination, ascending node,
 * argument of perihelion, longitude of perihelion, mean anomaly, true
 * anomaly, eccentric anomaly, mean longitude (degrees), sidereal period
 * (years), mean daily motion (degrees), tropical period (years), synodic
 * period (days), UT Julian day of perihelion passage, perihelion and
 * aphelion distance (AU). Same order as Swiss Ephemeris. VV_EARTH gives
 * the Earth-Moon barycentre. */
VV_API int vv_orbital_elements(double jd, int body, double out[17]);

enum vv_elements_method { VV_MEAN_ELEMENTS, VV_OSCULATING_ELEMENTS };

/* Ascending node, descending node, perihelion and aphelion of Mercury to
 * Pluto: longitude, latitude and distance of each, geocentric (geometric)
 * or heliocentric when heliocentric is non-zero. Mean elements are those
 * of Simon et al. (1994) for Mercury to Neptune; Pluto always uses the
 * osculating orbit. */
VV_API int vv_planet_nodes_apsides(double jd, int body, int method, int heliocentric,
                            double out[12]);

/* Position (AU) and velocity (AU/day) of Lagrange point 1 to 5 relative
 * to the major body, mean ecliptic of date: major VV_SUN with minor
 * Mercury to Pluto or VV_EARTH (the Earth-Moon barycentre), or major
 * VV_EARTH with minor VV_MOON. */
VV_API int vv_lagrange_point(double jd, int major, int minor, int point, double out[6]);

/* --- Further sky quantities ------------------------------------------ */

/* Apparent geocentric right ascension and declination referred to the
 * J2000 mean equator (degrees), and distance in AU. */
VV_API int vv_equatorial_j2000(double jd, int body, double out[3]);

/* Galactic longitude and latitude (IAU) from J2000 right ascension and
 * declination, all in degrees. */
VV_API int vv_galactic(double ra, double dec, double out[2]);

/* IAU constellation (0 to 87, alphabetical by abbreviation) containing a
 * J2000 direction, by the 1875 boundaries; its abbreviation and name. */
VV_API int vv_constellation(double ra, double dec, int *index);
VV_API const char *vv_constellation_symbol(int index);
VV_API const char *vv_constellation_name(int index);

/* Lunar libration in latitude and longitude, the Moon's ecliptic latitude
 * and longitude (degrees), distance (km) and apparent diameter (degrees). */
VV_API int vv_libration(double jd, double out[6]);

/* North pole right ascension and declination (J2000, degrees) and prime
 * meridian angle W (degrees) of the Sun, Moon, planets or VV_EARTH
 * (IAU WGCCRE 2015). */
VV_API int vv_rotation_axis(double jd, int body, double out[3]);

/* US standard atmosphere: pressure (Pa), temperature (K) and density
 * relative to sea level, for -500 to 100000 m. */
VV_API int vv_atmosphere(double elevation, double out[3]);

/* Gravitational acceleration (m/s^2) at a latitude and height (m). */
VV_API int vv_observer_gravity(double lat, double height, double *g);

/* Searches from start to end (UT Julian days). out[0] is the event time;
 * out[1] the elongation (degrees), heliocentric distance (AU) or visual
 * magnitude there. */
VV_API int vv_next_max_elongation(int body, double start, double end, double out[2]);
VV_API int vv_next_planet_apsis(int body, int aphelion, double start, double end, double out[2]);
VV_API int vv_next_peak_magnitude(int body, double start, double end, double out[2]);
/* The Moon crossing the ecliptic: ascending is 1 for the ascending node. */
VV_API int vv_next_moon_node(double start, double end, double *event, int *ascending);
/* The body's local hour angle reaching the given value (0 to 24 hours)
 * within 1.2 days of start, geocentric apparent position. */
VV_API int vv_next_hour_angle(int body, double lat, double lon, double hours, double start,
                       double *event);
/* The body's topocentric geometric altitude crossing the given value,
 * rising (non-zero) or setting. */
VV_API int vv_next_altitude(int body, double lat, double lon, double altitude, int rising,
                     double start, double end, double *event);

/* Local sidereal time in hours, mean or apparent (with the equation of
 * the equinoxes). */
VV_API int vv_sidereal_time(double jd, double lon, int apparent, double *hours);

/* Equation of time in minutes: local apparent minus local mean time. */
VV_API int vv_equation_of_time(double jd, double *minutes);

/* --- Time scales and coordinate conversions ------------------------- */

/* TAI - UTC in seconds at a UTC Julian day (VV_NO_EVENT and 0 before 1972). */
VV_API int vv_leap_seconds(double jd_utc, int *tai_minus_utc);

/* A UTC civil date and time (second may be 60 in an inserted leap second)
 * to Julian days: out[0] TT, out[1] UT1 (from the Delta T model). Before
 * 1972 the time is taken as UT1. */
VV_API int vv_utc_to_jd(int year, int month, int day, int hour, int minute, double second,
                 int calendar, double out[2]);

/* A TT Julian day to a UTC civil date and time (UT1 before 1972). */
VV_API int vv_jd_to_utc(double jd_tt, int calendar, int *year, int *month, int *day, int *hour,
                 int *minute, double *second);

/* Time scales for vv_time_convert. UTC uses SOFA's convention: a day
 * holding a leap second has 86401 seconds in its Julian-day fraction. */
enum vv_time_scale { VV_SCALE_UTC, VV_SCALE_TAI, VV_SCALE_TT, VV_SCALE_TDB, VV_SCALE_UT1 };

/* Bits set in vv_time_convert's flags when a result rests on a model or
 * convention rather than a defined or observed relation:
 * VV_TIME_UT1_MODEL    UT1 from the Delta T model (no IERS table loaded
 *                      for the date, see vv_load_eop);
 * VV_TIME_UTC_AS_UT1   before 1960, where UTC did not exist, taken as UT1;
 * VV_TIME_LEAP_UNKNOWN after June 2027, beyond the last IERS Bulletin C,
 *                      TAI - UTC held at 37 s;
 * VV_TIME_POLE_MODEL   no IERS polar motion or celestial pole offsets for
 *                      the date: taken as zero. */
enum vv_time_flag { VV_TIME_UT1_MODEL = 1, VV_TIME_UTC_AS_UT1 = 2, VV_TIME_LEAP_UNKNOWN = 4,
                    VV_TIME_POLE_MODEL = 8 };

/* A two-part Julian day (jd1 + jd2; for full precision put the date in
 * one part and the time of day in the other) from one time scale to
 * another, as SOFA/ERFA do: UTC with leap seconds from 1972 and the drift
 * rates of 1960-1971, TT = TAI + 32.184 s, geocentric TDB from the full
 * Fairhead-Bretagnon series (ns), UT1 from IERS UT1 - UTC where loaded.
 * out receives the result in the same two-part split; flags (may be NULL)
 * the vv_time_flag bits. */
VV_API int vv_time_convert(double jd1, double jd2, int from_scale, int to_scale, double out[2],
                    int *flags);

/* TDB - TT in seconds at a two-part TT Julian day: the full Fairhead-
 * Bretagnon series with JPL masses, plus the observer terms (up to about
 * 2 microseconds) at a WGS84 latitude, east longitude (degrees) and
 * height (metres). A NaN latitude gives the geocentric value. */
VV_API int vv_tdb_minus_tt_at(double jd1, double jd2, double lat, double lon, double height,
                       double *seconds);

/* --- Earth orientation, IAU 2006/2000A (CIO based) -------------------
 * These follow SOFA/ERFA and stand apart from the IAU 2000B nutation and
 * equinox-based sidereal time used for charts, which they do not change.
 * Two-part Julian days throughout; angles in degrees unless stated. */

/* IAU 2000A nutation (1365 terms) with the IAU 2006 adjustments, in
 * longitude and obliquity (degrees), at a TT Julian day. */
VV_API int vv_nutation_iau2006a(double jd1, double jd2, double *dpsi, double *deps);

/* The CIP coordinates X and Y in the GCRS and the CIO locator s, all in
 * arcseconds, at a TT Julian day (IAU 2006/2000A, without observed
 * celestial pole offsets). */
VV_API int vv_cip(double jd1, double jd2, double out[3]);

/* Earth rotation angle (IAU 2000) at a UT1 Julian day. */
VV_API int vv_earth_rotation_angle(double ut1_1, double ut1_2, double *degrees);

/* Greenwich apparent sidereal time, IAU 2006/2000A (ERA minus the
 * equation of the origins), at UT1 and TT Julian days. */
VV_API int vv_gast_iau2006a(double ut1_1, double ut1_2, double tt1, double tt2, double *degrees);

/* GCRS to ITRS rotation matrix (row-major, out[9]) at TT and UT1 Julian
 * days, with polar motion xp, yp and celestial pole offsets dX, dY in
 * arcseconds (0 for none): IAU 2006/2000A, CIO based, with the TIO
 * locator s'. A GCRS vector v gives the ITRS vector out * v. */
VV_API int vv_celestial_to_terrestrial(double tt1, double tt2, double ut1_1, double ut1_2,
                                double xp, double yp, double dx, double dy, double out[9]);

/* The same at a UTC Julian day, taking TT, UT1 and the pole from
 * vv_time_convert and a loaded IERS table (vv_load_eop); flags as
 * vv_time_convert, with VV_TIME_POLE_MODEL when the table has no pole
 * for the date. */
VV_API int vv_celestial_to_terrestrial_utc(double utc1, double utc2, double out[9], int *flags);

/* --- Uncertainty ------------------------------------------------------
 * The error budget of the geocentric position of the Sun, Moon or Mercury
 * to Pluto at a UT Julian day. Each term is a measured maximum or a
 * published standard error, never an estimate made up here; a term that
 * has neither is NaN.
 * out[0] data pack against DE440 (arcsec, measured maximum)
 * out[1] apparent place against an independent reference (JPL Horizons
 *        with SOFA reductions; arcsec, measured maximum)
 * out[2] Delta T error (seconds): the IERS-published UT1 error or an upper
 *        bound from the absolute interpolation weights and row errors;
 *        otherwise the model's standard error (1 sigma). NaN when any
 *        contributing IERS error is absent or the caller fixed Delta T.
 * out[3] the body's motion over out[2] (arcsec): its position error for a
 *        UT moment
 * out[4] Earth's rotation over out[2] (arcsec): the error of houses, the
 *        ascendant and local sidereal time; rise and set times move by
 *        out[2] seconds
 * out[5] the larger of out[0] and out[1], plus out[3] (arcsec) */
enum vv_uncertainty_flag {
    VV_UNC_DELTA_T_OBSERVED = 1,   /* observed IERS or USNO data */
    VV_UNC_DELTA_T_FIXED = 2,      /* the caller fixed Delta T: its error unknown */
    VV_UNC_DELTA_T_PREDICTED = 4,  /* predicted IERS row or extrapolated Delta T */
    VV_UNC_NO_DATA = 8,            /* no data pack: fallback theories, not measured */
    VV_UNC_NOT_CHARACTERISED = 16  /* not the Sun, Moon or a planet */
};
VV_API int vv_uncertainty_ex(double jd, int body, double out[6], int *flags);

/* Local mean time and local apparent (sundial) time at a longitude
 * (degrees, east positive), both as Julian days in that local time. */
VV_API int vv_lmt_to_lat(double jd_lmt, double lon, double *jd_lat);
VV_API int vv_lat_to_lmt(double jd_lat, double lon, double *jd_lmt);

/* Atmospheric refraction: a true altitude to the apparent one, or back,
 * in degrees, for a pressure (hPa; 1013.25 standard, 0 for none) and
 * temperature (degrees C). */
enum vv_refraction_direction { VV_TRUE_TO_APPARENT, VV_APPARENT_TO_TRUE };
VV_API int vv_refraction(double altitude, double pressure_hpa, double temperature_c, int direction,
                  double *out);

/* Azimuth (from north through east) and true altitude to apparent right
 * ascension and declination of date at a UT Julian day, and back. Remove
 * refraction first with vv_refraction for an observed altitude. */
VV_API int vv_horizontal_to_equatorial(double jd, double lat, double lon, double azimuth,
                                double altitude, double out[2]);
VV_API int vv_equatorial_to_horizontal(double jd, double lat, double lon, double ra, double dec,
                                double out[2]);

/* Rotate spherical coordinates about the equinox by eps degrees: a
 * positive obliquity turns equatorial into ecliptic coordinates, a
 * negative one ecliptic into equatorial (as Swiss Ephemeris swe_cotrans). */
VV_API int vv_cotrans(double lon, double lat, double eps, double out[2]);

/* --- General calculation --------------------------------------------- */

/* Bodies for vv_calc beyond enum vv_body (and VV_EARTH): lunar points and
 * the hypothetical bodies: the Hamburg school's Uranian planets (Cupido to
 * Poseidon), Transpluto/Isis, Nibiru, Harrington, the Leverrier and Adams
 * Neptunes and the Lowell and Pickering Plutos. */
enum vv_calc_body {
    VV_MEAN_NODE = 11, VV_TRUE_NODE, VV_MEAN_APOGEE, VV_OSCU_APOGEE,
    VV_CUPIDO = 40, VV_HADES, VV_ZEUS, VV_KRONOS, VV_APOLLON, VV_ADMETOS,
    VV_VULKANUS, VV_POSEIDON, VV_ISIS, VV_NIBIRU, VV_HARRINGTON,
    VV_NEPTUNE_LEVERRIER, VV_NEPTUNE_ADAMS, VV_PLUTO_LOWELL, VV_PLUTO_PICKERING
};

enum vv_calc_flags {
    VV_FLG_HELIOCENTRIC = 1,     /* centre: the Sun */
    VV_FLG_BARYCENTRIC = 2,      /* centre: the solar system barycentre */
    VV_FLG_J2000 = 4,            /* J2000 frame instead of mean of date */
    VV_FLG_EQUATORIAL = 8,       /* right ascension and declination */
    VV_FLG_XYZ = 16,             /* x, y, z (AU) instead of angles */
    VV_FLG_TRUEPOS = 32,         /* geometric: no light time, no aberration */
    VV_FLG_NOABERR = 64,         /* light time but no aberration */
    VV_FLG_NUTATION = 128,       /* true equinox (and equator) of date */
    VV_FLG_SIDEREAL = 256,       /* subtract the ayanamsa */
    VV_FLG_SIDEREAL_ECL_T0 = 512,  /* sidereal on the ecliptic of t0 */
    VV_FLG_SIDEREAL_SSY = 1024,  /* sidereal on the invariable plane */
    VV_FLG_SPEED = 2048,        /* also daily motions */
    VV_FLG_ICRF = 4096,         /* equatorial ICRF axes, including frame bias */
    VV_FLG_IAU2000A = 8192,     /* with VV_FLG_NUTATION: IAU 2006/2000A
                                   (1365 terms) instead of 2000B (77) */
    VV_FLG_STRICT = 16384       /* never the fallback theories, even when
                                   vv_set_fallback(1): VV_INVALID instead */
};

/* Bits vv_calc_ex reports: what a result rests on besides the data pack.
 * VV_MODEL_DELTA_T          UT to TT from the Delta T model (no IERS table
 *                           for the date; see vv_load_eop);
 * VV_MODEL_DELTA_T_SET      UT to TT from a value the caller set;
 * VV_MODEL_NUTATION_2000B   true-of-date places with IAU 2000B (within
 *                           1 mas of 2000A near the present, 0.03" at
 *                           1550/2650; VV_FLG_IAU2000A for the full series);
 * VV_MODEL_FALLBACK         an approximate theory, not the data pack
 *                           (see vv_set_fallback for coverage);
 * VV_MODEL_LONG_TERM        precession from Vondrak et al. (2011), blended
 *                           in outside 1300-2700. */
enum vv_model_flag {
    VV_MODEL_DELTA_T = 1, VV_MODEL_DELTA_T_SET = 2, VV_MODEL_NUTATION_2000B = 4,
    VV_MODEL_FALLBACK = 8, VV_MODEL_LONG_TERM = 16
};

/* Position of any body: longitude, latitude (or right ascension,
 * declination, or x, y) and distance in AU, then their daily motions when
 * VV_FLG_SPEED is set. Default: apparent geocentric, mean ecliptic and
 * equinox of date, tropical. mode is the ayanamsa for the sidereal flags;
 * for VV_FLG_SIDEREAL_ECL_T0 and _SSY the built-in modes use t0 = J2000
 * and VV_USER_AYANAMSA its own t0. Sidereal output is ecliptic, of date.
 * VV_FLG_ICRF selects inertial equatorial coordinates and cannot be
 * combined with nutation or sidereal output. */
VV_API int vv_calc(double jd, int body, int flags, int mode, double out[6]);
/* vv_calc, also reporting in models (may be NULL) the vv_model_flag bits
 * for this result, so a model or fallback never enters silently. */
VV_API int vv_calc_ex(double jd, int body, int flags, int mode, double out[6], int *models);

/* The first moment in [start, end] (UT) at which a body's longitude reaches
 * a given value, as vv_calc gives it with the same body, flags and mode:
 * for example a sankranti (VV_SUN, VV_FLG_SIDEREAL, VV_LAHIRI), Saturn at
 * 15 degrees sidereal Aquarius, the Moon at a natal degree, or a
 * heliocentric crossing (VV_FLG_HELIOCENTRIC). Equatorial, XYZ and ICRF
 * output are refused. out: the UT moment and the body's daily motion in
 * longitude there (negative while retrograde), so a retrograde planet that
 * crosses a degree three times is found once per call; call again from
 * just after the moment to get the next. VV_NO_EVENT if none. */
VV_API int vv_next_crossing(int body, double longitude, int flags, int mode, double start,
                            double end, double out[2]);

/* --- Minor bodies ----------------------------------------------------- */

/* Asteroids and comets from element packs made by
 * tools/make_asteroid_pack.py from JPL's ELEMENTS.NUMBR (numbered
 * asteroids), ELEMENTS.UNNUM (unnumbered) and ELEMENTS.COMET (comets), in
 * any combination. Numbered asteroids are bodies VV_AST_OFFSET + number;
 * vv_find_minor gives the body id of any entry by name or designation
 * ("Halley" or "1P/Halley", "2014 MU69"). Positions are integrated from
 * the osculating elements under the Sun, planets, Pluto, the Moon, the
 * largest asteroids (when a loaded pack holds Ceres, Pallas, Vesta, Hygiea
 * and Interamnia) and the Sun's relativistic term, plus non-gravitational
 * forces where set (vv_set_nongrav). A first call far from the element epoch takes
 * longer; nearby times reuse the last state. The cache is per thread. */
enum vv_minor_bodies { VV_AST_OFFSET = 10000, VV_MINOR_OFFSET = 100000000 };
/* vv_load_asteroids replaces every loaded element pack; vv_add_asteroids
 * adds one (up to 8). */
VV_API int vv_load_asteroids(const char *path);
VV_API int vv_load_asteroids_memory(const void *data, size_t size);
VV_API int vv_add_asteroids(const char *path);
VV_API int vv_add_asteroids_memory(const void *data, size_t size);
VV_API void vv_unload_asteroids(void);
/* Entries in all loaded packs. */
VV_API int vv_asteroid_count(void);
/* Body id of a pack entry by name or designation (case-insensitive). */
VV_API int vv_find_minor(const char *name, int *body);
/* The entry's name, valid until the next call on the same thread. */
VV_API int vv_minor_name(int body, const char **name);
/* out: epoch (JD TT), perihelion distance q (AU), e, inclination, argument
 * of perihelion, node (degrees, J2000 ecliptic), time of perihelion (JD
 * TT), H (comets: total magnitude M1), G (comets: slope K1). */
VV_API int vv_minor_info(int body, double out[9]);
/* Numbered asteroids by number: out as Swiss/JPL list them: epoch, a, e,
 * inclination, argument of perihelion, node, mean anomaly at the epoch,
 * H, G. */
VV_API int vv_asteroid_info(int number, double out[9]);
VV_API int vv_asteroid_name(int number, const char **name);
/* Number of a numbered asteroid by name; VV_NO_EVENT if none. */
VV_API int vv_find_asteroid(const char *name, int *number);

/* User-defined orbits (like Swiss Ephemeris seorbel.txt): body
 * VV_USER_ORBIT + slot in vv_calc. vv_set_user_orbit takes an elliptic
 * orbit by semi-major axis and mean anomaly at the epoch; vv_set_user_comet
 * takes any conic (parabolic, hyperbolic too) by perihelion distance and
 * time of perihelion. Epochs are TT Julian days, distances AU, angles
 * degrees in the J2000 ecliptic. A non-zero perturbed integrates as for
 * asteroids; zero keeps a fixed Kepler orbit. */
enum vv_user_orbits { VV_USER_ORBIT = 60, VV_USER_ORBIT_COUNT = 16 };
enum vv_moon_bodies { VV_PLANET_MOON_BODY = 100 };
VV_API int vv_set_user_orbit(int slot, double epoch, double a, double e, double inclination,
                             double perihelion, double node, double mean_anomaly, int perturbed);
VV_API int vv_set_user_comet(int slot, double epoch, double q, double e, double inclination,
                             double perihelion, double node, double tp, int perturbed);
/* Seed the perturbed integrator with a geometric solar-system barycentric
 * ICRF position (AU) and velocity (AU/day), at the given TT Julian day.
 * Query VV_USER_ORBIT + slot with vv_calc. A loaded planetary ephemeris
 * must cover both the epoch and the calculation. Updates the same slot
 * as vv_set_user_orbit or vv_set_user_comet. */
VV_API int vv_set_user_barycentric_state(int slot, double epoch, double x, double y,
                                        double z, double vx, double vy, double vz);
VV_API int vv_clear_user_orbit(int slot);

/* Non-gravitational forces for a minor body or user orbit (body id as in
 * vv_calc): Marsden's A1, A2, A3 (AU/day^2, radial, transverse, normal, as
 * in JPL's small-body database) times g(r) = alpha (r/r0)^-m (1 +
 * (r/r0)^n)^-k. vv_set_nongrav uses the comets' water-ice law (0.1112620426,
 * 2.808 AU, 2.15, 5.093, 4.6142); vv_set_nongrav_law takes JPL's ALN, R0,
 * NM, NN, NK (an asteroid's Yarkovsky drift: 1, 1, 2, 5.093, 0). All A zero
 * removes them. Up to 16 bodies, process-wide. */
VV_API int vv_set_nongrav(int body, double a1, double a2, double a3);
/* Opt into the exterior Earth's J2 term for numerical minor-body orbits.
 * 0 (default) keeps the point-mass model, 1 enables oblateness about the
 * pole of date. Updates the process-wide model and invalidates cached
 * integrations. The exterior model ends at the Earth reference radius. */
VV_API int vv_set_earth_j2(int enabled);

VV_API int vv_set_nongrav_law(int body, double a1, double a2, double a3, double alpha, double r0,
                       double m, double n, double k);

/* Delay the activity law by DT days (negative values advance it), after
 * setting the body's nonzero Marsden acceleration. The heliocentric
 * distance at t-DT is evaluated on the instantaneous two-body conic. The
 * RTN frame and all gravitational forces are evaluated at t. Zero is the
 * default. Clearing the non-gravitational acceleration clears this lag. */
VV_API int vv_set_nongrav_lag(int body, double days);

/* Orbit uncertainty: the covariance of a body's cometary elements at
 * their epoch, set entry by entry (symmetric), in JPL small-body database
 * order and units: 0 e, 1 q (AU), 2 tp (TT Julian day), 3 node, 4 argument
 * of perihelion, 5 inclination (degrees, J2000 ecliptic), and where the
 * orbit solution estimates them 6 A1, 7 A2, 8 A3 (AU/day^2), 9 DT (days), so their
 * correlations with the elements count (Apophis: 17 km of 2029 distance
 * sigma without A2's, 1.1 km with). Up to 16 bodies, process-wide.
 * vv_orbit_covariance_at propagates it linearly (numerical Jacobian of the
 * integrated orbit) to a TT Julian day: out is the upper triangle, row by
 * row, of the 6x6 covariance of the heliocentric J2000 ecliptic state x, y,
 * z (AU), vx, vy, vz (AU/day). Not for orbits seeded with a state. */
VV_API int vv_set_orbit_covariance(int body, int row, int column, double value);
VV_API int vv_clear_orbit_covariance(int body);
VV_API int vv_orbit_covariance_at(int body, double tt, double out[21]);

/* Propagate 2–4096 Gaussian clones using the same element covariance and
 * orbital force model. The fixed seed makes the sample repeatable. out[0..5]
 * is the sample mean state and out[6..26] the unbiased 6x6 covariance in
 * the same upper triangle order and units as vv_orbit_covariance_at.
 * An invalid covariance, unphysical clone or failed propagation fails
 * the calculation rather than discarding draws and biasing the sample. */
VV_API int vv_orbit_covariance_monte_carlo(int body, double tt, int samples, int seed,
                                           double out[27]);

/* The first closest approach of a minor body or user orbit to the Sun, the
 * Moon, Mercury to Pluto or VV_EARTH between two TT Julian days (geometric,
 * centre to centre): out[0] its TT Julian day, out[1] the distance (AU),
 * out[2] the relative speed (km/s). VV_NO_EVENT if the distance only
 * shrinks or grows over the interval. */
VV_API int vv_next_close_approach(int body, int target, double start, double end, double out[3]);

/* Search each Gaussian clone separately for the first approach. out[0]
 * is the number of clones with an encounter in the window, out[1] is the
 * sample count. The remaining slots are p05, median, p95 for encounter TT
 * Julian day, distance (AU) and speed (km/s), in that order. Quantiles are
 * conditional on an encounter and are NaN when no clone encounters.
 * A failed propagation or invalid clone returns VV_INVALID. */
VV_API int vv_close_approach_monte_carlo(int body, int target, double start, double end,
                                         int samples, int seed, double out[11]);

/* The same approach with the body's orbit uncertainty (set with
 * vv_set_orbit_covariance) mapped linearly to the time of closest
 * approach and onto the modified target plane, the plane through the
 * target's centre perpendicular to the relative velocity at closest
 * approach (as JPL's close-approach data; the target's own uncertainty and
 * gravitational focusing are not included). Axes after Valsecchi et al.
 * (2003): eta along the relative velocity, zeta opposite to the target's
 * heliocentric velocity projected on the plane, xi = eta x zeta. out[0..2]
 * as vv_next_close_approach; out[3] the time's standard deviation
 * (seconds); out[4] the distance's (AU); out[5], out[6] xi and zeta of the
 * nominal approach (AU); out[7], out[8] their standard deviations (AU) and
 * out[9] their correlation; out[10], out[11] the least and greatest
 * distance from the target's centre to the 3-sigma ellipse in the plane
 * (AU; the least is zero when the ellipse covers the centre). */
VV_API int vv_close_approach_uncertainty(int body, int target, double start, double end,
                                         double out[12]);

/* Minimum orbit intersection distance (MOID) between two heliocentric
 * conics, each given as perihelion distance q (AU), eccentricity e and
 * inclination i, node and argument of perihelion (degrees, in one frame):
 * out[0] the MOID (AU), out[1] and out[2] the true anomalies (degrees;
 * signed for hyperbolas) of the closest points on the first and second
 * orbit, out[3] how many distinct local minima the distance has (one to
 * four for two ellipses), out[4] the second least of them (AU; NaN when
 * there is one). Every local minimum of a 0.5 degree grid is polished by
 * Newton's method to machine precision. Hyperbolic and parabolic orbits
 * are searched to 1000 times their perihelion distance. */
VV_API int vv_moid_elements(double q1, double e1, double i1, double node1, double peri1,
                            double q2, double e2, double i2, double node2, double peri2,
                            double out[5]);

/* The MOID of a minor body or user orbit with Mercury to Pluto or
 * VV_EARTH at TT jd: both osculating heliocentric conics in the J2000
 * ecliptic with the Sun's GM alone, and the Earth itself rather than the
 * Earth-Moon barycentre, as JPL's small-body database computes its MOIDs.
 * out as vv_moid_elements, the first orbit being the minor body's. */
VV_API int vv_moid(int body, int target, double tt, double out[5]);

/* --- Data ------------------------------------------------------------- */

/* The coefficient data pack (vishwamitra-vedh-de440.vvd). Load from a file
 * (memory-mapped where the platform allows) or a buffer. Do not modify or
 * truncate a mapped file. Keep caller buffers alive and immutable until
 * the load that replaces them or vv_unload_data returns. Without an
 * explicit load the library uses a pack compiled in with VV_EMBED_DATA, or
 * else the file named by the VISHWAMITRA_VEDH_DATA environment variable.
 * Functions that need missing data return VV_INVALID. */
/* Library version, "MAJOR.MINOR.PATCH". */
#define VV_VERSION_STRING "1.2.0"
VV_API const char *vv_version(void);

/* Geometric target minus center from a single NAIF DAF/SPK (.bsp) kernel.
 * Target and center are signed NAIF IDs. et is TDB seconds past J2000.
 * Output is J2000-frame X, Y, Z (km) and VX, VY, VZ (km/s). Supports
 * IEEE segments of types 2, 3 and 21 in frame 1, with later covering
 * segments taking priority. VV_NO_EVENT when no common center can be
 * reached at et. Malformed or unsupported data returns VV_INVALID.
 * Output is written on success. The memory API borrows data only during
 * the call. Native file queries read directly from disk. */
VV_API int vv_spk_state(const char *path, int target, int center, double et, double out[6]);
VV_API int vv_spk_state_memory(const void *data, size_t size, int target, int center,
                              double et, double out[6]);

/* Combine states from count kernels using the same units as vv_spk_state.
 * Each later kernel overrides earlier covering segments for the same
 * target. Both target and center chains may cross kernel boundaries.
 * The buffers and sizes arrays are parallel and borrowed for one call.
 * A missing or malformed kernel fails the query without changing out. */
VV_API int vv_spk_state_files(const char *const *paths, size_t count, int target,
                             int center, double et, double out[6]);
VV_API int vv_spk_state_buffers(const void *const *buffers, const size_t *sizes,
                               size_t count, int target, int center, double et,
                               double out[6]);

/* vv_load_data and vv_load_data_memory replace every loaded pack. */
VV_API int vv_load_data(const char *path);
VV_API int vv_load_data_memory(const void *data, size_t size);
/* Add a further pack, such as a DE441 extension for dates outside
 * 1550-2650 (tools/make_extended_pack.py); each date uses the pack that
 * covers it. Up to 64 packs. */
VV_API int vv_add_data(const char *path);
VV_API int vv_add_data_memory(const void *data, size_t size);
VV_API void vv_unload_data(void);
VV_API int vv_data_loaded(void);
/* The TT Julian days covered without a gap by the loaded Moon data. */
VV_API int vv_data_range(double *first, double *last);

/* Integrity. Packs from tools/make_data_pack.py and make_extended_pack.py
 * end with the SHA-256 of their contents; a truncated one is always
 * rejected. vv_set_data_check sets what later loads require:
 * VV_DATA_CHECK_NONE (default: structure only, the pages stay unread until
 * used), VV_DATA_CHECK_PRESENT (verify the digest when the pack has one,
 * reading the whole pack, about 0.1 s for the full DE440 pack) or
 * VV_DATA_CHECK_REQUIRED (also refuse packs without one). */
enum {
    VV_DATA_CHECK_NONE = 0,
    VV_DATA_CHECK_PRESENT = 1,
    VV_DATA_CHECK_REQUIRED = 2
};
VV_API int vv_set_data_check(int mode);
/* Loaded packs, in load order (the first loaded that covers a date is
 * used). Loads the default pack first if none is loaded. */
VV_API int vv_data_pack_count(void);
/* out[0] bytes, out[1] channels, out[2] first and out[3] last TT Julian day
 * held by any channel (end exclusive), out[4] 1 with an integrity
 * trailer, out[5] storage: 0 caller's memory, 1 copied, 2 memory-mapped. */
VV_API int vv_data_pack_info(int index, double out[6]);
/* Recompute a loaded pack's SHA-256: VV_OK when it matches, VV_NO_EVENT
 * for a pack without a trailer, VV_INVALID when it differs (the pack was
 * corrupted or changed on disk while mapped) or for a bad index. */
VV_API int vv_data_verify(int index);
/* Opt-in fallback when a data pack is unavailable (off by default).
 * VSOP87E, the Moshier lunar series and compact DE440 corrections cover
 * 1550–2649 for geocentric apparent positions. Unadjusted lunar and
 * Schlyter theories serve other dates. Charts, panchang and related
 * functions use the configured fallback. Requests for heliocentric and
 * barycentric vectors and strict calls still require ephemeris data. */
VV_API int vv_set_fallback(int on);
/* 1 when any call on this thread used the fallback theories since the
 * last call of this function (which clears it), else 0: lets callers of
 * the chart, panchang and position APIs see when the fallback served them.
 * vv_calc_ex reports it per call (VV_MODEL_FALLBACK); VV_FLG_STRICT
 * refuses it per call. */
VV_API int vv_fallback_used(void);

/* --- Calendar ---------------------------------------------------------- */

enum vv_calendar {
    VV_JULIAN_CALENDAR, VV_GREGORIAN_CALENDAR,
    /* Julian up to 4 October 1582, Gregorian from 15 October 1582. */
    VV_HISTORICAL_CALENDAR
};

/* Julian day of a calendar date and UT hour (0 <= hour < 24), and back.
 * Years are astronomical: 0 is 1 BC. Day of week: 0 Monday ... 6 Sunday. */
VV_API int vv_julday(int year, int month, int day, double hour, int calendar, double *jd);
VV_API int vv_revjul(double jd, int calendar, int *year, int *month, int *day, double *hour);
VV_API int vv_day_of_week(double jd, int *weekday);

/* Other civil calendars, date for date (out: year, month, day):
 * Indian national calendar (Saka era; Calendar Reform Committee 1957):
 * Chaitra 1 is 22 March (21 March in Gregorian leap years), Saka year =
 * Gregorian year - 78; months Chaitra 30 days (31 in leap years), Vaisakha
 * to Bhadra 31, Asvina to Phalguna 30.
 * Tabular Islamic (Hijri): 30-year cycle with leap years 2, 5, 7, 10, 13,
 * 16, 18, 21, 24, 26, 29; 1 Muharram 1 AH = 16 July 622 Julian (civil
 * epoch). Observance by moon sighting can differ by a day or two.
 * Nanakshahi (2003): Chet 1 = 14 March, year = Gregorian year - 1468;
 * Chet to Sawan 31 days, Bhadon to Phagun 30 (Phagun 31 when the year
 * holds 29 February). */
VV_API int vv_national_from_gregorian(int year, int month, int day, double out[3]);
VV_API int vv_national_to_gregorian(int year, int month, int day, double out[3]);
VV_API int vv_hijri_from_gregorian(int year, int month, int day, double out[3]);
VV_API int vv_hijri_to_gregorian(int year, int month, int day, double out[3]);
VV_API int vv_nanakshahi_from_gregorian(int year, int month, int day, double out[3]);
VV_API int vv_nanakshahi_to_gregorian(int year, int month, int day, double out[3]);

/* Historical switch from the Julian to the Gregorian calendar, which came
 * at different dates in different places (VV_HISTORICAL_CALENDAR is Rome's
 * of 1582): vv_gregorian_switch gives the Julian day (0h) of a region's
 * first Gregorian day: Rome (Italy, Spain, Portugal, Poland) 15 October
 * 1582, France 20 December 1582, Britain and its colonies (British India
 * included) 14 September 1752, Sweden 1 March 1753, Japan 1 January 1873,
 * China 1 January 1912, Russia 14 February 1918, Greece 1 March 1923,
 * Turkey 1 January 1926. vv_julday_switch and vv_revjul_switch convert a
 * date with the switch at any Julian day (dates the switch skipped are
 * VV_INVALID). */
enum vv_calendar_region {
    VV_SWITCH_ROME, VV_SWITCH_FRANCE, VV_SWITCH_BRITAIN, VV_SWITCH_SWEDEN, VV_SWITCH_JAPAN,
    VV_SWITCH_CHINA, VV_SWITCH_RUSSIA, VV_SWITCH_GREECE, VV_SWITCH_TURKEY
};
VV_API int vv_gregorian_switch(int region, double *jd);
VV_API int vv_julday_switch(int year, int month, int day, double hour, double first_gregorian,
                            double *jd);
VV_API int vv_revjul_switch(double jd, double first_gregorian, int *year, int *month, int *day,
                            double *hour);

/* --- Panchang ---------------------------------------------------------- */

/* The limbs of the panchang, each a fixed division of one angle:
 * tithi (Moon - Sun elongation / 12°, 1-30: 1-15 Shukla Pratipada to
 * Purnima, 16-30 Krishna Pratipada to Amavasya), nakshatra (Moon / 13°20′,
 * 1 Ashwini to 27 Revati), pada (Moon / 3°20′, numbered 1-108 for a span),
 * yoga ((Sun + Moon) / 13°20′, 1 Vishkambha to 27 Vaidhriti), karana
 * (half-tithi, named 1-11 as in enum vv_karana), Moon rashi and Sun rashi
 * (1 Mesha to 12 Meena; the Sun rashi spans start at the sankrantis). */
enum vv_panchang_limb {
    VV_LIMB_TITHI, VV_LIMB_NAKSHATRA, VV_LIMB_PADA, VV_LIMB_YOGA, VV_LIMB_KARANA,
    VV_LIMB_MOON_RASHI, VV_LIMB_SUN_RASHI, VV_LIMB_COUNT
};
enum vv_karana {
    VV_BAVA = 1, VV_BALAVA, VV_KAULAVA, VV_TAITILA, VV_GARA, VV_VANIJA, VV_VISHTI,
    VV_SHAKUNI, VV_CHATUSHPADA, VV_NAGA, VV_KIMSTUGHNA
};

/* Panchang at a UT moment with an ayanamsa (vv_get_ayanamsa modes):
 * tithi (1-30), fraction of it elapsed, nakshatra (1-27), fraction elapsed,
 * pada (1-4), yoga (1-27), fraction elapsed, karana (enum vv_karana),
 * half-tithi number (1-60), sidereal Sun, sidereal Moon, Moon - Sun
 * elongation (degrees). Tithi, karana and elongation do not depend on the
 * ayanamsa. */
VV_API int vv_panchang(double jd, int mode, double out[12]);

/* The span of a limb that contains jd: its number (as in vv_panchang, pada
 * 1-108 counted from 0° Ashwini), and the UT start and end.
 * A span includes its start and excludes its end. */
VV_API int vv_panchang_span(double jd, int limb, int mode, double out[3]);

/* The first span of a limb with the given number that starts within
 * [start, end] UT: out is its start and end. For example the next
 * Ekadashi tithi (11 or 26), Pushya nakshatra (8) or Makara sankranti
 * (VV_LIMB_SUN_RASHI, 10). VV_NO_EVENT when none starts in the interval. */
VV_API int vv_next_panchang(int limb, int value, int mode, double start, double end,
                            double out[2]);

/* The Hindu day (sunrise to sunrise) containing a UT moment, at a site:
 * sunrise, sunset (NaN if none before the next sunrise), next sunrise
 * (UT, upper limb with standard refraction, as vv_rise_transit), vara
 * (enum vv_vara, the weekday of the local date at sunrise), tithi at
 * sunrise (udaya tithi), a kshaya tithi that begins and ends within the
 * day (0 if none), 1 when the sunrise tithi is still current at the next
 * sunrise (vriddhi), nakshatra, yoga and karana at sunrise, dinamana and
 * ratrimana (hours). VV_NO_EVENT where the Sun does not rise. */
enum vv_vara {
    VV_RAVIVARA = 1, VV_SOMAVARA, VV_MANGALAVARA, VV_BUDHAVARA, VV_GURUVARA,
    VV_SHUKRAVARA, VV_SHANIVARA
};
VV_API int vv_hindu_day(double jd, double lat, double lon, int mode, double out[12]);

/* The lunar month containing a UT moment. Months are amanta (new moon to
 * new moon) and named, 1 Chaitra to 12 Phalguna, after the rashi the Sun
 * enters during them (Mesha sankranti falls in Chaitra), using the
 * sidereal Sun of the ayanamsa. A month without a sankranti is adhik and
 * takes the next month's name; a month with two is kshaya and the second
 * name is dropped.
 * out: amanta month, 1 if adhik, start and end (new moons, UT), the month
 * dropped by a kshaya month (0 if none), purnimanta month (full moon to
 * full moon: the Krishna paksha belongs to the next month; an adhik month
 * stays whole), 1 if that is adhik, Vikram samvat, Shaka samvat (both from
 * Chaitra Shukla Pratipada), samvatsara of the 60-year cycle (1 Prabhava to
 * 60 Akshaya, southern reckoning from the Shaka year), ritu (1 Vasanta to
 * 6 Shishira, two months each from Chaitra) and Kali yuga year. */
VV_API int vv_lunar_month(double jd, int mode, double out[12]);

/* --- Festivals --------------------------------------------------------- */

/* The civil day on which a tithi of an amanta lunar month (1 Chaitra ...
 * 12 Phalguna, as vv_lunar_month names them; tithi 1-15 Shukla, 16-30
 * Krishna, so a Krishna paksha festival of purnimanta month m is amanta
 * m - 1) is observed in a Gregorian year, by the karmakala, the part of
 * the day its rite belongs to (Nirnaya Sindhu, Dharma Sindhu): the day
 * whose karmakala the tithi covers; when it covers two days' karmakalas,
 * the first, the second or the one it covers more of (rule); when it
 * covers none, the day it begins. Days run sunrise to sunrise at the site
 * (latitude, east longitude); tz is the site's time zone (hours east of
 * UT) for the civil date. A nija month is used, not its adhik namesake,
 * unless flags holds VV_OBSERVE_ADHIK. For ordinary observances a
 * two-ingress lunation matches both names (vv_lunar_month slots 0 and 4).
 * An adhik request matches only a genuine intercalary month. The first
 * match in the civil year is returned. VV_OBSERVE_KSHAYA requests only
 * the dropped name, even if a regular match occurred earlier that year.
 * The two selectors are mutually exclusive.
 * Karmakalas: sunrise; purvahna (sunrise to midday); madhyahna and
 * aparahna (the third and fourth fifths of the day); pradosha (sunset and
 * the first fifth of the night); nishita (the eighth of the night's
 * fifteen muhurtas); arunodaya (four ghatikas before sunrise, scaled to
 * the night); moonrise.
 * out: civil year, month and day, that day's sunrise (UT), the tithi's
 * start and end (UT) and the karmakala's start and end (UT).
 * VV_NO_EVENT when the tithi has no observance in that year. */
enum vv_karmakala {
    VV_KALA_SUNRISE, VV_KALA_PURVAHNA, VV_KALA_MADHYAHNA, VV_KALA_APARAHNA, VV_KALA_PRADOSHA,
    VV_KALA_NISHITA, VV_KALA_ARUNODAYA, VV_KALA_MOONRISE
};
enum vv_observe_rule { VV_OBSERVE_FIRST, VV_OBSERVE_SECOND, VV_OBSERVE_GREATER };
enum { VV_OBSERVE_ADHIK = 1, VV_OBSERVE_KSHAYA = 4 };
VV_API int vv_tithi_observance(int year, int month, int tithi, int kala, int rule, int flags,
                               double lat, double lon, double tz, int mode, double out[8]);

/* Preset festivals, Smarta and North Indian by default; out as
 * vv_tithi_observance. Each preset's month, tithi, karmakala and rule are
 * listed in docs/FESTIVALS.md. For Onam and Thaipusam, the span is the
 * nakshatra; for Pongal it is the Sun’s sidereal Makara span. */
enum vv_festival {
    VV_FEST_VASANT_PANCHAMI = 1, VV_FEST_MAHA_SHIVARATRI, VV_FEST_HOLIKA_DAHAN, VV_FEST_HOLI,
    VV_FEST_CHAITRA_NAVRATRI, VV_FEST_RAMA_NAVAMI, VV_FEST_HANUMAN_JAYANTI,
    VV_FEST_AKSHAYA_TRITIYA, VV_FEST_BUDDHA_PURNIMA, VV_FEST_GURU_PURNIMA,
    VV_FEST_NAG_PANCHAMI, VV_FEST_RAKSHA_BANDHAN, VV_FEST_JANMASHTAMI,
    VV_FEST_GANESH_CHATURTHI, VV_FEST_ANANT_CHATURDASHI, VV_FEST_SHARAD_NAVRATRI,
    VV_FEST_DURGA_ASHTAMI, VV_FEST_DUSSEHRA, VV_FEST_SHARAD_PURNIMA, VV_FEST_KARWA_CHAUTH,
    VV_FEST_DHANTERAS, VV_FEST_DIWALI, VV_FEST_GOVARDHAN_PUJA, VV_FEST_BHAI_DOOJ,
    VV_FEST_CHHATH, VV_FEST_KARTIKA_PURNIMA,
    VV_FEST_ONAM, VV_FEST_PONGAL, VV_FEST_THAIPUSAM, VV_FEST_DURGA_SHASHTHI,
    VV_FEST_DURGA_SAPTAMI, VV_FEST_BENGAL_MAHA_NAVAMI,
    VV_FEST_JANMASHTAMI_VAISHNAVA, VV_FEST_JANMASHTAMI_ISKCON, VV_FEST_COUNT
};
VV_API int vv_festival(int festival, int year, double lat, double lon, double tz, int mode,
                       double out[8]);

/* The next Ekadashi after a UT moment: the Smarta day is the first whose
 * sunrise falls in Ekadashi (the day it begins when it holds no sunrise),
 * or the second when Ekadashi holds two sunrises and Dashami still runs at
 * the first one's arunodaya; VV_EKADASHI_VAISHNAVA takes the second when
 * Ekadashi holds two sunrises and always passes over a day whose
 * arunodaya still has Dashami. out as
 * vv_tithi_observance (the karmakala is the sunrise). */
enum { VV_EKADASHI_VAISHNAVA = 1 };
VV_API int vv_next_ekadashi(double start, double lat, double lon, double tz, int mode, int flags,
                            double out[8]);

/* Regional solar (saura) calendars: the date of the Hindu day holding a
 * UT moment, at a site (latitude, east longitude, time zone in hours east
 * of UT), months beginning with the sidereal sankrantis of the ayanamsa
 * by the regional rule for the hour of the sankranti (Sewell and Dikshit,
 * The Indian Calendar, art. 28): VV_SOLAR_TAMIL the same day if before
 * sunset, else the next; VV_SOLAR_MALAYALAM the same day if in the first
 * three fifths of the daytime, else the next; VV_SOLAR_ODIA the same day if
 * before midnight (the middle of the night), else the next;
 * VV_SOLAR_BENGALI the next day if before midnight, else the day after.
 * out: year (Shaka year from Mesha for Tamil and Odia, Bangabda from
 * Boishakh for Bengali, Kollam era from Chingam for Malayalam), month as
 * the rashi of the Sun (1 Mesha: Chithirai, Medam, Baisakha, Boishakh ...
 * 12 Meena), day of the month (1-32), the Gregorian date of the month's
 * first day (year, month, day) and the month's length in days. */
enum vv_solar_scheme { VV_SOLAR_TAMIL, VV_SOLAR_MALAYALAM, VV_SOLAR_ODIA, VV_SOLAR_BENGALI };
VV_API int vv_solar_date(double jd, double lat, double lon, double tz, int mode, int scheme,
                         double out[7]);

/* --- Muhurta ---------------------------------------------------------- */

/* Periods of the Hindu day (vv_hindu_day) containing a UT moment at a
 * site, each as UT start and end: Rahu kaal, Yamaganda and Gulika kaal
 * (the parts of the day, sunrise to sunset in eight, ruled by each for the
 * vara), Abhijit (8th of the day's 15 muhurtas; traditionally avoided on
 * Budhavara), Brahma muhurta (14th of the night's 15, before the next
 * sunrise), Vijaya (11th of the day) and Nishita (8th of the night).
 * VV_NO_EVENT where the Sun does not rise and set. */
VV_API int vv_muhurta(double jd, double lat, double lon, double out[14]);

/* Additional windows of the Hindu day, sunrise to next sunrise. */
enum vv_panchang_period_kind {
    VV_PERIOD_DURMUHURTA = 1, VV_PERIOD_VARJYAM, VV_PERIOD_AMRIT_KAAL,
    VV_PERIOD_SARVARTHA_SIDDHI, VV_PERIOD_AMRIT_SIDDHI, VV_PERIOD_RAVI_YOGA,
    VV_PERIOD_DWIPUSHKAR, VV_PERIOD_TRIPUSHKAR
};

/* Windows (UT start/end pairs), clipped to the Hindu day containing jd.
 * Unused pairs are NaN; VV_NO_EVENT where there is no daily solar frame.
 * Kind selects a rule from enum vv_panchang_period_kind. */
VV_API int vv_panchang_periods(double jd, double lat, double lon, int mode, int kind, double out[16]);

/* All inputs are one-based: nakshatras 1–27 and rashis 1–12. Output:
 * tara 1–9, favourable tara flag, inclusive Moon-sign count 1–12,
 * favourable Moon-sign flag. Janma tara is treated as mixed. */
VV_API int vv_panchang_bala(int birth_nak, int transit_nak, int birth_rashi, int transit_rashi,
                            double out[4]);

/* The 16 choghadiyas of the Hindu day containing a UT moment, eight from
 * sunrise to sunset and eight to the next sunrise: for each, its kind
 * (enum vv_choghadiya_kind) and UT start and end. */
enum vv_choghadiya_kind {
    VV_UDVEG = 1, VV_CHAR, VV_LABH, VV_AMRIT, VV_KAAL, VV_SHUBH, VV_ROG
};
VV_API int vv_choghadiya(double jd, double lat, double lon, double out[48]);

enum vv_gowri_kind {
    VV_GOWRI_UTHI = 1, VV_GOWRI_AMIRDHA, VV_GOWRI_LAABAM, VV_GOWRI_DHANAM,
    VV_GOWRI_SUGAM, VV_GOWRI_ROGAM, VV_GOWRI_SORAM, VV_GOWRI_VISHAM
};

/* Tamil Gowri Panchangam of the Hindu day containing the UT moment,
 * eight intervals from sunrise to sunset and eight to next sunrise.
 * Each row gives enum vv_gowri_kind and UT start and end. Kinds 1–5
 * are the favourable Gowri periods (Nalla Neram). Uses the Pambu
 * Panchangam table, including Soram in the last slot of Saturday
 * night. VV_NO_EVENT where the Sun does not rise and set. */
VV_API int vv_gowri_panchangam(double jd, double lat, double lon, double out[48]);

/* The 24 horas of the Hindu day containing a UT moment, twelve from
 * sunrise to sunset and twelve to the next sunrise, the first ruled by
 * the lord of the vara and the rest in Chaldean order: for each, its lord
 * (enum vv_body, Sun to Saturn) and UT start and end. */
VV_API int vv_hora(double jd, double lat, double lon, double out[72]);

/* --- Vargas and upagrahas ----------------------------------------------- */

/* The varga (divisional chart) sign of a sidereal longitude, by the rules
 * of Brihat Parashara Hora Shastra: division 1 (rashi), 2 (hora), 3
 * (drekkana), 4 (chaturthamsha), 7 (saptamsha), 9 (navamsha), 10
 * (dashamsha), 12 (dvadashamsha), 16 (shodashamsha), 20 (vimshamsha), 24
 * (chaturvimshamsha), 27 (bhamsha), 30 (trimshamsha), 40 (khavedamsha), 45
 * (akshavedamsha), 60 (shashtyamsha) and 81 (navanavamsha); and outside
 * BPHS's sixteen, after P. V. R. Narasimha Rao (Vedic Astrology: An
 * Integrated Approach, 6.2), 5 (panchamsha: Ar Aq Sg Ge Li in odd signs, Ta
 * Vi Pi Cp Sc in even), 6 (shashthamsha: from Ar or Li), 8 (ashtamsha: from
 * Ar, Sg or Le in movable, fixed or dual signs) and 11 (rudramsha: from the
 * sign as far back from Aries as the sign is ahead of it). out: sign 1-12
 * and the longitude in the varga (sign plus the part's fraction spread
 * over 30°). VV_INVALID for other divisions. */
VV_API int vv_varga(double longitude, int division, double out[2]);

/* Schemes for vv_varga_ex, as Jagannatha Hora names them:
 * VV_VARGA_PARASHARA          vv_varga (the default);
 * VV_VARGA_PARIVRITTI         the N parts of every sign run on through the
 *                             zodiac from Aries (part p of sign s in sign
 *                             N s + p, mod 12): parivritti dwaya hora for D2,
 *                             parivritti traya drekkana for D3, BPHS's own
 *                             D9, D27 and D81; any division 1-300 (D108, D144
 *                             and the rest; for the Chandra Kala Nadi count
 *                             of D150 use vv_nadi_amsha);
 * VV_VARGA_PARIVRITTI_EVEN_REVERSED the same with the parts of even signs in
 *                             reverse order and the degree counted back: the
 *                             Uma-Shambhu hora (D2), Uniform Krishna Mishra
 *                             navamsha (D9); any division;
 * VV_VARGA_SOMANATHA          odd signs on from Aries, even signs back from
 *                             Pisces, each pair taking the next N parts
 *                             (Somanatha's alternate parivritti); any division;
 * VV_VARGA_JAGANNATHA         D3 only: from the movable sign of the sign's
 *                             element, then its 5th and 9th;
 * VV_VARGA_KASHINATHA         D2 only: the two signs of the sign's lord (Mars
 *                             for Scorpio, Saturn for Aquarius) in Kashinatha's
 *                             order (Mercury Virgo then Gemini, Venus Libra
 *                             then Taurus, Mars Scorpio then Aries, Jupiter
 *                             Pisces then Sagittarius, Saturn Aquarius then
 *                             Capricorn; Sun Leo, Moon Cancer for both
 *                             halves), reversed in even signs;
 * VV_VARGA_NADI               D9 only: fire from Aries and air from Libra
 *                             forward, earth from Capricorn and water from
 *                             Cancer backward (Rangacharya's Krishna Mishra or
 *                             Sanjay Rath's nadi navamsha).
 * VV_VARGA_RAMAN_HORA         D2 only: natal sign lord then eleventh sign
 *                             lord. Use day then night domiciles in odd
 *                             signs, night then day in even signs.
 * VV_VARGA_KALACHAKRA        D9: in apasavya use the other domicile of
 *                             the ordinary navamsha lord. Keep Cancer and Leo.
 * VV_VARGA_D10_FORWARD_REVERSE D10: even signs start nine signs forward
 *                             (inclusive) and proceed backward.
 * VV_VARGA_D10_REVERSE_REVERSE D10: even signs start nine signs backward
 *                             (inclusive) and proceed backward.
 * Both D10 options keep odd signs and degrees within parts forward.
 * Divisions a scheme does not cover give VV_INVALID. */
enum vv_varga_scheme { VV_VARGA_PARASHARA, VV_VARGA_PARIVRITTI, VV_VARGA_PARIVRITTI_EVEN_REVERSED,
                       VV_VARGA_SOMANATHA, VV_VARGA_JAGANNATHA, VV_VARGA_KASHINATHA,
                       VV_VARGA_NADI, VV_VARGA_RAMAN_HORA, VV_VARGA_KALACHAKRA,
                       VV_VARGA_D10_FORWARD_REVERSE, VV_VARGA_D10_REVERSE_REVERSE };
VV_API int vv_varga_ex(double longitude, int division, int scheme, double out[2]);

enum vv_pushkara_scheme { VV_PUSHKARA_PARIJATA = 0, VV_PUSHKARA_ELEMENTAL };
/* Sidereal longitude, Pushkara Bhaga scheme and tolerance (0 to 1 degree).
 * Returns Rashi, Navamsa sign, Vargottama flag, Pushkara Navamsa flag,
 * Bhaga degree in the sign, and within-tolerance flag. Signs are 1–12. */
VV_API int vv_navamsa_flags(double longitude, int scheme, double tolerance, double out[6]);

/* Moon's Gandanta and Ganda Moola at a UT moment. A zero orb uses the
 * BPHS interval of 48 minutes either side of the water–fire crossing.
 * A positive orb (at most 3 1/3 degrees) selects an angular convention.
 * Returns nakshatra (1–27), Ganda Moola flag, Gandanta flag, nearby
 * junction longitude, and its UT Julian day. The last two are NaN
 * outside the six Ganda Moola nakshatras. */
VV_API int vv_gandanta(double jd, int mode, double orb, double out[5]);

/* A varga chart: the ascendant, Sun, Moon, Mercury, Venus, Mars, Jupiter,
 * Saturn, Rahu (mean or true node) and Ketu, each as varga sign and varga
 * longitude, from vv_chart_ex with the ayanamsa mode. */
VV_API int vv_varga_chart(double jd, double lat, double lon, int mode, int true_node,
                          int division, double out[20]);
VV_API int vv_varga_chart_ex(double jd, double lat, double lon, int mode, int true_node,
                             int division, int scheme, double out[20]);

/* Upagrahas at a UT moment and site, sidereal longitudes in degrees.
 * Time-based ones use the half of the Hindu day (vv_hindu_day) holding the
 * moment, cut into eight parts ruled from the vara lord in weekday order
 * (at night from the fifth lord), the eighth part lordless:
 * Gulika as the ascendant at the start, middle and end of Saturn's part
 * (traditions differ; the middle is often called Mandi), Mandi by the
 * Kerala ghatika rule (Prasna Marga), then Dhuma (Sun + 133°20′),
 * Vyatipata, Parivesha, Indrachapa and Upaketu, then Kala, Mrityu,
 * Ardhaprahara and Yamaghantaka as the ascendant at the start of the parts
 * of the Sun, Mars, Mercury and Jupiter. */
VV_API int vv_upagrahas(double jd, double lat, double lon, int mode, double out[13]);

enum vv_sphuta_convention {
    VV_SPHUTA_KERALA = 0, VV_SPHUTA_GULIKA_START = 1,
    VV_SPHUTA_GULIKA_MIDDLE = 2, VV_SPHUTA_GULIKA_END = 3
};
/* Six Prasna Marga longitudes (degrees): Tri, Chatur, Pancha, Prana,
 * Deha, Mrityu. Kerala uses the traditional Mandi time for Gulika; other
 * conventions use the start, middle or end of Saturn's part. true_node
 * selects the Rahu used in Pancha (0 mean, 1 true). */
VV_API int vv_sphutas(double jd, double lat, double lon, int mode, int convention,
                     int true_node, double out[6]);

/* Special lagnas and sphutas at a UT moment and site, sidereal degrees
 * with the ayanamsa mode: 0 bhava lagna, 1 hora lagna, 2 ghati lagna,
 * 3 vighati lagna (a sign every 5 ghatis, 2.5 ghatis, ghati and 6
 * vighatis after sunrise, counted from the Sun), 4 pranapada (BPHS 3:
 * vighatis over 15 as signs from the Sun, its 9th or its 5th for a
 * movable, fixed or dual Sun sign), 5 sree lagna, 6 indu lagna (sign from
 * the kalas of the 9th lords, the Moon's degree), 7 varnada lagna (B. V.
 * Raman's count), 8 bhrigu bindu (midway from the mean Rahu to the Moon),
 * 9 yogi point (Sun + Moon + 93 deg 20'), 10 avayogi point; then 11 the
 * yogi planet, 12 the duplicate yogi and 13 the avayogi planet (enum
 * vv_body, VV_RAHU or VV_KETU), 14 the sunrise used (UT: the Hindu sunrise,
 * disc centre with no refraction). The time-based lagnas start from the
 * Sun's longitude at that sunrise, as BPHS and P. V. R. Narasimha Rao's
 * book give it; add VV_SUN_AT_BIRTH to mode to start from the Sun at the
 * moment instead, as Jagannatha Hora does. VV_NO_EVENT where the Sun does
 * not rise. */
enum { VV_SUN_AT_BIRTH = 131072 };
VV_API int vv_special_lagnas(double jd, double lat, double lon, int mode, double out[15]);

/* Avasthas of the seven planets (BPHS 45) at a UT moment and site with an
 * ayanamsa, in the order Sun, Moon, Mars, Mercury, Jupiter, Venus, Saturn,
 * four values each:
 *  0 Baladi: 1 bala, 2 kumara, 3 yuva, 4 vriddha, 5 mrita (6-degree
 *    spans, forward in odd signs, backward in even ones);
 *  1 Jagradadi: 1 jagrat (own or exaltation sign), 2 swapna, 3 sushupti
 *    (debilitated or in a natural enemy's sign);
 *  2 Deeptadi, every state that applies, as bits: 1 deepta (exalted),
 *    2 svastha (own sign), 4 mudita, 8 shanta, 16 deena, 32 duhkhita
 *    (great friend's, friend's, neutral's, enemy's sign, by compound
 *    friendship), 64 vikala (with Mars, Saturn, Rahu or Ketu), 128 khala
 *    (great enemy's sign), 256 kopi (with the Sun);
 *  3 Lajjitadi, as bits: 1 lajjita (5th from the lagna, or with Rahu,
 *    Ketu, the Sun, Saturn or Mars), 2 garvita (exalted or moolatrikona),
 *    4 kshudhita (in an enemy's sign, with or aspected by an enemy, or with
 *    Saturn), 8 trishita (watery sign, aspected by an enemy and by no
 *    benefic), 16 mudita (in a friend's sign, with or aspected by a friend,
 *    or with Jupiter), 32 kshobhita (with the Sun and aspected by a
 *    malefic or an enemy); natural friendship, full graha drishti.
 * "With" means in the same sign. VV_MOOLATRIKONA_BY_SIGN may be added to
 * mode. The Shayanadi avasthas are not given. */
VV_API int vv_avasthas(double jd, double lat, double lon, int mode, double out[28]);

/* Combustion (asta) of Moon, Mars, Mercury, Jupiter, Venus and Saturn at a
 * UT moment: for each, the elongation from the Sun (degrees, 0-180), the
 * orb that applies (the retrograde orb when the planet is retrograde) and
 * 1 if combust (closer than the orb). vv_combustion uses the orbs
 * attributed to the Surya Siddhanta: Moon 12, Mars 17, Mercury 14 (12
 * retrograde), Jupiter 11, Venus 10 (8 retrograde), Saturn 15;
 * vv_combustion_orbs takes any (degrees, 0-180), for the traditions that
 * differ (some give Mars 8 when retrograde). */
VV_API int vv_combustion(double jd, double out[18]);
VV_API int vv_combustion_orbs(double jd, double moon, double mars, double mars_retro,
                              double mercury, double mercury_retro, double jupiter,
                              double venus, double venus_retro, double saturn, double out[18]);

/* Graha drishti (BPHS ch. 26) of Sun, Moon, Mars, Mercury, Jupiter, Venus,
 * Saturn, Rahu and Ketu (mean node) on the signs Aries to Pisces, by whole
 * signs: out[12 p + s] the strength of the aspect, 1 full. By default the
 * full aspects only: the 7th for all, also the 4th and 8th for Mars, the
 * 5th and 9th for Jupiter, the 3rd and 10th for Saturn; the nodes none.
 * VV_DRISHTI_PARTIAL adds BPHS 26.3-4's partial aspects (3rd and 10th a
 * quarter, 5th and 9th a half, 4th and 8th three quarters);
 * VV_DRISHTI_NODES gives Rahu and Ketu full 5th, 7th and 9th aspects, as
 * many follow. */
enum vv_drishti_flags { VV_DRISHTI_PARTIAL = 1, VV_DRISHTI_NODES = 2 };
VV_API int vv_graha_drishti(double jd, double lat, double lon, int mode, int flags,
                            double out[108]);

/* Shayanadi avasthas (BPHS 45) at a birth moment and site: for Sun, Moon,
 * Mars, Mercury, Jupiter, Venus, Saturn, Rahu and Ketu (numbers 1-9, mean
 * nodes), pairs of avastha and sub-state. The avastha is (the graha's
 * nakshatra 1-27 x its number x its navamsha within the sign 1-9) + the
 * janma (Moon's) nakshatra + the running ghati from the Hindu sunrise +
 * the lagna sign (1-12), mod 12: 1 Shayana, 2 Upaveshana, 3 Netrapani,
 * 4 Prakashana, 5 Gamanechchha, 6 Gamana, 7 Sabha, 8 Agama, 9 Bhojana,
 * 10 Nrityalipsa, 11 Kautuka, 12 Nidra (remainder 0). The sub-state is
 * (avastha squared + name_value, the number of the first syllable of the
 * native's name in the caller's table, 0 if not used) mod 12, plus the
 * graha's dhruvanka (5, 2, 2, 3, 5, 3, 3, 4, 4), mod 3: 1 Drishti,
 * 2 Cheshta, 3 Vicheshta (remainder 0). Translations differ on the
 * navamsha (within the sign or from Mesha); this follows the worked
 * examples, which count within the sign. */
VV_API int vv_shayanadi(double jd, double lat, double lon, int mode, int name_value,
                        double out[18]);

/* Ashtakavarga (BPHS) at a UT moment and site with an ayanamsa: the
 * bhinnashtakavarga bindus of the Sun, Moon, Mercury, Venus, Mars, Jupiter
 * and Saturn (enum vv_body order), twelve signs each from Mesha, then the
 * twelve sarvashtakavarga totals. Totals are always 48, 49, 54, 52, 39,
 * 56 and 39, and 337 in all. */
VV_API int vv_ashtakavarga(double jd, double lat, double lon, int mode, double out[96]);

/* BPHS Ashtakavarga reductions for one body (Sun through Saturn). Returns
 * 12 Trikona bindus, 12 Ekadhipatya bindus, Rashi Pinda, Graha Pinda,
 * and Shodhya Pinda. The classical seven planets determine occupancy. */
VV_API int vv_shodhya_pinda(double jd, double lat, double lon, int mode, int body, double out[27]);

/* Shadbala at a UT moment and site with an ayanamsa, in virupas (60 to a
 * rupa), after BPHS ch. 27 as worked by B. V. Raman ("Graha and Bhava
 * Balas"); both of Raman's worked examples and V. P. Jain's are checked in
 * tests/check_shadbala.py. Seven planets in the traditional order Sun,
 * Moon, Mars, Mercury, Jupiter, Venus, Saturn, 24 values each:
 *  0 uchcha, 1 saptavargaja (D1, D2, D3, D7, D9, D12, D30; moolatrikona
 *    45 in the rasi only, within BPHS's degree range (the whole sign with
 *    VV_MOOLATRIKONA_BY_SIGN added to mode), own 30, then by
 *    compound relationship adhimitra 22.5, mitra 15, sama 7.5, satru
 *    3.75, adhisatru 1.875), 2 ojhayugma (rasi and navamsha), 3 kendradi
 *    (by sign from the lagna), 4 drekkana (male planets in the 1st,
 *    Mercury and Saturn in the 2nd, Moon and Venus in the 3rd),
 *    5 sthana bala total;
 *  6 dig bala (distance from the powerless angle / 3);
 *  7 natonnata (from the Sun's hour angle; Mercury always 60), 8 paksha
 *    (benefics Jupiter and Venus: elongation / 3, malefics 60 less that;
 *    Mercury a malefic when the malefics in its sign (Sun, Mars, Saturn,
 *    Rahu, Ketu, waning Moon) outnumber the benefics there; the Moon as a
 *    benefic in Shukla paksha and a malefic in Krishna, doubled),
 *    9 tribhaga, 10 abda (15), 11 masa (30) (lords of the 360-day year and
 *    30-day month, ahargana counted from JD 588465 as in Raman's
 *    examples), 12 vara (45), 13 hora (60), 14 ayana (30 (e +/- kranti) / e,
 *    kranti from the tropical longitude; the Sun's doubled), 15 yuddha
 *    (Mars to Saturn within 1 degree of longitude: the northern one wins
 *    the difference of the two planets' sthana, dig and kala balas over
 *    the difference of their disc diameters, the other loses it; else 0),
 *    16 kala bala total;
 *  17 chesta (Mars to Saturn from the cheshta kendra with modern mean
 *     longitudes, the seeghrochchas of Mercury and Venus set 13.0 and 2.74
 *     degrees ahead as in Raman's tables; 0 for the Sun and Moon, whose
 *     doubled ayana and paksha balas stand for it), 18 naisargika,
 *  19 drik (net sphuta drishti of benefics less malefics / 4, with the full
 *     special aspects of Mars, Jupiter and Saturn);
 *  20 total (virupas), 21 total in rupas, 22 required minimum in rupas
 *     (6.5, 6, 5, 7, 6.5, 5.5, 5), 23 total over the minimum.
 * Programs differ in several of these rules; compare before relying on
 * small differences. */
VV_API int vv_shadbala(double jd, double lat, double lon, int mode, double out[168]);

enum vv_ayurdaya_method { VV_PINDAYU = 1, VV_NISARGAYU = 2, VV_AMSAYU = 4 };

/* Traditional BPHS Ayurdaya at a UT moment and site. Decimal years are
 * arithmetic outputs of Jyotish formulae. Three rows of eight adjusted
 * contributions (Pindayu, Nisargayu, Amsayu), each Sun, Moon, Mars,
 * Mercury, Jupiter, Venus, Saturn and lagna. Then three row totals,
 * the selected total (averaged on ties), and the selection bit mask.
 * With VV_NO_EVENT from Shadbala, the function returns VV_NO_EVENT.
 * See docs/AYURDAYA.md for conventions used in the reductions. */
VV_API int vv_ayurdaya(double jd, double lat, double lon, int mode, double out[29]);

/* Ishta and Kashta phala of Sun, Moon, Mars, Mercury, Jupiter, Venus,
 * Saturn (virupas, 0-60), pairs from vv_shadbala: ishta the square root of
 * uchcha times chesta bala, kashta of their shortfalls from 60. The Sun's
 * chesta is its ayana bala and the Moon's its paksha bala. */
VV_API int vv_ishta_kashta(double jd, double lat, double lon, int mode, double out[14]);
/* Add to the mode of vv_shadbala and vv_bhava_bala to count moolatrikona by
 * the whole sign, as V. P. Jain does, instead of BPHS's degree ranges. */
enum { VV_MOOLATRIKONA_BY_SIGN = 65536 };

/* --- Surya Siddhanta ------------------------------------------------------ */

/* True (sphuta) longitudes by the rules of the Surya Siddhanta (Burgess's
 * translation, ch. 1-2), not from the modern ephemeris: mean planets from
 * the revolutions in a mahayuga counted from the Kali yuga (midnight on the
 * Ujjain meridian, 17/18 February 3102 BCE), apogees from their kalpa
 * revolutions, the manda equation for the Sun and Moon and the four-step
 * manda and shighra correction for the star planets, with epicycles varying
 * between the ends of the even and odd quadrants. out: Sun, Moon, Mercury,
 * Venus, Mars, Jupiter, Saturn (enum vv_body order), Rahu (mean node),
 * Ketu, all sidereal in the Siddhanta's frame; the Siddhanta's ayanamsa
 * (libration of 27° with 600 revolutions a mahayuga, zero in 499 CE); and
 * the ahargana (days from the Kali epoch). The bhujantara and other
 * refinements of later commentators are not applied. */
VV_API int vv_surya_siddhanta(double jd, double out[11]);

/* --- Batch calls ---------------------------------------------------------- */

/* Sun to Pluto (enum vv_body order), Rahu and Ketu (mean or true node):
 * sidereal longitude with the ayanamsa mode, latitude and daily motion
 * (degrees/day), three values each. */
VV_API int vv_positions(double jd, int mode, int true_node, double out[36]);
/* Sidereal longitudes of one body (Sun to Pluto, VV_RAHU or VV_KETU, mean
 * node) at count (1-400) moments start, start + step, ... (UT days). */
VV_API int vv_longitude_series(int body, int mode, double start, double step, int count,
                               double out[400]);
/* count (1-31) consecutive Hindu days from the one containing start, twelve
 * values each as vv_hindu_day: a month's calendar in one call. */
VV_API int vv_hindu_days(double start, double lat, double lon, int mode, int count,
                         double out[372]);

/* How far to trust a position at UT jd: the ephemeris fit (arcsec, the
 * measured maximum against DE440; about an arcminute on the fallback
 * theories), the Delta T error (seconds, as in vv_uncertainty_ex), the longitude
 * error that Delta T causes through the body's motion (arcsec), and their
 * root-sum-square (arcsec). vv_uncertainty_ex gives the full budget. */
VV_API int vv_uncertainty(double jd, int body, double out[4]);

/* --- Earth satellites ----------------------------------------------------- */

/* NORAD two-line elements (TLE, as published by Celestrak) propagated with
 * SGP4 and SDP4 (Spacetrack Report #3 as revised by Vallado et al. 2006,
 * WGS-72, improved mode): low orbits and deep space alike, with the
 * lunar-solar terms and the 12- and 24-hour resonances (GPS, Molniya,
 * geostationary). Lines must be 69 characters with valid checksums.
 * vv_satellite: TEME position (km) and velocity (km/s) at UT jd;
 * vv_satellite_since_epoch: the same at minutes from the TLE epoch.
 * VV_NO_EVENT once the orbit has decayed. */
VV_API int vv_satellite(const char *line1, const char *line2, double jd, double out[6]);
VV_API int vv_satellite_since_epoch(const char *line1, const char *line2, double minutes,
                                    double out[6]);

/* The satellite from a site (WGS-84, height in metres) at UT jd: azimuth
 * (from north through east) and elevation (degrees, no refraction), range
 * (km), range rate (km/s), sub-satellite latitude, longitude and height
 * (km), 1 if the satellite is sunlit, and the Sun's altitude at the site.
 * These three keep their original results: UTC taken as UT1, no polar
 * motion, a cylindrical shadow. vv_sat_observe and vv_sat_next_pass apply
 * UT1, the pole, refraction and light time. */
VV_API int vv_satellite_look(const char *line1, const char *line2, double jd, double lat,
                             double lon, double height_m, double out[9]);

/* The next pass that rises above horizon (degrees of elevation) within
 * [start, end] UT: rise time and azimuth, time and elevation of the
 * highest point, set time and azimuth, 1 if visible to the eye at some
 * point (satellite sunlit while the Sun is more than 6° below the site's
 * horizon), and duration in minutes. VV_NO_EVENT when none. */
VV_API int vv_next_satellite_pass(const char *line1, const char *line2, double lat, double lon,
                                  double height_m, double start, double end, double horizon,
                                  double out[8]);

/* The same and more for any element set as text: a TLE (two lines,
 * optionally after a title line; five-digit or Alpha-5 catalogue numbers)
 * or a CCSDS Orbit Mean-elements Message (OMM 2.0) in KVN, XML, JSON or
 * CSV as Celestrak and Space-Track publish it. The first element set in
 * the text is used; an OMM must be SGP4 mean elements (EPHEMERIS_TYPE 0,
 * TEME, UTC) and is refused otherwise. Times are UTC Julian days. flags
 * (may be NULL) receives the vv_time_flag bits of the Earth orientation
 * used: UT1, polar motion and length of day come from a loaded IERS table
 * (vv_load_eop), otherwise UT1 from the Delta T model and a zero pole.
 *
 * Frames (Vallado, Crawford, Hujsak and Kelso 2006, AIAA 2006-6753 Rev 2):
 * VV_SAT_TEME as SGP4 gives it; VV_SAT_ITRS, Earth-fixed: GMST (IAU 1982)
 * at UT1, then polar motion; VV_SAT_GCRS from the ITRS with the IAU
 * 2006/2000A matrix (vv_celestial_to_terrestrial). Position km, velocity
 * km/s. */
enum vv_sat_frame { VV_SAT_TEME, VV_SAT_ITRS, VV_SAT_GCRS };
/* Option for vv_sat_observe and vv_sat_next_pass: the satellite where it
 * was when the light now arriving left it (a few milliseconds; about 20 m
 * along the track in low orbit). Aberration is not applied (at most 0.3"
 * diurnal; none annual, the satellite moving with the Earth). */
enum vv_sat_option { VV_SAT_LIGHT_TIME = 1 };
VV_API int vv_sat_state(const char *elements, double jd, int frame, double out[6], int *flags);

/* The element set: epoch (UTC Julian day), catalogue number (NaN in an
 * OMM without NORAD_CAT_ID), inclination, right ascension of the node,
 * eccentricity, argument of perigee, mean anomaly (degrees), mean motion
 * as given (revolutions per day), B* (1/earth radii), period (minutes),
 * perigee and apogee heights (km above the WGS-72 equator; both from the
 * SGP4 mean semi-major axis). */
VV_API int vv_sat_elements(const char *elements, double out[12]);

/* The satellite from a site (WGS-84 geodetic latitude, east longitude,
 * height in metres, all in the ITRS) at UTC jd: azimuth (from north
 * through east) and elevation (degrees; refracted with vv_refraction when
 * pressure_hpa > 0, geometric with 0), range (km), range rate (km/s),
 * topocentric right ascension and declination in the GCRS (degrees,
 * unrefracted), sub-satellite latitude, longitude and height (WGS-84, km),
 * the sunlit fraction of the Sun's disc as seen from the satellite (0 in
 * the umbra, 1 in full sunlight; conical shadow of a spherical Earth),
 * the Sun's geometric altitude at the site and the phase angle (Sun,
 * satellite, observer; degrees). */
VV_API int vv_sat_observe(const char *elements, double jd, double lat, double lon,
                          double height_m, double pressure_hpa, double temperature_c, int options,
                          double out[12], int *flags);

/* The next pass in [start, end] UTC whose elevation (as vv_sat_observe
 * gives it) rises above horizon degrees: rise time and azimuth, time,
 * elevation and azimuth of culmination, set time and azimuth, the first
 * and last moments the satellite can be seen with the eye (above the
 * horizon, at least partly sunlit, the Sun more than 6 degrees below the
 * site's horizon; NaN when never), duration in minutes and range at
 * culmination (km). Times to about a millisecond, visibility to 0.1 s; a
 * pass under way at start is skipped, and the search steps at most 20 s
 * and a fiftieth of the period so that short and grazing passes are
 * found. VV_NO_EVENT when none. */
VV_API int vv_sat_next_pass(const char *elements, double lat, double lon, double height_m,
                            double pressure_hpa, double temperature_c, int options, double start,
                            double end, double horizon, double out[11], int *flags);

/* --- Dashas ------------------------------------------------------------- */

enum vv_dasha_system {
    VV_VIMSHOTTARI, VV_YOGINI, VV_ASHTOTTARI, VV_TRIBHAGI,
    VV_SHODASOTTARI, VV_DWADASOTTARI, VV_PANCHOTTARI, VV_SHATABDIKA,
    VV_CHATURASEETI_SAMA, VV_DWISAPTATI_SAMA, VV_SHASHTIHAYANI, VV_SHATTRIMSA_SAMA,
    VV_SHASHTIHAYANI_ABHIJIT
};
/* Dasha lords: Sun to Saturn as enum vv_body, and the lunar nodes. */
enum { VV_RAHU = 101, VV_KETU = 102 };
/* The eight yoginis (lords Moon, Sun, Jupiter, Mars, Mercury, Saturn,
 * Venus, Rahu; 1 to 8 years). */
enum vv_yogini {
    VV_MANGALA = 201, VV_PINGALA, VV_DHANYA, VV_BHRAMARI, VV_BHADRIKA, VV_ULKA, VV_SIDDHA,
    VV_SANKATA
};

/* Running dashas at UT moment jd for a birth at UT moment birth, from the
 * Moon's sidereal nakshatra with the ayanamsa mode: mahadasha, antardasha,
 * pratyantardasha, sookshma and prana, each as lord and UT start and end.
 * Vimshottari runs Ketu 7, Venus 20, Sun 6, Moon 10, Mars 7, Rahu 18,
 * Jupiter 16, Saturn 19, Mercury 17 years from Ashwini's Ketu; Yogini runs
 * Mangala 1 ... Sankata 8 years from Ashwini's Bhramari; Ashtottari runs
 * Sun 6, Moon 15, Mars 8, Mercury 17, Saturn 10, Jupiter 19, Rahu 12, Venus
 * 21 years over groups of nakshatras from Ardra (BPHS, Abhijit counted in
 * Saturn's group); Tribhagi runs the Vimshottari order with every period a
 * third as long (40 years). The other systems follow the sequences in
 * BPHS 46. VV_SHASHTIHAYANI_ABHIJIT selects the alternate 28-slot grouping.
 * Applicability can be checked with vv_dasha_applicable.
 * The first mahadasha starts before birth, by the part of the nakshatra
 * (for Ashtottari and Shashtihayani, of the lord's group) the Moon has
 * crossed. year_days is the length of a dasha year: 0 for 365.25 days;
 * traditions also use 365.2425, the sidereal year 365.25636 or 360. Every
 * year_days in this header is 0 or 300 to 400 days, else VV_INVALID. */
VV_API int vv_dasha(double birth, int system, int mode, double year_days, double jd,
                    double out[15]);

/* All periods at a level (1 mahadashas of the cycle containing jd, 2
 * antardashas of the mahadasha running at jd, 3 pratyantardashas, 4, 5)
 * as lord, start and end; unused entries (Yogini has 8) are NaN. */
VV_API int vv_dasha_list(double birth, int system, int mode, double year_days, double jd,
                         int level, double out[27]);

enum vv_dasha_tradition {
    VV_DASHA_BPHS = 0, VV_DASHA_PANCHOTTARI_D12, VV_DASHA_ASHTOTTARI_PAKSHA
};

/* Traditional eligibility of a dasha for a site and UT birth moment.
 * Set *out to 1 when eligible and 0 otherwise. The defaults follow the
 * Sanskrit BPHS text. The optional D12 rule applies only to Panchottari
 * and the optional day/night paksha rule only to Ashtottari. Choosing a
 * system in vv_dasha or vv_dasha_list always permits manual calculation. */
VV_API int vv_dasha_applicable(double birth, double lat, double lon, int mode, int system,
                               int tradition, int *out);

/* --- Birth chart tables ---------------------------------------------------- */

/* Avakahada chakra at a UT moment and site with an ayanamsa: Moon's
 * nakshatra (1-27) and pada (1-4), Moon rashi (1 Mesha ... 12 Meena), its
 * lord (enum vv_body), the nakshatra lord (enum vv_body, VV_RAHU or
 * VV_KETU), varna (1 Brahmin, 2 Kshatriya, 3 Vaishya, 4 Shudra), vashya
 * (enum vv_vashya), yoni (enum vv_yoni), gana (1 Deva, 2 Manushya,
 * 3 Rakshasa), nadi (1 Adi, 2 Madhya, 3 Antya), paya by nakshatra and paya
 * by the Moon's house from the lagna (1 gold, 2 silver, 3 copper, 4 iron),
 * tatva of the Moon rashi (1 fire, 2 earth, 3 air, 4 water), the
 * nakshatra-pada number (1-108, for the name syllable), lagna rashi, its
 * lord, sidereal and tropical Sun sign, Moon's house from the lagna and the
 * sidereal Moon (degrees). */
enum vv_vashya { VV_CHATUSHPADA_VASHYA = 1, VV_MANAVA, VV_JALACHARA, VV_VANACHARA, VV_KEETA };
enum vv_yoni {
    VV_ASHWA = 1, VV_GAJA, VV_MESHA_YONI, VV_SARPA, VV_SHWANA, VV_MARJARA, VV_MUSHAKA, VV_GAU,
    VV_MAHISHA, VV_VYAGHRA, VV_MRIGA, VV_VANARA, VV_NAKULA, VV_SIMHA_YONI
};
VV_API int vv_avakahada(double jd, double lat, double lon, int mode, double out[20]);

/* Ghataka (ghata) chakra of a Moon sign (1-12), after Muhurta Chintamani
 * as printed in the Date panchang: month (1 Chaitra ... 12 Phalguna), tithi
 * group (1 Nanda: 1, 6, 11; 2 Bhadra; 3 Jaya; 4 Rikta; 5 Purna: 5, 10,
 * 15), vara (enum vv_vara), nakshatra, yoga, karana (enum vv_karana),
 * prahara (1-4), and the ghata Chandra rashi for men and for women.
 * Other tables differ in some entries (Vrishabha's yoga is Shula in some,
 * Sukarma in some software). */
VV_API int vv_ghataka(int moon_sign, double out[9]);

/* Panchadha maitri of Sun, Moon, Mars, Mercury, Jupiter, Venus, Saturn
 * (traditional order) at a UT moment: three 7 x 7 tables, row planet
 * towards column planet: naisargika (1 friend, 0 neutral, -1 enemy),
 * tatkalika (1 friend when 2, 3, 4, 10, 11 or 12 signs on, else -1) and
 * panchadha (2 intimate, 1 friend, 0 neutral, -1 enemy, -2 bitter enemy).
 * The diagonal is 0. */
VV_API int vv_maitri(double jd, int mode, double out[147]);

/* Prastharashtakavarga of one planet (enum vv_body, Sun to Saturn): 1 where
 * a contributor gives a bindu to a sign, rows Sun, Moon, Mars, Mercury,
 * Jupiter, Venus, Saturn and Lagna, twelve signs each from Mesha. Column
 * sums are the bhinnashtakavarga of vv_ashtakavarga. */
VV_API int vv_prastara_ashtakavarga(double jd, double lat, double lon, int mode, int body,
                                    double out[96]);

/* Jaimini chara karakas at a UT moment: count 8 (Sun to Saturn and Rahu,
 * Rahu's degrees counted back from the end of its sign) gives Atma,
 * Amatya, Bhratri, Matri, Pitri, Putra, Gnati and Dara karaka; count 7
 * (no Rahu) leaves the Pitri slot NaN. Values are enum vv_body or VV_RAHU.
 * Then the karakamsha (navamsha rashi of the Atmakaraka, 1-12) and the
 * Atmakaraka's degrees in its sign. The Swamsa chart is the navamsha chart
 * read from the karakamsha. */
VV_API int vv_chara_karakas(double jd, int mode, int count, double out[10]);

/* Ishtakala of a UT moment: the sunrise that starts its Hindu day (UT JD),
 * the time since then in ghatikas, and that as whole ghatikas, palas and
 * vipalas; local mean time (hours) at the east longitude, and the local
 * time correction (LMT minus the zone time, minutes) for a time zone of
 * zone_hours east of UTC. */
VV_API int vv_ishtakala(double jd, double lat, double lon, double zone_hours, double out[7]);

/* Bhava bala of the twelve houses at a UT moment and site with an
 * ayanamsa, in virupas, after B. V. Raman's "Graha and Bhava Balas", with
 * Porphyry bhava madhyas and Sripati sandhis: per house, bhavadhipati bala
 * (the lord's shadbala), bhava dig bala (nara signs strongest in the lagna,
 * jalachara in the 4th, keeta in the 7th, chatushpada in the 10th: 60
 * there and 10 less for each house away), bhava drishti bala (sphuta drishti
 * on the madhya: Jupiter and Mercury in full, Venus and the waxing Moon a
 * quarter added, the others a quarter taken off), occupation (+60 for
 * Jupiter or Mercury, -60 for the Sun, Mars or Saturn in the bhava), +15
 * for a seershodaya sign by day, prishtodaya by night or Pisces within two
 * ghatikas of sunrise or sunset, and the total. Six values per house.
 * V. P. Jain's worked example counts only the first three; see
 * tests/check_shadbala.py. */
VV_API int vv_bhava_bala(double jd, double lat, double lon, int mode, double out[72]);

/* Aspects of Sun ... Saturn (traditional order) on the twelve bhava
 * madhyas (Porphyry) at a UT moment and site with an ayanamsa: per planet,
 * per house, the aspect (0, 180, 60, 45 or 135 degrees; NaN if none) and its
 * strength weight * (1 - orb / max orb), with weight and max orb 10 and 15°
 * for conjunction and opposition, 3 and 6° for the sextile, and 1 and 1°
 * for the semi-square and sesquiquadrate. With one_sided 1 the angle is
 * the madhya less the planet in [0°, 360°), so a conjunction counts only
 * when the madhya lies ahead of the planet and a 45° or 135° aspect only
 * forward, as one popular program shows them; 0 measures both ways. */
VV_API int vv_bhava_aspects(double jd, double lat, double lon, int mode, int one_sided,
                            double out[168]);

/* Ashtakoota (guna) milan from the sidereal Moon longitudes of the groom
 * and the bride: varna (1), vashya (2), tara (3), yoni (4), graha maitri
 * (5), gana (6), bhakoot (7) and nadi (8) points, the total out of 36, 1
 * for nadi dosha (same nadi) and 1 for bhakoot dosha (2/12, 5/9 or 6/8).
 * Vashya and gana follow the common groom-by-bride tables (gana: Deva
 * groom with Rakshasa bride 0, Rakshasa groom with Deva bride 1); traditions
 * differ in a few entries, and no parihara (cancellation) is applied. */
VV_API int vv_ashtakoota(double groom_moon, double bride_moon, double out[11]);

/* Manglik (kuja) dosha at a UT moment and site with an ayanamsa: Mars's
 * house (whole sign) from the lagna, the Moon and Venus; for each, 1 when
 * it is 1, 2, 4, 7, 8 or 12 (with the second house, as in South India);
 * for each, 1 when it is 1, 4, 7, 8 or 12; and 1 when Mars is in Mesha,
 * Vrishchika or Makara, a widely accepted cancellation. */
VV_API int vv_manglik(double jd, double lat, double lon, int mode, double out[10]);

/* --- Kaal Sarp, Sade Sati, Jaimini and Varshaphala ------------------------ */

/* Kaal Sarp dosha at a UT moment and site with an ayanamsa, mean (0) or
 * true (1) nodes: 1 when Sun to Saturn all lie on one side of the
 * Rahu-Ketu axis by longitude; 1 for a partial yoga, when they do so only
 * by sign (a planet in a node's sign but past it); the direction (1 Rahu
 * towards Ketu in the order of the signs, Kaal Sarp; 2 Ketu towards Rahu,
 * Kaal Amrit; 0 none); the kind by Rahu's house from the lagna (1 Anant,
 * 2 Kulik, 3 Vasuki, 4 Shankhapal, 5 Padma, 6 Mahapadma, 7 Takshak,
 * 8 Karkotak, 9 Shankhachud, 10 Ghatak, 11 Vishdhar, 12 Sheshnag; 0 when no
 * yoga) and Rahu's house (whole sign) in any case. */
VV_API int vv_kaal_sarp(double jd, double lat, double lon, int mode, int true_node,
                        double out[5]);

/* Shani's Sade Sati and dhaiyas for a Moon sign (1-12) between UT moments
 * start and end (at most 150 years apart): up to 100 periods as kind,
 * start and end, in time order, NaN after the last. Kind 1, 2 and 3 are
 * the three phases of Sade Sati (Saturn in the 12th, 1st and 2nd sign
 * from the Moon), 4 the kantaka and 8 the ashtama dhaiya (4th and 8th).
 * Saturn's retrograde returns give separate periods; a period cut by
 * start or end begins or ends there. Sidereal signs with the ayanamsa. */
VV_API int vv_sade_sati(int moon_sign, int mode, double start, double end, double out[300]);

/* Jaimini rashi drishti of a sign (1-12): the three signs it aspects.
 * Movable signs aspect the fixed ones but the adjacent one, fixed signs the
 * movable ones but the adjacent one, dual signs the other duals. */
VV_API int vv_rashi_drishti(int sign, double out[3]);

/* Arudha padas of the twelve houses (A1 = arudha lagna ... A12 =
 * upapada) as signs 1-12, at a UT moment and site with an ayanamsa: as far
 * from the house's lord as the lord is from the house; when that falls in
 * the house or the 7th from it, the 10th from there. Vrishchika and Kumbha
 * take the stronger of their two lords (Mars or Ketu, Saturn or Rahu): one
 * in another sign; else the one with more planets with it; else the
 * exalted one; else the one further in its sign. */
VV_API int vv_arudha(double jd, double lat, double lon, int mode, double out[12]);

/* Graha arudha padas (1-12) for Sun, Moon, Mars, Mercury, Jupiter,
 * Venus, Saturn, Rahu and Ketu. From each graha's position, project
 * through the stronger of its owned signs (P. V. R. Narasimha Rao,
 * ch. 9), using the usual arudha exceptions. division and scheme are
 * as in vv_varga_ex. true_node 0 for mean nodes, 1 for true nodes. */
VV_API int vv_graha_arudhas(double jd, int mode, int true_node, int division, int scheme,
                          double out[9]);

/* Jaimini Chara dasha (as taught by K. N. Rao) for a birth at a UT moment
 * and site with an ayanamsa: from the lagna, forward when the 9th sign is
 * savya (Mesha, Vrishabha, Mithuna, Tula, Vrishchika, Dhanu), else
 * backward; each sign runs as many years as signs from it to its lord
 * (counted forward for savya signs, back for the others; 12 when the lord
 * is in the sign; one more when exalted, one less when debilitated, Rahu
 * exalted in Vrishabha and Ketu in Vrishchika), then a second cycle of 12
 * less those years. 24 periods as sign, UT start and end (NaN for a
 * period of 0 years); year_days 0 for 365.25. No antardashas. */
VV_API int vv_chara_dasha(double birth, double lat, double lon, int mode, double year_days,
                          double out[72]);

/* Narayana dasha (Jaimini, as P. V. R. Narasimha Rao gives it after
 * Sanjay Rath) for a birth at a UT moment and site with an ayanamsa. It
 * starts from the stronger of the lagna and the 7th (more planets; more of
 * Jupiter, Mercury and the sign's lord with or aspecting it; an exalted
 * planet in it; its lord in a sign of the other parity; dual over fixed
 * over movable; its lord further in its sign). Movable signs follow one
 * another, fixed signs go every 6th and dual signs by trines, forward from
 * an odd-footed sign (Mesha, Vrishabha, Mithuna, Tula, Vrishchika, Dhanu),
 * backward from the others; Ketu in the first sign reverses this, Saturn
 * there makes it one after another forward. Years: signs from the dasha
 * sign to its lord less one (counted as the sign's footedness says), 12
 * with the lord in the sign, one more when exalted, one less when
 * debilitated; then a second cycle of 12 less those years. Vrishchika and
 * Kumbha take the stronger of their two lords. Same layout as
 * vv_chara_dasha: 24 periods as sign, UT start and end (NaN for 0 years);
 * year_days 0 for 365.25. */
VV_API int vv_narayana_dasha(double birth, double lat, double lon, int mode, double year_days,
                             double out[72]);
/* The 12 antardasha signs (1-12, in order, each a twelfth of the dasha)
 * of the Narayana dasha of sign (1-12): from the sign holding the lord of
 * the stronger of the dasha sign and its 7th, forward from an odd sign,
 * backward from an even one; forward when Saturn is in that stronger sign,
 * reversed when Ketu is. */
VV_API int vv_narayana_antardasha(double birth, double lat, double lon, int mode, int sign,
                                  double out[12]);

/* Sthira dasha (Jaimini, P. V. R. Narasimha Rao ch. 22): Brahma (enum
 * vv_body: of the 6th, 8th and 12th lords from the stronger of the lagna
 * and the 7th, the best placed in a friendly, own or exaltation sign, an
 * odd sign and the first seven houses from that sign, ties to the stronger
 * planet), then twelve rows of sign (1-12), UT start and end, zodiacally
 * from Brahma's sign: 7 years for movable, 8 fixed, 9 dual signs (96 in
 * all). Antardashas run as Narayana's (vv_narayana_antardasha), each a
 * twelfth. */
VV_API int vv_sthira_dasha(double birth, double lat, double lon, int mode, double year_days,
                           double out[37]);

/* Shoola dasha (ch. 23), for longevity: 9 years each, zodiacally from the
 * stronger of the lagna and the 7th. Twelve rows of sign (1-12), UT start
 * and end. */
VV_API int vv_shoola_dasha(double birth, double lat, double lon, int mode, double year_days,
                           double out[36]);
/* Antardasha signs of a Shoola dasha sign (1-12): zodiacally from the
 * stronger of the sign and its 7th, each a twelfth. */
VV_API int vv_shoola_antardasha(double birth, double lat, double lon, int mode, int sign,
                                double out[12]);

enum vv_rashi_dasha_system {
    VV_YOGARDHA = 0, VV_KENDRADI_LAGNA = 1, VV_KENDRADI_ATMAKARAKA = 2,
    VV_MANDUKA = 3, VV_TRIKONA = 4, VV_SUDASA = 5, VV_DRIG = 6,
    VV_CHAKRA_DASHA = 7, VV_VARNADA_DASHA = 8, VV_NAVAMSA_DASHA = 9, VV_PARYAYA = 10
};
enum vv_rashi_dasha_tradition {
    VV_RASHI_DEFAULT = 0, VV_RASHI_SUDASA_PLANET_DIRECTION = 1,
    VV_RASHI_CHAKRA_SEASONAL = 2, VV_RASHI_NAVAMSA_ADARSHA = 3,
    VV_RASHI_VARNADA_SEED_DIRECTION = 4
};
/* Sign dashas, with the default traditions in docs/RASHI_DASHAS.md. Yogardha and Manduka start from the stronger of
 * lagna and its opposite, as does Lagna Kendradi. Atmakaraka Kendradi
 * starts from the seven-karaka Atmakaraka's sign; Trikona from the
 * strongest of the lagna, fifth and ninth. Direction is from the seed's
 * odd/even sign. Kendradi runs by angular, succedent and cadent groups,
 * strongest first within each. Manduka visits each group by steps of
 * three signs; its years are 7/8/9 by modality. Yogardha averages those
 * same fixed durations with Chara's; the other systems use Chara years.
 * Returns the first twelve major periods as sign (1-12), UT start and
 * end. year_days 0 means 365.25. See docs/RASHI_DASHAS.md. */
VV_API int vv_rashi_dasha(double birth, double lat, double lon, int mode, int system,
                         double year_days, double out[36]);

/* Like vv_rashi_dasha, with an explicit tradition. VV_RASHI_DEFAULT
 * works for every system. Other values must match the system's name.
 * Sudasa's first period is the balance at birth. Zero-length periods
 * retain their sign and have identical start and end. */
VV_API int vv_rashi_dasha_ex(double birth, double lat, double lon, int mode, int system,
                           int tradition, double year_days, double out[36]);
/* Twelve subdivisions (sign, UT start, UT end) of one major period,
 * indexed 0-11 as in vv_rashi_dasha_ex. For Sudasa at birth, fully
 * elapsed rows are NaN. VV_NO_EVENT for a zero-length major period. */
VV_API int vv_rashi_antardasha(double birth, double lat, double lon, int mode, int system,
                             int tradition, double year_days, int period, double out[36]);

/* Argala and virodhargala (BPHS 31) on each sign from Mesha: for the
 * argala houses 2nd, 4th, 11th, 5th and 3rd (malefics only: Sun, Mars,
 * Saturn, Rahu, Ketu) from the sign, obstructed by the 12th, 10th, 3rd,
 * 9th and (for the 3rd) none, three values each: the planets causing it
 * and those obstructing it as bit masks (1 Sun, 2 Moon, 4 Mars, 8 Mercury,
 * 16 Jupiter, 32 Venus, 64 Saturn, 128 Rahu, 256 Ketu), then 1 when the
 * argala stands (more planets causing than obstructing). 12 x 5 x 3
 * values; houses are counted zodiacally for every planet. */
VV_API int vv_argala(double jd, double lat, double lon, int mode, double out[180]);

/* Sarvatobhadra chakra (Narapati Jayacharya) for the grahas at a UT
 * moment, with 28 nakshatras (Abhijit the 22nd: the last pada of Uttara
 * Ashadha and the first fifteenth of Shravana, 276°40' to 280°53'20"):
 * the 9 x 9 grid has Krittika to Ashlesha along its top, Magha to Vishakha
 * down its right, Anuradha to Shravana along its bottom and Dhanishtha to
 * Bharani up its left, and the signs on the ring two cells in. Each graha
 * casts vedha from its nakshatra straight across the grid and along both
 * diagonals. out: for the 28 nakshatras, then the 12 signs from Mesha, the
 * grahas piercing them as a bit mask (1 Sun, 2 Moon, 4 Mars, 8 Mercury, 16
 * Jupiter, 32 Venus, 64 Saturn, 128 Rahu, 256 Ketu, mean nodes); then the
 * nakshatra (1-28) of each of the nine grahas. */
VV_API int vv_sarvatobhadra(double jd, int mode, double out[49]);

/* Surya Kalanala chakra for a UT moment and a birth: the Sun's nakshatra
 * (1-28, with Abhijit), the birth Moon's (janma) nakshatra, the janma
 * nakshatra's place counted from the Sun's (1-28), the reading (1 fear for
 * 1, 2 and 28; 3 recovery from disease for 9 and 21; 4 danger for 11 to 19;
 * 2 gains otherwise), and 1 when it is a point of the trident (1, 9, 15,
 * 21). Cast at each sankranti. */
VV_API int vv_kalanala(double jd, double birth, int mode, double out[5]);

/* Shoola (trishula) chakra: the nakshatra (1-28, with Abhijit) of each of
 * the nine grahas at a UT moment, counted from the birth Moon's nakshatra
 * (1 the handle; 9, 15 and 21 the three points), then a bit mask (as
 * vv_sarvatobhadra) of the grahas on the handle or a point. */
VV_API int vv_shoola_chakra(double jd, double birth, int mode, double out[10]);

enum vv_kota_ring {
    VV_KOTA_STAMBHA = 1, VV_KOTA_MADHYA = 2, VV_KOTA_PRAKARA = 3, VV_KOTA_BAHYA = 4
};
enum vv_kota_path { VV_KOTA_OUTWARD = -1, VV_KOTA_INWARD = 1 };
/* Kota Chakra at transit and birth UT JDs. Header: birth star (1-28,
 * Abhijit 22), birth pada (0 for Abhijit), Kota Swami and Kota Paala
 * (enum vv_body or VV_RAHU). Then five values for each graha in
 * Sun, Moon, Mars, Mercury, Jupiter, Venus, Saturn, Rahu, Ketu order:
 * transit star, slot (1-28 from birth star), ring, path and retrograde
 * flag. Retrograde grahas reverse the path. Nodes are mean nodes. */
VV_API int vv_kota_chakra(double jd, double birth, int mode, double out[49]);

/* Kalachakra dasha (BPHS 46, as P. V. R. Narasimha Rao works it) from the
 * Moon's sidereal nakshatra pada at birth (UT) with the ayanamsa mode.
 * Every pada names a run of nine signs; the savya nakshatras' padas form
 * one cycle of eight runs and the apasavya nakshatras' another, and the
 * dashas carry on through the cycle. Years: Mesha 7, Vrishabha 16,
 * Mithuna 9, Karka 21, Simha 5, Kanya 9, Tula 16, Vrishchika 7, Dhanu 10,
 * Makara 4, Kumbha 4, Meena 10. The first dasha starts before birth by the
 * part of the run the Moon has crossed. 30 periods as sign (1-12), UT
 * start and end; year_days 0 for 365.25. */
VV_API int vv_kalachakra_dasha(double birth, int mode, double year_days, double out[90]);
/* Antardashas of Kalachakra dasha number index (0-29, as vv_kalachakra_dasha
 * lists them): the nine signs of the cycle from the dasha's own, each its
 * share of the dasha by its years. Nine rows of sign, UT start and end. */
VV_API int vv_kalachakra_antardasha(double birth, int mode, double year_days, int index,
                                    double out[27]);

/* Varshaphala (Tajika annual horoscope) for a birth at a UT moment and site
 * and the completed age (0-150), cast for the site lat, lon (the birth
 * place or the residence), with an ayanamsa: the UT moment of the sidereal
 * solar return, the year's ascendant (degrees), Muntha sign (1-12, the
 * natal lagna sign advanced one sign a year) and its house from the
 * year's lagna; the five office-bearers as enum vv_body: Muntha lord,
 * birth lagna lord, year lagna lord, tri-rashi pati and dina-ratri pati
 * (lord of the Sun's sign by day, the Moon's by night); 1 for a day
 * return; 1 for Ikkabala (all seven planets in kendras and panapharas),
 * 1 for Induvara (all in apoklimas); then a 7 x 7 table, Sun to Saturn,
 * 1 for Ithasala and 2 for Isharaf between two planets in Tajika aspect by
 * sign, within half the sum of their deeptamshas (Sun 15, Moon 12, Mars 8,
 * Mercury 7, Jupiter 9, Venus 7, Saturn 9), the faster behind the slower
 * in degrees of the sign (Ithasala) or past it (Isharaf). The year lord
 * itself is chosen from the office-bearers by their strength, which is
 * left to the caller. */
VV_API int vv_varshphal(double birth, double birth_lat, double birth_lon, double lat,
                        double lon, int mode, int age, double out[61]);

/* The 36 Tajika sahams (sensitive points) of the chart cast for a UT
 * moment and site (the year's solar return from vv_varshphal), sidereal
 * longitudes with the ayanamsa mode, in the order Punya, Vidya, Yasas,
 * Mitra, Mahatmya, Asha, Samartha, Bhratri, Gaurava, Pitri, Rajya, Matri,
 * Putra, Jeeva, Karma, Roga, Kali, Sastra, Bandhu, Mrityu, Paradesa, Artha,
 * Paradara, Vanik, Karyasiddhi, Vivaha, Santapa, Sraddha, Preeti, Jadya,
 * Vyapara, Satru, Jalapatana, Bandhana, Apamrityu, Labha. Each is A - B + C
 * plus 30° when C does not fall from B onwards to A; most swap A and B in
 * a night chart (Tajika Neelakanthi; P. V. R. Narasimha Rao ch. 28). House
 * points are the ascendant degree carried to that sign. */
VV_API int vv_sahams(double jd, double lat, double lon, int mode, double out[36]);

/* Harsha bala of Sun, Moon, Mars, Mercury, Jupiter, Venus, Saturn, 0-20: 5 each for
 * the planet's house of joy (Sun 9, Moon 3, Mars 6, Mercury 1, Jupiter 11,
 * Venus 5, Saturn 12), its own or exaltation sign, a female planet (Moon,
 * Mercury, Venus, Saturn) in houses 1-3 or 7-9 or a male one in 4-6 or
 * 10-12, and a male planet by day or a female one by night. */
VV_API int vv_harsha_bala(double jd, double lat, double lon, int mode, double out[7]);

/* Pancha-vargiya bala of Sun, Moon, Mars, Mercury, Jupiter, Venus,
 * Saturn: seven rows of kshetra (30), uchcha (20, the distance from deep
 * debilitation / 9), hadda (15, Egyptian terms), drekkana (10) and
 * navamsha (5) bala and the total / 4 (0-20). A division gets its full
 * share when the planet rules it, 3/4 when the ruler is a natural friend,
 * 1/2 neutral and 1/4 enemy. */
VV_API int vv_pancha_vargiya_bala(double jd, double lat, double lon, int mode,
                                  double out[42]);

/* Bits of vv_tajik_yogas, for a pair of planets. */
enum vv_tajik_yoga {
    VV_ITHASALA = 1, VV_ISHARAPHA = 2, VV_NAKTA = 4, VV_YAMAYA = 8, VV_MANAHOO = 16,
    VV_KAMBOOLA = 32, VV_GAIRI_KAMBOOLA = 64, VV_KHALLASARA = 128, VV_RADDA = 256,
    VV_DUHPHALI_KUTTHA = 512, VV_DUTTHOTTHA_DAVIRA = 1024, VV_TAMBIRA = 2048,
    VV_KUTTHA = 4096, VV_DURUPHA = 8192
};

/* The sixteen Tajika yogas of a chart: 1 for Ikkavala (all seven planets
 * in kendras and panapharas), 1 for Induvara (all in apoklimas), then a
 * symmetric 7 x 7 table (Sun, Moon, Mars, Mercury, Jupiter, Venus, Saturn)
 * of enum vv_tajik_yoga bits for each pair. Ithasala and Isharapha as
 * vv_varshphal; Nakta and Yamaya, a pair not in aspect joined by a faster
 * or slower third planet in Ithasala with both; for an Ithasala pair,
 * Manahoo (Mars or Saturn joined to the faster planet by sign or a 4, 7 or
 * 10 aspect within orbs), Kamboola (the Moon in Ithasala with either),
 * Gairi-kamboola (the Moon void of course in its last degree, in Ithasala
 * with either from the next sign), Khallasara (the Moon void of course),
 * Radda (either combust, retrograde or debilitated), Duhphali-kuttha (the
 * slower in own or exaltation sign, the faster weak: debilitated, in an
 * enemy's sign, combust or retrograde), Dutthottha-davira (both weak, one
 * in Ithasala with a strong third), Kuttha (both strong or unafflicted in
 * kendras or panapharas, one in own or exaltation sign) and Durupha (both
 * weak or in houses 6, 8, 12); Tambira, no Ithasala yet but the faster
 * planet in the last degree of its sign forms one from the next sign. */
VV_API int vv_tajik_yogas(double jd, double lat, double lon, int mode, double out[51]);

/* Mudda (varsha Vimshottari) dasha of the year starting at annual (the
 * solar return from vv_varshphal) for a birth at UT moment birth: the
 * Vimshottari periods squeezed into one year of year_days (0 for 365.25),
 * from the natal Moon's nakshatra lord advanced one lord per completed
 * year, starting before the return by the part of the natal nakshatra
 * crossed. Nine rows of lord (enum vv_body, VV_RAHU, VV_KETU) and UT start
 * and end. */
VV_API int vv_mudda_dasha(double birth, double annual, int mode, double year_days,
                          double out[27]);
/* Antardashas of Mudda dasha number index (0-8): nine rows as above. */
VV_API int vv_mudda_antardasha(double birth, double annual, int mode, double year_days,
                               int index, double out[27]);

/* Patyayini dasha of the annual chart cast for a UT moment and site: the
 * seven planets and the ascendant (lord -1) ordered by their degrees in the
 * sign, each running for its gap to the one before (patyamsha) as a share
 * of the largest, over a year of year_days (0 for 365.25). Eight rows of
 * lord (enum vv_body or -1) and UT start and end. */
VV_API int vv_patyayini_dasha(double jd, double lat, double lon, int mode, double year_days,
                              double out[24]);
/* Antardashas of Patyayini dasha number index (0-7): the same eight lords
 * from the dasha's own, each its share. */
VV_API int vv_patyayini_antardasha(double jd, double lat, double lon, int mode,
                                   double year_days, int index, double out[24]);

/* --- Yogas --------------------------------------------------------------- */

/* Yogas of a chart at a UT moment and site with an ayanamsa, one value per
 * enum vv_yoga: 1 or 0, or for Raja (Parashari), Dhana, Neecha Bhanga and
 * the three Parivartanas the number of combinations found. Houses are
 * whole signs from the lagna and aspects Parashari graha drishti by sign;
 * natural benefics are Jupiter, Venus, Mercury and the waxing Moon. The
 * rules (BPHS, Phaladeepika) are stated in docs/YOGAS.md; the Nabhasa
 * yogas count the seven planets Sun to Saturn. */
#define VV_YOGA_COUNT 77
enum vv_yoga {
    VV_YOGA_RUCHAKA = 0, VV_YOGA_BHADRA, VV_YOGA_HAMSA, VV_YOGA_MALAVYA, VV_YOGA_SHASHA,
    VV_YOGA_SUNAPHA, VV_YOGA_ANAPHA, VV_YOGA_DURUDHARA, VV_YOGA_KEMADRUMA,
    VV_YOGA_KEMADRUMA_BHANGA, VV_YOGA_GAJAKESARI, VV_YOGA_ADHI, VV_YOGA_CHANDRA_MANGALA,
    VV_YOGA_SHAKATA, VV_YOGA_AMALA, VV_YOGA_VESI, VV_YOGA_VASI, VV_YOGA_UBHAYACHARI,
    VV_YOGA_BUDHA_ADITYA, VV_YOGA_GURU_CHANDALA, VV_YOGA_GRAHANA, VV_YOGA_SHRAPIT,
    VV_YOGA_ANGARAKA, VV_YOGA_KAAL_SARP, VV_YOGA_RAJA, VV_YOGA_YOGAKARAKA, VV_YOGA_DHANA,
    VV_YOGA_HARSHA, VV_YOGA_SARALA, VV_YOGA_VIMALA, VV_YOGA_NEECHA_BHANGA,
    VV_YOGA_MAHA_PARIVARTANA, VV_YOGA_KHALA_PARIVARTANA, VV_YOGA_DAINYA_PARIVARTANA,
    VV_YOGA_LAKSHMI, VV_YOGA_SHUBHA_KARTARI, VV_YOGA_PAPA_KARTARI, VV_YOGA_CHATUSSAGARA,
    VV_YOGA_MAHABHAGYA_MALE, VV_YOGA_MAHABHAGYA_FEMALE, VV_YOGA_SARASWATI, VV_YOGA_PARVATA,
    VV_YOGA_KAHALA, VV_YOGA_CHAMARA, VV_YOGA_SHANKHA, VV_YOGA_RAJJU, VV_YOGA_MUSALA,
    VV_YOGA_NALA, VV_YOGA_MALA, VV_YOGA_SARPA, VV_YOGA_GADA, VV_YOGA_SHAKATA_NABHASA,
    VV_YOGA_VIHAGA, VV_YOGA_SHRINGATAKA, VV_YOGA_HALA, VV_YOGA_VAJRA, VV_YOGA_YAVA,
    VV_YOGA_KAMALA, VV_YOGA_VAPI, VV_YOGA_YUPA, VV_YOGA_ISHU, VV_YOGA_SHAKTI, VV_YOGA_DANDA,
    VV_YOGA_NAUKA, VV_YOGA_KOOTA, VV_YOGA_CHHATRA, VV_YOGA_CHAPA, VV_YOGA_ARDHACHANDRA,
    VV_YOGA_CHAKRA, VV_YOGA_SAMUDRA, VV_YOGA_VALLAKI, VV_YOGA_DAAMA, VV_YOGA_PAASHA,
    VV_YOGA_KEDARA, VV_YOGA_SHOOLA, VV_YOGA_YUGA, VV_YOGA_GOLA
};
VV_API int vv_yogas(double jd, double lat, double lon, int mode, double out[77]);
/* English transliteration of a yoga's name (enum vv_yoga). */
VV_API int vv_yoga_name(int yoga, const char **name);

/* --- Muhurta search ------------------------------------------------------- */

/* Undertakings with a preset rule. */
enum vv_muhurta_kind {
    VV_MUHURTA_VIVAH = 1, VV_MUHURTA_GRIHA_PRAVESH, VV_MUHURTA_VAHAN, VV_MUHURTA_VYAPAR,
    VV_MUHURTA_NAMKARAN, VV_MUHURTA_MUNDAN
};
/* Doshas a rule can avoid, and other conditions (flags). */
enum vv_muhurta_flag {
    VV_AVOID_BHADRA = 1,       /* Vishti karana */
    VV_AVOID_RAHU_KAAL = 2,
    VV_AVOID_PANCHAK = 4,      /* Moon in Kumbha or Meena */
    VV_AVOID_KHARMAS = 8,      /* Sun in Dhanu or Meena */
    VV_AVOID_ASTA = 16,        /* Jupiter within 11 degrees of the Sun, Venus within
                                  10 (8 when retrograde) */
    VV_AVOID_CHATURMAS = 32,   /* Devshayani to Prabodhini Ekadashi */
    VV_LAGNA_SHUDDHI = 64,     /* no malefic in the 7th or 8th from the lagna, the
                                  Moon not in the 6th, 8th or 12th */
    VV_DAYTIME = 128,          /* between sunrise and sunset */
    VV_AVOID_ADHIK = 256       /* adhik (mala) masa */
};

/* The preset rule of an undertaking (enum vv_muhurta_kind), as allowed
 * nakshatras (bit n-1 for nakshatra n), tithis (bit t-1 for tithi 1-30),
 * varas (bit v-1, 1 Ravivara), lagna signs (bit s-1) and flags. The
 * presets follow Muhurta Chintamani as commonly applied: for example
 * Vivah allows Rohini, Mrigashira, Magha, Uttara Phalguni, Hasta, Swati,
 * Anuradha, Mula, Uttara Ashadha, Uttara Bhadrapada and Revati, tithis 2,
 * 3, 5, 7, 10, 11, 13 of either paksha, Monday, Wednesday, Thursday and
 * Friday, and avoids Bhadra, Kharmas, the setting of Jupiter or Venus,
 * Chaturmas and adhik masa, with lagna shuddhi. Traditions differ; pass a changed rule to
 * vv_muhurta_search. */
VV_API int vv_muhurta_preset(int kind, double out[5]);

/* Windows between UT moments start and end (at most 400 days apart) at a
 * site with an ayanamsa where every condition of the rule holds: up to 100
 * windows as UT start and end, NaN after the last. Varas run from sunrise;
 * the moment is sampled every 5 minutes and each change found to a second,
 * so windows shorter than 5 minutes can be missed. */
VV_API int vv_muhurta_search(double start, double end, double lat, double lon, int mode,
                             int nakshatras, int tithis, int varas, int lagnas, int flags,
                             double out[200]);

enum vv_bala_filter { VV_REQUIRE_TARABALA = 1, VV_REQUIRE_CHANDRABALA = 2 };

/* The same muhurta search with optional birth-relative filters. Supply a
 * one-based birth nakshatra or rashi for the corresponding filter. Pass
 * zero for an unused birth value. */
VV_API int vv_muhurta_search_bala(double start, double end, double lat, double lon, int mode,
                                  int nakshatras, int tithis, int varas, int lagnas, int flags,
                                  int birth_nak, int birth_rashi, int bala, double out[200]);

/* Paged vv_muhurta_search_bala with a sample interval of 10–300 seconds.
 * Shorter windows and gaps can be missed. Entries 0–199 are up to 100
 * UT start/end pairs padded with NaN. If out[200] is finite, call again
 * with it as start and the other inputs unchanged. NaN means complete.
 * A continuation may return no windows. Use 0,0,0 for no birth filters. */
VV_API int vv_muhurta_search_page(double start, double end, double lat, double lon, int mode,
                                     int nakshatras, int tithis, int varas, int lagnas, int flags,
                                     int birth_nak, int birth_rashi, int bala, int seconds, double out[201]);

/* --- Krishnamurti Paddhati ----------------------------------------------- */

/* Sign, star (nakshatra), sub and sub-sub lords of a sidereal longitude, as
 * enum vv_body or VV_RAHU / VV_KETU. Each nakshatra is divided among the
 * nine Vimshottari lords in proportion to their years from its own lord,
 * and each sub again the same way. */
VV_API int vv_kp_lords(double lon, double out[4]);

/* KP chart at a UT moment and site with an ayanamsa (normally
 * VV_KRISHNAMURTI): the twelve Placidus cusps, each as longitude and its
 * four lords (sign, star, sub, sub-sub), then the Sun, Moon, Mars, Mercury,
 * Jupiter, Venus, Saturn, Rahu and Ketu (true nodes) the same way; five
 * values each, 105 in all. */
VV_API int vv_kp_chart(double jd, double lat, double lon, int mode, double out[105]);

/* The four levels of KP significators of each house (Placidus cusps, true
 * nodes): planets in the star of occupants of the house, occupants,
 * planets in the star of the owner of the cusp's sign, and that owner;
 * four bit masks per house (bit 0 Sun, 1 Moon, 2 Mars, 3 Mercury,
 * 4 Jupiter, 5 Venus, 6 Saturn, 7 Rahu, 8 Ketu). The nodes' agency for
 * their sign lords and associates is left to the caller. */
VV_API int vv_kp_significators(double jd, double lat, double lon, int mode, double out[48]);

/* KP ruling planets of a UT moment and site: lord of the day (vara from
 * sunrise), the Moon's sign, star and sub lords, the lagna's sign, star and
 * sub lords, as enum vv_body or VV_RAHU / VV_KETU. */
VV_API int vv_kp_ruling_planets(double jd, double lat, double lon, int mode, double out[7]);

/* Start (sidereal degrees) of a KP horary number (1-249): the 243 subs from
 * 0 Aries, each sub that crosses a sign boundary counted twice. */
VV_API int vv_kp_horary_start(int number, double out[1]);

/* KP horary chart of a number (1-249) asked at a UT moment and site: the
 * number's degree as ascendant, then the twelve Placidus cusps for the
 * moment within the sidereal day around jd when that degree rises there
 * (the first cusp equal to the ascendant). Planets are taken at jd
 * (vv_kp_chart). */
VV_API int vv_kp_horary(int number, double jd, double lat, double lon, int mode,
                        double out[13]);

/* --- Shodashavarga strength, gochar, Sudarshan Chakra, Prashna ------------ */

/* Vimshopaka bala (BPHS 7) of Sun ... Saturn (traditional order) at a UT
 * moment with an ayanamsa: out of 20 in the Shadvarga, Saptavarga,
 * Dashavarga and Shodashavarga schemes (own or exaltation sign 20, then by
 * the compound relation with the varga sign's lord: great friend 18,
 * friend 15, neutral 10, enemy 7, great enemy 5), the number of Dashavarga
 * vargas in own or exaltation sign, and the Dashavarga amsha (2 Parijata,
 * 3 Uttama, 4 Gopura, 5 Simhasana, 6 Paravata, 7 Devaloka, 8 Brahmaloka,
 * 9 Airavata, 10 Sridhama; 0 below 2). Six values per planet. */
VV_API int vv_vimshopaka(double jd, int mode, double out[42]);

/* Transits of a body (enum vv_body, VV_RAHU or VV_KETU, mean nodes) over a
 * birth chart between UT moments start and end (at most 40 years): the
 * state at start, then every change of sidereal sign or nakshatra, up to
 * 50 entries of eight values: UT moment, sign (1-12), nakshatra (1-27),
 * house from the natal lagna and from the natal Moon (whole signs), the
 * body's own Ashtakavarga bindus in that sign (Sun to Saturn; NaN for the
 * others), the Sarvashtakavarga there, and the pada entered. NaN after the
 * last entry. */
VV_API int vv_gochar(double birth, double lat, double lon, int mode, int body, double start,
                     double end, double out[400]);

/* Sudarshan Chakra dasha at a UT moment for a birth: the sign (1-12) whose
 * year runs, counting one sign a year from the lagna, the Moon and the Sun
 * (completed tropical years), then the sign of the running month (twelve
 * equal months a year) from each. */
VV_API int vv_sudarshan(double birth, double lat, double lon, int mode, double jd,
                        double out[6]);

/* Prashna (horary) at a UT moment and site for a question about a house
 * (1-12): lagna sign, lagna lord (enum vv_body), the house's sign and lord
 * (karyesh), then the Tajika relation of lagna lord and karyesh, of the
 * Moon and karyesh, and of the Moon and lagna lord (1 Ithasala, applying;
 * 2 Isharaf, separating; 0 none; 3 the same planet), and the lagna lord's
 * house. KP horary charts: vv_kp_horary. */
VV_API int vv_prashna(double jd, double lat, double lon, int mode, int house, double out[8]);

/* --- Names and JSON ------------------------------------------------------- */

/* Naming syllable (namakshar) of a nakshatra pada (1-108, nakshatra-1)*4 +
 * pada, as in vv_avakahada): Roman spelling ("Chu" ... "Chi") or
 * Devanagari (UTF-8), after the swara tables of panchangas. */
VV_API int vv_namakshar(int pada, const char **text);
VV_API int vv_namakshar_devanagari(int pada, const char **text);

/* Nadi amsha (D150) of a sidereal longitude: the nadi number 1-150 (counted
 * forward in movable signs, back from the end in fixed signs, and from the
 * 76th in dual signs, the Chandra Kala Nadi count), 1 or 2 for its former
 * or latter half, and the sign (1-12). */
VV_API int vv_nadi_amsha(double lon, double out[3]);

/* A chart as one JSON document: moment, site, ayanamsa, lagna and the nine
 * grahas (longitude, sign, degree, nakshatra, pada, sign, star and sub lords,
 * house, speed, retrograde; true nodes), panchang (tithi, paksha,
 * nakshatra, yoga, karana, vara, sunrise, sunset), the Vimshottari dashas
 * running at the moment (five levels, for a birth chart those at birth) and
 * the yogas present. The text stays valid until the calling thread's next
 * call. */
VV_API int vv_chart_json(double jd, double lat, double lon, int mode, const char **json);

#if defined(__cplusplus)
}
#endif
#endif
