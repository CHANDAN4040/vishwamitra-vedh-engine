// Android library module for the Java/Kotlin binding. Include it from an
// app's settings.gradle.kts (include(":vishwamitra-vedh") with projectDir
// pointing here). Ship vishwamitra-vedh-de440.vvd in the app's assets and
// call VishwamitraVedh.loadData(path) or loadDataBytes(bytes) at start-up.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.kiranstudio.vishwamitravedh"
    compileSdk = 35
    defaultConfig {
        minSdk = 21
        externalNativeBuild { cmake { arguments += listOf("-DANDROID_STL=none") } }
    }
    externalNativeBuild { cmake { path = file("CMakeLists.txt") } }
    sourceSets["main"].java.srcDirs("src/main/java")
}
