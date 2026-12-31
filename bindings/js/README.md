# vishwamitra-vedh (JavaScript / WebAssembly)

The [Vishwamitra Vedh](https://github.com/CHANDAN4040/vishwamitra-vedh-engine) engine
for browsers and Node.js. The package contains the WebAssembly build (4.1 MB)
and the Lite DE440 data pack (23.5 MB, about 10 MB compressed in transfer).
For the High Precision pack (134 MB), build one with `python3 tools/make_data_pack.py data out.vvd`
and pass it as `data`.

```js
import { createVedh } from 'vishwamitra-vedh';

const vv = await createVedh();          // Node.js: bundled files
// Browser: await createVedh({ wasm: '/vv/vishwamitra_vedh.wasm',
//                             data: '/vv/vishwamitra-vedh-de440.vvd' })
const jd = vv.julday(2000, 1, 1, 12.0, vv.GREGORIAN_CALENDAR);
vv.position(jd, vv.MARS);                    // { longitude, latitude, distance_au }
vv.houses(jd, 28.61, 77.21, vv.PLACIDUS, vv.LAHIRI);
vv.nextEvent(vv.SOLAR_ECLIPSE, vv.SUN, jd, jd + 1000, [28.61, 77.21]);
```

Every C function `vv_<name>` is `vv.<name>`; constants drop `VV_`. Several
outputs come back as an object keyed by the C parameter names; `null` means
no event. Build from source with `npm run build` (needs `pip install ziglang`).

Licence: AGPL-3.0-or-later, with a commercial licence for closed-source use.
