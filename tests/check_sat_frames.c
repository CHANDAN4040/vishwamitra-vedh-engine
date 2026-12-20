/* TEME to ITRS against the worked example of Vallado, Crawford, Hujsak
 * and Kelso, "Revisiting Spacetrack Report #3", AIAA 2006-6753 Rev 2,
 * Appendix C: 2004 April 6, 07:51:28.386009 UTC, UT1 - UTC -0.4399619 s,
 * xp -0.140682", yp 0.333309", LOD 1.5563 ms; and against ERFA 2.0.1.5
 * (gmst82, pom00 with sp00) for the same inputs. The published figures
 * stand 8.6 mm (0.2 mas of GMST) from IAU 1982 GMST as SOFA evaluates it
 * at that UT1, so they are met to 1 cm and ERFA to 1 micrometre. */
#include "internal.h"
#include <math.h>
#include <stdio.h>

int main(void) {
    const double teme[6] = {5094.18016210, 6127.64465950, 6380.34453270,
                            -4.746131487, 0.785818041, 5.531931288};
    const double want[6] = {-1033.4793830, 7901.2952754, 6380.3565958,
                            -3.225636520, -2.872451450, 5.531924446};
    const double erfa[6] = {-1033.4793915834407, 7901.295274270811, 6380.3565957511255,
                            -3.2256365169412424, -2.8724514528564185, 5.531924446303695};
    double day;
    if (vv_julday(2004, 4, 6, 0, VV_GREGORIAN_CALENDAR, &day)) return 1;
    const double utc = (7 * 3600 + 51 * 60 + 28.386009) / 86400;
    const double ut1 = utc - 0.4399619 / 86400, tt = day + utc + (32 + 32.184) / 86400;
    double out[6];
    vv_sat_teme_to_itrs_with(day, ut1, tt, -0.140682, 0.333309, 0.0015563, teme, out);
    double dr = 0, dv = 0, er = 0, ev = 0;
    for (int i = 0; i < 3; ++i) {
        dr = fmax(dr, fabs(out[i] - want[i]));
        dv = fmax(dv, fabs(out[i + 3] - want[i + 3]));
        er = fmax(er, fabs(out[i] - erfa[i]));
        ev = fmax(ev, fabs(out[i + 3] - erfa[i + 3]));
    }
    printf("TEME->ITRF: Vallado %.3g km %.3g km/s; ERFA %.3g km %.3g km/s\n", dr, dv, er, ev);
    return dr < 1e-5 && dv < 1e-8 && er < 1e-9 && ev < 1e-12 ? 0 : 2;
}
