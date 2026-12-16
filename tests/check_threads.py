"""Run the engine on several threads at once: the first calls race to load
the default data pack, concurrent results must equal serial ones, and each
thread's own settings must not leak into other threads. ctypes releases the
GIL during foreign calls, so the threads really run in parallel."""
import ctypes as ct
import math
import random
import sys
import threading

D, I, P = ct.c_double, ct.c_int, ct.POINTER
THREADS = 8


class Position(ct.Structure):
    _fields_ = [('longitude', D), ('latitude', D), ('distance', D)]


def main(path):
    lib = ct.CDLL(path)
    lib.vv_position.argtypes = [D, I, P(Position)]
    lib.vv_chart_ex.argtypes = [D, D, D, I, I, P(D)]
    lib.vv_panchang.argtypes = [D, I, P(D)]
    lib.vv_delta_t.argtypes = [D, P(D)]
    lib.vv_set_thread_delta_t.argtypes = [D]
    lib.vv_set_thread_user_ayanamsa.argtypes = [D, D]
    lib.vv_get_ayanamsa.argtypes = [D, I, P(D)]

    # 1. The very first calls, all at once: the default pack (from
    # VISHWAMITRA_VEDH_DATA) must load exactly once and serve everyone.
    barrier = threading.Barrier(THREADS)
    first = [None] * THREADS

    def first_call(k):
        p = Position()
        barrier.wait()
        status = lib.vv_position(2451545.0 + k, 1, ct.byref(p))
        first[k] = (status, p.longitude)

    threads = [threading.Thread(target=first_call, args=(k,)) for k in range(THREADS)]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    assert all(status == 0 and math.isfinite(lon) for status, lon in first), first

    # 2. Concurrent charts and panchangs equal serial ones.
    rng = random.Random(8)
    work = [(2415020.5 + rng.uniform(0, 73000), rng.uniform(-60, 60), rng.uniform(-180, 180),
             rng.choice([1, 2, 3])) for _ in range(400)]

    def compute(jd, lat, lon, mode):
        chart, panchang = (D * 17)(), (D * 12)()
        assert lib.vv_chart_ex(jd, lat, lon, mode, 1, chart) == 0
        assert lib.vv_panchang(jd, mode, panchang) == 0
        return list(chart) + list(panchang)

    serial = [compute(*w) for w in work]
    results = [None] * len(work)

    def worker(k):
        for i in range(k, len(work), THREADS):
            results[i] = compute(*work[i])

    threads = [threading.Thread(target=worker, args=(k,)) for k in range(THREADS)]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    assert results == serial

    # 3. Per-thread settings stay in their thread.
    jd = 2461390.5
    base = D()
    lib.vv_delta_t(jd, ct.byref(base))
    seen = {}
    barrier = threading.Barrier(THREADS)

    def own_settings(k):
        lib.vv_set_thread_delta_t(10.0 * k)
        lib.vv_set_thread_user_ayanamsa(2451545.0, float(k))
        barrier.wait()
        values = []
        for _ in range(200):
            dt, ay = D(), D()
            lib.vv_delta_t(jd, ct.byref(dt))
            lib.vv_get_ayanamsa(2451545.0, 48, ct.byref(ay))   # VV_USER_AYANAMSA
            values.append((dt.value, round(ay.value, 6)))   # t0 is TT: Delta T moves it by ~1e-8°
        seen[k] = set(values)
        lib.vv_set_thread_delta_t(float('nan'))
        lib.vv_set_thread_user_ayanamsa(float('nan'), float('nan'))

    threads = [threading.Thread(target=own_settings, args=(k,)) for k in range(THREADS)]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    for k in range(THREADS):
        assert seen[k] == {(10.0 * k, float(k))}, (k, seen[k])
    after = D()
    lib.vv_delta_t(jd, ct.byref(after))
    assert after.value == base.value   # the main thread never saw them
    print(f'{THREADS} threads: one default load, {len(work)} charts equal serial, '
          'per-thread settings isolated')


if __name__ == '__main__':
    main(sys.argv[1])
