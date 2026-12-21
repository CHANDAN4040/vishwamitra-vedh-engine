/* Shadbala, the six-fold strength of the Sun to Saturn, in virupas
 * (60 virupas = 1 rupa), after BPHS ch. 27 as worked out in B. V. Raman's
 * "Graha and Bhava Balas". Programs differ in several small rules; the
 * choices made here are listed in vishwamitra_vedh.h. */
#include "internal.h"

#include <math.h>
#include <stdlib.h>

/* Planets in the traditional order Sun, Moon, Mars, Mercury, Jupiter,
 * Venus, Saturn, as vv_body values. */
static const int planet[7] = {VV_SUN, VV_MOON, VV_MARS, VV_MERCURY, VV_JUPITER, VV_VENUS,
                              VV_SATURN};
enum { SU, MO, MA, ME, JU, VE, SA };

/* Deep exaltation points (sidereal). */
static const double exaltation[7] = {10, 33, 298, 165, 95, 357, 200};
/* Lords of the signs Aries ... Pisces, in the order above. */
static const int sign_lord[12] = {MA, VE, ME, MO, SU, ME, VE, MA, JU, SA, SA, JU};
/* Moolatrikona sign and degree range in the rasi chart. */
static const int mt_sign[7] = {4, 1, 0, 5, 8, 6, 10};
static const double mt_from[7] = {0, 3, 0, 15, 0, 0, 0};
static const double mt_to[7] = {20, 30, 12, 20, 10, 15, 20};
static const double required[7] = {390, 360, 300, 420, 390, 330, 300};

static double reduce180(double a) {
    a = vv_wrap(a);
    return a > 180 ? 360 - a : a;
}

static int sign_of(double lon) { return (int)floor(vv_wrap(lon) / 30) % 12; }
static const int chart_slot[7] = {0, 1, 4, 2, 5, 3, 6}; /* in vv_chart order */

/* Points in one varga for planet p whose varga sign is s, given the rasi
 * signs of all planets (for temporary relationships). */
static double varga_points(int p, int s, const int rasi[7], int rasi_chart, double deg,
                           int mt_by_sign) {
    if (rasi_chart && s == mt_sign[p] && (mt_by_sign || (deg >= mt_from[p] && deg < mt_to[p])))
        return 45;
    const int lord = sign_lord[s];
    if (lord == p) return 30;
    const int house = (rasi[lord] - rasi[p] + 12) % 12 + 1;
    const int temporary = (house == 2 || house == 3 || house == 4 || house == 10 ||
                           house == 11 || house == 12) ? 1 : -1;
    /* Raman's scale: adhimitra 22.5, mitra 15, sama 7.5, satru 3.75,
     * adhisatru 1.875 virupas. */
    switch (vv_natural_relation[p][lord] + temporary) {
    case 2: return 22.5;
    case 1: return 15;
    case 0: return 7.5;
    case -1: return 3.75;
    default: return 1.875;
    }
}

/* Sphuta drishti of a planet at distance d (aspected minus aspecting),
 * with the full special aspects of Saturn, Jupiter and Mars. */
static double drishti(int p, double d) {
    d = vv_wrap(d);
    double v = 0;
    if (d >= 30 && d < 60) v = (d - 30) / 2;
    else if (d >= 60 && d < 90) v = d - 60 + 15;
    else if (d >= 90 && d < 120) v = (120 - d) / 2 + 30;
    else if (d >= 120 && d < 150) v = 150 - d;
    else if (d >= 150 && d < 180) v = (d - 150) * 2;
    else if (d >= 180 && d < 300) v = (300 - d) / 2;
    if (p == SA && ((d >= 60 && d < 90) || (d >= 270 && d < 300))) v += 45;
    if (p == JU && ((d >= 120 && d < 150) || (d >= 240 && d < 270))) v += 30;
    if (p == MA && ((d >= 90 && d < 120) || (d >= 210 && d < 240))) v += 15;
    return v;
}

/* Mean longitudes (Meeus, J2000 mean equinox of date), tropical degrees. */
static double mean_longitude(int body, double t) {
    switch (body) {
    case VV_SUN: return vv_wrap(280.466457 + 36000.7698278 * t);
    case VV_MERCURY: return vv_wrap(252.250906 + 149474.0722491 * t);
    case VV_VENUS: return vv_wrap(181.979801 + 58519.2130302 * t);
    case VV_MARS: return vv_wrap(355.433000 + 19141.6964471 * t);
    case VV_JUPITER: return vv_wrap(34.351519 + 3036.3027748 * t);
    default: return vv_wrap(50.077444 + 1223.5110686 * t);
    }
}

