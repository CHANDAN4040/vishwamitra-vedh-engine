/* Yogas of a birth chart: the Pancha Mahapurusha, lunar and solar yogas,
 * Raja and Dhana yogas, Vipareeta Raja yogas, Neecha Bhanga, Parivartana,
 * the 32 Nabhasa yogas of BPHS and a few others in common use.
 *
 * Houses are whole signs from the lagna; aspects are Parashari graha
 * drishti by sign (7th for all, Mars also 4th and 8th, Jupiter 5th and
 * 9th, Saturn 3rd and 10th). Natural benefics are Jupiter, Venus, Mercury
 * and the waxing Moon (within 180 degrees ahead of the Sun); the Sun,
 * Mars, Saturn, the nodes and the waning Moon are malefics. The Nabhasa
 * yogas count the seven planets Sun to Saturn only. */
#include "internal.h"

#include <math.h>

enum { SU, MO, MA, ME, JU, VE, SA, RA, KE, NP = 9 };
static const int lord_of[12] = {MA, VE, ME, MO, SU, ME, VE, MA, JU, SA, SA, JU};
static const int exalted_in[7] = {0, 1, 9, 5, 3, 11, 6};
static const int exalted_here[12] = {SU, MO, -1, JU, -1, ME, SA, -1, -1, MA, -1, VE};

static const char *const names[VV_YOGA_COUNT] = {
    "Ruchaka", "Bhadra", "Hamsa", "Malavya", "Shasha",
    "Sunapha", "Anapha", "Durudhara", "Kemadruma", "Kemadruma bhanga",
    "Gajakesari", "Adhi", "Chandra-Mangala", "Shakata", "Amala",
    "Vesi", "Vasi", "Ubhayachari", "Budha-Aditya",
    "Guru-Chandala", "Grahana", "Shrapit", "Angaraka", "Kaal Sarp",
    "Raja (Parashari)", "Yogakaraka", "Dhana", "Harsha", "Sarala", "Vimala",
    "Neecha Bhanga", "Maha Parivartana", "Khala Parivartana", "Dainya Parivartana",
    "Lakshmi", "Shubha Kartari", "Papa Kartari", "Chatussagara",
    "Mahabhagya (male)", "Mahabhagya (female)", "Saraswati", "Parvata", "Kahala",
    "Chamara", "Shankha",
    "Rajju", "Musala", "Nala", "Mala", "Sarpa",
    "Gada", "Shakata (Nabhasa)", "Vihaga", "Shringataka", "Hala", "Vajra", "Yava",
    "Kamala", "Vapi", "Yupa", "Ishu", "Shakti", "Danda", "Nauka", "Koota", "Chhatra",
    "Chapa", "Ardhachandra", "Chakra", "Samudra",
    "Vallaki", "Daama", "Paasha", "Kedara", "Shoola", "Yuga", "Gola",
};

VV_EXPORT int vv_yoga_name(int yoga, const char **name) {
    if (!name || yoga < 0 || yoga >= VV_YOGA_COUNT) return VV_INVALID;
    *name = names[yoga];
    return VV_OK;
}

typedef struct {
    double lon[NP];
    int sign[NP];
    int house[NP];  /* 1-12 from the lagna */
    int lagna;
    int benefic[NP];
} chart_t;

static int sign_of(double lon) { return (int)floor(vv_wrap(lon) / 30) % 12; }
static int own(int p, int s) { return p < 7 && (lord_of[s] == p); }
static int exalted(int p, int s) { return p < 7 && exalted_in[p] == s; }
static int debilitated(int p, int s) { return p < 7 && (exalted_in[p] + 6) % 12 == s; }
static int kendra(int h) { return h == 1 || h == 4 || h == 7 || h == 10; }
static int trikona(int h) { return h == 1 || h == 5 || h == 9; }
static int dusthana(int h) { return h == 6 || h == 8 || h == 12; }
/* House of sign s counted from sign from (1-12). */
static int from(int base, int s) { return (s - base + 12) % 12 + 1; }
static int lord_of_house(const chart_t *c, int h) { return lord_of[(c->lagna + h - 1) % 12]; }

