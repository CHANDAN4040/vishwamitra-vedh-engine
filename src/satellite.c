/* Earth satellites from NORAD two-line elements (TLE) with SGP4.
 *
 * SGP4 and SDP4 after Spacetrack Report #3 as revised by Vallado,
 * Crawford, Hujsak and Kelso (2006), WGS-72 constants, "improved" mode.
 * Deep-space orbits (SDP4: GPS, geostationary, Molniya) with the lunar-solar
 * periodics and the 12- and 24-hour resonances. Positions are in the TEME frame of the TLE; the
 * two-line observer functions rotate them to the Earth with Greenwich mean
 * sidereal time (IAU 1982) at UTC, ignoring polar motion. The text API at
 * the end (vv_sat_*) adds OMM, UT1, polar motion, the GCRS, refraction,
 * light time and a conical shadow. */
#include "internal.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TWO_PI (2 * VV_PI)
/* WGS-72 */
static const double mu = 398600.8, re = 6378.135;
static const double j2 = 0.001082616, j3 = -0.00000253881, j4 = -0.00000165597;

typedef struct {
    double epoch;      /* JD (UTC) */
    double bstar, inclo, nodeo, ecco, argpo, mo, no;   /* no: un-Kozai after init */
    double kozai;      /* mean motion as given, rad/min */
    int isimp, deep, irez;
    double xke, gsto, t;
    double aycof, con41, cc1, cc4, cc5, d2, d3, d4, delmo, eta, argpdot, omgcof, sinmao,
        t2cof, t3cof, t4cof, t5cof, x1mth2, x7thm1, mdot, nodedot, xlcof, xmcof, nodecf;
    /* deep space */
    double e3, ee2, peo, pgho, pho, pinco, plo, se2, se3, sgh2, sgh3, sgh4, sh2, sh3, si2, si3,
        sl2, sl3, sl4, xgh2, xgh3, xgh4, xh2, xh3, xi2, xi3, xl2, xl3, xl4, zmol, zmos;
    double atime, d2201, d2211, d3210, d3222, d4410, d4422, d5220, d5232, d5421, d5433, dedt,
        didt, dmdt, dnodt, domdt, del1, del2, del3, xfact, xlamo, xli, xni;
} sat;

/* Python-style modulo (result has the sign of the divisor), as in the
 * reference implementation. */
static double pmod(double x, double m) {
    const double r = fmod(x, m);
    return r < 0 ? r + m : r;
}

/* Parse a fixed-width TLE field into a double. */
static double field(const char *line, int from, int to) {
    char buf[32];
    int n = 0;
    for (int i = from - 1; i < to && line[i]; ++i)
        if (!isspace((unsigned char)line[i])) buf[n++] = line[i];
    buf[n] = 0;
    return n ? atof(buf) : 0;
}

/* Fields with an implied decimal point and exponent, such as " 28098-4". */
static double implied(const char *line, int from, int to) {
    char buf[32];
    int n = 0, sign = 1;
    for (int i = from - 1; i < to && line[i]; ++i) {
        const char c = line[i];
        if (c == ' ') continue;
        buf[n++] = c;
    }
    buf[n] = 0;
    if (!n) return 0;
    const char *p = buf;
    if (*p == '-') { sign = -1; ++p; }
    else if (*p == '+') ++p;
    char mant[24];
    int m = 0;
    while (*p && *p != '-' && *p != '+' && m < 20) mant[m++] = *p++;
    mant[m] = 0;
    const int exponent = *p ? atoi(p) : 0;
    return sign * atof(mant) * pow(10, -m) * pow(10, exponent);
}

static int checksum_ok(const char *line) {
    int sum = 0;
    for (int i = 0; i < 68; ++i) {
        const char c = line[i];
        if (isdigit((unsigned char)c)) sum += c - '0';
        else if (c == '-') sum += 1;
    }
    return isdigit((unsigned char)line[68]) && sum % 10 == line[68] - '0';
}

static int parse(const char *l1, const char *l2, sat *s) {
    if (!l1 || !l2 || strlen(l1) < 69 || strlen(l2) < 69 || l1[0] != '1' || l2[0] != '2' ||
        !checksum_ok(l1) || !checksum_ok(l2))
        return VV_INVALID;
    memset(s, 0, sizeof *s);
    const double yy_field = field(l1, 19, 20), day = field(l1, 21, 32);
    /* Fields are read with atof, which also takes "1e300" or "nan": keep
     * the epoch to a real day of a real year. */
    if (!(yy_field >= 0 && yy_field <= 99) || !(day >= 0 && day < 367)) return VV_INVALID;
    const int yy = (int)yy_field;
    const int year = yy < 57 ? 2000 + yy : 1900 + yy;
    double jan1;
    if (vv_julday(year, 1, 1, 0, VV_GREGORIAN_CALENDAR, &jan1)) return VV_INVALID;
    s->epoch = jan1 - 1 + day;
    s->bstar = implied(l1, 54, 61);
    s->inclo = field(l2, 9, 16) * VV_RAD;
    s->nodeo = field(l2, 18, 25) * VV_RAD;
    char ecc[16] = "0.";
    memcpy(ecc + 2, l2 + 26, 7);
    ecc[9] = 0;
    s->ecco = atof(ecc);
    s->argpo = field(l2, 35, 42) * VV_RAD;
    s->mo = field(l2, 44, 51) * VV_RAD;
    s->no = s->kozai = field(l2, 53, 63) * TWO_PI / 1440;   /* rad/min (Kozai) */
    if (!(s->no > 0) || !isfinite(s->no) || !(s->ecco >= 0 && s->ecco < 1) ||
        !isfinite(s->bstar) || !isfinite(s->inclo) || !isfinite(s->nodeo) ||
        !isfinite(s->argpo) || !isfinite(s->mo))
        return VV_INVALID;
    return VV_OK;
}

/* Greenwich mean sidereal time (IAU 1982), radians. */
static double gmst(double jd) {
    const double t = (jd - VV_J2000) / 36525;
    double g = -6.2e-6 * t * t * t + 0.093104 * t * t + (876600.0 * 3600 + 8640184.812866) * t +
               67310.54841;
    g = fmod(g * VV_RAD / 240, TWO_PI);
    return g < 0 ? g + TWO_PI : g;
}

/* --- Deep space (SDP4): lunar-solar periodics and resonances. Ported from
 * Vallado's reference code (via python-sgp4, MIT licence). */

static void dpper(const sat *s, int init, double *ep, double *inclp, double *nodep,
                  double *argpp, double *mp) {
    const double zns = 1.19459e-5, zes = 0.01675, znl = 1.5835218e-4, zel = 0.05490;
    double zm = init ? s->zmos : s->zmos + zns * s->t;
    double zf = zm + 2 * zes * sin(zm), sinzf = sin(zf);
    double f2 = 0.5 * sinzf * sinzf - 0.25, f3 = -0.5 * sinzf * cos(zf);
    const double ses = s->se2 * f2 + s->se3 * f3, sis = s->si2 * f2 + s->si3 * f3;
    const double sls = s->sl2 * f2 + s->sl3 * f3 + s->sl4 * sinzf;
    const double sghs = s->sgh2 * f2 + s->sgh3 * f3 + s->sgh4 * sinzf;
    const double shs = s->sh2 * f2 + s->sh3 * f3;
    zm = init ? s->zmol : s->zmol + znl * s->t;
    zf = zm + 2 * zel * sin(zm);
    sinzf = sin(zf);
    f2 = 0.5 * sinzf * sinzf - 0.25;
    f3 = -0.5 * sinzf * cos(zf);
    const double sel = s->ee2 * f2 + s->e3 * f3, sil = s->xi2 * f2 + s->xi3 * f3;
    const double sll = s->xl2 * f2 + s->xl3 * f3 + s->xl4 * sinzf;
    const double sghl = s->xgh2 * f2 + s->xgh3 * f3 + s->xgh4 * sinzf;
    const double shll = s->xh2 * f2 + s->xh3 * f3;
    double pe = ses + sel, pinc = sis + sil, pl = sls + sll, pgh = sghs + sghl, ph = shs + shll;
    if (init) return;
    pe -= s->peo;
    pinc -= s->pinco;
    pl -= s->plo;
    pgh -= s->pgho;
    ph -= s->pho;
    *inclp += pinc;
    *ep += pe;
    const double sinip = sin(*inclp), cosip = cos(*inclp);
    if (*inclp >= 0.2) {
        ph /= sinip;
        pgh -= cosip * ph;
        *argpp += pgh;
        *nodep += ph;
        *mp += pl;
    } else {
        /* Lyddane modification. */
        const double sinop = sin(*nodep), cosop = cos(*nodep);
        double alfdp = sinip * sinop, betdp = sinip * cosop;
        const double dalf = ph * cosop + pinc * cosip * sinop;
        const double dbet = -ph * sinop + pinc * cosip * cosop;
        alfdp += dalf;
        betdp += dbet;
        *nodep = *nodep >= 0 ? fmod(*nodep, TWO_PI) : -fmod(-*nodep, TWO_PI);
        const double xls = *mp + *argpp + pl + pgh + (cosip - pinc * sinip) * *nodep;
        const double xnoh = *nodep;
        *nodep = atan2(alfdp, betdp);
        if (fabs(xnoh - *nodep) > VV_PI) *nodep += *nodep < xnoh ? TWO_PI : -TWO_PI;
        *mp += pl;
        *argpp = xls - *mp - cosip * *nodep;
    }
}

typedef struct {
    double snodm, cnodm, sinim, cosim, sinomm, cosomm, day, em, emsq, gam, rtemsq;
    double s1, s2, s3, s4, s5, s6, s7, ss1, ss2, ss3, ss4, ss5, ss6, ss7;
    double sz1, sz2, sz3, sz11, sz12, sz13, sz21, sz22, sz23, sz31, sz32, sz33;
    double z1, z2, z3, z11, z12, z13, z21, z22, z23, z31, z32, z33, nm;
} dscom_out;