/* Weekday lord (Sunday 0 ... Saturday 6 -> planet index) of a JD's day. */
static int weekday_planet(double jd) {
    static const int lord[7] = {MO, MA, ME, JU, VE, SA, SU}; /* Monday first */
    const long d = (long)floor(jd + 0.5);
    return lord[((d % 7) + 7) % 7];
}

VV_EXPORT int vv_shadbala(double jd, double lat, double lon, int mode, double out[168]) {
    const int mt_by_sign = (mode & VV_MOOLATRIKONA_BY_SIGN) != 0;
    mode &= ~VV_MOOLATRIKONA_BY_SIGN;
    if (!out || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT) return VV_INVALID;
    double sid[17], trop[17], day[12], angles[8], hora[72];
    int status = vv_hindu_day(jd, lat, lon, mode, day);
    if (status) return status;
    if (!isfinite(day[1])) return VV_NO_EVENT;
    if (vv_chart_ex(jd, lat, lon, mode, 0, sid) || vv_chart_ex(jd, lat, lon, VV_TROPICAL, 0, trop) ||
        vv_angles(jd, lat, lon, mode, angles) ||
        vv_hora(jd, lat, lon, hora))
        return VV_INVALID;
    double L[7], T[7];
    int rasi[7];
    for (int p = 0; p < 7; ++p) {
        L[p] = sid[1 + 2 * chart_slot[p]];
        T[p] = trop[1 + 2 * chart_slot[p]];
        rasi[p] = sign_of(L[p]);
    }
    const double asc = angles[0], mc = angles[1];
    const double elong = reduce180(L[MO] - L[SU]);
    const int shukla = vv_wrap(L[MO] - L[SU]) < 180;
    const int is_day = jd < day[1];
    const double eps = 23.4392911 * VV_RAD;

    /* Sun's hour angle from apparent local sidereal time. */
    double lst, eq[3];
    if (vv_sidereal_time(jd, lon, 1, &lst) || vv_equatorial(jd, VV_SUN, eq)) return VV_INVALID;
    const double hour_angle = fabs(vv_signed_angle(lst * 15 - eq[0]));

    /* Varsha and masa lords: weekday of the start of the current 360-day
     * year and 30-day month counted from the Kali yuga epoch. Raman counts
     * the ahargana from the civil day before the Kali midnight (JD 588465,
     * a Thursday); with that count both worked examples of "Graha and
     * Bhava Balas" and V. P. Jain's example give the printed lords.
     * Vara: the Hindu day's; hora: the current hora's. */
    const double kali = 588464.5;
    const double ahargana = floor(day[0] + 0.5 + lon / 360) - 0.5 - kali;
    const int year_lord = weekday_planet(kali + 360 * floor(ahargana / 360));
    const int month_lord = weekday_planet(kali + 30 * floor(ahargana / 30));
    static const int vara_planet[7] = {SU, MO, MA, ME, JU, VE, SA};
    const int vara_lord = vara_planet[(int)day[3] - 1];
    int hora_lord = SU;
    for (int i = 0; i < 24; ++i)
        if (jd >= hora[3 * i + 1] && jd < hora[3 * i + 2])
            for (int p = 0; p < 7; ++p)
                if (planet[p] == (int)hora[3 * i]) hora_lord = p;
    /* Tribhaga: thirds of the day (Mercury, Sun, Saturn) and night (Moon,
     * Venus, Mars); Jupiter always. */
    const double from = is_day ? day[0] : day[1], to = is_day ? day[1] : day[2];
    int third = (int)floor(3 * (jd - from) / (to - from));
    if (third > 2) third = 2;
    if (third < 0) third = 0;
    static const int day_third[3] = {ME, SU, SA}, night_third[3] = {MO, VE, MA};
    const int tribhaga_lord = is_day ? day_third[third] : night_third[third];

    const double tt = (vv_terrestrial(jd) - VV_J2000) / 36525;
    const double mean_sun = mean_longitude(VV_SUN, tt);

    /* Mercury takes the nature of the planets in its sign: a malefic when
     * the malefics there (Sun, Mars, Saturn, Rahu, Ketu, the waning Moon)
     * outnumber the benefics (Jupiter, Venus, the waxing Moon). */
    int with_malefic = 0, with_benefic = 0;
    for (int q = 0; q < 7; ++q) {
        if (q == ME || rasi[q] != rasi[ME]) continue;
        if (q == JU || q == VE || (q == MO && shukla)) ++with_benefic;
        else ++with_malefic;
    }
    const int rahu = sign_of(sid[15]);  /* the node is the last pair of vv_chart */
    if (rahu == rasi[ME]) ++with_malefic;
    if ((rahu + 6) % 12 == rasi[ME]) ++with_malefic;  /* Ketu */
    const int mercury_benefic = with_malefic <= with_benefic;

    double drik[7] = {0};
    for (int a = 0; a < 7; ++a) {      /* aspecting */
        const int benefic = a == JU || a == VE || (a == ME && mercury_benefic) ||
                            (a == MO && shukla);
        for (int b = 0; b < 7; ++b) {  /* aspected */
            if (a == b) continue;
            const double v = drishti(a, L[b] - L[a]);
            drik[b] += benefic ? v / 4 : -v / 4;
        }
    }

    for (int p = 0; p < 7; ++p) {
        double *o = out + 24 * p;
        const double deg = L[p] - 30 * rasi[p];
        /* Sthana bala */
        const double uchcha = reduce180(L[p] - exaltation[p] - 180) / 3;
        static const int vargas[7] = {1, 2, 3, 7, 9, 12, 30};
        double sapta = 0;
        for (int v = 0; v < 7; ++v) {
            double vs[2];
            vv_varga(L[p], vargas[v], vs);
            sapta += varga_points(p, (int)vs[0] - 1, rasi, v == 0, deg, mt_by_sign);
        }
        double nav[2];
        vv_varga(L[p], 9, nav);
        const int female = p == MO || p == VE;
        const int odd_rasi = rasi[p] % 2 == 0, odd_nav = ((int)nav[0] - 1) % 2 == 0;
        const double ojha = 15 * ((female ? !odd_rasi : odd_rasi) + (female ? !odd_nav : odd_nav));
        /* Kendradi by sign from the lagna's sign, as Raman works it. */
        const int house = (rasi[p] - sign_of(asc) + 12) % 12 + 1;
        const int k = (house - 1) % 3;
        const double kendra = k == 0 ? 60 : k == 1 ? 30 : 15;
        const int decanate = deg < 10 ? 0 : deg < 20 ? 1 : 2;
        const int wanted = (p == SU || p == MA || p == JU) ? 0 : (p == ME || p == SA) ? 1 : 2;
        const double drekkana = decanate == wanted ? 15 : 0;
        const double sthana = uchcha + sapta + ojha + kendra + drekkana;
        /* Dig bala: distance from the powerless point (opposite the
         * strongest angle) over 3. */
        double weak;
        if (p == SU || p == MA) weak = mc + 180;
        else if (p == JU || p == ME) weak = asc + 180;
        else if (p == MO || p == VE) weak = mc;
        else weak = asc;
        const double dig = reduce180(L[p] - weak) / 3;
        /* Kala bala */
        double natonnata = 60;
        if (p == SU || p == JU || p == VE) natonnata = 60 * (1 - hour_angle / 180);
        else if (p == MO || p == MA || p == SA) natonnata = 60 * hour_angle / 180;
        double paksha;
        if (p == MO) paksha = 2 * (shukla ? elong / 3 : 60 - elong / 3);
        else if (p == JU || p == VE || (p == ME && mercury_benefic)) paksha = elong / 3;
        else paksha = 60 - elong / 3;
        const double tribhaga = (p == JU || p == tribhaga_lord) ? 60 : 0;
        const double abda = p == year_lord ? 15 : 0;
        const double masa = p == month_lord ? 30 : 0;
        const double vara = p == vara_lord ? 45 : 0;
        const double hora_bala = p == hora_lord ? 60 : 0;
        const double sin_dec = sin(eps) * sin(T[p] * VV_RAD);
        const double kranti = asin(sin_dec) / VV_RAD;
        const double e = 23.4392911;
        double ayana;
        if (p == ME) ayana = 30 * (e + fabs(kranti)) / e;
        else if (p == MO || p == SA) ayana = 30 * (e - kranti) / e;
        else ayana = 30 * (e + kranti) / e;
        if (p == SU) ayana *= 2;  /* BPHS 27: the Sun's ayana bala is doubled */
        const double yuddha = 0;
        const double kala = natonnata + paksha + tribhaga + abda + masa + vara + hora_bala +
                            ayana + yuddha;
        /* Chesta bala of Mars to Saturn from the cheshta kendra, the
         * seeghrochcha less the mean of the mean and true longitudes. The
         * Sun and the Moon get none here: their motional strength is the
         * doubled ayana and paksha balas already in kala bala, as in
         * Raman's worked examples (counting them again would add them
         * twice). */
        double chesta = 0;
        if (p != SU && p != MO) {
            const int inner = p == ME || p == VE;
            const double mean = inner ? mean_sun : mean_longitude(planet[p], tt);
            /* The seeghrochchas of Mercury and Venus in Raman's tables run
             * ahead of the modern heliocentric mean longitudes by a nearly
             * constant 13.0 and 2.7 degrees: back-solved from the printed
             * chesta of both of Raman's and V. P. Jain's examples (63 years
             * apart), which agree within 0.13 and 0.6 degrees. */
            const double table_offset = p == ME ? 13.0 : p == VE ? 2.74 : 0;
            const double seeghra = inner ? vv_wrap(mean_longitude(planet[p], tt) + table_offset)
                                         : mean_sun;
            const double average = vv_wrap(mean + vv_signed_angle(T[p] - mean) / 2);
            chesta = reduce180(seeghra - average) / 3;
        }
        const double naisargika = 60.0 * (7 - (p == SU ? 0 : p == MO ? 1 : p == VE ? 2 :
                                                  p == JU ? 3 : p == ME ? 4 : p == MA ? 5 : 6)) / 7;
        const double total = sthana + dig + kala + chesta + naisargika + drik[p];
        const double values[24] = {
            uchcha, sapta, ojha, kendra, drekkana, sthana, dig, natonnata, paksha, tribhaga,
            abda, masa, vara, hora_bala, ayana, yuddha, kala, chesta, naisargika, drik[p],
            total, total / 60, required[p] / 60, total / required[p]
        };
        for (int i = 0; i < 24; ++i) o[i] = values[i];
    }
    /* Yuddha bala: Mars, Mercury, Jupiter, Venus or Saturn within a degree
     * of longitude of another are at war. The one further north in
     * ecliptic latitude wins (Surya Siddhanta 7.18-23). The difference of
     * the two planets' sthana, dig and kala balas, divided by the
     * difference of their disc diameters (Raman's values, in seconds of
     * arc), is added to the winner and taken from the loser (BPHS 27). */
    static const double disc[7] = {0, 0, 9.4, 6.6, 190.4, 16.6, 158.0};
    double pos[36], base[7], war[7] = {0};
    if (vv_positions(jd, mode, 0, pos)) return VV_INVALID;
    for (int p = 0; p < 7; ++p) base[p] = out[24 * p + 5] + out[24 * p + 6] + out[24 * p + 16];
    static const int fighters[5] = {MA, ME, JU, VE, SA};
    for (int i = 0; i < 5; ++i)
        for (int j = i + 1; j < 5; ++j) {
            const int a = fighters[i], b = fighters[j];
            if (fabs(vv_signed_angle(L[a] - L[b])) >= 1) continue;
            const int winner = pos[3 * planet[a] + 1] >= pos[3 * planet[b] + 1] ? a : b;
            const int loser = winner == a ? b : a;
            const double diff = fabs(base[a] - base[b]) / fabs(disc[a] - disc[b]);
            war[winner] += diff;
            war[loser] -= diff;
        }
    for (int p = 0; p < 7; ++p) {
        if (war[p] == 0) continue;
        double *o = out + 24 * p;
        o[15] = war[p];
        o[16] += war[p];
        o[20] += war[p];
        o[21] = o[20] / 60;
        o[23] = o[20] / required[p];
    }
    return VV_OK;
}

