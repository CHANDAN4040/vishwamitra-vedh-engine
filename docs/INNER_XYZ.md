# Optional DE440 inner-planet precision

Use Python 3.12 with tools/requirements-benchmark.txt and the original
DE440 BSP. Build a combined pack from the repository root in a clean directory.

```sh
mkdir -p build/inner
cp data/*.gz build/inner/
python tools/generate_inner_xyz.py de440.bsp build/inner
python tools/make_data_pack.py build/inner build/inner.vvd
python tools/check_de440_precision.py de440.bsp build/libvishwamitra_vedh.so build/inner.vvd --json inner.json
```

Load build/inner.vvd with vv_load_data. Each inner_BODY_x/y/z triplet stores
heliocentric coordinates in the mean ecliptic of date, scaled by 10^9 per AU.
Earth and Mercury use approximately eight-day records, Venus and Mars 32 days.
The reader differentiates the same polynomial for velocity. Missing triplets or
dates beyond their grids use the existing spherical channels. Partial or
inconsistent triplets are rejected. Keep the original channels for compatibility.
The separate NEO Earth state retains priority where already used.

The comparative workflow checks 95th-percentile geometric angle, range and
velocity errors against the stock pack for Mercury, Venus and Mars on both
epoch sets. These tests do not establish a bound for every date or apparent place.

## Higher precision for all ten benchmark bodies

The comparative workflow builds a combined pack as the **de440-precise**
artifact (seven-day retention). Load the extracted precise.vvd with vv_load_data
or set VISHWAMITRA_VEDH_DATA to its absolute path before starting the engine.
For an offline rebuild with the same BSP and dependencies:

```sh
mkdir -p build/precise
cp data/*.gz build/precise/
python tools/generate_inner_xyz.py de440.bsp build/precise --precise
python tools/make_data_pack.py build/precise build/precise.vvd
python tools/check_de440_precision.py de440.bsp build/libvishwamitra_vedh.so build/precise.vvd --json precise.json
```

Each prec_BODY_axis channel stores coefficients in units of 10^-7 AU.
Its _fine companion stores the remainder in units of 10^-14 AU. All six
components must share a grid. The engine adds both values and their rates
before rotating frames. These data take precedence over inner channels
within coverage. The pack includes Earth and Mercury through Pluto relative
to the Sun, plus the geometric Moon relative to Earth. Apparent lunar
positions still use the original apparent channels. The standard build
continues to work without downloading a BSP or installing extra dependencies.

The geometric comparison measures agreement with the source DE440 kernel,
including interpolation and time conversion errors. Swiss Ephemeris uses
its embedded DE441, so lower residuals here do not prove superior physical
accuracy. The stock Horizons test is a separate apparent-place check.