/* Does planet p aspect sign s (graha drishti by sign)? */
static int aspects(const chart_t *c, int p, int s) {
    if (p >= RA) return 0;
    const int h = from(c->sign[p], s);
    if (h == 7) return 1;
    if (p == MA) return h == 4 || h == 8;
    if (p == JU) return h == 5 || h == 9;
    if (p == SA) return h == 3 || h == 10;
    return 0;
}
/* Conjunction, mutual aspect or exchange of signs. */
static int related(const chart_t *c, int a, int b) {
    if (a == b) return 0;
    if (c->sign[a] == c->sign[b]) return 1;
    if (aspects(c, a, c->sign[b]) && aspects(c, b, c->sign[a])) return 1;
    return own(a, c->sign[b]) && own(b, c->sign[a]);
}
static int strong(const chart_t *c, int p) {
    return own(p, c->sign[p]) || exalted(p, c->sign[p]) || kendra(c->house[p]) ||
           trikona(c->house[p]);
}
/* Planets Mars to Saturn in house h (from base sign). */
static int count_in(const chart_t *c, int base, int h, int with_sun) {
    int n = 0;
    for (int p = with_sun ? SU : MA; p <= SA; ++p) {
        if (p == MO) continue;
        if (from(base, c->sign[p]) == h) ++n;
    }
    return n;
}

static int load(double jd, double lat, double lon, int mode, chart_t *c) {
    double chart[17];
    if (mode < VV_TROPICAL || mode >= VV_AYANAMSA_COUNT ||
        vv_chart_ex(jd, lat, lon, mode, 0, chart))
        return VV_INVALID;
    static const int slot[8] = {SU, MO, ME, VE, MA, JU, SA, RA};
    for (int i = 0; i < 8; ++i) c->lon[slot[i]] = vv_wrap(chart[1 + 2 * i]);
    c->lon[KE] = vv_wrap(c->lon[RA] + 180);
    c->lagna = sign_of(chart[0]);
    for (int p = 0; p < NP; ++p) {
        c->sign[p] = sign_of(c->lon[p]);
        c->house[p] = from(c->lagna, c->sign[p]);
    }
    const int waxing = vv_wrap(c->lon[MO] - c->lon[SU]) < 180;
    for (int p = 0; p < NP; ++p)
        c->benefic[p] = p == JU || p == VE || p == ME || (p == MO && waxing);
    return VV_OK;
}

/* Nabhasa: are the seven planets confined to houses in the mask (bit h-1)? */
static int confined(const chart_t *c, unsigned mask) {
    for (int p = SU; p <= SA; ++p)
        if (!(mask & (1u << (c->house[p] - 1)))) return 0;
    return 1;
}
/* ... and is each house in the mask occupied? */
static int fills(const chart_t *c, unsigned mask) {
    unsigned seen = 0;
    for (int p = SU; p <= SA; ++p) seen |= 1u << (c->house[p] - 1);
    return confined(c, mask) && seen == mask;
}
static unsigned houses(int a, int b, int d) {
    unsigned m = 0;
    for (int h = a; h <= b; ++h) m |= 1u << (((h - 1) % 12 + d) % 12);
    return m;
}