static void dscom(double epoch, double ep, double argpp, double tc, double inclp, double nodep,
                  double np, sat *s, dscom_out *o) {
    const double zes = 0.01675, zel = 0.05490, c1ss = 2.9864797e-6, c1l = 4.7968065e-7;
    const double zsinis = 0.39785416, zcosis = 0.91744867, zcosgs = 0.1945905;
    const double zsings = -0.98088458;
    o->nm = np;
    o->em = ep;
    o->snodm = sin(nodep);
    o->cnodm = cos(nodep);
    o->sinomm = sin(argpp);
    o->cosomm = cos(argpp);
    o->sinim = sin(inclp);
    o->cosim = cos(inclp);
    o->emsq = o->em * o->em;
    const double betasq = 1 - o->emsq;
    o->rtemsq = sqrt(betasq);
    s->peo = s->pinco = s->plo = s->pgho = s->pho = 0;
    o->day = epoch + 18261.5 + tc / 1440;
    const double xnodce = pmod(4.5236020 - 9.2422029e-4 * o->day, TWO_PI);
    const double stem = sin(xnodce), ctem = cos(xnodce);
    const double zcosil = 0.91375164 - 0.03568096 * ctem;
    const double zsinil = sqrt(1 - zcosil * zcosil);
    const double zsinhl = 0.089683511 * stem / zsinil;
    const double zcoshl = sqrt(1 - zsinhl * zsinhl);
    o->gam = 5.8351514 + 0.0019443680 * o->day;
    double zx = 0.39785416 * stem / zsinil;
    const double zy = zcoshl * ctem + 0.91744867 * zsinhl * stem;
    zx = atan2(zx, zy);
    zx = o->gam + zx - xnodce;
    const double zcosgl = cos(zx), zsingl = sin(zx);
    double zcosg = zcosgs, zsing = zsings, zcosi = zcosis, zsini = zsinis;
    double zcosh = o->cnodm, zsinh = o->snodm, cc = c1ss;
    const double xnoi = 1 / o->nm;
    for (int lsflg = 1; lsflg <= 2; ++lsflg) {
        const double a1 = zcosg * zcosh + zsing * zcosi * zsinh;
        const double a3 = -zsing * zcosh + zcosg * zcosi * zsinh;
        const double a7 = -zcosg * zsinh + zsing * zcosi * zcosh;
        const double a8 = zsing * zsini;
        const double a9 = zsing * zsinh + zcosg * zcosi * zcosh;
        const double a10 = zcosg * zsini;
        const double a2 = o->cosim * a7 + o->sinim * a8;
        const double a4 = o->cosim * a9 + o->sinim * a10;
        const double a5 = -o->sinim * a7 + o->cosim * a8;
        const double a6 = -o->sinim * a9 + o->cosim * a10;
        const double x1 = a1 * o->cosomm + a2 * o->sinomm;
        const double x2 = a3 * o->cosomm + a4 * o->sinomm;
        const double x3 = -a1 * o->sinomm + a2 * o->cosomm;
        const double x4 = -a3 * o->sinomm + a4 * o->cosomm;
        const double x5 = a5 * o->sinomm, x6 = a6 * o->sinomm;
        const double x7 = a5 * o->cosomm, x8 = a6 * o->cosomm;
        o->z31 = 12 * x1 * x1 - 3 * x3 * x3;
        o->z32 = 24 * x1 * x2 - 6 * x3 * x4;
        o->z33 = 12 * x2 * x2 - 3 * x4 * x4;
        o->z1 = 3 * (a1 * a1 + a2 * a2) + o->z31 * o->emsq;
        o->z2 = 6 * (a1 * a3 + a2 * a4) + o->z32 * o->emsq;
        o->z3 = 3 * (a3 * a3 + a4 * a4) + o->z33 * o->emsq;
        o->z11 = -6 * a1 * a5 + o->emsq * (-24 * x1 * x7 - 6 * x3 * x5);
        o->z12 = -6 * (a1 * a6 + a3 * a5) +
                 o->emsq * (-24 * (x2 * x7 + x1 * x8) - 6 * (x3 * x6 + x4 * x5));
        o->z13 = -6 * a3 * a6 + o->emsq * (-24 * x2 * x8 - 6 * x4 * x6);
        o->z21 = 6 * a2 * a5 + o->emsq * (24 * x1 * x5 - 6 * x3 * x7);
        o->z22 = 6 * (a4 * a5 + a2 * a6) +
                 o->emsq * (24 * (x2 * x5 + x1 * x6) - 6 * (x4 * x7 + x3 * x8));
        o->z23 = 6 * a4 * a6 + o->emsq * (24 * x2 * x6 - 6 * x4 * x8);
        o->z1 = o->z1 + o->z1 + betasq * o->z31;
        o->z2 = o->z2 + o->z2 + betasq * o->z32;
        o->z3 = o->z3 + o->z3 + betasq * o->z33;
        o->s3 = cc * xnoi;
        o->s2 = -0.5 * o->s3 / o->rtemsq;
        o->s4 = o->s3 * o->rtemsq;
        o->s1 = -15 * o->em * o->s4;
        o->s5 = x1 * x3 + x2 * x4;
        o->s6 = x2 * x3 + x1 * x4;
        o->s7 = x2 * x4 - x1 * x3;
        if (lsflg == 1) {
            o->ss1 = o->s1; o->ss2 = o->s2; o->ss3 = o->s3; o->ss4 = o->s4;
            o->ss5 = o->s5; o->ss6 = o->s6; o->ss7 = o->s7;
            o->sz1 = o->z1; o->sz2 = o->z2; o->sz3 = o->z3;
            o->sz11 = o->z11; o->sz12 = o->z12; o->sz13 = o->z13;
            o->sz21 = o->z21; o->sz22 = o->z22; o->sz23 = o->z23;
            o->sz31 = o->z31; o->sz32 = o->z32; o->sz33 = o->z33;
            zcosg = zcosgl;
            zsing = zsingl;
            zcosi = zcosil;
            zsini = zsinil;
            zcosh = zcoshl * o->cnodm + zsinhl * o->snodm;
            zsinh = o->snodm * zcoshl - o->cnodm * zsinhl;
            cc = c1l;
        }
    }
    s->zmol = pmod(4.7199672 + 0.22997150 * o->day - o->gam, TWO_PI);
    s->zmos = pmod(6.2565837 + 0.017201977 * o->day, TWO_PI);
    s->se2 = 2 * o->ss1 * o->ss6;
    s->se3 = 2 * o->ss1 * o->ss7;
    s->si2 = 2 * o->ss2 * o->sz12;
    s->si3 = 2 * o->ss2 * (o->sz13 - o->sz11);
    s->sl2 = -2 * o->ss3 * o->sz2;
    s->sl3 = -2 * o->ss3 * (o->sz3 - o->sz1);
    s->sl4 = -2 * o->ss3 * (-21 - 9 * o->emsq) * zes;
    s->sgh2 = 2 * o->ss4 * o->sz32;
    s->sgh3 = 2 * o->ss4 * (o->sz33 - o->sz31);
    s->sgh4 = -18 * o->ss4 * zes;
    s->sh2 = -2 * o->ss2 * o->sz22;
    s->sh3 = -2 * o->ss2 * (o->sz23 - o->sz21);
    s->ee2 = 2 * o->s1 * o->s6;
    s->e3 = 2 * o->s1 * o->s7;
    s->xi2 = 2 * o->s2 * o->z12;
    s->xi3 = 2 * o->s2 * (o->z13 - o->z11);
    s->xl2 = -2 * o->s3 * o->z2;
    s->xl3 = -2 * o->s3 * (o->z3 - o->z1);
    s->xl4 = -2 * o->s3 * (-21 - 9 * o->emsq) * zel;
    s->xgh2 = 2 * o->s4 * o->z32;
    s->xgh3 = 2 * o->s4 * (o->z33 - o->z31);
    s->xgh4 = -18 * o->s4 * zel;
    s->xh2 = -2 * o->s2 * o->z22;
    s->xh3 = -2 * o->s2 * (o->z23 - o->z21);
}

static const double rptim = 4.37526908801129966e-3;

