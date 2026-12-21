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
to a state must use frame 1 (J2000). The reader works with one kernel per
query. A Sun-centered Horizons kernel can be queried with center 10.

`VV_NO_EVENT` means the two bodies have no common center at the requested
epoch. Unsupported frames or segment types and malformed files return
`VV_INVALID`. Position queries in the existing engine continue to use the
installed ephemeris.

Format and algorithm references are NAIF's [DAF Required Reading](https://naif.jpl.nasa.gov/pub/naif/toolkit_docs/C/req/daf.html)
and [SPK Required Reading](https://naif.jpl.nasa.gov/pub/naif/toolkit_docs/C/req/spk.html).

The offline regression covers both byte orders, all three interpolation
types, priority across summary records, and reverse and chained states.
An independent CSPICE N0067 comparison used 352 states from DE440s,
DE442 and the Horizons 433 Eros kernel, including coverage endpoints,
plus 64 states from a Type 3 reference kernel. Maximum component
differences were 3e-8 km and 4e-15 km/s in that sample.
