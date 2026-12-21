# JNI library for the Java/Kotlin binding: desktop JVMs and Android (the
# Android Gradle plugin passes ANDROID and provides jni.h).
cmake_minimum_required(VERSION 3.16)
project(vishwamitra_vedh_jni LANGUAGES C)

set(ENGINE "${CMAKE_CURRENT_SOURCE_DIR}/../..")
add_library(vishwamitra_vedh_jni SHARED
  jni/vv_jni.c
  ${ENGINE}/src/ephemeris.c ${ENGINE}/src/events.c ${ENGINE}/src/stars.c
  ${ENGINE}/src/objects.c ${ENGINE}/src/sky.c ${ENGINE}/src/calendar.c
  ${ENGINE}/src/houses.c ${ENGINE}/src/orbits.c ${ENGINE}/src/astro.c ${ENGINE}/src/data.c
  ${ENGINE}/src/calc.c ${ENGINE}/src/timecoord.c ${ENGINE}/src/minor.c ${ENGINE}/src/longterm.c
  ${ENGINE}/src/panchang.c ${ENGINE}/src/varga.c ${ENGINE}/src/dasha.c ${ENGINE}/src/shadbala.c ${ENGINE}/src/suryasiddhanta.c ${ENGINE}/src/satellite.c ${ENGINE}/src/festival.c ${ENGINE}/src/sha256.c ${ENGINE}/src/mutual.c ${ENGINE}/src/meteors.c ${ENGINE}/src/eop.c ${ENGINE}/src/earth.c ${ENGINE}/src/uncertainty.c ${ENGINE}/src/batch.c ${ENGINE}/src/fallback.c ${ENGINE}/src/analytic_moon.c ${ENGINE}/src/analytic_planets.c ${ENGINE}/src/chakra.c ${ENGINE}/src/jaimini.c ${ENGINE}/src/yogas.c ${ENGINE}/src/tajik.c ${ENGINE}/src/yoga.c ${ENGINE}/src/muhurta_search.c ${ENGINE}/src/kp.c ${ENGINE}/src/vimshopaka.c ${ENGINE}/src/gochar.c ${ENGINE}/src/naming.c ${ENGINE}/src/json.c ${ENGINE}/src/lagnas.c ${ENGINE}/src/avastha.c ${ENGINE}/src/kalachakra.c ${ENGINE}/src/tajik2.c ${ENGINE}/src/spk.c ${ENGINE}/src/lal_kitab.c)
target_include_directories(vishwamitra_vedh_jni PRIVATE ${ENGINE}/include ${ENGINE}/src)
set_target_properties(vishwamitra_vedh_jni PROPERTIES C_VISIBILITY_PRESET hidden C_STANDARD 11)
if(NOT ANDROID)
  find_package(JNI REQUIRED)
  target_include_directories(vishwamitra_vedh_jni PRIVATE ${JNI_INCLUDE_DIRS})
endif()
if(NOT MSVC)
  find_package(Threads REQUIRED)
  target_link_libraries(vishwamitra_vedh_jni PRIVATE m Threads::Threads)
endif()
