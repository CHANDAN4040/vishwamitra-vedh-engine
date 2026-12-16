# Vishwamitra Vedh for Java and Kotlin

`com.kiranstudio.vishwamitravedh.VishwamitraVedh` exposes every engine
function as a static method (`vv_next_station` → `nextStation`), callable
from Kotlin as is. Inputs follow the C order; every output of a call comes
back in one `double[]` (a position is longitude, latitude, distance), `null`
means no event, and errors throw `VedhException`.

```kotlin
VishwamitraVedh.loadData(File(filesDir, "vishwamitra-vedh-de440.vvd").path)
val jd = VishwamitraVedh.julday(2000, 1, 1, 12.0, VishwamitraVedh.GREGORIAN_CALENDAR)[0]
val mars = VishwamitraVedh.position(jd, VishwamitraVedh.MARS)      // [lon, lat, au]
val cusps = VishwamitraVedh.houses(jd, 28.61, 77.21, VishwamitraVedh.PLACIDUS, VishwamitraVedh.LAHIRI)
```

- Android: add this directory as a library module (`build.gradle.kts`); the
  NDK builds `libvishwamitra_vedh_jni.so` from `CMakeLists.txt`.
- Desktop JVM: build the JNI library with CMake (`cmake -S . -B build`) and
  run with `-Djava.library.path=build`.

The desktop build and `src/test/java/Example.java` are tested; the Android
Gradle module needs the Android SDK and NDK and was not built here.