static void dsinit(sat *s, const dscom_out *o, double xpidot, double eccsq, double *em,
                   double *argpm, double *inclm, double *mm, double *nm, double *nodem) {
    const double q22 = 1.7891679e-6, q31 = 2.1460748e-6, q33 = 2.2123015e-7;
    const double root22 = 1.7891679e-6, root44 = 7.3636953e-9, root54 = 2.1765803e-9;
    const double root32 = 3.7393792e-7, root52 = 1.1428639e-7, x2o3 = 2.0 / 3;
    const double znl = 1.5835218e-4, zns = 1.19459e-5;
    const double cosim = o->cosim, sinim = o->sinim, t = s->t, tc = 0;
    double emsq = o->emsq;
    s->irez = 0;
    if (*nm > 0.0034906585 && *nm < 0.0052359877) s->irez = 1;
    if (*nm >= 8.26e-3 && *nm <= 9.24e-3 && *em >= 0.5) s->irez = 2;
    const double ses = o->ss1 * zns * o->ss5;
    const double sis = o->ss2 * zns * (o->sz11 + o->sz13);
    const double sls = -zns * o->ss3 * (o->sz1 + o->sz3 - 14 - 6 * emsq);
    const double sghs = o->ss4 * zns * (o->sz31 + o->sz33 - 6);
    double shs = -zns * o->ss2 * (o->sz21 + o->sz23);
    if (*inclm < 5.2359877e-2 || *inclm > VV_PI - 5.2359877e-2) shs = 0;
    if (sinim != 0) shs /= sinim;
    const double sgs = sghs - cosim * shs;
    s->dedt = ses + o->s1 * znl * o->s5;
    s->didt = sis + o->s2 * znl * (o->z11 + o->z13);
    s->dmdt = sls - znl * o->s3 * (o->z1 + o->z3 - 14 - 6 * emsq);
    const double sghl = o->s4 * znl * (o->z31 + o->z33 - 6);
    double shll = -znl * o->s2 * (o->z21 + o->z23);
    if (*inclm < 5.2359877e-2 || *inclm > VV_PI - 5.2359877e-2) shll = 0;
    s->domdt = sgs + sghl;
    s->dnodt = shs;
    if (sinim != 0) {
        s->domdt -= cosim / sinim * shll;
        s->dnodt += shll / sinim;
    }
    const double dndt = 0;
    const double theta = pmod(s->gsto + tc * rptim, TWO_PI);
    *em += s->dedt * t;
    *inclm += s->didt * t;
    *argpm += s->domdt * t;
    *nodem += s->dnodt * t;
    *mm += s->dmdt * t;
    if (s->irez == 0) return;
    const double aonv = pow(*nm / s->xke, x2o3);
    if (s->irez == 2) {
        const double cosisq = cosim * cosim, emo = *em, emsqo = emsq;
        const double e = s->ecco;
        emsq = eccsq;
        const double eoc = e * emsq;
        const double g201 = -0.306 - (e - 0.64) * 0.440;
        double g211, g310, g322, g410, g422, g520, g521, g532, g533;
        if (e <= 0.65) {
            g211 = 3.616 - 13.2470 * e + 16.2900 * emsq;
            g310 = -19.302 + 117.3900 * e - 228.4190 * emsq + 156.5910 * eoc;
            g322 = -18.9068 + 109.7927 * e - 214.6334 * emsq + 146.5816 * eoc;
            g410 = -41.122 + 242.6940 * e - 471.0940 * emsq + 313.9530 * eoc;
            g422 = -146.407 + 841.8800 * e - 1629.014 * emsq + 1083.4350 * eoc;
            g520 = -532.114 + 3017.977 * e - 5740.032 * emsq + 3708.2760 * eoc;
        } else {
            g211 = -72.099 + 331.819 * e - 508.738 * emsq + 266.724 * eoc;
            g310 = -346.844 + 1582.851 * e - 2415.925 * emsq + 1246.113 * eoc;
            g322 = -342.585 + 1554.908 * e - 2366.899 * emsq + 1215.972 * eoc;
            g410 = -1052.797 + 4758.686 * e - 7193.992 * emsq + 3651.957 * eoc;
            g422 = -3581.690 + 16178.110 * e - 24462.770 * emsq + 12422.520 * eoc;
            if (e > 0.715) g520 = -5149.66 + 29936.92 * e - 54087.36 * emsq + 31324.56 * eoc;
            else g520 = 1464.74 - 4664.75 * e + 3763.64 * emsq;
        }
        if (e < 0.7) {
            g533 = -919.22770 + 4988.6100 * e - 9064.7700 * emsq + 5542.21 * eoc;
            g521 = -822.71072 + 4568.6173 * e - 8491.4146 * emsq + 5337.524 * eoc;
            g532 = -853.66600 + 4690.2500 * e - 8624.7700 * emsq + 5341.4 * eoc;
        } else {
            g533 = -37995.780 + 161616.52 * e - 229838.20 * emsq + 109377.94 * eoc;
            g521 = -51752.104 + 218913.95 * e - 309468.16 * emsq + 146349.42 * eoc;
            g532 = -40023.880 + 170470.89 * e - 242699.48 * emsq + 115605.82 * eoc;
        }
        const double sini2 = sinim * sinim;
        const double f220 = 0.75 * (1 + 2 * cosim + cosisq);
        const double f221 = 1.5 * sini2;
        const double f321 = 1.875 * sinim * (1 - 2 * cosim - 3 * cosisq);
        const double f322 = -1.875 * sinim * (1 + 2 * cosim - 3 * cosisq);
        const double f441 = 35 * sini2 * f220;
        const double f442 = 39.3750 * sini2 * sini2;
        const double f522 = 9.84375 * sinim * (sini2 * (1 - 2 * cosim - 5 * cosisq) +
                                               0.33333333 * (-2 + 4 * cosim + 6 * cosisq));
        const double f523 = sinim * (4.92187512 * sini2 * (-2 - 4 * cosim + 10 * cosisq) +
                                     6.56250012 * (1 + 2 * cosim - 3 * cosisq));
        const double f542 = 29.53125 * sinim *
                            (2 - 8 * cosim + cosisq * (-12 + 8 * cosim + 10 * cosisq));
        const double f543 = 29.53125 * sinim *
                            (-2 - 8 * cosim + cosisq * (12 + 8 * cosim - 10 * cosisq));
        const double xno2 = *nm * *nm, ainv2 = aonv * aonv;
        double temp1 = 3 * xno2 * ainv2, temp = temp1 * root22;
        s->d2201 = temp * f220 * g201;
        s->d2211 = temp * f221 * g211;
        temp1 *= aonv;
        temp = temp1 * root32;
        s->d3210 = temp * f321 * g310;
        s->d3222 = temp * f322 * g322;
        temp1 *= aonv;
        temp = 2 * temp1 * root44;
        s->d4410 = temp * f441 * g410;
        s->d4422 = temp * f442 * g422;
        temp1 *= aonv;
        temp = temp1 * root52;
        s->d5220 = temp * f522 * g520;
        s->d5232 = temp * f523 * g532;
        temp = 2 * temp1 * root54;
        s->d5421 = temp * f542 * g521;
        s->d5433 = temp * f543 * g533;
        s->xlamo = pmod(s->mo + s->nodeo + s->nodeo - theta - theta, TWO_PI);
        s->xfact = s->mdot + s->dmdt + 2 * (s->nodedot + s->dnodt - rptim) - s->no;
        *em = emo;
        emsq = emsqo;
    }
    if (s->irez == 1) {
        const double g200 = 1 + emsq * (-2.5 + 0.8125 * emsq);
        const double g310 = 1 + 2 * emsq;
        const double g300 = 1 + emsq * (-6 + 6.60937 * emsq);
        const double f220 = 0.75 * (1 + cosim) * (1 + cosim);
        const double f311 = 0.9375 * sinim * sinim * (1 + 3 * cosim) - 0.75 * (1 + cosim);
        double f330 = 1 + cosim;
        f330 = 1.875 * f330 * f330 * f330;
        s->del1 = 3 * *nm * *nm * aonv * aonv;
        s->del2 = 2 * s->del1 * f220 * g200 * q22;
        s->del3 = 3 * s->del1 * f330 * g300 * q33 * aonv;
        s->del1 = s->del1 * f311 * g310 * q31 * aonv;
        s->xlamo = pmod(s->mo + s->nodeo + s->argpo - theta, TWO_PI);
        s->xfact = s->mdot + xpidot - rptim + s->dmdt + s->domdt + s->dnodt - s->no;
    }
    s->xli = s->xlamo;
    s->xni = s->no;
    s->atime = 0;
    *nm = s->no + dndt;
}

/* Resonance integration; s->atime, xli and xni carry state between calls. */
static void dspace(sat *s, double t, double *em, double *argpm, double *inclm, double *mm,
                   double *nodem, double *nm) {
    const double fasx2 = 0.13130908, fasx4 = 2.8843198, fasx6 = 0.37448087;
    const double g22 = 5.7686396, g32 = 0.95240898, g44 = 1.8014998, g52 = 1.0508330;
    const double g54 = 4.4108898, stepp = 720, stepn = -720, step2 = 259200;
    const double tc = t;
    const double theta = pmod(s->gsto + tc * rptim, TWO_PI);
    *em += s->dedt * t;
    *inclm += s->didt * t;
    *argpm += s->domdt * t;
    *nodem += s->dnodt * t;
    *mm += s->dmdt * t;
    if (s->irez == 0) return;
    double ft = 0, xndt = 0, xldot = 0, xnddt = 0;
    if (s->atime == 0 || t * s->atime <= 0 || fabs(t) < fabs(s->atime)) {
        s->atime = 0;
        s->xni = s->no;
        s->xli = s->xlamo;
    }
    const double delt = t > 0 ? stepp : stepn;
    for (;;) {
        const double xli = s->xli, xni = s->xni;
        if (s->irez != 2) {
            xndt = s->del1 * sin(xli - fasx2) + s->del2 * sin(2 * (xli - fasx4)) +
                   s->del3 * sin(3 * (xli - fasx6));
            xldot = xni + s->xfact;
            xnddt = s->del1 * cos(xli - fasx2) + 2 * s->del2 * cos(2 * (xli - fasx4)) +
                    3 * s->del3 * cos(3 * (xli - fasx6));
            xnddt *= xldot;
        } else {
            const double xomi = s->argpo + s->argpdot * s->atime;
            const double x2omi = xomi + xomi, x2li = xli + xli;
            xndt = s->d2201 * sin(x2omi + xli - g22) + s->d2211 * sin(xli - g22) +
                   s->d3210 * sin(xomi + xli - g32) + s->d3222 * sin(-xomi + xli - g32) +
                   s->d4410 * sin(x2omi + x2li - g44) + s->d4422 * sin(x2li - g44) +
                   s->d5220 * sin(xomi + xli - g52) + s->d5232 * sin(-xomi + xli - g52) +
                   s->d5421 * sin(xomi + x2li - g54) + s->d5433 * sin(-xomi + x2li - g54);
            xldot = xni + s->xfact;
            xnddt = s->d2201 * cos(x2omi + xli - g22) + s->d2211 * cos(xli - g22) +
                    s->d3210 * cos(xomi + xli - g32) + s->d3222 * cos(-xomi + xli - g32) +
                    s->d5220 * cos(xomi + xli - g52) + s->d5232 * cos(-xomi + xli - g52) +
                    2 * (s->d4410 * cos(x2omi + x2li - g44) + s->d4422 * cos(x2li - g44) +
                         s->d5421 * cos(xomi + x2li - g54) + s->d5433 * cos(-xomi + x2li - g54));
            xnddt *= xldot;
        }
        if (fabs(t - s->atime) >= stepp) {
            s->xli = xli + xldot * delt + xndt * step2;
            s->xni = xni + xndt * delt + xnddt * step2;
            s->atime += delt;
        } else {
            ft = t - s->atime;
            break;
        }
    }
    *nm = s->xni + xndt * ft + xnddt * ft * ft * 0.5;
    const double xl = s->xli + xldot * ft + xndt * ft * ft * 0.5;
    if (s->irez != 1) *mm = xl - 2 * *nodem + 2 * theta;
    else *mm = xl - *nodem - *argpm + theta;
    *nm = s->no + (*nm - s->no);
}

static int propagate(sat *s, double t, double r[3], double v[3]);

