"""Check namakshar syllables against the published table, the Nadi amsha
count, and vv_chart_json against the engine's own functions. No network
or third-party modules."""
import ctypes as ct
import json
import random
import sys

D, I, P = ct.c_double, ct.c_int, ct.POINTER
LAHIRI = 1
PUBLISHED = """Chu Che Cho La|Li Lu Le Lo|A I U E|O Va Vi Vu|Ve Vo Ka Ki|Ku Gha Nga Chha|
Ke Ko Ha Hi|Hu He Ho Da|Di Du De Do|Ma Mi Mu Me|Mo Ta Ti Tu|Te To Pa Pi|Pu Sha Na Tha|
Pe Po Ra Ri|Ru Re Ro Ta|Ti Tu Te To|Na Ni Nu Ne|No Ya Yi Yu|Ye Yo Bha Bhi|Bhu Dha Pha Dha|
Bhe Bho Ja Ji|Khi Khu Khe Kho|Ga Gi Gu Ge|Go Sa Si Su|Se So Da Di|Du Tha Jha Nya|De Do Cha Chi"""
DEVANAGARI = ("चू चे चो ला ली लू ले लो अ ई उ ए ओ वा वी वू वे वो का की कू घ ङ छ के को हा ही हू हे हो डा "
              "डी डू डे डो मा मी मू मे मो टा टी टू टे टो पा पी पू ष ण ठ पे पो रा री रू रे रो ता ती तू ते तो "
              "ना नी नू ने नो या यी यू ये यो भा भी भू धा फा ढा भे भो जा जी खी खू खे खो गा गी गू गे गो सा सी सू "
              "से सो दा दी दू थ झ ञ दे दो चा ची").split()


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


def text(lib, name, *args):
    f = getattr(lib, name)
    f.argtypes = [I, P(ct.c_char_p)]
    s = ct.c_char_p()
    assert f(*args, ct.byref(s)) == 0
    return s.value.decode('utf-8')


def main(path):
    lib = ct.CDLL(path)
    want = PUBLISHED.replace('\n', '').replace('|', ' ').split()
    assert len(want) == 108 and len(DEVANAGARI) == 108
    for i in range(108):
        assert text(lib, 'vv_namakshar', i + 1) == want[i], i
        assert text(lib, 'vv_namakshar_devanagari', i + 1) == DEVANAGARI[i], i
    for bad in (0, 109):
        assert lib.vv_namakshar(bad, ct.byref(ct.c_char_p())) != 0
    # Nadi amsha: Mesha from the start; in Vrishabha (fixed) the first nadi
    # is 29 deg 48' to 30 deg; in Mithuna (dual) the count begins at 76.
    nadi = lambda x: call(lib, 'vv_nadi_amsha', 3, [D], x)
    assert nadi(0.01)[:3] == [1, 1, 1] and nadi(0.15)[:2] == [1, 2] and nadi(29.99)[0] == 150
    assert nadi(30 + 29.9)[0] == 1 and nadi(30.05)[0] == 150 and nadi(30 + 29.7)[0] == 2
    assert nadi(60.05)[0] == 76 and nadi(60 + 15.05)[0] == 1 and nadi(60 + 29.95)[0] == 75
    assert nadi(90.05)[0] == 1 and nadi(120.05)[0] == 150 and nadi(330.05)[0] == 76
    # JSON.
    lib.vv_chart_json.argtypes = [D, D, D, I, P(ct.c_char_p)]
    import locale
    saved = locale.setlocale(locale.LC_NUMERIC)
    try:
        for loc in ('C', 'de_DE.UTF-8', 'German_Germany.1252', 'fr_FR.UTF-8'):
            try:
                locale.setlocale(locale.LC_NUMERIC, loc)
            except locale.Error:
                continue
            s = ct.c_char_p()
            assert lib.vv_chart_json(2461042, 28.6, 77.2, LAHIRI, ct.byref(s)) == 0
            assert json.loads(s.value)['latitude'] == 28.6
    finally:
        locale.setlocale(locale.LC_NUMERIC, saved)
    rng = random.Random(8)
    for _ in range(40):
        jd = jd_of(1950, 1, 1) + rng.uniform(0, 30000)
        lat, lon = rng.uniform(-55, 55), rng.uniform(-180, 180)
        s = ct.c_char_p()
        assert lib.vv_chart_json(jd, lat, lon, LAHIRI, ct.byref(s)) == 0
        doc = json.loads(s.value)
        c = call(lib, 'vv_chart_ex', 17, [D, D, D, I, I], jd, lat, lon, LAHIRI, 1)
        assert abs(doc['lagna']['longitude'] - c[0] % 360) < 1e-6
        slot = [0, 1, 4, 2, 5, 3, 6, 7, 7]
        names = ['Sun', 'Moon', 'Mars', 'Mercury', 'Jupiter', 'Venus', 'Saturn', 'Rahu', 'Ketu']
        lag = int(c[0] % 360 // 30)
        for i, g in enumerate(doc['grahas']):
            L = (c[1 + 2 * slot[i]] + (180 if i == 8 else 0)) % 360
            assert g['name'] == names[i] and abs(g['longitude'] - L) < 1e-6
            assert g['sign'] == int(L // 30) + 1 and g['house'] == (int(L // 30) - lag) % 12 + 1
            assert g['nakshatra'] == int(L // (40 / 3)) + 1
            assert g['retrograde'] == (c[2 + 2 * slot[i]] < 0)
        pan = call(lib, 'vv_panchang', 12, [D, I], jd, LAHIRI)
        assert doc['panchang']['tithi'] == pan[0] and doc['panchang']['yoga'] == pan[5]
        yogas = call(lib, 'vv_yogas', 77, [D, D, D, I], jd, lat, lon, LAHIRI)
        assert len(doc['yogas']) == sum(1 for y in yogas if y > 0)
        assert len(doc['vimshottari']) == 5
    print('names and json: ok')


if __name__ == '__main__':
    main(sys.argv[1])
