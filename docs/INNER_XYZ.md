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
artifact (90-day retention). Load the extracted precise.vvd with vv_load_data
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
to the Sun, plus the geometric Moon relative to Earth. Apparent lunar positions use the geometric Moon at emission, Earth barycentric
velocity over the flight time, and relativistic aberration. Missing coverage
falls back to the original apparent channels.

The geometric comparison measures agreement with the source DE440 kernel,
including interpolation and time conversion errors. Swiss Ephemeris uses
its embedded DE441, so lower residuals here do not prove superior physical
accuracy. The stock Horizons test is a separate apparent-place check.

## Offline default and Lite builds

The 60 compressed channels in data/precise are versioned with the engine.
A normal checkout and build needs no BSP, network access or scientific
Python packages to assemble the default data. Use an installed compiler,
CMake and Python 3. The runtime does not fetch data.

```sh
cmake -S . -B high -DCMAKE_BUILD_TYPE=Release
cmake --build high --config Release
cmake -S . -B lite -DVV_USE_PRECISE=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build lite --config Release
```

Both produce vishwamitra-vedh-de440.vvd in their own build directory.
Install only the selected pack. Use vv_load_data with the file path, set
VISHWAMITRA_VEDH_DATA, or enable VV_EMBED_DATA when building.
The standalone packer also defaults to precision for data/ and accepts
--lite to omit the additional channels. The 90-day Actions download is
only a convenience copy. To regenerate from a local original kernel,
install the benchmark dependencies and pass -DVV_DE440_KERNEL=/absolute/path/de440.bsp.
Keep the kernel outside the source tree. Lite parity fixtures use the
historical pack, while the precision benchmark compares the bundled data
with DE440, independent lunar reductions and Horizons.
