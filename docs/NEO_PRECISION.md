# Earth ephemeris and NEO reference checks

The optional Earth pack uses geometric Earth-centre and Sun states from the
same JPL SPK kernel. It stores the heliocentric Earth vector in ICRF on a
four-day TDB grid. Position and velocity come from the same Chebyshev
polynomial. The engine rotates them to its J2000 ecliptic and uses them for
Earth MOID, Earth and Moon close approaches, and the Earth position in the
minor-body integrator. Outside the add-on's span the engine uses the core
ephemeris. Load the core pack first, then the add-on with `vv_add_data`.
Choose a pack spanning the whole propagation arc when comparing integrations.
The other planetary and lunar ephemerides come from the core pack.

## Reproduce the benchmark

Use a local copy of [JPL DE440s](https://naif.jpl.nasa.gov/pub/naif/generic_kernels/spk/planets/de440s.bsp)
and the [JPL numbered asteroid elements](https://ssd.jpl.nasa.gov/dat/ELEMENTS.NUMBR).
The observed kernel SHA-256 was
`c1c7feeab882263fc493a9d5a5b2ddd71b54826cdf65d8d17a76126b260a49f2`.
JPL updates the elements file periodically. The run below used the file with
SHA-256 `c721dfe671bbbeac45811d80e81f57d3a34c88058f63dc927fd34278d1b56c3b`
and epoch JD 2461200.5 for all five perturbers. The tools record the source
checksums in their manifests.

```sh
python -m pip install -r tools/requirements.txt
python tools/make_neo_earth_pack.py de440s.bsp earth.vvd --start-year 1900 --end-year 2041
python tools/make_asteroid_pack.py perturbers.vva ELEMENTS.NUMBR --numbers 1,2,4,10,704 --manifest
python tools/benchmark_neo.py build/libvishwamitra_vedh.so build/vishwamitra-vedh-de440.vvd \
  --earth earth.vvd --asteroids perturbers.vva --repeat 3
```

The generator verified maximum sampled fit differences of 0.00039 m in
position and 0.00000013 m/s in velocity against the source kernel. These
figures measure the fit to DE440s. The end-to-end accuracy also depends on
the input orbit, force model and ephemeris.

## Results

The benchmark uses 20 Earth MOIDs and seven close approaches from
`tests/neo_cases.json`. Errors in the table are absolute, and the approach
batch timings are rounded medians from one Linux release build.

| Engine configuration | Largest MOID error (AU) | Largest approach distance error (km) | Apophis distance error (km) | 2021 TG4 distance error (km) | Batch time (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Core | 1.36e-5 | 237.15 | 51.67 | 237.15 | 133 |
| Core and Earth J2 | 1.36e-5 | 237.14 | 51.59 | 237.14 | 2,400 |
| Core and five perturbers | 1.36e-5 | 51.62 | 51.62 | 26.57 | 273 |
| Core and Earth pack | 4.18e-7 | 241.95 | 57.84 | 241.95 | 143 |
| All optional inputs | 4.18e-7 | 57.68 | 57.68 | 31.36 | 7,560 |

The Earth pack reduces the maximum MOID error by a factor of about 32.
The five perturbers account for most of the improvement in the 2021 TG4
encounter, including its timing error dropping from 60.3 s to 7.8 s. Effects
vary by object. Apophis's nominal distance error increases with the Earth
pack, and its residual remains about 58 km with all three options. The
close-approach search now computes the relative velocity from the
ephemeris derivatives and refines the time root to roughly a millisecond.
This is numerical resolution. The table reports agreement with the
external reference.

### Apophis short-arc check

A second comparison starts from the checked-in Horizons barycentric state
shortly before the 2029 flyby. It uses the same initial state for each
configuration. The benchmark converts the fixture's TDB times to TT before
passing them to the engine.

| Configuration | Absolute time error | Absolute distance error | Absolute speed error |
| --- | ---: | ---: | ---: |
| Core | 2.24 s | 5.92 km | 0.192 m/s |
| Earth pack | 17.9 ms | 101 m | 0.00884 m/s |
| Earth pack and Earth J2 | 4.2 ms | 4.8 m | 0.00136 m/s |

This comparison measures the shorter propagation from a supplied state.
The long-arc SBDB element case above includes years of accumulated
trajectory differences.