/* --- Bhava bala ---------------------------------------------------------- */

VV_EXPORT int vv_bhava_bala(double jd, double lat, double lon, int mode, double out[72]) {
    const int option = mode & VV_MOOLATRIKONA_BY_SIGN;
    mode &= ~VV_MOOLATRIKONA_BY_SIGN;
    if (!out || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT) return VV_INVALID;
    double sb[168], sid[17], madhya[12], sandhi[12], day[12];
    int status = vv_shadbala(jd, lat, lon, mode | option, sb);
    if (status) return status;
    if ((status = vv_hindu_day(jd, lat, lon, mode, day))) return status;
    if (vv_chart_ex(jd, lat, lon, mode, 0, sid) ||
        vv_houses(jd, lat, lon, VV_PORPHYRY, mode, madhya) ||
        vv_houses(jd, lat, lon, VV_SRIPATI, mode, sandhi))
        return VV_INVALID;
    double L[7];
    for (int p = 0; p < 7; ++p) L[p] = sid[1 + 2 * chart_slot[p]];
    const int shukla = vv_wrap(L[MO] - L[SU]) < 180;
    const int is_day = jd >= day[0] && jd < day[1];
    const double sandhya = 2.0 / 60; /* two ghatikas either side of sunrise and sunset */
    const int twilight = fabs(jd - day[0]) < sandhya || fabs(jd - day[1]) < sandhya ||
                         fabs(jd - day[2]) < sandhya;
    /* Sign kinds for dig bala: 0 nara, 1 jalachara, 2 keeta, 3 chatushpada. */
    static const int kind[12] = {3, 3, 0, 1, 3, 0, 0, 2, 0, 3, 0, 1};
    /* House (0-based) of zero strength for each kind: nara strongest in the
     * lagna, jalachara in the 4th, keeta in the 7th, chatushpada in the
     * 10th, each nil in the house opposite. */
    static const int zero_house[4] = {6, 9, 0, 3};
    /* Udaya: 1 seershodaya, 2 prishtodaya, 3 ubhayodaya (Pisces). */
    static const int udaya[12] = {2, 2, 1, 2, 1, 1, 1, 1, 2, 2, 1, 3};
    for (int h = 0; h < 12; ++h) {
        double *o = out + 6 * h;
        const double m = madhya[h];
        const int s = sign_of(m);
        const double deg = m - 30 * s;
        const int lord = sign_lord[s];
        const double adhipati = sb[24 * lord + 20];
        int k = kind[s];
        if (s == 8) k = deg < 15 ? 0 : 3;
        if (s == 9) k = deg < 15 ? 3 : 1;
        /* 60 in the house where the madhya's kind is strongest, 10 less for
         * each house away, nil in the opposite one (Raman; V. P. Jain's
         * worked example counts it so). */
        const int strong = (zero_house[k] + 6) % 12;
        const int away = abs(h - strong) > 6 ? 12 - abs(h - strong) : abs(h - strong);
        const double dig = 60 - 10 * away;
        double drishti_bala = 0, occupation = 0;
        for (int p = 0; p < 7; ++p) {
            const double v = drishti(p, m - L[p]);
            if (p == JU || p == ME) drishti_bala += v;
            else if (p == VE || (p == MO && shukla)) drishti_bala += v / 4;
            else drishti_bala -= v / 4;
            const double span = vv_wrap(sandhi[(h + 1) % 12] - sandhi[h]);
            if (vv_wrap(L[p] - sandhi[h]) < span) {
                if (p == JU || p == ME) occupation += 60;
                else if (p == SA || p == MA || p == SU) occupation -= 60;
            }
        }
        double rising = 0;
        if (udaya[s] == 3 ? twilight : (udaya[s] == 1 ? is_day : !is_day)) rising = 15;
        o[0] = adhipati;
        o[1] = dig;
        o[2] = drishti_bala;
        o[3] = occupation;
        o[4] = rising;
        o[5] = adhipati + dig + drishti_bala + occupation + rising;
    }
    return VV_OK;
}

