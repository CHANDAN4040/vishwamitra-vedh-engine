"""Build optional solar eclipse profiles offline from LOLA and site terrain."""
import argparse
import json
import re
from pathlib import Path

import numpy as np

WGS84_A = 6378137.0
WGS84_F = 1 / 298.257223563
MOON_RADIUS = 1737400.0


def bins(azimuth, values, count):
    # Sample angles are at bin centres. The first is true/celestial north.
    index = np.floor(azimuth * count / (2 * np.pi) + 0.5).astype(int) % count
    profile = np.full(count, -np.inf)
    np.maximum.at(profile, index, values)
    if not np.isfinite(profile).all():
        raise ValueError("input does not cover every angle bin; use fewer samples or denser data")
    return profile


def lunar(args, utc):
    import erfa
    import spiceypy as spice

    label = args.label.read_text(encoding="ascii")

    def field(key):
        match = re.search(rf"^\s*{key}\s*=\s*([^\r\n]+)", label, re.M)
        if match is None:
            raise ValueError(f"LOLA label is missing {key}")
        return match.group(1).strip().split(" <")[0]

    rows, cols = int(field("LINES")), int(field("LINE_SAMPLES"))
    if (field("MAP_PROJECTION_TYPE") != '"SIMPLE CYLINDRICAL"'
            or field("POSITIVE_LONGITUDE_DIRECTION") != '"EAST"'
            or field("SAMPLE_TYPE") != "LSB_INTEGER" or int(field("SAMPLE_BITS")) != 16
            or float(field("MINIMUM_LATITUDE")) != -90 or float(field("MAXIMUM_LATITUDE")) != 90
            or float(field("WESTERNMOST_LONGITUDE")) != 0 or float(field("EASTERNMOST_LONGITUDE")) != 360
            or float(field("MAP_PROJECTION_ROTATION")) != 0 or cols != 2 * rows):
        raise ValueError("expected an unrotated global LOLA signed little-endian IMG with its label")
    if args.image.stat().st_size != rows * cols * 2:
        raise ValueError("IMG size does not match the label")
    raster = np.memmap(args.image, dtype="<i2", mode="r", shape=(rows, cols))
    scale, datum = float(field("SCALING_FACTOR")), float(field("OFFSET"))
    et = spice.str2et(utc)
    site = spice.georec(np.deg2rad(args.lon), np.deg2rad(args.lat), args.height / 1000,
                        WGS84_A / 1000, WGS84_F)
    state, light_time = spice.spkcpo("MOON", et, "MOON_ME", "TARGET", "CN",
                                   site, "EARTH", "ITRF93")
    direction = state[:3] / np.linalg.norm(state[:3])
    distance = np.linalg.norm(state[:3]) * 1000
    tdt = spice.unitim(et, "TDB", "TDT")
    pole = spice.pxform("J2000", "MOON_ME", et - light_time) @ erfa.pmat06(2451545.0, tdt / 86400)[2]
    east = np.cross(pole, direction)
    east /= np.linalg.norm(east)
    north = np.cross(direction, east)
    longitude = (np.arange(cols) + 0.5) * (2 * np.pi / cols)
    cos_lon, sin_lon = np.cos(longitude), np.sin(longitude)
    outline = np.full(args.samples, -np.inf)
    # Scan in stripes so even high-resolution maps do not need to fit in RAM.
    for first in range(0, rows, 64):
        last = min(rows, first + 64)
        lat = np.pi / 2 - (np.arange(first, last) + 0.5) * (np.pi / rows)
        radius = datum + scale * raster[first:last].astype(float)
        x = radius * np.cos(lat)[:, None] * cos_lon
        y = radius * np.cos(lat)[:, None] * sin_lon
        z = radius * np.sin(lat)[:, None]
        e = x * east[0] + y * east[1] + z * east[2]
        n = x * north[0] + y * north[1] + z * north[2]
        depth = distance + x * direction[0] + y * direction[1] + z * direction[2]
        angle = np.arctan2(e, n)
        index = np.floor(angle * args.samples / (2 * np.pi) + 0.5).astype(int) % args.samples
        np.maximum.at(outline, index, np.hypot(e, n) / depth)
    if not np.isfinite(outline).all():
        raise ValueError("lunar map is too sparse for the requested number of angle samples")
    utc_jd = 2451545.0 + (et - spice.deltet(et, "ET")) / 86400
    return utc_jd, distance * np.sin(np.arctan(outline)) - MOON_RADIUS


