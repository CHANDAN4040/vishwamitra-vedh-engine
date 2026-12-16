# vishwamitra_vedh (Dart and Flutter)

dart:ffi bindings for the [Vishwamitra Vedh](https://github.com/CHANDAN4040/vishwamitra-vedh-engine)
engine. A build hook compiles the C engine for the target (Android, iOS,
macOS, Windows, Linux) as a native asset; no prebuilt binaries are needed.

```dart
import 'package:flutter/services.dart';
import 'package:vishwamitra_vedh/vishwamitra_vedh.dart' as vv;

final pack = await rootBundle.load('assets/vishwamitra-vedh-de440.vvd');
vv.loadDataBytes(pack.buffer.asUint8List());
final jd = vv.julday(2000, 1, 1, 12.0, vv.GREGORIAN_CALENDAR)![0];
final chart = vv.chartEx(jd, 28.61, 77.21, vv.LAHIRI, 1)!;   // Lagna + grahas
```

Every C function `vv_<name>` is `vv.<lowerCamelName>`; outputs come back in
one `List<double>`, `null` means no event, and errors throw `VedhException`.
Add the data pack (from the engine's CMake build or a release) to your app's
assets. Requires a Dart SDK with native assets (3.8 or later).

Not yet compiled or tested in this repository's CI: the generated code
follows the engine header and the native-assets pattern used by BhagyaDarpan.
