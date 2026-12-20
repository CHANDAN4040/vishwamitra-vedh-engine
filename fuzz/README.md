# Fuzzing

libFuzzer targets, built with AddressSanitizer and UBSan (clang):

```sh
cmake -S . -B fuzzbuild -DCMAKE_C_COMPILER=clang -DVV_FUZZ=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build fuzzbuild -j
export VISHWAMITRA_VEDH_DATA=$PWD/fuzzbuild/vishwamitra-vedh-de440.vvd
mkdir -p work && ./fuzzbuild/fuzz_api work fuzz/corpus/api -max_total_time=600 -timeout=60
```

| Target | Input |
|---|---|
| `fuzz_api` | every public function except file loaders (generated from `bindings/api.json` by `tools/generate_fuzz_api.py`): up to 8 calls per input with decoded doubles (special values, times near J2000, small quantities, raw bits), ints, short strings, and output buffers of exactly their documented size |
| `fuzz_data_pack` | `vv_load_data_memory` under each check policy, then lookups |
| `fuzz_eop` | IERS EOP text, then Earth-orientation and time-scale queries |
| `fuzz_asteroids` | VVAST element packs, then positions and names |
| `fuzz_satellite` | TLE pairs and OMM (KVN, XML, JSON, CSV) through every satellite function |

To read a crashing `fuzz_api` input, rebuild the target with `-DFUZZ_TRACE`;
it prints each call with its arguments. CI (`fuzz` job) runs each target
from `fuzz/corpus` for a few minutes per pull request; `sanitizers` runs the
whole test suite under ASan/UBSan and `tests/check_concurrency.c` under TSan.

A timeout is not always a defect: searches take time in proportion to
their span, so one over the whole data range for a condition never met (a
crescent threshold of 1e308, a star too faint ever to be seen heliacally)
runs for minutes but ends. `fuzz_api` therefore limits any `start`-`end`
span to ten years; the CI timeout is 60 s per input.

Findings fixed so far (regressions in `tests/check_robustness.py` and
`tests/check_calendars.py`): a signed overflow and wrong leap years before
1 AH in the Hijri calendar; NaN longitudes from a user ayanamsa anchored at
an absurd epoch; TLE fields read as huge or NaN, and an unbounded deep-space
resonance integration for times centuries from the epoch; an OMM epoch parser overflow; a NaN annual moment in the mudda dasha; weekdays of day numbers beyond 1e8; an asteroid body id overflow from a damaged record number; an endless dasha loop for a year of 1e308 days (the timeout first seen in CI); a Sudarshan year count from a moment 1e87 days away; orbits and their covariances integrated for centuries before failing outside the planets' data; an int overflow for absurd varga divisions.