static int init(sat *s) {
    const double x2o3 = 2.0 / 3, temp4 = 1.5e-12, j3oj2 = j3 / j2;
    s->xke = 60 / sqrt(re * re * re / mu);
    const double ss = 78 / re + 1, qzms2t = pow((120 - 78) / re, 4);
    const double eccsq = s->ecco * s->ecco, omeosq = 1 - eccsq, rteosq = sqrt(omeosq);
    const double cosio = cos(s->inclo), cosio2 = cosio * cosio;
    const double ak = pow(s->xke / s->no, x2o3);
    const double d1 = 0.75 * j2 * (3 * cosio2 - 1) / (rteosq * omeosq);
    double del = d1 / (ak * ak);
    const double adel = ak * (1 - del * del - del * (1.0 / 3 + 134 * del * del / 81));
    del = d1 / (adel * adel);
    s->no = s->no / (1 + del);
    const double ao = pow(s->xke / s->no, x2o3);
    const double sinio = sin(s->inclo), po = ao * omeosq;
    const double con42 = 1 - 5 * cosio2;
    s->con41 = -con42 - cosio2 - cosio2;
    const double posq = po * po, rp = ao * (1 - s->ecco);
    s->gsto = gmst(s->epoch);
    s->t = 0;
    s->isimp = rp < 220 / re + 1;
    double sfour = ss, qzms24 = qzms2t;
    const double perige = (rp - 1) * re;
    if (perige < 156) {
        sfour = perige - 78;
        if (perige < 98) sfour = 20;
        qzms24 = pow((120 - sfour) / re, 4);
        sfour = sfour / re + 1;
    }
    const double pinvsq = 1 / posq, tsi = 1 / (ao - sfour);
    s->eta = ao * s->ecco * tsi;
    const double etasq = s->eta * s->eta, eeta = s->ecco * s->eta;
    const double psisq = fabs(1 - etasq), coef = qzms24 * pow(tsi, 4);
    const double coef1 = coef / pow(psisq, 3.5);
    const double cc2 = coef1 * s->no *
                       (ao * (1 + 1.5 * etasq + eeta * (4 + etasq)) +
                        0.375 * j2 * tsi / psisq * s->con41 * (8 + 3 * etasq * (8 + etasq)));
    s->cc1 = s->bstar * cc2;
    double cc3 = 0;
    if (s->ecco > 1e-4) cc3 = -2 * coef * tsi * j3oj2 * s->no * sinio / s->ecco;
    s->x1mth2 = 1 - cosio2;
    s->cc4 = 2 * s->no * coef1 * ao * omeosq *
             (s->eta * (2 + 0.5 * etasq) + s->ecco * (0.5 + 2 * etasq) -
              j2 * tsi / (ao * psisq) *
                  (-3 * s->con41 * (1 - 2 * eeta + etasq * (1.5 - 0.5 * eeta)) +
                   0.75 * s->x1mth2 * (2 * etasq - eeta * (1 + etasq)) * cos(2 * s->argpo)));
    s->cc5 = 2 * coef1 * ao * omeosq * (1 + 2.75 * (etasq + eeta) + eeta * etasq);
    const double cosio4 = cosio2 * cosio2;
    const double temp1 = 1.5 * j2 * pinvsq * s->no, temp2 = 0.5 * temp1 * j2 * pinvsq;
    const double temp3 = -0.46875 * j4 * pinvsq * pinvsq * s->no;
    s->mdot = s->no + 0.5 * temp1 * rteosq * s->con41 +
              0.0625 * temp2 * rteosq * (13 - 78 * cosio2 + 137 * cosio4);
    s->argpdot = -0.5 * temp1 * con42 + 0.0625 * temp2 * (7 - 114 * cosio2 + 395 * cosio4) +
                 temp3 * (3 - 36 * cosio2 + 49 * cosio4);
    const double xhdot1 = -temp1 * cosio;
    s->nodedot = xhdot1 + (0.5 * temp2 * (4 - 19 * cosio2) + 2 * temp3 * (3 - 7 * cosio2)) * cosio;
    const double xpidot = s->argpdot + s->nodedot;
    s->omgcof = s->bstar * cc3 * cos(s->argpo);
    s->xmcof = s->ecco > 1e-4 ? -x2o3 * coef * s->bstar / eeta : 0;
    s->nodecf = 3.5 * omeosq * xhdot1 * s->cc1;
    s->t2cof = 1.5 * s->cc1;
    s->xlcof = fabs(cosio + 1) > 1.5e-12 ? -0.25 * j3oj2 * sinio * (3 + 5 * cosio) / (1 + cosio)
                                         : -0.25 * j3oj2 * sinio * (3 + 5 * cosio) / temp4;
    s->aycof = -0.5 * j3oj2 * sinio;
    s->delmo = pow(1 + s->eta * cos(s->mo), 3);
    s->sinmao = sin(s->mo);
    s->x7thm1 = 7 * cosio2 - 1;
    if (TWO_PI / s->no >= 225) {
        s->deep = 1;
        s->isimp = 1;
        dscom_out o;
        const double inclm0 = s->inclo;
        dscom(s->epoch - 2433281.5, s->ecco, s->argpo, 0, s->inclo, s->nodeo, s->no, s, &o);
        dpper(s, 1, &s->ecco, &s->inclo, &s->nodeo, &s->argpo, &s->mo);
        (void)inclm0;
        double em = o.em, argpm = 0, inclm = s->inclo, mm = 0, nm = o.nm, nodem = 0;
        dsinit(s, &o, xpidot, eccsq, &em, &argpm, &inclm, &mm, &nm, &nodem);
    }
    if (!s->isimp) {
        const double cc1sq = s->cc1 * s->cc1;
        s->d2 = 4 * ao * tsi * cc1sq;
        const double temp = s->d2 * tsi * s->cc1 / 3;
        s->d3 = (17 * ao + sfour) * temp;
        s->d4 = 0.5 * temp * ao * tsi * (221 * ao + 31 * sfour) * s->cc1;
        s->t3cof = s->d2 + 2 * cc1sq;
        s->t4cof = 0.25 * (3 * s->d3 + s->cc1 * (12 * s->d2 + 10 * cc1sq));
        s->t5cof = 0.2 * (3 * s->d4 + 12 * s->cc1 * s->d3 + 6 * s->d2 * s->d2 +
                          15 * cc1sq * (2 * s->d2 + cc1sq));
    }
    double r[3], v[3];
    propagate(s, 0, r, v);
    return VV_OK;
}

/* Position (km) and velocity (km/s) in TEME, t minutes from epoch. */
/* Two centuries from the epoch in minutes: far beyond SGP4's validity,
 * and it bounds the deep-space resonance integrator (12-hour steps). */
static const double max_minutes = 1.05e8;

static int propagate(sat *s, double t, double r[3], double v[3]) {
    if (!(fabs(t) <= max_minutes)) return VV_INVALID;
    const double x2o3 = 2.0 / 3, temp4 = 1.5e-12, j3oj2 = j3 / j2;
    const double vkmpersec = re * s->xke / 60;
    s->t = t;
    const double xmdf = s->mo + s->mdot * t, argpdf = s->argpo + s->argpdot * t;
    const double nodedf = s->nodeo + s->nodedot * t;
    double argpm = argpdf, mm = xmdf;
    const double t2 = t * t;
    double nodem = nodedf + s->nodecf * t2;
    double tempa = 1 - s->cc1 * t, tempe = s->bstar * s->cc4 * t, templ = s->t2cof * t2;
    if (!s->isimp) {
        const double delomg = s->omgcof * t;
        const double delmtemp = 1 + s->eta * cos(xmdf);
        const double delm = s->xmcof * (delmtemp * delmtemp * delmtemp - s->delmo);
        const double temp = delomg + delm;
        mm = xmdf + temp;
        argpm = argpdf - temp;
        const double t3 = t2 * t, t4 = t3 * t;
        tempa = tempa - s->d2 * t2 - s->d3 * t3 - s->d4 * t4;
        tempe = tempe + s->bstar * s->cc5 * (sin(mm) - s->sinmao);
        templ = templ + s->t3cof * t3 + t4 * (s->t4cof + t * s->t5cof);
    }
    double nm = s->no, em = s->ecco, inclm = s->inclo;
    if (s->deep) dspace(s, t, &em, &argpm, &inclm, &mm, &nodem, &nm);
    if (nm <= 0) return VV_INVALID;
    const double am = pow(s->xke / nm, x2o3) * tempa * tempa;
    nm = s->xke / pow(am, 1.5);
    em = em - tempe;
    if (em >= 1 || em < -0.001) return VV_INVALID;
    if (em < 1e-6) em = 1e-6;
    mm = mm + s->no * templ;
    double xlm = mm + argpm + nodem;
    nodem = nodem >= 0 ? fmod(nodem, TWO_PI) : -fmod(-nodem, TWO_PI);
    argpm = pmod(argpm, TWO_PI);
    xlm = pmod(xlm, TWO_PI);
    mm = pmod(xlm - argpm - nodem, TWO_PI);
    double ep = em, xincp = inclm, argpp = argpm, nodep = nodem, mp = mm;
    double sinip = sin(inclm), cosip = cos(inclm);
    double aycof = s->aycof, xlcof = s->xlcof, con41 = s->con41, x1mth2 = s->x1mth2;
    double x7thm1 = s->x7thm1;
    if (s->deep) {
        dpper(s, 0, &ep, &xincp, &nodep, &argpp, &mp);
        if (xincp < 0) {
            xincp = -xincp;
            nodep += VV_PI;
            argpp -= VV_PI;
        }
        if (ep < 0 || ep > 1) return VV_INVALID;
        sinip = sin(xincp);
        cosip = cos(xincp);
        aycof = -0.5 * j3oj2 * sinip;
        xlcof = fabs(cosip + 1) > 1.5e-12 ? -0.25 * j3oj2 * sinip * (3 + 5 * cosip) / (1 + cosip)
                                          : -0.25 * j3oj2 * sinip * (3 + 5 * cosip) / temp4;
    }
    /* Long-period periodics. */
    const double axnl = ep * cos(argpp);
    double temp = 1 / (am * (1 - ep * ep));
    const double aynl = ep * sin(argpp) + temp * aycof;
    const double xl = mp + argpp + nodep + temp * xlcof * axnl;
    /* Kepler's equation. */
    const double u = pmod(xl - nodep, TWO_PI);
    double eo1 = u, tem5 = 9999.9, sineo1 = 0, coseo1 = 1;
    for (int k = 1; fabs(tem5) >= 1e-12 && k <= 10; ++k) {
        sineo1 = sin(eo1);
        coseo1 = cos(eo1);
        tem5 = 1 - coseo1 * axnl - sineo1 * aynl;
        tem5 = (u - aynl * coseo1 + axnl * sineo1 - eo1) / tem5;
        if (fabs(tem5) >= 0.95) tem5 = tem5 > 0 ? 0.95 : -0.95;
        eo1 += tem5;
    }
    /* Short-period periodics. */
    const double ecose = axnl * coseo1 + aynl * sineo1;
    const double esine = axnl * sineo1 - aynl * coseo1;
    const double el2 = axnl * axnl + aynl * aynl, pl = am * (1 - el2);
    if (pl < 0) return VV_INVALID;
    const double rl = am * (1 - ecose);
    const double rdotl = sqrt(am) * esine / rl, rvdotl = sqrt(pl) / rl;
    const double betal = sqrt(1 - el2);
    temp = esine / (1 + betal);
    const double sinu = am / rl * (sineo1 - aynl - axnl * temp);
    const double cosu = am / rl * (coseo1 - axnl + aynl * temp);
    double su = atan2(sinu, cosu);
    const double sin2u = (cosu + cosu) * sinu, cos2u = 1 - 2 * sinu * sinu;
    temp = 1 / pl;
    const double temp1 = 0.5 * j2 * temp, temp2 = temp1 * temp;
    if (s->deep) {
        const double cosisq = cosip * cosip;
        con41 = 3 * cosisq - 1;
        x1mth2 = 1 - cosisq;
        x7thm1 = 7 * cosisq - 1;
    }
    const double mrt = rl * (1 - 1.5 * temp2 * betal * con41) + 0.5 * temp1 * x1mth2 * cos2u;
    su = su - 0.25 * temp2 * x7thm1 * sin2u;
    const double xnode = nodep + 1.5 * temp2 * cosip * sin2u;
    const double xinc = xincp + 1.5 * temp2 * cosip * sinip * cos2u;
    const double mvt = rdotl - nm * temp1 * x1mth2 * sin2u / s->xke;
    const double rvdot = rvdotl + nm * temp1 * (x1mth2 * cos2u + 1.5 * con41) / s->xke;
    const double sinsu = sin(su), cossu = cos(su), snod = sin(xnode), cnod = cos(xnode);
    const double sini = sin(xinc), cosi = cos(xinc);
    const double xmx = -snod * cosi, xmy = cnod * cosi;
    const double ux = xmx * sinsu + cnod * cossu, uy = xmy * sinsu + snod * cossu, uz = sini * sinsu;
    const double vx = xmx * cossu - cnod * sinsu, vy = xmy * cossu - snod * sinsu, vz = sini * cossu;
    r[0] = mrt * ux * re;
    r[1] = mrt * uy * re;
    r[2] = mrt * uz * re;
    v[0] = (mvt * ux + rvdot * vx) * vkmpersec;
    v[1] = (mvt * uy + rvdot * vy) * vkmpersec;
    v[2] = (mvt * uz + rvdot * vz) * vkmpersec;
    if (mrt < 1) return VV_NO_EVENT;   /* decayed */
    return VV_OK;
}

