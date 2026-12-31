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
