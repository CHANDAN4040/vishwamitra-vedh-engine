/* The precession matrix interpolated between whole TT days (phase 13)
 * against the exact one: within 1e-13 over 1000-3000, continuous at the
 * day boundaries, and orthonormal (to 5e-13, as the exact matrix). */
#include "internal.h"
#include <math.h>
#include <stdio.h>

static double max_diff(double a[3][3], double b[3][3]) {
    double w = 0;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) w = fmax(w, fabs(a[i][j] - b[i][j]));
    return w;
}

int main(void) {
    double worst = 0, jump = 0, ortho = 0;
    unsigned long s = 12345;
    for (int n = 0; n < 200000; ++n) {
        s = s * 6364136223846793005UL + 1442695040888963407UL;
        const double t = -10 + 20 * (double)(s >> 11) / 9007199254740992.0;   /* 1000-3000 */
        double a[3][3], b[3][3];
        vv_precession_matrix(t, a);
        vv_precession_matrix_exact(t, b);
        worst = fmax(worst, max_diff(a, b));
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) {
                const double d = a[0][i] * a[0][j] + a[1][i] * a[1][j] + a[2][i] * a[2][j];
                ortho = fmax(ortho, fabs(d - (i == j)));
            }
        /* Either side of a day boundary. */
        const double k = floor(t * 36525);
        double l[3][3], r[3][3];
        vv_precession_matrix((k - 1e-9) / 36525, l);
        vv_precession_matrix((k + 1e-9) / 36525, r);
        jump = fmax(jump, max_diff(l, r));
    }
    printf("precession: interpolated %.2g from exact, %.2g across days, orthonormal %.2g\n", worst,
           jump, ortho);
    return worst < 1e-13 && jump < 1e-13 && ortho < 5e-13 ? 0 : 1;   /* the exact matrix itself is orthonormal to about 1e-13 */
}