VV_EXPORT int vv_yogas(double jd, double lat, double lon, int mode, double out[77]) {
    chart_t c;
    if (!out || load(jd, lat, lon, mode, &c)) return VV_INVALID;
    for (int i = 0; i < VV_YOGA_COUNT; ++i) out[i] = 0;
    int y = 0;

    /* Pancha Mahapurusha: Mars, Mercury, Jupiter, Venus, Saturn in own or
     * exaltation sign in a kendra from the lagna. */
    static const int maha[5] = {MA, ME, JU, VE, SA};
    for (int i = 0; i < 5; ++i) {
        const int p = maha[i];
        out[y++] = kendra(c.house[p]) && (own(p, c.sign[p]) || exalted(p, c.sign[p]));
    }
    /* Lunar yogas (planets Mars to Saturn, not the Sun or nodes). */
    const int second = count_in(&c, c.sign[MO], 2, 0), twelfth = count_in(&c, c.sign[MO], 12, 0);
    out[y++] = second > 0 && twelfth == 0;                  /* Sunapha */
    out[y++] = twelfth > 0 && second == 0;                  /* Anapha */
    out[y++] = second > 0 && twelfth > 0;                   /* Durudhara */
    const int kema = second == 0 && twelfth == 0;
    out[y++] = kema;                                        /* Kemadruma */
    int bhanga = 0;
    for (int p = SU; p <= SA; ++p) {
        if (p != MO && (kendra(c.house[p]) || kendra(from(c.sign[MO], c.sign[p])))) bhanga = 1;
        if (p == MO && kendra(c.house[MO])) bhanga = 1;
    }
    out[y++] = kema && bhanga;                              /* Kemadruma bhanga */
    out[y++] = kendra(from(c.sign[MO], c.sign[JU]));        /* Gajakesari */
    int adhi = 1;
    static const int gentle[3] = {ME, JU, VE};
    for (int i = 0; i < 3; ++i) {
        const int h = from(c.sign[MO], c.sign[gentle[i]]);
        if (h < 6 || h > 8) adhi = 0;
    }
    out[y++] = adhi;                                        /* Adhi */
    out[y++] = c.sign[MO] == c.sign[MA];                    /* Chandra-Mangala */
    out[y++] = dusthana(from(c.sign[JU], c.sign[MO]));      /* Shakata */
    int amala = 0;
    for (int base = 0; base < 2; ++base) {
        const int s = ((base ? c.sign[MO] : c.lagna) + 9) % 12;
        int good = 0, bad = 0;
        for (int p = SU; p < NP; ++p) {
            if (p == MO && base) continue;
            if (c.sign[p] == s) {
                if (p == JU || p == VE || p == ME) ++good;
                else ++bad;
            }
        }
        if (good && !bad) amala = 1;
    }
    out[y++] = amala;                                       /* Amala */
    /* Solar yogas (planets Mars to Saturn, not the Moon). */
    const int s2 = count_in(&c, c.sign[SU], 2, 0), s12 = count_in(&c, c.sign[SU], 12, 0);
    out[y++] = s2 > 0 && s12 == 0;                          /* Vesi */
    out[y++] = s12 > 0 && s2 == 0;                          /* Vasi */
    out[y++] = s2 > 0 && s12 > 0;                           /* Ubhayachari */
    out[y++] = c.sign[SU] == c.sign[ME];                    /* Budha-Aditya */
    /* Node combinations. */
    out[y++] = c.sign[JU] == c.sign[RA] || c.sign[JU] == c.sign[KE];
    out[y++] = c.sign[SU] == c.sign[RA] || c.sign[SU] == c.sign[KE] ||
               c.sign[MO] == c.sign[RA] || c.sign[MO] == c.sign[KE];
    out[y++] = c.sign[SA] == c.sign[RA];
    out[y++] = c.sign[MA] == c.sign[RA] || c.sign[MA] == c.sign[KE];
    int ahead = 0, behind = 0;
    for (int p = SU; p <= SA; ++p) {
        if (vv_wrap(c.lon[p] - c.lon[RA]) < 180) ++ahead;
        else ++behind;
    }
    out[y++] = ahead == 7 || behind == 7;                   /* Kaal Sarp */
    /* Raja yoga: pairs of a kendra lord and a trikona lord in conjunction,
     * mutual aspect or exchange; Yogakaraka: one planet ruling both a
     * kendra and a trikona (other than the lagna). */
    int raja = 0, karaka = 0;
    for (int a = SU; a <= SA; ++a)
        for (int b = a + 1; b <= SA; ++b) {
            int ka = 0, kb = 0, ta = 0, tb = 0;
            for (int h = 1; h <= 12; ++h) {
                const int l = lord_of_house(&c, h);
                if (kendra(h)) { ka |= l == a; kb |= l == b; }
                if (trikona(h)) { ta |= l == a; tb |= l == b; }
            }
            if (((ka && tb) || (kb && ta)) && related(&c, a, b)) ++raja;
        }
    for (int p = SU; p <= SA; ++p) {
        int k = 0, t = 0;
        for (int h = 2; h <= 12; ++h) {
            if (lord_of_house(&c, h) != p) continue;
            if (kendra(h)) k = 1;
            if (trikona(h)) t = 1;
        }
        if (k && t) karaka = 1;
    }
    out[y++] = raja;
    out[y++] = karaka;
    /* Dhana yoga: pairs among the lords of 1, 2, 5, 9 and 11 related. */
    int dhana = 0;
    for (int a = SU; a <= SA; ++a)
        for (int b = a + 1; b <= SA; ++b) {
            int ia = 0, ib = 0;
            static const int wealth[5] = {1, 2, 5, 9, 11};
            for (int i = 0; i < 5; ++i) {
                ia |= lord_of_house(&c, wealth[i]) == a;
                ib |= lord_of_house(&c, wealth[i]) == b;
            }
            if (ia && ib && related(&c, a, b)) ++dhana;
        }
    out[y++] = dhana;
    /* Vipareeta Raja: lord of 6 (Harsha), 8 (Sarala), 12 (Vimala) in a
     * dusthana. */
    out[y++] = dusthana(c.house[lord_of_house(&c, 6)]);
    out[y++] = dusthana(c.house[lord_of_house(&c, 8)]);
    out[y++] = dusthana(c.house[lord_of_house(&c, 12)]);
    /* Neecha Bhanga: debilitated planets whose fall is cancelled by the lord
     * of the sign, the lord of its exaltation sign, or the planet exalted in
     * that sign standing in a kendra from the lagna or the Moon. */
    int neecha = 0;
    for (int p = SU; p <= SA; ++p) {
        if (!debilitated(p, c.sign[p])) continue;
        const int cand[3] = {lord_of[c.sign[p]], lord_of[exalted_in[p]], exalted_here[c.sign[p]]};
        for (int i = 0; i < 3; ++i) {
            const int q = cand[i];
            if (q < 0) continue;
            if (kendra(c.house[q]) || kendra(from(c.sign[MO], c.sign[q]))) {
                ++neecha;
                break;
            }
        }
    }
    out[y++] = neecha;
    /* Parivartana: two lords in each other's signs. Maha between lords of
     * 1, 2, 4, 5, 7, 9, 10, 11; Dainya with the lord of 6, 8 or 12; Khala
     * with the lord of 3 (and not Dainya). */
    int maha_p = 0, khala = 0, dainya = 0;
    for (int a = SU; a <= SA; ++a)
        for (int b = a + 1; b <= SA; ++b) {
            if (!(own(a, c.sign[b]) && own(b, c.sign[a]))) continue;
            const int ha = from(c.lagna, c.sign[b]), hb = from(c.lagna, c.sign[a]);
            if (dusthana(ha) || dusthana(hb)) ++dainya;
            else if (ha == 3 || hb == 3) ++khala;
            else ++maha_p;
        }
    out[y++] = maha_p;
    out[y++] = khala;
    out[y++] = dainya;
    /* Lakshmi: the 9th lord in own or exaltation sign in a kendra or
     * trikona, and the lagna lord strong. */
    {
        const int l9 = lord_of_house(&c, 9), l1 = lord_of_house(&c, 1);
        out[y++] = (own(l9, c.sign[l9]) || exalted(l9, c.sign[l9])) &&
                   (kendra(c.house[l9]) || trikona(c.house[l9])) && strong(&c, l1);
    }
    /* Kartari: natural benefics (malefics) in both the 2nd and 12th from the
     * lagna, and none of the other kind there. */
    {
        int b2 = 0, b12 = 0, m2 = 0, m12 = 0;
        for (int p = SU; p < NP; ++p) {
            if (c.house[p] == 2) ++*(c.benefic[p] ? &b2 : &m2);
            if (c.house[p] == 12) ++*(c.benefic[p] ? &b12 : &m12);
        }
        out[y++] = b2 && b12 && !m2 && !m12;
        out[y++] = m2 && m12 && !b2 && !b12;
    }
    /* Chatussagara: every kendra occupied (Sun to Saturn). */
    {
        unsigned seen = 0;
        for (int p = SU; p <= SA; ++p) seen |= 1u << (c.house[p] - 1);
        out[y++] = (seen & 0x249u) == 0x249u;
    }
    /* Mahabhagya: by day, lagna, Sun and Moon in odd signs (for a man); by
     * night, in even signs (for a woman). */
    {
        double day[12];
        const int ok = vv_hindu_day(jd, lat, lon, mode, day) == VV_OK;
        const int by_day = ok && jd >= day[0] && jd < day[1];
        const int odd = c.lagna % 2 == 0 && c.sign[SU] % 2 == 0 && c.sign[MO] % 2 == 0;
        const int even = c.lagna % 2 == 1 && c.sign[SU] % 2 == 1 && c.sign[MO] % 2 == 1;
        out[y++] = ok && by_day && odd;
        out[y++] = ok && !by_day && even;
    }
    /* Saraswati: Jupiter, Venus and Mercury in kendras, trikonas or the
     * 2nd, Jupiter in own, exaltation or a friend's sign. */
    {
        int good = 1;
        for (int i = 0; i < 3; ++i) {
            const int h = c.house[gentle[i]];
            if (!(kendra(h) || trikona(h) || h == 2)) good = 0;
        }
        const int disp = lord_of[c.sign[JU]];
        /* vv_natural_relation uses the order Su Mo Ma Me Ju Ve Sa, the same
         * as this file's. */
        const int friendly = own(JU, c.sign[JU]) || exalted(JU, c.sign[JU]) ||
                             vv_natural_relation[JU][disp] == 1;
        out[y++] = good && friendly;
    }
    /* Parvata: benefics in kendras, and the 6th and 8th empty or holding
     * only benefics. */
    {
        int benefic_kendra = 0, bad = 0;
        for (int p = SU; p < NP; ++p) {
            if (c.benefic[p] && kendra(c.house[p])) benefic_kendra = 1;
            if ((c.house[p] == 6 || c.house[p] == 8) && !c.benefic[p]) bad = 1;
        }
        out[y++] = benefic_kendra && !bad;
    }
    /* Kahala: lords of 4 and 9 in kendras from each other, lagna lord
     * strong. */
    {
        const int l4 = lord_of_house(&c, 4), l9 = lord_of_house(&c, 9);
        out[y++] = l4 != l9 && kendra(from(c.sign[l4], c.sign[l9])) &&
                   strong(&c, lord_of_house(&c, 1));
    }
    /* Chamara: lagna lord exalted in a kendra and aspected by Jupiter. */
    {
        const int l1 = lord_of_house(&c, 1);
        out[y++] = exalted(l1, c.sign[l1]) && kendra(c.house[l1]) &&
                   (l1 == JU || aspects(&c, JU, c.sign[l1]));
    }
    /* Shankha: lords of 5 and 6 in kendras from each other, lagna lord
     * strong. */
    {
        const int l5 = lord_of_house(&c, 5), l6 = lord_of_house(&c, 6);
        out[y++] = l5 != l6 && kendra(from(c.sign[l5], c.sign[l6])) &&
                   strong(&c, lord_of_house(&c, 1));
    }

    /* --- Nabhasa yogas (BPHS 35) --- */
    {
        int movable = 1, fixed = 1, dual = 1;
        for (int p = SU; p <= SA; ++p) {
            const int k = c.sign[p] % 3;
            movable &= k == 0;
            fixed &= k == 1;
            dual &= k == 2;
        }
        out[y++] = movable;  /* Rajju */
        out[y++] = fixed;    /* Musala */
        out[y++] = dual;     /* Nala */
        /* Mala: benefics in three kendras, no malefic in a kendra; Sarpa the
         * reverse. Benefics here: Mercury, Jupiter, Venus, waxing Moon. */
        unsigned bk = 0, mk = 0;
        for (int p = SU; p <= SA; ++p) {
            if (!kendra(c.house[p])) continue;
            if (c.benefic[p]) bk |= 1u << c.house[p];
            else mk |= 1u << c.house[p];
        }
        int nb = 0, nm = 0;
        for (int h = 1; h <= 10; h += 3) {
            nb += (bk >> h) & 1;
            nm += (mk >> h) & 1;
        }
        out[y++] = nb >= 3 && !mk;  /* Mala */
        out[y++] = nm >= 3 && !bk;  /* Sarpa */
    }
    /* Akriti yogas, by houses holding all seven planets. */
    {
        const unsigned H1 = 1u, H4 = 1u << 3, H7 = 1u << 6, H10 = 1u << 9;
        out[y++] = fills(&c, H1 | H4) || fills(&c, H4 | H7) || fills(&c, H7 | H10) ||
                   fills(&c, H10 | H1);                               /* Gada */
        out[y++] = fills(&c, H1 | H7);                                /* Shakata */
        out[y++] = fills(&c, H4 | H10);                               /* Vihaga */
        out[y++] = fills(&c, H1 | 1u << 4 | 1u << 8);                 /* Shringataka */
        out[y++] = fills(&c, 1u << 1 | 1u << 5 | H10) || fills(&c, 1u << 2 | H7 | 1u << 10) ||
                   fills(&c, H4 | 1u << 7 | 1u << 11);                /* Hala */
        int vajra = 1, yava = 1;
        for (int p = SU; p <= SA; ++p) {
            const int h = c.house[p];
            vajra &= c.benefic[p] ? (h == 1 || h == 7) : (h == 4 || h == 10);
            yava &= c.benefic[p] ? (h == 4 || h == 10) : (h == 1 || h == 7);
        }
        out[y++] = vajra;
        out[y++] = yava;
        out[y++] = fills(&c, H1 | H4 | H7 | H10);                     /* Kamala */
        out[y++] = confined(&c, 1u << 1 | 1u << 4 | 1u << 7 | 1u << 10) ||
                   confined(&c, 1u << 2 | 1u << 5 | 1u << 8 | 1u << 11); /* Vapi */
        out[y++] = confined(&c, houses(1, 4, 0));                    /* Yupa */
        out[y++] = confined(&c, houses(4, 7, 0));                    /* Ishu */
        out[y++] = confined(&c, houses(7, 10, 0));                   /* Shakti */
        out[y++] = confined(&c, houses(10, 13, 0));                  /* Danda */
        out[y++] = confined(&c, houses(1, 7, 0));                    /* Nauka */
        out[y++] = confined(&c, houses(4, 10, 0));                   /* Koota */
        out[y++] = confined(&c, houses(7, 13, 0));                   /* Chhatra */
        out[y++] = confined(&c, houses(10, 16, 0));                  /* Chapa */
        int ardha = 0;
        for (int start = 2; start <= 12; ++start)
            if (!kendra(start) && confined(&c, houses(start, start + 6, 0))) ardha = 1;
        out[y++] = ardha;                                             /* Ardhachandra */
        out[y++] = fills(&c, 0x555u);                                 /* Chakra: 1,3,5,7,9,11 */
        out[y++] = fills(&c, 0xAAAu);                                 /* Samudra: 2,4,...,12 */
    }
    /* Sankhya yogas: the number of signs the seven planets occupy. */
    {
        unsigned seen = 0;
        for (int p = SU; p <= SA; ++p) seen |= 1u << c.sign[p];
        int n = 0;
        for (int s = 0; s < 12; ++s) n += (seen >> s) & 1;
        for (int k = 7; k >= 1; --k) out[y++] = n == k;
    }
    return y == VV_YOGA_COUNT ? VV_OK : VV_INVALID;
}