static int load(const char *l1, const char *l2, sat *s) {
    const int status = parse(l1, l2, s);
    return status ? status : init(s);
}

VV_EXPORT int vv_satellite(const char *line1, const char *line2, double jd, double out[6]) {
    sat s;
    if (!out || !isfinite(jd) || load(line1, line2, &s)) return VV_INVALID;
    return propagate(&s, (jd - s.epoch) * 1440, out, out + 3);
}

VV_EXPORT int vv_satellite_since_epoch(const char *line1, const char *line2, double minutes,
                                       double out[6]) {
    sat s;
    if (!out || !isfinite(minutes) || load(line1, line2, &s)) return VV_INVALID;
    return propagate(&s, minutes, out, out + 3);
}

/* WGS-84 site in Earth-fixed km. */
static void site(double lat, double lon, double height_m, double out[3]) {
    const double a = 6378.137, f = 1 / 298.257223563, e2 = f * (2 - f);
    const double sl = sin(lat * VV_RAD), cl = cos(lat * VV_RAD);
    const double n = a / sqrt(1 - e2 * sl * sl), h = height_m / 1000;
    out[0] = (n + h) * cl * cos(lon * VV_RAD);
    out[1] = (n + h) * cl * sin(lon * VV_RAD);
    out[2] = (n * (1 - e2) + h) * sl;
}

/* Low-precision geocentric Sun direction (equator of date), unit vector. */
static void sun_dir(double jd, double out[3]) {
    const double n = jd - VV_J2000;
    const double L = (280.460 + 0.9856474 * n) * VV_RAD, g = (357.528 + 0.9856003 * n) * VV_RAD;
    const double lambda = L + (1.915 * sin(g) + 0.020 * sin(2 * g)) * VV_RAD;
    const double eps = (23.439 - 4e-7 * n) * VV_RAD;
    out[0] = cos(lambda);
    out[1] = cos(eps) * sin(lambda);
    out[2] = sin(eps) * sin(lambda);
}

/* Is a TEME position (km) in sunlight? Cylindrical Earth shadow. */
static int sunlit(double jd, const double r[3]) {
    double s[3];
    sun_dir(jd, s);
    const double along = r[0] * s[0] + r[1] * s[1] + r[2] * s[2];
    if (along > 0) return 1;
    const double px = r[0] - along * s[0], py = r[1] - along * s[1], pz = r[2] - along * s[2];
    return sqrt(px * px + py * py + pz * pz) > 6371.0;
}

static int look(sat *s, double jd, double lat, double lon, double height_m, double out[9]) {
    double r[3], v[3];
    const int status = propagate(s, (jd - s->epoch) * 1440, r, v);
    if (status) return status;
    const double g = gmst(jd), cg = cos(g), sg = sin(g);
    /* TEME -> Earth-fixed (pseudo, no polar motion). */
    const double x = cg * r[0] + sg * r[1], y = -sg * r[0] + cg * r[1], z = r[2];
    const double omega = 7.292115e-5;
    const double vxe = cg * v[0] + sg * v[1] + omega * y, vye = -sg * v[0] + cg * v[1] - omega * x;
    const double vze = v[2];
    double o[3];
    site(lat, lon, height_m, o);
    const double dx = x - o[0], dy = y - o[1], dz = z - o[2];
    const double sl = sin(lat * VV_RAD), cl = cos(lat * VV_RAD);
    const double so = sin(lon * VV_RAD), co = cos(lon * VV_RAD);
    const double south = sl * co * dx + sl * so * dy - cl * dz;
    const double east = -so * dx + co * dy;
    const double up = cl * co * dx + cl * so * dy + sl * dz;
    const double range = sqrt(dx * dx + dy * dy + dz * dz);
    out[0] = vv_wrap(atan2(east, -south) / VV_RAD);
    out[1] = asin(up / range) / VV_RAD;
    out[2] = range;
    out[3] = (dx * vxe + dy * vye + dz * vze) / range;
    /* Sub-satellite point (WGS-84, iterated). */
    const double a = 6378.137, f = 1 / 298.257223563, e2 = f * (2 - f);
    const double p = sqrt(x * x + y * y);
    double phi = atan2(z, p * (1 - e2)), h = 0;
    for (int i = 0; i < 6; ++i) {
        const double sp = sin(phi), n = a / sqrt(1 - e2 * sp * sp);
        h = p / cos(phi) - n;
        phi = atan2(z, p * (1 - e2 * n / (n + h)));
    }
    out[4] = phi / VV_RAD;
    out[5] = vv_signed_angle(atan2(y, x) / VV_RAD);
    out[6] = h;
    out[7] = sunlit(jd, r);
    /* Sun's altitude at the observer, for visibility. */
    double sd[3];
    sun_dir(jd, sd);
    const double sx = cg * sd[0] + sg * sd[1], sy = -sg * sd[0] + cg * sd[1], sz = sd[2];
    out[8] = asin(cl * co * sx + cl * so * sy + sl * sz) / VV_RAD;
    return VV_OK;
}

VV_EXPORT int vv_satellite_look(const char *line1, const char *line2, double jd, double lat,
                                double lon, double height_m, double out[9]) {
    sat s;
    if (!out || !isfinite(jd) || !isfinite(lat) || !isfinite(lon) || fabs(lat) > 90 ||
        load(line1, line2, &s))
        return VV_INVALID;
    return look(&s, jd, lat, lon, height_m, out);
}

static double elevation(sat *s, double jd, double lat, double lon, double h, double horizon) {
    double o[9];
    if (look(s, jd, lat, lon, h, o)) return NAN;
    return o[1] - horizon;
}

static double refine(sat *s, double a, double b, double lat, double lon, double h,
                     double horizon) {
    double fa = elevation(s, a, lat, lon, h, horizon);
    for (int i = 0; i < 50; ++i) {
        const double m = (a + b) / 2, fm = elevation(s, m, lat, lon, h, horizon);
        if ((fm > 0) == (fa > 0)) { a = m; fa = fm; }
        else b = m;
    }
    return (a + b) / 2;
}

VV_EXPORT int vv_next_satellite_pass(const char *line1, const char *line2, double lat, double lon,
                                     double height_m, double start, double end, double horizon,
                                     double out[8]) {
    sat s;
    if (!out || !isfinite(start) || !isfinite(end) || end < start || !isfinite(horizon) ||
        load(line1, line2, &s))
        return VV_INVALID;
    const double step = 20.0 / 86400;   /* 20 s */
    double t = start, e = elevation(&s, t, lat, lon, height_m, horizon);
    if (!isfinite(e)) return VV_INVALID;
    /* Skip a pass already under way at start. */
    while (e > 0 && t <= end) {
        t += step;
        e = elevation(&s, t, lat, lon, height_m, horizon);
        if (!isfinite(e)) return VV_INVALID;
    }
    for (; t <= end; t += step) {
        const double e2 = elevation(&s, t + step, lat, lon, height_m, horizon);
        if (!isfinite(e2)) return VV_INVALID;
        if (e <= 0 && e2 > 0) {
            const double rise = refine(&s, t, t + step, lat, lon, height_m, horizon);
            double set = rise + step, peak = rise, best = -90;
            for (;;) {
                const double el = elevation(&s, set, lat, lon, height_m, horizon);
                if (!isfinite(el)) return VV_INVALID;
                if (el + horizon > best) { best = el + horizon; peak = set; }
                if (el <= 0) break;
                set += step;
                if (set - rise > 1) return VV_INVALID;
            }
            set = refine(&s, set - step, set, lat, lon, height_m, horizon);
            /* Golden-section search for the highest point. */
            double a = peak - step, b = peak + step;
            for (int i = 0; i < 40; ++i) {
                const double m1 = b - 0.618 * (b - a), m2 = a + 0.618 * (b - a);
                if (elevation(&s, m1, lat, lon, height_m, 0) < elevation(&s, m2, lat, lon, height_m, 0))
                    a = m1;
                else
                    b = m2;
            }
            peak = (a + b) / 2;
            double o[9];
            int visible = 0;
            for (double u = rise; u <= set; u += 10.0 / 86400)
                if (!look(&s, u, lat, lon, height_m, o) && o[7] > 0 && o[8] < -6) visible = 1;
            look(&s, rise, lat, lon, height_m, o);
            out[0] = rise;
            out[1] = o[0];
            look(&s, peak, lat, lon, height_m, o);
            out[2] = peak;
            out[3] = o[1];
            look(&s, set, lat, lon, height_m, o);
            out[4] = set;
            out[5] = o[0];
            out[6] = visible;
            out[7] = (set - rise) * 1440;
            return VV_OK;
        }
        e = e2;
    }
    return VV_NO_EVENT;
}

/* --- Element sets as text, frames and observer corrections ---------------
 *
 * One text argument carries the element set: a TLE (two lines, optionally
 * after a title line) or a CCSDS Orbit Mean-elements Message (OMM 2.0) in
 * KVN, XML, JSON or CSV, as Celestrak and Space-Track publish them. The
 * first element set in the text is used.
 *
 * Frames follow Vallado, Crawford, Hujsak and Kelso (2006, AIAA 2006-6753
 * Rev 2): TEME to the pseudo-Earth-fixed frame by GMST (IAU 1982) at UT1,
 * then polar motion (with the TIO locator s'); the GCRS from the ITRS with
 * the IAU 2006/2000A CIO-based matrix of earth.c. UT1, the pole and the
 * length of day come from a loaded IERS table (vv_load_eop) when it covers
 * the date, otherwise UT1 from the Delta T model and a zero pole, reported
 * in flags. */

static double catalog_number(const char *field5) {
    /* Five columns, digits or Alpha-5 (a letter, I and O skipped, then four
     * digits: A0000 is 100000). */
    char c = field5[0];
    double head;
    if (c == ' ' || isdigit((unsigned char)c)) head = c == ' ' ? 0 : c - '0';
    else if (c >= 'A' && c <= 'Z' && c != 'I' && c != 'O')
        head = 10 + (c - 'A') - (c > 'I') - (c > 'O');
    else return NAN;
    double tail = 0;
    for (int i = 1; i < 5; ++i) {
        if (field5[i] == ' ') { tail *= 10; continue; }
        if (!isdigit((unsigned char)field5[i])) return NAN;
        tail = tail * 10 + (field5[i] - '0');
    }
    return head * 10000 + tail;
}

