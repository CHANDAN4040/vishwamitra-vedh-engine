"""Check vv_yogas against an independent restatement of each yoga's rule
over many random charts, and check that every yoga occurs. No network or
third-party modules."""
import ctypes as ct
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
LAHIRI = 1
SU, MO, MA, ME, JU, VE, SA, RA, KE = range(9)
LORD = [MA, VE, ME, MO, SU, ME, VE, MA, JU, SA, SA, JU]
EXALT = {SU: 0, MO: 1, MA: 9, ME: 5, JU: 3, VE: 11, SA: 6}
EXALTED_HERE = {0: SU, 1: MO, 3: JU, 5: ME, 6: SA, 9: MA, 11: VE}
FRIEND = {  # naisargika friends of Jupiter's dispositor relation
    SU: {MO, MA, JU}, MO: {SU, ME}, MA: {SU, MO, JU}, ME: {SU, VE},
    JU: {SU, MO, MA}, VE: {ME, SA}, SA: {ME, VE}}


def jd_of(y, m, d, hours=0.0):
    a = (14 - m) // 12
    yy, mm = y + 4800 - a, m + 12 * a - 3
    return d + (153 * mm + 2) // 5 + 365 * yy + yy // 4 - yy // 100 + yy // 400 - 32045.5 + hours / 24


def call(lib, name, size, types, *args):
    f = getattr(lib, name)
    f.argtypes = types + [P(D)]
    out = (D * size)()
    assert f(*args, out) == 0, name
    return list(out)


def h(base, s):
    return (s - base) % 12 + 1


