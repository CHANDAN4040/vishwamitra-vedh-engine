# Local solar eclipse profiles

A site-specific lunar silhouette changes the geometric contact times. A local
skyline changes which contacts can be seen. The native
`vv_solar_contacts_profile` API takes either or both profiles and returns
C1, C2, C3, C4 in UT, followed by a visibility mask. Missing central contacts
are NaN. A contact behind terrain still has a geometric time. The existing
spherical APIs remain available.

## Lunar silhouette

The profile is a uniformly spaced series of radial offsets in metres from
1737.4 km, beginning at mean celestial north and increasing eastward. Supply a
topocentric silhouette for the eclipse and observer, without duplicating the
first sample. One profile is held fixed around the supplied local peak. The
solver joins samples with short arcs and finds the phase boundaries around that
peak. For a varying silhouette use `vv_solar_contacts_profile_series` and finer
input data where available. See [Scientific extensions](SCIENTIFIC_EXTENSIONS.md)
for time-dependent contact calculations and their scope. Contact visibility uses standard refraction
and the solar upper limb, so refraction close to the skyline remains approximate.

The repository includes a small reference profile from the [NASA PDS LOLA
LDEM_4 archive][lola]. The raw map and orientation kernels are external and the
native engine consumes the profile entirely offline. To regenerate it, install
NumPy, SpiceyPy and PyERFA, then download `ldem_4.img`, `ldem_4.lbl` and the
[JPL NAIF generic kernels][naif]. The lunar binary and frame kernels select
`MOON_ME`. The Earth binary orientation kernel must cover the site epoch.

```sh
python tools/eclipse_profiles.py lunar ldem_4.img ldem_4.lbl \
  --lat 32.78306 --lon -96.80667 --height 131 --utc 2024-04-08T18:42:38 \
  --kernel naif0012.tls --kernel de440s.bsp \
  --kernel moon_de440_250416.tf --kernel moon_pa_de440_200625.bpc \
  --kernel earth_1962_260806_2126_combined.bpc > dallas.json
```

The April 2024 Dallas fixture was generated using LDEM_4 V3.0 (4 pixels per
degree), SpiceyPy 8.4.0 and PyERFA 2.0.1.5. Its regression test verifies changes
to the engine's spherical contacts. These values are numerical regression
targets, with no observational accuracy claim. Use the published data and
kernel checksums to verify the inputs. The exact fixture source filenames and
SHA-256 digests were:

| File | SHA-256 |
| --- | --- |
| `ldem_4.img` | `c04632eba6449af49e3108ed7c25b3b1c450600abd3690df4fc815853a1af476` |
| `ldem_4.lbl` | `b5a197b4d417e3b5e0e84f8fe15f9a1d2203b8eb5d7213236c0ffbc86e940cc6` |
| `naif0012.tls` | `678e32bdb5a744117a467cd9601cd6b373f0e9bc9bbde1371d5eee39600a039b` |
| `de440s.bsp` | `c1c7feeab882263fc493a9d5a5b2ddd71b54826cdf65d8d17a76126b260a49f2` |
| `moon_de440_250416.tf` | `a47c71e9c9f33796bdafb2c9d69a7ee447b6016ecad80f71cd6f3e479f9cf768` |
| `moon_pa_de440_200625.bpc` | `60cd55aa401ea2ea97360636f567554bfe4e37bb829f901b4460a455dfaf783f` |
| `earth_1962_260806_2126_combined.bpc` | `cc87ad1a495cf598800ba403763d350f087ac0b97da9fec603278a3864c6a53e` |

## Terrain skyline

Pass a measured skyline in elevation degrees, sampled uniformly clockwise
from true north, or generate one from terrain points around the site. The
terrain command accepts a headerless CSV with latitude, longitude and height
in WGS84 ellipsoidal metres. It accounts for Earth curvature by computing
directions in a local east/north/up frame. Supply enough points in all
directions and far enough to include the skyline. The tool requires at least one terrain sample in each azimuth bin. [SRTM heights][srtm] are relative
to EGM96, so convert them to ellipsoidal heights before mixing with WGS84
site height.

```sh
python tools/eclipse_profiles.py terrain terrain.csv \
  --lat 32.78306 --lon -96.80667 --height 131 --samples 360 > skyline.json
```

The full profiles are read-only arrays passed to the native C call. Pass
`NULL, 0` for an omitted profile. The regular language binding tables still
expose the spherical API.

[lola]: https://pds-geosciences.wustl.edu/lro/lro-l-lola-3-rdr-v1/lrolol_1xxx/data/lola_gdr/cylindrical/img/
[naif]: https://naif.jpl.nasa.gov/pub/naif/generic_kernels/
[srtm]: https://www.usgs.gov/centers/eros/science/usgs-eros-archive-digital-elevation-shuttle-radar-topography-mission-srtm