def terrestrial_xyz(lat, lon, height):
    latitude, longitude = np.deg2rad(lat), np.deg2rad(lon)
    e2 = WGS84_F * (2 - WGS84_F)
    n = WGS84_A / np.sqrt(1 - e2 * np.sin(latitude) ** 2)
    x = (n + height) * np.cos(latitude) * np.cos(longitude)
    y = (n + height) * np.cos(latitude) * np.sin(longitude)
    z = (n * (1 - e2) + height) * np.sin(latitude)
    return np.stack((x, y, z), axis=-1)


def terrain(args):
    points = np.loadtxt(args.points, delimiter=",", ndmin=2)
    if (points.shape[1] != 3 or not np.isfinite(points).all()
            or np.any(abs(points[:, 0]) > 90) or np.any(abs(points[:, 1]) > 180)):
        raise ValueError("terrain rows must be latitude,longitude,ellipsoidal_height_m")
    origin = terrestrial_xyz(args.lat, args.lon, args.height)
    delta = terrestrial_xyz(points[:, 0], points[:, 1], points[:, 2]) - origin
    lat, lon = np.deg2rad([args.lat, args.lon])
    east = np.array([-np.sin(lon), np.cos(lon), 0])
    up = np.array([np.cos(lat) * np.cos(lon), np.cos(lat) * np.sin(lon), np.sin(lat)])
    north = np.cross(up, east)
    e, n, z = delta @ east, delta @ north, delta @ up
    valid = np.hypot(e, n) > 0.001
    return bins(np.arctan2(e[valid], n[valid]),
                np.rad2deg(np.arctan2(z[valid], np.hypot(e[valid], n[valid]))), args.samples)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="kind", required=True)
    moon = modes.add_parser("lunar", help="LOLA raster and SPICE geometry")
    moon.add_argument("image", type=Path)
    moon.add_argument("label", type=Path)
    moon.add_argument("--utc", required=True, action="append")
    moon.add_argument("--dut1", type=float, action="append", help="UT1-UTC seconds per epoch in a series")
    moon.add_argument("--kernel", type=Path, action="append", required=True)
    earth = modes.add_parser("terrain", help="terrain points in WGS84 geographic coordinates")
    earth.add_argument("points", type=Path)
    for mode in (moon, earth):
        mode.add_argument("--lat", type=float, required=True)
        mode.add_argument("--lon", type=float, required=True)
        mode.add_argument("--height", type=float, required=True, help="WGS84 ellipsoidal metres")
        mode.add_argument("--samples", type=int, default=360)
    args = parser.parse_args()
    if not (abs(args.lat) < 90 and abs(args.lon) <= 180 and np.isfinite(args.height)
            and 8 <= args.samples <= 4096):
        parser.error("invalid site or sample count")
    result = {"site": [args.lat, args.lon, args.height]}
    if args.kind == "lunar":
        import spiceypy as spice
        for kernel in args.kernel:
            spice.furnsh(str(kernel))
    if args.kind == "terrain":
        result.update(utc=None, horizon_deg=terrain(args).round(5).tolist())
    elif len(args.utc) == 1:
        _, profile = lunar(args, args.utc[0])
        result.update(utc=args.utc[0], limb_m=profile.round(5).tolist())
    else:
        if (len(args.utc) > 1024 or args.dut1 is None or len(args.dut1) != len(args.utc)
                or not all(abs(value) <= 1 for value in args.dut1)):
            parser.error("a series needs 2–1024 UTC epochs and a matching UT1-UTC in seconds for each")
        frames = [lunar(args, utc) for utc in args.utc]
        epochs = [utc_jd + dut1 / 86400 for (utc_jd, _), dut1 in zip(frames, args.dut1)]
        if any(a >= b for a, b in zip(epochs, epochs[1:])):
            parser.error("series epochs must increase")
        result.update(utc=args.utc, ut1_jd=epochs, samples=args.samples,
                      limb_m=[p.round(5).tolist() for _, p in frames])
    print(json.dumps(result, allow_nan=False))



if __name__ == "__main__":
    main()
