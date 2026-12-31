# vishwamitra-vedh (Python)

Python bindings for the [Vishwamitra Vedh](https://github.com/CHANDAN4040/vishwamitra-vedh-engine)
astronomy engine. The wheel contains the native library and the DE440 data
pack (1550–2649), so it works offline after `pip install vishwamitra-vedh`. It is the High
Precision pack (a 54 MB wheel, 134 MB installed); for the 23.5 MB Lite pack
install from source with
`pip install --no-binary vishwamitra-vedh -Ccmake.define.VV_USE_PRECISE=OFF vishwamitra-vedh`.

```python
import vishwamitra_vedh as vv

jd = vv.julday(2000, 1, 1, 12.0, vv.GREGORIAN_CALENDAR)   # UT
mars = vv.position(jd, vv.MARS)                           # tropical, AU
lahiri = vv.get_ayanamsa(jd, vv.LAHIRI)
cusps = vv.houses(jd, 28.61, 77.21, vv.PLACIDUS, vv.LAHIRI)
chart = vv.chart_ex(jd, 28.61, 77.21, vv.LAHIRI, 1)        # asc + 8 grahas with speeds
sunrise = vv.rise_transit(jd, 28.61, 77.21, vv.SUN, vv.RISE, 0.0, 0)
eclipse = vv.next_event(vv.SOLAR_ECLIPSE, vv.SUN, jd, jd + 1000, (28.61, 77.21))
```

Every C function `vv_<name>` is `vv.<name>`; constants drop the `VV_`
prefix. Output parameters are returned; `None` means no event was found.
See the engine README for units, frames and accuracy.

Licence: AGPL-3.0-or-later; a commercial licence is available for closed-source
use. Bundled data carries its own notices (THIRD-PARTY.md).

## Kundli chart export

Pass the JSON returned by `chart_json` to the chart renderer. The three
layouts place the same whole-sign chart in North Indian, South Indian or
East Indian style. The renderer marks the ascendant as `As`.

```python
import json

import vishwamitra_vedh as vv
from vishwamitra_vedh.chart_render import render_svg

jd = vv.julday(2000, 1, 1, 12, vv.GREGORIAN_CALENDAR)
kundli = json.loads(vv.chart_json(jd, 28.61, 77.21, vv.LAHIRI))
svg = render_svg(kundli, "north")
```

Export a previously saved chart with
`python -m vishwamitra_vedh.chart_render kundli.json kundli.svg --layout east`.
Install the optional `chart-png` extra for PNG support. Then use a `.png`
output filename or call `render_png(kundli, "south", size=968)`.
