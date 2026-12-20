"""Measure observed-minus-computed residuals on an explicit reference sample."""
import argparse
import ctypes as ct
from datetime import datetime, timezone
import gzip
import json
import math
import os
from pathlib import Path

D, I = ct.c_double, ct.c_int


class Position(ct.Structure):
    _fields_ = [("longitude", D), ("latitude", D), ("distance", D)]


def check(status, message):
    if status:
        raise ValueError(f"{message} (engine status {status})")


def unit_vector(lon, lat):
    lon, lat = math.radians(lon), math.radians(lat)
    return (math.cos(lat) * math.cos(lon), math.cos(lat) * math.sin(lon), math.sin(lat))


def stars(lib, samples, catalogue):
    lib.vv_gaia_star_position.argtypes = [D, ct.c_char_p, ct.c_char_p, ct.POINTER(Position)]
    misses = []
    result = Position()
    for sample in samples:
        jd, lon, lat = sample["ut_jd"], sample["longitude_deg"], sample["latitude_deg"]
        key = sample["source_id"]
        if not isinstance(key, str) or not all(map(math.isfinite, (jd, lon, lat))) or abs(lat) > 90:
            raise ValueError("invalid stellar reference; Gaia source_id must be a decimal string")
        check(lib.vv_gaia_star_position(jd, os.fsencode(catalogue), key.encode("ascii"),
                                        ct.byref(result)), f"cannot compute Gaia source {key}")
        chord = math.dist(unit_vector(lon, lat), unit_vector(result.longitude, result.latitude))
        misses.append(math.degrees(2 * math.asin(min(1, chord / 2))) * 3600000)
    return misses, {}


def satellites(lib, samples, elements, frame):
    lib.vv_sat_state.argtypes = [ct.c_char_p, D, I, D * 6, ct.POINTER(I)]
    lib.vv_sat_elements.argtypes = [ct.c_char_p, D * 12]
    info, state, flags = (D * 12)(), (D * 6)(), I()
    check(lib.vv_sat_elements(elements, info), "invalid TLE/OMM")
    misses, ages, used_flags = [], [], 0
    for sample in samples:
        jd, position = sample["utc_jd"], sample["position_km"]
        if not math.isfinite(jd) or len(position) != 3 or not all(map(math.isfinite, position)):
            raise ValueError("reference positions must be finite three-component vectors in km")
        check(lib.vv_sat_state(elements, jd, frame, state, ct.byref(flags)),
              f"cannot compute satellite state at {jd}")
        misses.append(math.dist(position, state[:3]))
        ages.append(jd - info[0])
        used_flags |= flags.value
    return misses, {"element_age_days_min": min(ages), "element_age_days_max": max(ages),
                    "time_flags_or": used_flags}


def sp3_samples(lib, path, prn):
    """Read GPS-time ESA/IGS SP3 position samples in their terrestrial frame."""
    lib.vv_time_convert.argtypes = [D, D, I, I, D * 2, ct.POINTER(I)]
    read = gzip.open if path.suffix == ".gz" else open
    samples, gps_time, jd = [], False, None
    utc = (D * 2)()
    with read(path, "rt", encoding="ascii") as stream:
        head = next(stream)
        if not head.startswith(("#cP", "#dP", "#cV", "#dV")):
            raise ValueError("expected an SP3-c or SP3-d product")
        frame = head[46:51].strip()
        if not frame.upper().startswith(("IGS", "ITR", "IGB")):
            raise ValueError(f"expected a terrestrial SP3 reference frame, received {frame!r}")
        for line in stream:
            if line.startswith("%c") and "GPS" in line.split():
                gps_time = True
            elif line.startswith("*"):
                if not gps_time:
                    raise ValueError("expected GPS time in the SP3 header")
                y, m, d, hour, minute, second = line[1:].split()
                day = datetime(int(y), int(m), int(d), tzinfo=timezone.utc).timestamp() / 86400 + 2440587.5
                tai = (int(hour) * 3600 + int(minute) * 60 + float(second) + 19) / 86400
                check(lib.vv_time_convert(day, tai, 1, 0, utc, None), "cannot convert SP3 GPS time")
                jd = utc[0] + utc[1]
            elif line.startswith("P" + prn):
                position = [float(line[i:i + 14]) for i in (4, 18, 32)]
                if jd is None:
                    raise ValueError("SP3 position before its epoch")
                if any(position) and all(abs(value) < 999999 for value in position):
                    samples.append({"utc_jd": jd, "position_km": position})
    if not samples:
        raise ValueError(f"no valid positions for {prn}")
    return {"source": f"{path.name} / {prn} / {frame}", "samples": samples}


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("library", type=Path)
    cli.add_argument("reference", type=Path)
    cli.add_argument("--ephemeris", type=Path, required=True)
    cli.add_argument("--eop", type=Path)
    options = cli.add_subparsers(dest="kind", required=True)
    options.add_parser("stars").add_argument("catalogue", type=Path)
    sat = options.add_parser("satellite")
    sat.add_argument("elements", type=Path)
    sat.add_argument("--frame", choices=("TEME", "ITRS", "GCRS"), required=True)
    sat.add_argument("--sp3-prn", help="read the reference as a GPS-time SP3 file (for example G16)")
    args = cli.parse_args()
    lib = ct.CDLL(str(args.library.resolve()))
    lib.vv_load_data.argtypes = lib.vv_load_eop.argtypes = [ct.c_char_p]
    check(lib.vv_load_data(os.fsencode(args.ephemeris)), "cannot load ephemeris")
    if args.eop:
        check(lib.vv_load_eop(os.fsencode(args.eop)), "cannot load EOP")
    if args.kind == "satellite" and args.sp3_prn:
        if args.frame != "ITRS" or len(args.sp3_prn) != 3:
            cli.error("SP3 comparisons require --frame ITRS and a three-character satellite ID")
        data = sp3_samples(lib, args.reference, args.sp3_prn)
    else:
        data = json.loads(args.reference.read_text())
    if not data["source"] or not data["samples"]:
        cli.error("include a source and at least one reference sample")
    if args.kind == "stars":
        residuals, details = stars(lib, data["samples"], args.catalogue)
        unit = "mas"
    else:
        residuals, details = satellites(lib, data["samples"], args.elements.read_bytes(),
                                       ("TEME", "ITRS", "GCRS").index(args.frame))
        unit = "km"
    n = len(residuals)
    print(json.dumps({"source": data["source"], "samples": n, "unit": unit,
                      "rms": math.hypot(*residuals) / math.sqrt(n),
                      "p95": sorted(residuals)[math.ceil(.95 * n) - 1],
                      "max": max(residuals), **details}, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
