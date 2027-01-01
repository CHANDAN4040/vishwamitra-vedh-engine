cmake_minimum_required(VERSION 3.16)
project(vishwamitra_vedh VERSION 1.2.0 LANGUAGES C)

option(VV_EMBED_DATA "Compile the coefficient data pack into the library" OFF)
option(VV_BD_COMPAT "Also export the pre-1.0 bd_ function names" ON)
set(VV_OUTPUT_NAME "vishwamitra_vedh" CACHE STRING "Base name of the library file")

find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_package(Threads REQUIRED)
link_libraries(Threads::Threads)
file(GLOB COEFFICIENT_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/data/*.gz")
set(VV_PACK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/data")
set(VV_DE440_KERNEL "" CACHE FILEPATH "Local JPL kernel for the precision pack")
option(VV_USE_PRECISE "Use bundled offline DE440 precision channels" ON)
set(VV_PACK_OPTIONS "")
if(NOT VV_USE_PRECISE)
  set(VV_PACK_OPTIONS --lite)
elseif(VV_DE440_KERNEL AND EXISTS "${VV_DE440_KERNEL}")
  set(VV_PACK_DIR "${CMAKE_CURRENT_BINARY_DIR}/vv-precise-data")
  set(VV_GENERATOR "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_inner_xyz.py")
  add_custom_command(
    OUTPUT "${VV_PACK_DIR}/ready"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${VV_PACK_DIR}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${COEFFICIENT_FILES} "${VV_PACK_DIR}"
    COMMAND "${CMAKE_COMMAND}" -E env OPENBLAS_NUM_THREADS=1
            "${Python3_EXECUTABLE}" "${VV_GENERATOR}" "${VV_DE440_KERNEL}" "${VV_PACK_DIR}" --precise
    COMMAND "${CMAKE_COMMAND}" -E touch "${VV_PACK_DIR}/ready"
    DEPENDS ${COEFFICIENT_FILES} "${VV_DE440_KERNEL}" "${VV_GENERATOR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_ephemeris.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_heliocentric.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/make_data_pack.py"
    VERBATIM
  )
  set(COEFFICIENT_FILES "${VV_PACK_DIR}/ready")
elseif(VV_DE440_KERNEL)
  message(FATAL_ERROR "VV_DE440_KERNEL does not exist")
else()
  file(GLOB VV_PRECISE_FILES CONFIGURE_DEPENDS "${VV_PACK_DIR}/precise/*.gz")
  list(LENGTH VV_PRECISE_FILES VV_PRECISE_COUNT)
  if(NOT VV_PRECISE_COUNT EQUAL 60)
    message(FATAL_ERROR "Missing bundled precision data. Restore data/precise or configure -DVV_USE_PRECISE=OFF for Lite.")
  endif()
  list(APPEND COEFFICIENT_FILES ${VV_PRECISE_FILES})
endif()
set(PACK_TOOL "${CMAKE_CURRENT_SOURCE_DIR}/tools/make_data_pack.py")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/vv-pack-mode.txt" CONTENT "${VV_PACK_DIR}|${VV_DE440_KERNEL}|${VV_USE_PRECISE}")
set(DATA_PACK "${CMAKE_CURRENT_BINARY_DIR}/vishwamitra-vedh-de440.vvd")
add_custom_command(
  OUTPUT "${DATA_PACK}"
  COMMAND "${Python3_EXECUTABLE}" "${PACK_TOOL}" ${VV_PACK_OPTIONS} "${VV_PACK_DIR}" "${DATA_PACK}"
  DEPENDS ${COEFFICIENT_FILES} "${PACK_TOOL}" "${CMAKE_CURRENT_BINARY_DIR}/vv-pack-mode.txt"
  VERBATIM
)
add_custom_target(vv_data_pack ALL DEPENDS "${DATA_PACK}")

set(ENGINE_SOURCES
  src/ephemeris.c src/events.c src/stars.c src/objects.c src/sky.c src/calendar.c
  src/houses.c src/orbits.c src/astro.c src/data.c src/calc.c
  src/timecoord.c src/minor.c src/longterm.c src/panchang.c src/varga.c src/dasha.c src/shadbala.c src/suryasiddhanta.c src/satellite.c src/festival.c src/sha256.c src/mutual.c src/meteors.c src/eop.c src/earth.c src/uncertainty.c src/batch.c src/fallback.c src/analytic_moon.c src/analytic_planets.c src/chakra.c src/jaimini.c src/yogas.c src/tajik.c src/yoga.c src/muhurta_search.c src/kp.c src/vimshopaka.c src/gochar.c src/naming.c src/json.c src/lagnas.c src/avastha.c src/kalachakra.c src/tajik2.c src/spk.c src/lal_kitab.c)
if(VV_BD_COMPAT)
  list(APPEND ENGINE_SOURCES src/compat.c)
endif()
if(VV_EMBED_DATA)
  set(EMBEDDED_DATA "${CMAKE_CURRENT_BINARY_DIR}/embedded_pack.c")
  add_custom_command(
    OUTPUT "${EMBEDDED_DATA}"
    COMMAND "${Python3_EXECUTABLE}" "${PACK_TOOL}" ${VV_PACK_OPTIONS} "${VV_PACK_DIR}"
            "${EMBEDDED_DATA}" --c-source
    DEPENDS ${COEFFICIENT_FILES} "${PACK_TOOL}" "${CMAKE_CURRENT_BINARY_DIR}/vv-pack-mode.txt"
    VERBATIM
  )
  list(APPEND ENGINE_SOURCES "${EMBEDDED_DATA}")
endif()

add_library(vishwamitra_vedh SHARED ${ENGINE_SOURCES})
target_include_directories(vishwamitra_vedh PUBLIC include)
target_compile_features(vishwamitra_vedh PRIVATE c_std_99)
set_target_properties(vishwamitra_vedh PROPERTIES C_VISIBILITY_PRESET hidden
  OUTPUT_NAME "${VV_OUTPUT_NAME}")
if(NOT SKBUILD)
  set_target_properties(vishwamitra_vedh PROPERTIES
    VERSION ${PROJECT_VERSION} SOVERSION ${PROJECT_VERSION_MAJOR})
endif()
if(VV_EMBED_DATA)
  target_compile_definitions(vishwamitra_vedh PRIVATE VV_EMBED_DATA)
endif()
if(NOT MSVC)
  target_link_libraries(vishwamitra_vedh PRIVATE m)
endif()

# libFuzzer targets (clang): cmake -DVV_FUZZ=ON -DCMAKE_C_COMPILER=clang; see fuzz/README.md.
option(VV_FUZZ "Build the libFuzzer targets with AddressSanitizer and UBSan" OFF)
if(VV_FUZZ)
  set(VV_FUZZ_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer -g)
  add_library(vv_fuzz_engine STATIC ${ENGINE_SOURCES})
  target_include_directories(vv_fuzz_engine PUBLIC include PRIVATE src)
  target_compile_options(vv_fuzz_engine PRIVATE ${VV_FUZZ_FLAGS} -fsanitize=fuzzer-no-link)
  foreach(target api data_pack eop asteroids satellite)
    add_executable(fuzz_${target} fuzz/fuzz_${target}.c)
    target_compile_options(fuzz_${target} PRIVATE ${VV_FUZZ_FLAGS} -fsanitize=fuzzer)
    target_link_options(fuzz_${target} PRIVATE ${VV_FUZZ_FLAGS} -fsanitize=fuzzer)
    target_link_libraries(fuzz_${target} PRIVATE vv_fuzz_engine m)
  endforeach()
endif()

include(CTest)
if(BUILD_TESTING)
  add_executable(vv_palm_angle_check tests/check_palm_angle.c)
  target_compile_features(vv_palm_angle_check PRIVATE c_std_99)
  target_include_directories(vv_palm_angle_check PRIVATE include)
  if(NOT MSVC)
    target_link_libraries(vv_palm_angle_check PRIVATE m)
  else()
    target_compile_options(vv_palm_angle_check PRIVATE /utf-8)
  endif()
  add_test(NAME palm_angle COMMAND vv_palm_angle_check)
  add_executable(vv_palm_photo_check tests/check_palm_photo.c)
  target_compile_features(vv_palm_photo_check PRIVATE c_std_99)
  target_include_directories(vv_palm_photo_check PRIVATE include)
  add_test(NAME palm_photo COMMAND vv_palm_photo_check)
  add_executable(vv_palm_review_check tests/check_palm_review.c)
  target_compile_features(vv_palm_review_check PRIVATE c_std_99)
  target_include_directories(vv_palm_review_check PRIVATE include)
  if(MSVC)
    target_compile_options(vv_palm_review_check PRIVATE /utf-8)
  endif()
  add_test(NAME palm_review COMMAND vv_palm_review_check)
  add_executable(vv_palm_vision_check tests/check_palm_vision.c)
  target_compile_features(vv_palm_vision_check PRIVATE c_std_99)
  target_include_directories(vv_palm_vision_check PRIVATE include)
  if(MSVC)
    target_compile_options(vv_palm_vision_check PRIVATE /utf-8)
  endif()
  add_test(NAME palm_vision COMMAND vv_palm_vision_check)
  add_executable(vv_palmistry_check tests/check_palmistry.c)
  target_compile_features(vv_palmistry_check PRIVATE c_std_99)
  target_include_directories(vv_palmistry_check PRIVATE include)
  if(MSVC)
    target_compile_options(vv_palmistry_check PRIVATE /utf-8)
  endif()
  add_test(NAME palmistry COMMAND vv_palmistry_check)
  add_executable(vv_samudrik_check tests/check_samudrik.c)
  target_compile_features(vv_samudrik_check PRIVATE c_std_99)
  target_link_libraries(vv_samudrik_check PRIVATE vishwamitra_vedh)
  add_test(NAME samudrik COMMAND vv_samudrik_check)
  add_executable(vv_tdb_check tests/check_tdb.c ${ENGINE_SOURCES})
  target_include_directories(vv_tdb_check PRIVATE include src)
  target_compile_features(vv_tdb_check PRIVATE c_std_99)
  if(VV_EMBED_DATA)
    target_compile_definitions(vv_tdb_check PRIVATE VV_EMBED_DATA)
  endif()
  if(NOT MSVC)
    target_link_libraries(vv_tdb_check PRIVATE m)
  endif()
  add_test(NAME tdb_sanity COMMAND vv_tdb_check)
  add_executable(vv_sat_frames_check tests/check_sat_frames.c ${ENGINE_SOURCES})
  target_include_directories(vv_sat_frames_check PRIVATE include src)
  target_compile_features(vv_sat_frames_check PRIVATE c_std_99)
  if(VV_EMBED_DATA)
    target_compile_definitions(vv_sat_frames_check PRIVATE VV_EMBED_DATA)
  endif()
  if(NOT MSVC)
    target_link_libraries(vv_sat_frames_check PRIVATE m)
  endif()
  add_test(NAME satellite_frames COMMAND vv_sat_frames_check)
  add_executable(vv_precession_check tests/check_precession.c ${ENGINE_SOURCES})
  target_include_directories(vv_precession_check PRIVATE include src)
  target_compile_features(vv_precession_check PRIVATE c_std_99)
  if(VV_EMBED_DATA)
    target_compile_definitions(vv_precession_check PRIVATE VV_EMBED_DATA)
  endif()
  if(NOT MSVC)
    target_link_libraries(vv_precession_check PRIVATE m)
  endif()
  add_test(NAME precession_interpolation COMMAND vv_precession_check)
  add_executable(vv_parity_native tests/check_parity_native.c)
  target_link_libraries(vv_parity_native PRIVATE vishwamitra_vedh)
  if(NOT MSVC)
    target_link_libraries(vv_parity_native PRIVATE m)
  endif()
  # The original binding fixtures record exact Lite values.
  add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/parity-lite.vvd"
    COMMAND "${Python3_EXECUTABLE}" "${PACK_TOOL}" --lite "${CMAKE_CURRENT_SOURCE_DIR}/data"
            "${CMAKE_CURRENT_BINARY_DIR}/parity-lite.vvd"
    DEPENDS ${COEFFICIENT_FILES} "${PACK_TOOL}" VERBATIM)
  add_custom_target(vv_lite_fixture DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/parity-lite.vvd")
  add_dependencies(vv_parity_native vv_data_pack vv_lite_fixture)
  add_test(NAME native_parity COMMAND vv_parity_native "${CMAKE_CURRENT_BINARY_DIR}/parity-lite.vvd"
           "${CMAKE_CURRENT_SOURCE_DIR}/tests/binding_parity.tsv")
  if(VV_USE_PRECISE)
    add_test(NAME native_parity_precise COMMAND vv_parity_native "${DATA_PACK}"
             "${CMAKE_CURRENT_SOURCE_DIR}/tests/binding_parity_precise.tsv")
  endif()
  if(NOT WIN32)
    find_package(Threads)
    if(Threads_FOUND)
      add_executable(vv_concurrency_check tests/check_concurrency.c)
      target_link_libraries(vv_concurrency_check PRIVATE vishwamitra_vedh Threads::Threads m)
      add_test(NAME concurrency COMMAND vv_concurrency_check)
      set_tests_properties(concurrency PROPERTIES ENVIRONMENT "VISHWAMITRA_VEDH_DATA=${DATA_PACK}")
    endif()
  endif()
  foreach(check ephemeris reference_cases extended_api events_and_objects panchang varga dasha shadbala suryasiddhanta satellite sky_extras threads batch fallback chakra jyotish yoga muhurta_search kp jyotish2 names_json lagnas dashas2 tajik chakras2 time_scales earth_orientation horizons uncertainty nbody besselian gaia neo jyotish_rules festivals calendars precision_modes robustness coverage_gaps spk remaining_calculations lal_kitab)
    set(script_ephemeris check_ephemeris.py)
    set(script_reference_cases check_reference.py)
    set(script_extended_api check_extras.py)
    set(script_events_and_objects check_events.py)
    set(script_panchang check_panchang.py)
    set(script_varga check_varga.py)
    set(script_dasha check_dasha.py)
    set(script_shadbala check_shadbala.py)
    set(script_suryasiddhanta check_suryasiddhanta.py)
    set(script_satellite check_satellite.py)
    set(script_sky_extras check_sky_extras.py)
    set(script_threads check_threads.py)
    set(script_batch check_batch.py)
    set(script_fallback check_fallback.py)
    set(script_chakra check_chakra.py)
    set(script_jyotish check_jyotish.py)
    set(script_yoga check_yoga.py)
    set(script_muhurta_search check_muhurta_search.py)
    set(script_kp check_kp.py)
    set(script_jyotish2 check_jyotish2.py)
    set(script_names_json check_names_json.py)
    set(script_lagnas check_lagnas.py)
    set(script_dashas2 check_dashas2.py)
    set(script_tajik check_tajik.py)
    set(script_chakras2 check_chakras2.py)
    set(script_time_scales check_time.py)
    set(script_earth_orientation check_earth.py)
    set(script_horizons check_horizons.py)
    set(script_uncertainty check_uncertainty.py)
    set(script_nbody check_nbody.py)
    set(script_besselian check_besselian.py)
    set(script_gaia check_gaia.py)
    set(script_neo check_neo.py)
    set(script_jyotish_rules check_rules.py)
    set(script_festivals check_festivals.py)
    set(script_calendars check_calendars.py)
    set(script_precision_modes check_modes.py)
    set(script_robustness check_robustness.py)
    set(script_coverage_gaps check_coverage_gaps.py)
    set(script_spk check_spk.py)
    set(script_remaining_calculations check_remaining_calculations.py)
    set(script_lal_kitab check_lal_kitab.py)
    add_test(NAME ${check}
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/${script_${check}}"
              "$<TARGET_FILE:vishwamitra_vedh>")
    set_tests_properties(${check} PROPERTIES ENVIRONMENT "VISHWAMITRA_VEDH_DATA=${DATA_PACK}")
  endforeach()
  if(VV_USE_PRECISE)
    set_property(TEST remaining_calculations APPEND PROPERTY ENVIRONMENT "VV_EXPECT_PRECISE=1")
  endif()
  add_test(NAME compact_data_pack
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compact_pack.py"
            "$<TARGET_FILE:vishwamitra_vedh>" "${DATA_PACK}" "${CMAKE_CURRENT_SOURCE_DIR}" ${VV_PACK_OPTIONS})
  add_test(NAME data_pack_integrity
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_data_packs.py"
            "$<TARGET_FILE:vishwamitra_vedh>" "${DATA_PACK}")
  add_test(NAME swiss_parity
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_parity.py"
            "$<TARGET_FILE:vishwamitra_vedh>" "${DATA_PACK}")
  set_tests_properties(swiss_parity PROPERTIES ENVIRONMENT "VISHWAMITRA_VEDH_DATA=${DATA_PACK}")
endif()

if(SKBUILD)
  # Python wheel: the library and the data pack next to the package.
  install(TARGETS vishwamitra_vedh LIBRARY DESTINATION vishwamitra_vedh
          RUNTIME DESTINATION vishwamitra_vedh)
  install(FILES "${DATA_PACK}" DESTINATION vishwamitra_vedh)
else()
  include(GNUInstallDirs)
  install(TARGETS vishwamitra_vedh LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
          RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
          ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
  install(FILES include/vv_palm_angle.h include/vv_palm_photo.h include/vv_palm_review.h include/vv_palm_vision.h include/vv_palmistry.h include/vv_samudrik.h include/vishwamitra_vedh.h include/bhagyadarpan.h
          DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
  install(FILES "${DATA_PACK}" DESTINATION ${CMAKE_INSTALL_DATADIR}/vishwamitra-vedh)
endif()