/* Ishta and Kashta phala (BPHS 27, as Raman works them): the geometric
 * mean of uchcha and chesta bala, and of their shortfalls from 60. The
 * Sun's chesta is its ayana bala, the Moon's its paksha bala (vv_shadbala
 * gives both doubled). */
VV_EXPORT int vv_ayurdaya(double jd, double lat, double lon, int mode, double out[29]) {
    static const double pinda[7] = {19, 25, 15, 12, 15, 21, 20};
    static const double nisarga[7] = {20, 1, 2, 9, 18, 20, 50};
    double chart[17], bala[168], combustion[18], aspects[108];
    if (!out || mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT) return VV_INVALID;
    int status = vv_shadbala(jd, lat, lon, mode, bala);
    if (status != VV_OK) return status;
    if ((status = vv_chart_ex(jd, lat, lon, mode, 0, chart)) != VV_OK ||
        (status = vv_combustion(jd, combustion)) != VV_OK ||
        (status = vv_graha_drishti(jd, lat, lon, mode, 0, aspects)) != VV_OK)
        return status;

    double longitude[7], strength[7];
    int sign[7], strongest[12];
    for (int s = 0; s < 12; ++s) strongest[s] = -1;
    for (int p = 0; p < 7; ++p) {
        longitude[p] = chart[1 + 2 * chart_slot[p]];
        strength[p] = bala[p * 24 + 20];
        const int s = sign[p] = sign_of(longitude[p]);
        if (strongest[s] < 0 || strength[p] > strength[strongest[s]]) strongest[s] = p;
    }
    const int asc = sign_of(chart[0]), lord = sign_lord[asc];
    const int mercury_benefic = sign[ME] != sign[SU] && sign[ME] != sign[MA] &&
                                sign[ME] != sign[SA];
    const int is_benefic[7] = {0, vv_wrap(longitude[MO] - longitude[SU]) < 180,
                              0, mercury_benefic, 1, 1, 0};
    double rising_factor = 1;
    if (sign[SU] == asc || sign[MA] == asc || sign[SA] == asc) {
        int aspected = 0;
        for (int p = 0; p < 7; ++p) aspected |= is_benefic[p] && aspects[p * 12 + asc] == 1;
        rising_factor -= chart[0] / (aspected ? 720 : 360);
    }

    for (int p = 0; p < 7; ++p) {
        const int house = (sign[p] - asc + 12) % 12 + 1;
        const int combust = p > SU && p < VE && combustion[3 * (p - 1) + 2] == 1;
        const int enemy = vv_natural_relation[p][sign_lord[sign[p]]] < 0 &&
                          chart[2 + 2 * chart_slot[p]] >= 0;
        double remaining = combust ? 0.5 : enemy ? 2.0 / 3 : 1;
        if (house >= 7 && strongest[sign[p]] == p) {
            const int benefic = p == MO || is_benefic[p];
            remaining *= 1 - (benefic ? 0.5 : 1.0) / (13 - house);
        }
        remaining *= rising_factor;
        const double exalted_fraction = 1 - reduce180(longitude[p] - exaltation[p]) / 360;
        double d3[2], d9[2];
        if (vv_varga(longitude[p], 3, d3) || vv_varga(longitude[p], 9, d9)) return VV_INVALID;
        const int drekkana = (int)d3[0] - 1, navamsa = (int)d9[0] - 1;
        const int triple = sign[p] == sign_of(exaltation[p]) || sign_lord[sign[p]] == p;
        const int double_years = sign_lord[drekkana] == p || sign_lord[navamsa] == p ||
                                 sign[p] == navamsa;
        out[p] = pinda[p] * exalted_fraction * remaining;
        out[8 + p] = nisarga[p] * exalted_fraction * remaining;
        out[16 + p] = fmod(longitude[p] * 0.3, 12) * (triple ? 3 : double_years ? 2 : 1)
                      * remaining;
    }

    double d9[2];
    if (vv_varga(chart[0], 9, d9)) return VV_INVALID;
    const int navamsa_lord = sign_lord[(int)d9[0] - 1];
    const double lagna = strength[navamsa_lord] > strength[lord] ?
                         fmod(chart[0], 30) * 0.3 : chart[0] / 30;
    out[7] = out[15] = lagna;
    out[23] = fmod(chart[0] * 0.3, 12);

    int lord_aspected = 0;
    for (int p = 0; p < 7; ++p)
        lord_aspected |= is_benefic[p] && aspects[p * 12 + sign[lord]] == 1;
    const double score[3] = {strength[SU], strength[MO], lord_aspected ? strength[lord] : -INFINITY};
    const double best = fmax(fmax(score[0], score[1]), score[2]);
    double sum = 0;
    int mask = 0, count = 0;
    for (int method = 0; method < 3; ++method) {
        double total = 0;
        for (int p = 0; p < 8; ++p) total += out[8 * method + p];
        out[24 + method] = total;
        if (best - score[method] <= 1e-9) {
            sum += total;
            ++count;
            mask |= 1 << method;
        }
    }
    out[27] = sum / count;
    out[28] = mask;
    return VV_OK;
}

VV_EXPORT int vv_ishta_kashta(double jd, double lat, double lon, int mode, double out[14]) {
    double sb[168];
    if (!out) return VV_INVALID;
    const int status = vv_shadbala(jd, lat, lon, mode, sb);
    if (status) return status;
    for (int p = 0; p < 7; ++p) {
        const double *r = sb + 24 * p;
        const double u = r[0];
        double c = r[17];
        if (p == 0) c = r[14] / 2;
        else if (p == 1) c = r[8] / 2;
        if (c > 60) c = 60;
        if (c < 0) c = 0;
        out[2 * p] = sqrt(u * c);
        out[2 * p + 1] = sqrt((60 - u) * (60 - c));
    }
    return VV_OK;
}