/* The two element lines of a TLE in text, copied without line ends. */
static int find_tle(const char *text, char l1[70], char l2[70]) {
    const char *p = text;
    while (*p) {
        const char *end = p;
        while (*end && *end != '\n' && *end != '\r') ++end;
        if (end - p >= 69 && p[0] == '1' && p[1] == ' ') {
            const char *q = end;
            while (*q == '\r' || *q == '\n') ++q;
            const char *qend = q;
            while (*qend && *qend != '\n' && *qend != '\r') ++qend;
            if (qend - q < 69 || q[0] != '2' || q[1] != ' ') return 0;
            memcpy(l1, p, 69);
            memcpy(l2, q, 69);
            l1[69] = l2[69] = 0;
            return 1;
        }
        p = end;
        while (*p == '\r' || *p == '\n') ++p;
    }
    return 0;
}

enum { OMM_KVN, OMM_XML, OMM_JSON, OMM_CSV };

static int omm_format(const char *text) {
    while (isspace((unsigned char)*text)) ++text;
    if (*text == '{' || *text == '[') return OMM_JSON;
    if (*text == '<') return OMM_XML;
    const char *end = strchr(text, '\n');
    const size_t n = end ? (size_t)(end - text) : strlen(text);
    for (size_t i = 0; i < n; ++i)
        if (text[i] == '=') return OMM_KVN;
    return OMM_CSV;
}

static void copy_trimmed(const char *from, const char *to, char *buf, size_t size) {
    while (from < to && (isspace((unsigned char)*from) || *from == '"')) ++from;
    while (to > from && (isspace((unsigned char)to[-1]) || to[-1] == '"')) --to;
    size_t n = (size_t)(to - from);
    if (n >= size) n = size - 1;
    memcpy(buf, from, n);
    buf[n] = 0;
}

static int is_key_char(char c) { return isalnum((unsigned char)c) || c == '_'; }

/* The value of a keyword in an OMM, trimmed; 0 when absent. */
static int omm_value(const char *text, int format, const char *key, char *buf, size_t size) {
    const size_t k = strlen(key);
    if (format == OMM_JSON || format == OMM_XML) {
        for (const char *p = text; (p = strstr(p, key)) != NULL; p += k) {
            if (format == OMM_JSON) {
                if (p == text || p[-1] != '"' || p[k] != '"') continue;
                const char *v = p + k + 1;
                while (isspace((unsigned char)*v)) ++v;
                if (*v != ':') continue;
                ++v;
                while (isspace((unsigned char)*v)) ++v;
                const char *e = v;
                if (*v == '"') {
                    e = strchr(v + 1, '"');
                    if (!e) return 0;
                    copy_trimmed(v + 1, e, buf, size);
                } else {
                    while (*e && *e != ',' && *e != '}' && *e != ']' && !isspace((unsigned char)*e)) ++e;
                    copy_trimmed(v, e, buf, size);
                }
                return 1;
            }
            if (p == text || p[-1] != '<' || p[k] != '>') continue;
            const char *v = p + k + 1, *e = strchr(v, '<');
            if (!e) return 0;
            copy_trimmed(v, e, buf, size);
            return 1;
        }
        return 0;
    }
    if (format == OMM_KVN) {
        for (const char *line = text; *line;) {
            const char *end = line;
            while (*end && *end != '\n') ++end;
            const char *p = line;
            while (p < end && isspace((unsigned char)*p)) ++p;
            if ((size_t)(end - p) > k && !strncmp(p, key, k) && !is_key_char(p[k])) {
                const char *v = p + k;
                while (v < end && isspace((unsigned char)*v)) ++v;
                if (v < end && *v == '=') {
                    ++v;
                    const char *e = v;
                    while (e < end && *e != '[') ++e;   /* units */
                    copy_trimmed(v, e, buf, size);
                    return 1;
                }
            }
            line = *end ? end + 1 : end;
        }
        return 0;
    }
    /* CSV: a header line, then the first data line. */
    const char *head = text;
    while (*head && isspace((unsigned char)*head)) ++head;
    const char *head_end = head;
    while (*head_end && *head_end != '\n') ++head_end;
    const char *row = head_end;
    while (*row && isspace((unsigned char)*row)) ++row;
    int column = -1, index = 0;
    for (const char *p = head; p <= head_end; ++index) {
        const char *e = p;
        while (e < head_end && *e != ',') ++e;
        char name[64];
        copy_trimmed(p, e, name, sizeof name);
        if (!strcmp(name, key)) { column = index; break; }
        p = e + 1;
    }
    if (column < 0) return 0;
    const char *p = row;
    for (int i = 0; i < column; ++i) {
        while (*p && *p != ',' && *p != '\n') ++p;
        if (*p != ',') return 0;
        ++p;
    }
    const char *e = p;
    while (*e && *e != ',' && *e != '\n' && *e != '\r') ++e;
    copy_trimmed(p, e, buf, size);
    return 1;
}

static int omm_number(const char *text, int format, const char *key, double *out) {
    char buf[64], *end;
    if (!omm_value(text, format, key, buf, sizeof buf) || !*buf) return 0;
    *out = strtod(buf, &end);
    return *end == 0 && isfinite(*out);
}

/* CCSDS epoch: YYYY-MM-DDThh:mm:ss[.f][Z] or YYYY-DDDThh:mm:ss[.f][Z]. */
static int parse_epoch(const char *v, double *jd) {
    int year = 0, a = 0, b = 0, digits = 0;
    for (int i = 0; i < 4; ++i)
        if (!isdigit((unsigned char)v[i])) return VV_INVALID;
    if (sscanf(v, "%4d", &year) != 1 || v[4] != '-') return VV_INVALID;
    const char *p = v + 5;
    /* At most a three-digit day of year (more digits would overflow). */
    while (digits < 4 && isdigit((unsigned char)p[digits])) a = a * 10 + (p[digits++] - '0');
    p += digits;
    if (digits == 3) {
        if (a < 1 || a > 366) return VV_INVALID;
    } else if (digits == 2 && *p == '-' && isdigit((unsigned char)p[1]) &&
               isdigit((unsigned char)p[2])) {
        b = (p[1] - '0') * 10 + (p[2] - '0');
        p += 3;
        if (a < 1 || a > 12 || b < 1 || b > 31) return VV_INVALID;
    } else
        return VV_INVALID;
    double seconds = 0;
    if (*p == 'T' || *p == ' ') {
        int hh, mm, used = 0;
        double ss;
        if (sscanf(p + 1, "%2d:%2d:%lf%n", &hh, &mm, &ss, &used) != 3 || hh < 0 || hh > 23 ||
            mm < 0 || mm > 59 || !(ss >= 0 && ss < 61))
            return VV_INVALID;
        p += 1 + used;
        seconds = hh * 3600.0 + mm * 60.0 + ss;
    }
    if (*p == 'Z') ++p;
    if (*p) return VV_INVALID;
    double day0;
    if (vv_julday(year, digits == 3 ? 1 : a, digits == 3 ? 1 : b, 0, VV_GREGORIAN_CALENDAR, &day0))
        return VV_INVALID;
    *jd = day0 + (digits == 3 ? a - 1 : 0) + seconds / 86400;
    return VV_OK;
}

static int parse_omm(const char *text, sat *s, double *catalog) {
    const int format = omm_format(text);
    char buf[64];
    /* Refuse what SGP4 does not mean. */
    if (omm_value(text, format, "MEAN_ELEMENT_THEORY", buf, sizeof buf) &&
        (strncmp(buf, "SGP4", 4) || buf[4]))
        return VV_INVALID;
    if (omm_value(text, format, "REF_FRAME", buf, sizeof buf) && strcmp(buf, "TEME"))
        return VV_INVALID;
    if (omm_value(text, format, "TIME_SYSTEM", buf, sizeof buf) && strcmp(buf, "UTC"))
        return VV_INVALID;
    if (omm_value(text, format, "CENTER_NAME", buf, sizeof buf) && strcmp(buf, "EARTH"))
        return VV_INVALID;
    double type;
    if (omm_number(text, format, "EPHEMERIS_TYPE", &type) && type != 0) return VV_INVALID;
    double n, e, i, node, argp, m, bstar = 0, epoch;
    if (!omm_value(text, format, "EPOCH", buf, sizeof buf) || parse_epoch(buf, &epoch) ||
        !omm_number(text, format, "MEAN_MOTION", &n) ||
        !omm_number(text, format, "ECCENTRICITY", &e) ||
        !omm_number(text, format, "INCLINATION", &i) ||
        !omm_number(text, format, "RA_OF_ASC_NODE", &node) ||
        !omm_number(text, format, "ARG_OF_PERICENTER", &argp) ||
        !omm_number(text, format, "MEAN_ANOMALY", &m))
        return VV_INVALID;
    if (omm_value(text, format, "BSTAR", buf, sizeof buf) &&
        !omm_number(text, format, "BSTAR", &bstar))
        return VV_INVALID;
    memset(s, 0, sizeof *s);
    s->epoch = epoch;
    if (!(n > 0) || !(e >= 0 && e < 1) || i < 0 || i > 180) return VV_INVALID;
    s->bstar = bstar;
    s->inclo = i * VV_RAD;
    s->nodeo = node * VV_RAD;
    s->ecco = e;
    s->argpo = argp * VV_RAD;
    s->mo = m * VV_RAD;
    s->no = s->kozai = n * TWO_PI / 1440;
    double id;
    *catalog = omm_number(text, format, "NORAD_CAT_ID", &id) ? id : NAN;
    return VV_OK;
}

/* Any element set in text, initialised for propagation. */
static int load_text(const char *text, sat *s, double *catalog) {
    if (!text) return VV_INVALID;
    char l1[70], l2[70];
    double number = NAN;
    int status;
    if (find_tle(text, l1, l2)) {
        status = parse(l1, l2, s);
        number = catalog_number(l1 + 2);
    } else {
        status = parse_omm(text, s, &number);
    }
    if (status) return status;
    if (catalog) *catalog = number;
    return init(s);
}

/* Earth orientation at a UTC Julian day. */
typedef struct {
    double utc, ut1, tt;   /* Julian days */
    double gmst, xp, yp, sp, omega;
    double w[3][3];        /* PEF to ITRS (polar motion) */
    double m[3][3];        /* TEME to GCRS, when have_m */
    int have_m, flags;
} orient_t;

static void mat_mul(const double a[3][3], const double b[3][3], double out[3][3]) {
    double r[3][3];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
    memcpy(out, r, sizeof r);
}

static void mat_vec(const double m[3][3], const double v[3], double out[3]) {
    const double r[3] = {m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2],
                         m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2],
                         m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2]};
    memcpy(out, r, sizeof r);
}

static void mat_tvec(const double m[3][3], const double v[3], double out[3]) {
    const double r[3] = {m[0][0] * v[0] + m[1][0] * v[1] + m[2][0] * v[2],
                         m[0][1] * v[0] + m[1][1] * v[1] + m[2][1] * v[2],
                         m[0][2] * v[0] + m[1][2] * v[1] + m[2][2] * v[2]};
    memcpy(out, r, sizeof r);
}

