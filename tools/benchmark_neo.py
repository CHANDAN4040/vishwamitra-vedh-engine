#!/usr/bin/env python3
"""Compare NEO approach errors on the checked-in JPL SBDB/CAD cases."""

import argparse
import ctypes as ct
import json
import os
from pathlib import Path
from statistics import median
from time import perf_counter

D = ct.c_double
I = ct.c_int
AU_KM = 149597870.7
EARTH, USER = 10, 60
TEST_DATA = Path(__file__).resolve().parents[1] / "tests"
TT, TDB = 2, 3


def load_library(path):
    lib = ct.CDLL(str(path.resolve()))
    lib.vv_load_data.argtypes = [ct.c_char_p]
    lib.vv_add_data.argtypes = [ct.c_char_p]
    lib.vv_load_asteroids.argtypes = [ct.c_char_p]
    lib.vv_time_convert.argtypes = [D, D, I, I, D * 2, ct.POINTER(I)]
    lib.vv_set_user_barycentric_state.argtypes = [I] + [D] * 7
    lib.vv_set_user_comet.argtypes = [I] + [D] * 7 + [I]
    lib.vv_set_nongrav_law.argtypes = [I] + [D] * 8
    lib.vv_set_nongrav.argtypes = [I] + [D] * 3
    lib.vv_next_close_approach.argtypes = [I, I, D, D, D * 3]
    lib.vv_moid.argtypes = [I, I, D, D * 5]
    return lib


def check(status, operation):
    if status:
        raise RuntimeError(f"{operation} returned {status}")


def orbit(lib, elements, perturbed):
    e = elements
    check(lib.vv_set_user_comet(0, e["epoch"], e["q"], e["e"], e["i"],
                                e["peri"], e["node"], e["tp"], perturbed), "set orbit")


def configure(lib, core, earth, asteroids, j2):
    check(lib.vv_load_data(os.fsencode(core)), "load core ephemeris")
    lib.vv_unload_asteroids()
    if earth:
        check(lib.vv_add_data(os.fsencode(earth)), "add Earth ephemeris")
    if asteroids:
        check(lib.vv_load_asteroids(os.fsencode(asteroids)), "load asteroid elements")
    check(lib.vv_set_earth_j2(j2), "set Earth J2")


def apophis_short_arc(lib, case):
    def to_tt(tdb):
        parts = (D * 2)()
        check(lib.vv_time_convert(tdb, 0, TDB, TT, parts, None), "convert TDB to TT")
        return sum(parts)

    start = to_tt(case["start_tdb"])
    check(lib.vv_set_user_barycentric_state(0, start, *case["barycentric_icrf_state"]),
          "seed the Horizons state")
    check(lib.vv_set_nongrav(USER, 0, 0, 0), "clear the extra forces")
    out = (D * 3)()
    check(lib.vv_next_close_approach(USER, EARTH, start, start + 15, out),
          "search in the Apophis short arc")
    return ((out[0] - to_tt(case["closest_tdb"])) * 86400,
            (out[1] - case["distance_au"]) * AU_KM,
            out[2] - case["speed_km_s"])


def measure(lib, core, earth, asteroids, j2, cases, repeat):
    elapsed = []
    for _ in range(repeat):
        configure(lib, core, earth, asteroids, j2)
        start = perf_counter()
        approaches = []
        for case in cases["approaches"]:
            orbit(lib, case["elements"], 1)
            check(lib.vv_set_nongrav_law(USER, *case["nongrav"], *case["law"]), "set forces")
            out = (D * 3)()
            check(lib.vv_next_close_approach(USER, EARTH, case["jd"] - 5, case["jd"] + 5, out),
                  f"search for {case['des']}")
            approaches.append((case["des"], (out[0] - case["jd"]) * 86400,
                               (out[1] - case["dist"]) * AU_KM, out[2] - case["v_rel"]))
        elapsed.append(perf_counter() - start)
    moids = []
    for case in cases["moid"]:
        orbit(lib, case["elements"], 0)
        out = (D * 5)()
        check(lib.vv_moid(USER, EARTH, case["elements"]["epoch"], out), f"MOID for {case['des']}")
        moids.append(abs(out[0] - case["moid_earth"]))
    return approaches, max(moids), median(elapsed) * 1000


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("core", type=Path)
    parser.add_argument("--earth", type=Path)
    parser.add_argument("--asteroids", type=Path)
    parser.add_argument("--repeat", type=int, default=3)
    args = parser.parse_args()
    if args.repeat < 1:
        parser.error("--repeat must be positive")
    lib = load_library(args.library)
    cases = json.loads((TEST_DATA / "neo_cases.json").read_text())
    modes = [("core", None, None, 0), ("J2", None, None, 1)]
    if args.asteroids:
        modes.append(("asteroids", None, args.asteroids, 0))
    if args.earth:
        modes.append(("Earth", args.earth, None, 0))
    if args.earth and args.asteroids:
        modes.append(("all", args.earth, args.asteroids, 1))
    for name, earth, asteroids, j2 in modes:
        approaches, moid, elapsed = measure(lib, args.core, earth, asteroids, j2, cases, args.repeat)
        print(f"{name}: max Earth MOID error {moid:.3g} AU, seven approaches {elapsed:.1f} ms")
        for des, time, distance, speed in approaches:
            print(f"  {des:>8s}  {time:+10.3f} s  {distance:+11.3f} km  {speed:+.6f} km/s")
        print(flush=True)
    if args.earth:
        case = json.loads((TEST_DATA / "nbody_cases.json").read_text())["apophis_encounter"]
        for name, earth, j2 in (("core", None, 0), ("Earth", args.earth, 0),
                                ("Earth and J2", args.earth, 1)):
            configure(lib, args.core, earth, None, j2)
            time, distance, speed = apophis_short_arc(lib, case)
            print(f"Apophis Horizons short arc, {name}: "
                  f"{time:+.6f} s, {distance:+.6f} km, {speed:+.9f} km/s")


if __name__ == "__main__":
    main()