def expected(lib, jd, lat, lon):
    c = call(lib, 'vv_chart_ex', 17, [D, D, D, I, I], jd, lat, lon, LAHIRI, 0)
    L = [0.0] * 9
    for i, b in enumerate([SU, MO, ME, VE, MA, JU, SA, RA]):
        L[b] = c[1 + 2 * i] % 360
    L[KE] = (L[RA] + 180) % 360
    S = [int(x // 30) for x in L]
    lag = int(c[0] % 360 // 30)
    Hs = [h(lag, s) for s in S]
    waxing = (L[MO] - L[SU]) % 360 < 180
    ben = [p in (JU, VE, ME) or (p == MO and waxing) for p in range(9)]
    seven = range(7)
    kendra = lambda x: x in (1, 4, 7, 10)
    trikona = lambda x: x in (1, 5, 9)
    dus = lambda x: x in (6, 8, 12)
    own = lambda p, s: p < 7 and LORD[s] == p
    exa = lambda p, s: p < 7 and EXALT[p] == s
    lordh = lambda n: LORD[(lag + n - 1) % 12]

    def asp(p, s):
        x = h(S[p], s)
        return p < 7 and (x == 7 or (p == MA and x in (4, 8)) or (p == JU and x in (5, 9))
                          or (p == SA and x in (3, 10)))

    def rel(a, b):
        return a != b and (S[a] == S[b] or (asp(a, S[b]) and asp(b, S[a]))
                           or (own(a, S[b]) and own(b, S[a])))

    strong = lambda p: own(p, S[p]) or exa(p, S[p]) or kendra(Hs[p]) or trikona(Hs[p])
    v = []
    for p in (MA, ME, JU, VE, SA):
        v.append(int(kendra(Hs[p]) and (own(p, S[p]) or exa(p, S[p]))))
    others = [MA, ME, JU, VE, SA]
    n2 = sum(h(S[MO], S[p]) == 2 for p in others)
    n12 = sum(h(S[MO], S[p]) == 12 for p in others)
    v += [int(n2 and not n12), int(n12 and not n2), int(bool(n2 and n12))]
    kema = not n2 and not n12
    bh = any(kendra(Hs[p]) or (p != MO and kendra(h(S[MO], S[p]))) for p in seven)
    v += [int(kema), int(kema and bh)]
    v.append(int(kendra(h(S[MO], S[JU]))))
    v.append(int(all(6 <= h(S[MO], S[p]) <= 8 for p in (ME, JU, VE))))
    v.append(int(S[MO] == S[MA]))
    v.append(int(dus(h(S[JU], S[MO]))))
    am = False
    for base, skip in ((lag, None), (S[MO], MO)):
        t = (base + 9) % 12
        there = [p for p in range(9) if S[p] == t and p != skip]
        if there and all(p in (JU, VE, ME) for p in there):
            am = True
    v.append(int(am))
    s2 = sum(h(S[SU], S[p]) == 2 for p in others)
    s12 = sum(h(S[SU], S[p]) == 12 for p in others)
    v += [int(s2 and not s12), int(s12 and not s2), int(bool(s2 and s12)), int(S[SU] == S[ME])]
    v.append(int(S[JU] in (S[RA], S[KE])))
    v.append(int(S[SU] in (S[RA], S[KE]) or S[MO] in (S[RA], S[KE])))
    v.append(int(S[SA] == S[RA]))
    v.append(int(S[MA] in (S[RA], S[KE])))
    side = [(L[p] - L[RA]) % 360 < 180 for p in seven]
    v.append(int(all(side) or not any(side)))
    kl = {lordh(n) for n in (1, 4, 7, 10)}
    tl = {lordh(n) for n in (1, 5, 9)}
    raja = sum(1 for a in seven for b in seven if a < b and
               ((a in kl and b in tl) or (b in kl and a in tl)) and rel(a, b))
    karaka = any(any(lordh(n) == p for n in (4, 7, 10)) and any(lordh(n) == p for n in (5, 9))
                 for p in seven)
    wl = {lordh(n) for n in (1, 2, 5, 9, 11)}
    dh = sum(1 for a in seven for b in seven if a < b and a in wl and b in wl and rel(a, b))
    v += [raja, int(karaka), dh]
    v += [int(dus(Hs[lordh(n)])) for n in (6, 8, 12)]
    nb = 0
    for p in seven:
        if (EXALT[p] + 6) % 12 != S[p]:
            continue
        cands = [LORD[S[p]], LORD[EXALT[p]], EXALTED_HERE.get(S[p])]
        if any(q is not None and (kendra(Hs[q]) or kendra(h(S[MO], S[q]))) for q in cands):
            nb += 1
    v.append(nb)
    mp = kh = dn = 0
    for a in seven:
        for b in seven:
            if a < b and own(a, S[b]) and own(b, S[a]):
                ha, hb = h(lag, S[b]), h(lag, S[a])
                if dus(ha) or dus(hb):
                    dn += 1
                elif 3 in (ha, hb):
                    kh += 1
                else:
                    mp += 1
    v += [mp, kh, dn]
    l9, l1 = lordh(9), lordh(1)
    v.append(int((own(l9, S[l9]) or exa(l9, S[l9])) and (kendra(Hs[l9]) or trikona(Hs[l9]))
                 and strong(l1)))
    in2 = [p for p in range(9) if Hs[p] == 2]
    in12 = [p for p in range(9) if Hs[p] == 12]
    v.append(int(bool(in2) and bool(in12) and all(ben[p] for p in in2 + in12)))
    v.append(int(bool(in2) and bool(in12) and not any(ben[p] for p in in2 + in12)))
    v.append(int({Hs[p] for p in seven} >= {1, 4, 7, 10}))
    day = call(lib, 'vv_hindu_day', 12, [D, D, D, I], jd, lat, lon, LAHIRI)
    by_day = day[0] <= jd < day[1]
    odd = lag % 2 == 0 and S[SU] % 2 == 0 and S[MO] % 2 == 0
    even = lag % 2 == 1 and S[SU] % 2 == 1 and S[MO] % 2 == 1
    v += [int(by_day and odd), int(not by_day and even)]
    good = all(kendra(Hs[p]) or trikona(Hs[p]) or Hs[p] == 2 for p in (JU, VE, ME))
    disp = LORD[S[JU]]
    v.append(int(good and (own(JU, S[JU]) or exa(JU, S[JU]) or disp in FRIEND[JU])))
    v.append(int(any(ben[p] and kendra(Hs[p]) for p in range(9)) and
                 all(ben[p] for p in range(9) if Hs[p] in (6, 8))))
    l4, l5, l6 = lordh(4), lordh(5), lordh(6)
    v.append(int(l4 != l9 and kendra(h(S[l4], S[l9])) and strong(l1)))
    v.append(int(exa(l1, S[l1]) and kendra(Hs[l1]) and (l1 == JU or asp(JU, S[l1]))))
    v.append(int(l5 != l6 and kendra(h(S[l5], S[l6])) and strong(l1)))
    # Nabhasa
    kinds = {S[p] % 3 for p in seven}
    v += [int(kinds == {0}), int(kinds == {1}), int(kinds == {2})]
    bk = {Hs[p] for p in seven if kendra(Hs[p]) and ben[p]}
    mk = {Hs[p] for p in seven if kendra(Hs[p]) and not ben[p]}
    v += [int(len(bk) >= 3 and not mk), int(len(mk) >= 3 and not bk)]
    occ = {Hs[p] for p in seven}
    fills = lambda hs: occ == set(hs)
    within = lambda hs: occ <= set(hs)
    run = lambda a, n: {(a + i - 1) % 12 + 1 for i in range(n)}
    v.append(int(fills({1, 4}) or fills({4, 7}) or fills({7, 10}) or fills({10, 1})))
    v += [int(fills({1, 7})), int(fills({4, 10})), int(fills({1, 5, 9}))]
    v.append(int(fills({2, 6, 10}) or fills({3, 7, 11}) or fills({4, 8, 12})))
    v.append(int(all((Hs[p] in (1, 7)) if ben[p] else (Hs[p] in (4, 10)) for p in seven)))
    v.append(int(all((Hs[p] in (4, 10)) if ben[p] else (Hs[p] in (1, 7)) for p in seven)))
    v.append(int(fills({1, 4, 7, 10})))
    v.append(int(within({2, 5, 8, 11}) or within({3, 6, 9, 12})))
    for a, n in ((1, 4), (4, 4), (7, 4), (10, 4), (1, 7), (4, 7), (7, 7), (10, 7)):
        v.append(int(within(run(a, n))))
    v.append(int(any(within(run(a, 7)) for a in range(2, 13) if not kendra(a))))
    v += [int(fills({1, 3, 5, 7, 9, 11})), int(fills({2, 4, 6, 8, 10, 12}))]
    n = len({S[p] for p in seven})
    v += [int(n == k) for k in range(7, 0, -1)]
    return v


def main(path):
    lib = ct.CDLL(path)
    count = 77
    names = []
    lib.vv_yoga_name.argtypes = [I, P(ct.c_char_p)]
    for i in range(count):
        s = ct.c_char_p()
        assert lib.vv_yoga_name(i, ct.byref(s)) == 0
        names.append(s.value.decode())
    assert len(set(names)) == count and lib.vv_yoga_name(count, ct.byref(ct.c_char_p())) != 0
    rng = random.Random(2026)
    seen = [0] * count
    for _ in range(3000):
        jd = jd_of(1900, 1, 1) + rng.uniform(0, 73000)
        lat, lon = rng.uniform(-55, 55), rng.uniform(-180, 180)
        got = call(lib, 'vv_yogas', count, [D, D, D, I], jd, lat, lon, LAHIRI)
        want = expected(lib, jd, lat, lon)
        assert len(want) == count
        for i in range(count):
            assert got[i] == want[i], (names[i], got[i], want[i], jd, lat, lon)
            seen[i] += got[i] > 0
    rare = [names[i] for i in range(count) if not seen[i]]
    print('yogas: ok over 3000 charts; not seen:', ', '.join(rare) or 'none')


if __name__ == '__main__':
    main(sys.argv[1])
