# Direct SPK kernel states

`vv_spk_state(path, target, center, et, out)` evaluates a single JPL
NAIF DAF/SPK kernel directly from disk. `vv_spk_state_memory` takes bytes,
which it borrows for one call. In JavaScript, use
`vv.spkState(bytes, target, center, et)` with a typed array or ArrayBuffer.
Native clients can use the normal engine bindings with a local file path.

Use signed NAIF identifiers for target and center. For example, 301 is
the Moon, 399 is Earth, 10 is the Sun and 0 is the Solar System barycenter.
The time argument is TDB seconds relative to the J2000 epoch. Results are
geometric J2000 Cartesian position in kilometers and velocity in
kilometers per second, ordered X, Y, Z, VX, VY, VZ.

The reader accepts little- and big-endian IEEE DAF/SPK files. It evaluates
type 2 Chebyshev position series and their analytic derivatives, type 3
separate position and velocity series, and type 21 extended modified
difference arrays as used by JPL Horizons small-body kernels. The reader
combines relative states along the target and observer's center chains.
Later segments covering a target take priority. Each link that contributes
to a state must use frame 1 (J2000). A Sun-centered Horizons kernel can be
queried with center 10.

## Combining kernels

Pass paths to `vv_spk_state_files` or parallel arrays of byte pointers and
lengths to `vv_spk_state_buffers`. A center chain can use records from
several kernels. For example, a Horizons asteroid kernel centered on the
Sun can be combined with DE440 to calculate the asteroid relative to Earth.

```c
const char *paths[] = {"de440s.bsp", "asteroid.bsp"};
double state[6];
int status = vv_spk_state_files(paths, 2, 20000433, 399, et, state);
```

In Python, call `vv.spk_state_files([planet_path, asteroid_path], target, center, et)`.
In JavaScript, pass bytes to `vv.spkStateMany([planetBytes, asteroidBytes], target, center, et)`.

Later kernels take priority wherever their segments cover the same target
and epoch. Earlier kernels can still supply records for epochs outside the
later segment's coverage and for other links in the chain. All files must
be readable and have valid SPK summaries. Native queries read records
from disk and close their files before returning. Byte buffers need to live
only for the duration of the call.

`VV_NO_EVENT` means the two bodies have no common center at the requested
epoch. Unsupported frames or segment types and malformed files return
`VV_INVALID`. Position queries in the existing engine continue to use the
installed ephemeris.

Format and algorithm references are NAIF's [DAF Required Reading](https://naif.jpl.nasa.gov/pub/naif/toolkit_docs/C/req/daf.html)
and [SPK Required Reading](https://naif.jpl.nasa.gov/pub/naif/toolkit_docs/C/req/spk.html).

The offline regression covers both byte orders, all three interpolation
types, priority across summaries and files, date coverage, cycles, and
reverse and chained states.
An independent CSPICE N0067 comparison used 352 states from DE440s,
DE442 and the Horizons 433 Eros kernel, including coverage endpoints,
plus 64 states from a Type 3 reference kernel. Maximum component
differences were 3e-8 km and 4e-15 km/s in that sample.

A separate multi-kernel comparison used the official DE440s kernel and a
JPL Horizons SPK for 433 Eros requested for 2000-01-01 to 2001-01-01.
CSPICE N0067 supplied the Earth-relative and reverse states at 257 evenly
spaced epochs, including both coverage endpoints. The maximum differences
across the 514 states were 2.98e-8 km and 7.11e-15 km/s per component.