/* SOFA's iauRx/iauRy/iauRz: r = R(a) * r. */
static void rotate(int axis, double a, double r[3][3]) {
    const double c = cos(a), s = sin(a);
    double q[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    const int i = (axis + 1) % 3, j = (axis + 2) % 3;
    q[i][i] = c;
    q[i][j] = s;
    q[j][i] = -s;
    q[j][j] = c;
    mat_mul(q, r, r);
}

/* GMST (IAU 1982) at a two-part UT1 Julian day, radians, as gmst(). */
static double gmst2(double u1, double u2) {
    const double t = ((u1 - VV_J2000) + u2) / 36525;
    const double frac = fmod(u1, 1.0) + fmod(u2, 1.0);
    /* 86400 s for each day since J2000 (an integral Julian day) is the
     * fraction of the day here, kept apart for precision. */
    double g = 67310.54841 + (8640184.812866 + (0.093104 - 6.2e-6 * t) * t) * t +
               86400 * frac;
    g = fmod(g * VV_RAD / 240, TWO_PI);
    return g < 0 ? g + TWO_PI : g;
}

/* GMST, polar motion with s' and the rotation rate (with the length of
 * day lod in seconds) from UT1, TT, and the pole already in o. */
static void pole_and_rotation(double ut1_1, double ut1_2, double tt, double lod, orient_t *o) {
    const double as2r = VV_RAD / 3600;
    const double t = (tt - VV_J2000) / 36525;
    o->sp = -47e-6 * t * as2r;
    o->gmst = gmst2(ut1_1, ut1_2);
    o->omega = 7.292115146706979e-5 * (1 - lod / 86400);
    double (*w)[3] = o->w;
    memset(o->w, 0, sizeof o->w);
    w[0][0] = w[1][1] = w[2][2] = 1;
    rotate(2, o->sp, w);
    rotate(1, -o->xp * as2r, w);
    rotate(0, -o->yp * as2r, w);
}

static int orient(double utc, int need_m, orient_t *o) {
    const double day = floor(utc), frac = utc - day;
    double ut1[2], tt[2], eop[6];
    int f1 = 0, f2 = 0;
    if (vv_time_convert(day, frac, VV_SCALE_UTC, VV_SCALE_UT1, ut1, &f1) ||
        vv_time_convert(day, frac, VV_SCALE_UTC, VV_SCALE_TT, tt, &f2))
        return VV_INVALID;
    o->flags = f1 | f2;
    o->utc = utc;
    o->ut1 = ut1[0] + ut1[1];
    o->tt = tt[0] + tt[1];
    double lod = 0, dx = 0, dy = 0;
    if (vv_eop_full(utc, eop) == VV_OK) {
        o->xp = eop[0];
        o->yp = eop[1];
        lod = isfinite(eop[3]) ? eop[3] / 1000 : 0;
        if (isfinite(eop[4]) && isfinite(eop[5])) { dx = eop[4]; dy = eop[5]; }
        else o->flags |= VV_TIME_POLE_MODEL;
    } else {
        o->xp = o->yp = 0;
        o->flags |= VV_TIME_POLE_MODEL;
    }
    pole_and_rotation(ut1[0], ut1[1], o->tt, lod, o);
    o->have_m = 0;
    if (need_m) {
        double c[9];
        if (vv_celestial_to_terrestrial(tt[0], tt[1], ut1[0], ut1[1], o->xp, o->yp, dx, dy, c))
            return VV_INVALID;
        /* TEME -> GCRS = C^T W R3(gmst). */
        double r3[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, wr[3][3];
        rotate(2, o->gmst, r3);
        mat_mul(o->w, r3, wr);
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                o->m[i][j] = c[0 * 3 + i] * wr[0][j] + c[1 * 3 + i] * wr[1][j] +
                             c[2 * 3 + i] * wr[2][j];
        o->have_m = 1;
    }
    return VV_OK;
}

/* TEME position to the pseudo-Earth-fixed frame and on to the ITRS. */
static void teme_to_itrs(const orient_t *o, const double r[3], const double v[3],
                         double ri[3], double vi[3]) {
    const double c = cos(o->gmst), s = sin(o->gmst);
    const double p[3] = {c * r[0] + s * r[1], -s * r[0] + c * r[1], r[2]};
    mat_vec(o->w, p, ri);
    if (v) {
        const double q[3] = {c * v[0] + s * v[1] + o->omega * p[1],
                             -s * v[0] + c * v[1] - o->omega * p[0], v[2]};
        mat_vec(o->w, q, vi);
    }
}

/* ITRS to TEME, position only. */
static void itrs_to_teme(const orient_t *o, const double ri[3], double r[3]) {
    double p[3];
    mat_tvec(o->w, ri, p);
    const double c = cos(o->gmst), s = sin(o->gmst);
    r[0] = c * p[0] - s * p[1];
    r[1] = s * p[0] + c * p[1];
    r[2] = p[2];
}

/* For tests: a TEME state (km, km/s) to the ITRS at a two-part UT1
 * Julian day, TT, pole (arcsec) and length of day (s), as given. */
void vv_sat_teme_to_itrs_with(double ut1_1, double ut1_2, double tt, double xp, double yp,
                              double lod, const double teme[6], double out[6]) {
    orient_t o;
    o.xp = xp;
    o.yp = yp;
    pole_and_rotation(ut1_1, ut1_2, tt, lod, &o);
    teme_to_itrs(&o, teme, teme + 3, out, out + 3);
}

enum { SAT_TEME, SAT_ITRS, SAT_GCRS };

VV_EXPORT int vv_sat_state(const char *elements, double jd, int frame, double out[6], int *flags) {
    sat s;
    if (flags) *flags = 0;
    if (!out || !isfinite(jd) || frame < SAT_TEME || frame > SAT_GCRS ||
        load_text(elements, &s, NULL))
        return VV_INVALID;
    double r[3], v[3];
    const int status = propagate(&s, (jd - s.epoch) * 1440, r, v);
    if (status) return status;
    if (frame == SAT_TEME) {
        memcpy(out, r, sizeof r);
        memcpy(out + 3, v, sizeof v);
        return VV_OK;
    }
    orient_t o;
    if (orient(jd, frame == SAT_GCRS, &o)) return VV_INVALID;
    if (flags) *flags = o.flags;
    if (frame == SAT_ITRS) teme_to_itrs(&o, r, v, out, out + 3);
    else {
        mat_vec(o.m, r, out);
        mat_vec(o.m, v, out + 3);
    }
    return VV_OK;
}

VV_EXPORT int vv_sat_elements(const char *elements, double out[12]) {
    sat s;
    double number;
    if (!out || load_text(elements, &s, &number)) return VV_INVALID;
    /* s.no is the Brouwer mean motion (rad/min) after init. */
    const double a = pow(s.xke / s.no, 2.0 / 3) * re;
    out[0] = s.epoch;
    out[1] = number;
    out[2] = s.inclo / VV_RAD;
    out[3] = s.nodeo / VV_RAD;
    out[4] = s.ecco;
    out[5] = s.argpo / VV_RAD;
    out[6] = s.mo / VV_RAD;
    out[7] = s.kozai * 1440 / TWO_PI;
    out[8] = s.bstar;
    out[9] = TWO_PI / s.no;
    out[10] = a * (1 - s.ecco) - re;
    out[11] = a * (1 + s.ecco) - re;
    return VV_OK;
}

/* The Sun in the GCRS (km) at a UTC/TT moment, with light time; without
 * an ephemeris, the low-precision series of the equator of date taken as
 * TEME (about 0.01 degree). */
static void sun_gcrs(const orient_t *o, double out[3]) {
    double v[3];
    if (vv_geocentric_j2000(o->tt, VV_SUN, VV_GEO_LIGHT_TIME, v) == VV_OK) {
        vv_j2000_ecliptic_to_icrf(v);
        for (int i = 0; i < 3; ++i) out[i] = v[i] * VV_AU_KM;
        return;
    }
    sun_dir(o->utc, v);
    for (int i = 0; i < 3; ++i) v[i] *= VV_AU_KM;
    mat_vec(o->m, v, out);
}

static double norm3(const double v[3]) { return sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

/* Fraction of the solar disc seen from r (both geocentric, km): conical
 * umbra and penumbra of a spherical Earth (Montenbruck and Gill 2000,
 * 3.4.2). */
static double illumination(const double r[3], const double sun[3]) {
    const double rs = 696000.0, re84 = 6378.137;
    double d[3] = {sun[0] - r[0], sun[1] - r[1], sun[2] - r[2]};
    const double dn = norm3(d), rn = norm3(r);
    if (rn <= re84) return 0;
    const double a = asin(fmin(1, rs / dn)), b = asin(re84 / rn);
    const double cc = -(r[0] * d[0] + r[1] * d[1] + r[2] * d[2]) / (rn * dn);
    const double c = acos(fmax(-1, fmin(1, cc)));
    if (c >= a + b) return 1;
    if (c <= b - a) return 0;
    if (c <= a - b) return 1 - (b * b) / (a * a);
    const double x = (c * c + a * a - b * b) / (2 * c), y = sqrt(fmax(0, a * a - x * x));
    const double area = a * a * acos(fmax(-1, fmin(1, x / a))) +
                        b * b * acos(fmax(-1, fmin(1, (c - x) / b))) - c * y;
    return fmin(1, fmax(0, 1 - area / (VV_PI * a * a)));
}

/* East, north, up of an ITRS vector at a geodetic site. */
static void enu(double lat, double lon, const double d[3], double out[3]) {
    const double sl = sin(lat * VV_RAD), cl = cos(lat * VV_RAD);
    const double so = sin(lon * VV_RAD), co = cos(lon * VV_RAD);
    out[0] = -so * d[0] + co * d[1];
    out[1] = -sl * co * d[0] - sl * so * d[1] + cl * d[2];
    out[2] = cl * co * d[0] + cl * so * d[1] + sl * d[2];
}

typedef struct {
    double lat, lon, h, pressure, temperature;
    int options;
    double site[3];   /* ITRS, km */
} station;

#define C_KM_S 299792.458

/* Topocentric vector of the satellite in the ITRS (km), with light time
 * when asked, and the satellite's TEME state at emission. */
static int topocentric(sat *s, const orient_t *o, const station *st, double topo_itrs[3],
                       double r[3], double v[3], double *tau) {
    double obs_teme[3];
    itrs_to_teme(o, st->site, obs_teme);
    *tau = 0;
    for (int i = 0; i < ((st->options & VV_SAT_LIGHT_TIME) ? 3 : 1); ++i) {
        const int status = propagate(s, (o->utc - s->epoch) * 1440 - *tau / 60, r, v);
        if (status) return status;
        const double d[3] = {r[0] - obs_teme[0], r[1] - obs_teme[1], r[2] - obs_teme[2]};
        if (!(st->options & VV_SAT_LIGHT_TIME) || i == 2) {
            /* TEME at reception is a fixed inertial frame for this instant. */
            const double c = cos(o->gmst), sn = sin(o->gmst);
            const double p[3] = {c * d[0] + sn * d[1], -sn * d[0] + c * d[1], d[2]};
            mat_vec(o->w, p, topo_itrs);
            return VV_OK;
        }
        *tau = norm3(d) / C_KM_S;
    }
    return VV_OK;
}

/* Elevation (degrees, apparent when the station has a pressure). */
static double apparent_elevation(const station *st, double el) {
    if (st->pressure > 0) {
        double a;
        if (vv_refraction(el, st->pressure, st->temperature, VV_TRUE_TO_APPARENT, &a) == VV_OK)
            return a;
    }
    return el;
}

static int observe(sat *s, double jd, const station *st, int full, double out[12], int *flags) {
    orient_t o;
    if (orient(jd, full, &o)) return VV_INVALID;
    if (flags) *flags = o.flags;
    double topo[3], r[3], v[3], tau;
    const int status = topocentric(s, &o, st, topo, r, v, &tau);
    if (status) return status;
    double e[3];
    enu(st->lat, st->lon, topo, e);
    const double range = norm3(topo);
    out[0] = vv_wrap(atan2(e[0], e[1]) / VV_RAD);
    out[1] = apparent_elevation(st, asin(e[2] / range) / VV_RAD);
    out[2] = range;
    if (!full) return VV_OK;
    /* Range rate from the Earth-fixed velocity (the site is at rest). */
    double ri[3], vi[3];
    teme_to_itrs(&o, r, v, ri, vi);
    out[3] = (topo[0] * vi[0] + topo[1] * vi[1] + topo[2] * vi[2]) / range;
    /* Topocentric right ascension and declination in the GCRS. */
    double obs_teme[3], obs_g[3], sat_g[3];
    itrs_to_teme(&o, st->site, obs_teme);
    mat_vec(o.m, obs_teme, obs_g);
    mat_vec(o.m, r, sat_g);
    const double tg[3] = {sat_g[0] - obs_g[0], sat_g[1] - obs_g[1], sat_g[2] - obs_g[2]};
    out[4] = vv_wrap(atan2(tg[1], tg[0]) / VV_RAD);
    out[5] = asin(tg[2] / norm3(tg)) / VV_RAD;
    /* Sub-satellite point (WGS-84, iterated) from the ITRS position. */
    const double a = 6378.137, f = 1 / 298.257223563, e2 = f * (2 - f);
    const double p = sqrt(ri[0] * ri[0] + ri[1] * ri[1]);
    double phi = atan2(ri[2], p * (1 - e2)), h = 0;
    for (int i = 0; i < 8; ++i) {
        const double sp = sin(phi), n = a / sqrt(1 - e2 * sp * sp);
        h = p / cos(phi) - n;
        phi = atan2(ri[2], p * (1 - e2 * n / (n + h)));
    }
    out[6] = phi / VV_RAD;
    out[7] = vv_signed_angle(atan2(ri[1], ri[0]) / VV_RAD);
    out[8] = h;
    /* Sunlight, the Sun's altitude and the phase angle. */
    double sun[3];
    sun_gcrs(&o, sun);
    out[9] = illumination(sat_g, sun);
    double so[3] = {sun[0] - obs_g[0], sun[1] - obs_g[1], sun[2] - obs_g[2]}, sun_teme[3],
           sun_itrs[3], se[3];
    mat_tvec(o.m, so, sun_teme);
    {
        const double c = cos(o.gmst), sn = sin(o.gmst);
        const double q[3] = {c * sun_teme[0] + sn * sun_teme[1], -sn * sun_teme[0] + c * sun_teme[1],
                             sun_teme[2]};
        mat_vec(o.w, q, sun_itrs);
    }
    enu(st->lat, st->lon, sun_itrs, se);
    out[10] = asin(se[2] / norm3(se)) / VV_RAD;
    const double ss[3] = {sun[0] - sat_g[0], sun[1] - sat_g[1], sun[2] - sat_g[2]};
    const double so2[3] = {-tg[0], -tg[1], -tg[2]};
    const double cp = (ss[0] * so2[0] + ss[1] * so2[1] + ss[2] * so2[2]) / (norm3(ss) * norm3(so2));
    out[11] = acos(fmax(-1, fmin(1, cp))) / VV_RAD;
    return VV_OK;
}

static int make_station(double lat, double lon, double height_m, double pressure,
                        double temperature, int options, station *st) {
    if (!isfinite(lat) || fabs(lat) > 90 || !isfinite(lon) || !isfinite(height_m) ||
        !isfinite(pressure) || pressure < 0 || !isfinite(temperature) || temperature <= -273.15 ||
        (options & ~VV_SAT_LIGHT_TIME))
        return VV_INVALID;
    st->lat = lat;
    st->lon = lon;
    st->h = height_m;
    st->pressure = pressure;
    st->temperature = temperature;
    st->options = options;
    site(lat, lon, height_m, st->site);
    return VV_OK;
}

VV_EXPORT int vv_sat_observe(const char *elements, double jd, double lat, double lon,
                             double height_m, double pressure_hpa, double temperature_c,
                             int options, double out[12], int *flags) {
    sat s;
    station st;
    if (flags) *flags = 0;
    if (!out || !isfinite(jd) ||
        make_station(lat, lon, height_m, pressure_hpa, temperature_c, options, &st) ||
        load_text(elements, &s, NULL))
        return VV_INVALID;
    return observe(&s, jd, &st, 1, out, flags);
}

/* Elevation above the horizon (degrees); NaN when propagation fails. */
static double pass_height(sat *s, double jd, const station *st, double horizon) {
    double o[12];
    if (observe(s, jd, st, 0, o, NULL)) return NAN;
    return o[1] - horizon;
}

static double bisect(sat *s, double a, double b, const station *st, double horizon) {
    const double fa = pass_height(s, a, st, horizon);
    for (int i = 0; i < 40 && b - a > 1e-8; ++i) {   /* about 1 ms */
        const double m = (a + b) / 2, fm = pass_height(s, m, st, horizon);
        if ((fm > 0) == (fa > 0)) a = m;
        else b = m;
    }
    return (a + b) / 2;
}

/* The highest point in [a, b] by golden section. */
static double culmination(sat *s, double a, double b, const station *st) {
    const double g = 0.6180339887498949;
    double x1 = b - g * (b - a), x2 = a + g * (b - a);
    double f1 = pass_height(s, x1, st, 0), f2 = pass_height(s, x2, st, 0);
    for (int i = 0; i < 60 && b - a > 1e-8; ++i) {
        if (f1 < f2) { a = x1; x1 = x2; f1 = f2; x2 = a + g * (b - a); f2 = pass_height(s, x2, st, 0); }
        else { b = x2; x2 = x1; f2 = f1; x1 = b - g * (b - a); f1 = pass_height(s, x1, st, 0); }
    }
    return (a + b) / 2;
}

static int visible_at(sat *s, double t, const station *st, double horizon) {
    double o[12];
    if (observe(s, t, st, 1, o, NULL)) return 0;
    return o[1] > horizon && o[9] > 0 && o[10] < -6;
}

static double visible_edge(sat *s, double a, double b, const station *st, double horizon) {
    const int va = visible_at(s, a, st, horizon);
    for (int i = 0; i < 30 && b - a > 1e-6; ++i) {   /* 0.1 s */
        const double m = (a + b) / 2;
        if (visible_at(s, m, st, horizon) == va) a = m;
        else b = m;
    }
    return (a + b) / 2;
}

VV_EXPORT int vv_sat_next_pass(const char *elements, double lat, double lon, double height_m,
                               double pressure_hpa, double temperature_c, int options,
                               double start, double end, double horizon, double out[11],
                               int *flags) {
    sat s;
    station st;
    if (flags) *flags = 0;
    if (!out || !isfinite(start) || !isfinite(end) || end < start || !isfinite(horizon) ||
        fabs(horizon) > 90 ||
        make_station(lat, lon, height_m, pressure_hpa, temperature_c, options, &st) ||
        load_text(elements, &s, NULL))
        return VV_INVALID;
    /* Steps of a fiftieth of the orbital period, at most 20 s, so that a
     * short pass shows as a rise or as a peak between samples. */
    const double period_days = TWO_PI / s.no / 1440;
    const double step = fmin(20.0 / 86400, period_days / 50);
    double t = start, e = pass_height(&s, t, &st, horizon);
    if (!isfinite(e)) return VV_INVALID;
    while (e > 0 && t <= end) {   /* a pass under way at start is skipped */
        t += step;
        e = pass_height(&s, t, &st, horizon);
        if (!isfinite(e)) return VV_INVALID;
    }
    double previous = NAN;
    for (; t <= end; t += step) {
        const double e2 = pass_height(&s, t + step, &st, horizon);
        if (!isfinite(e2)) return VV_INVALID;
        double rise = NAN;
        if (e <= 0 && e2 > 0) rise = bisect(&s, t, t + step, &st, horizon);
        else if (e <= 0 && e2 <= 0 && isfinite(previous) && e > previous && e >= e2) {
            /* A peak between samples: check whether it clears the horizon. */
            const double peak = culmination(&s, t - step, t + step, &st);
            if (pass_height(&s, peak, &st, horizon) > 0) rise = bisect(&s, t - step, peak, &st, horizon);
        }
        if (isfinite(rise)) {
            double set = fmax(rise, t) + step, el;
            while ((el = pass_height(&s, set, &st, horizon)) > 0) {
                set += step;
                if (set - rise > 1) return VV_INVALID;   /* a day: not a pass */
            }
            if (!isfinite(el)) return VV_INVALID;
            double peak_t = culmination(&s, rise, set, &st);
            set = bisect(&s, fmax(rise, set - step), set, &st, horizon);
            if (peak_t > set) peak_t = (rise + set) / 2;
            double o[12];
            int f = 0;
            observe(&s, rise, &st, 0, o, &f);
            out[0] = rise;
            out[1] = o[0];
            observe(&s, peak_t, &st, 0, o, NULL);
            out[2] = peak_t;
            out[3] = o[1];
            out[4] = o[0];
            out[10] = o[2];
            observe(&s, set, &st, 0, o, NULL);
            out[5] = set;
            out[6] = o[0];
            /* Visibility: sampled every 5 s, edges to 0.1 s. */
            const double dv = 5.0 / 86400;
            double first = NAN, last = NAN;
            int was = 0;
            double u = rise;
            for (;;) {
                const double w = fmin(u, set);
                const int now = visible_at(&s, w, &st, horizon);
                if (now != was && w > rise)
                    (now ? (first = isfinite(first) ? first : visible_edge(&s, w - dv, w, &st, horizon))
                         : (last = visible_edge(&s, w - dv, w, &st, horizon)));
                else if (now && w == rise && !isfinite(first))
                    first = rise;
                was = now;
                if (w >= set) break;
                u += dv;
            }
            if (was) last = set;
            out[7] = first;
            out[8] = isfinite(first) ? last : NAN;
            out[9] = (set - rise) * 1440;
            if (flags) *flags = f;
            return VV_OK;
        }
        previous = e;
        e = e2;
    }
    return VV_NO_EVENT;
}
