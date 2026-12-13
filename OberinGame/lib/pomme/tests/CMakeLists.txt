# Pomme Test Framework CMake Configuration
# Following modern CMake best practices for C++ testing

# Comprehensive testing framework for Pomme graphics library
# Tests all PICT formats, optimization targets, and QuickTime containers

# Test framework setup - Catch2 is fetched by parent CMakeLists.txt
# find_package(Catch2 3 REQUIRED)  # Not needed - parent already made it available

# Test data directory configuration
set(POMME_TEST_DATA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/test_data")
set(POMME_REFERENCE_DATA_DIR "${CMAKE_CURRENT_BINARY_DIR}/reference_data")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/prepare_reference_data.cmake")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/test_config.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/test_config.h"
)

# Common test utilities and helpers
add_library(pomme_test_common STATIC
    test_helpers.cpp
    test_helpers.h
    test_main_with_summary.cpp
)

target_link_libraries(pomme_test_common 
    PUBLIC Catch2::Catch2 
    PUBLIC Pomme
)

target_include_directories(pomme_test_common 
    PUBLIC "${CMAKE_CURRENT_BINARY_DIR}"
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
)

# Copy test data to build directory for easy access
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/test_data 
     DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

# Comprehensive test suite - ALL unit, integration, and regression tests
# ⚠️ IMPORTANT: File list duplicated in ../../CMakeLists.txt for Xcode builds
# When adding test files here, also add to ../../CMakeLists.txt (search for "pomme_tests")
# Otherwise tests will work here but be missing from Xcode integrated builds

add_executable(pomme_tests
    # Unit tests (22 files)
    unit/test_argbpixmap.cpp
    unit/test_bigendianstream.cpp
    unit/test_pict_parser.cpp
    unit/test_unpack_functions.cpp
    unit/test_endianness.cpp
    unit/test_copybits_transparent.cpp
    unit/test_copymask.cpp
    unit/test_copymask_bounds.cpp
    unit/test_per_port_colors.cpp
    unit/test_drawing_primitives.cpp
    unit/test_pict_palette_properties.cpp
    unit/test_indexed_palette_bounds.cpp
    unit/test_drawargbpixmap.cpp
    unit/test_setpixels_from_surface.cpp
    unit/test_memory_handles.cpp
    unit/test_pict_region_opcodes.cpp
    unit/test_planar_format.cpp
    unit/test_direct_optimization_targets.cpp
    unit/test_io_pattern_bottlenecks.cpp
    unit/test_optimization_edge_cases.cpp
    unit/test_clonepicture.cpp
    unit/test_getpicture_from_file.cpp
    unit/test_graphics_integration.cpp
    unit/test_memory_management.cpp
    unit/test_pict_error_handling.cpp
    unit/test_pict_strict_mode.cpp
    # Integration tests (8 files)
    integration/test_pict_to_argb.cpp
    integration/test_resource_loading.cpp
    integration/test_graphics_rendering.cpp
    integration/test_quicktime_overwrite_guard.cpp
    integration/test_quicktime_music_loading.cpp
    integration/test_drawpicture_oberin_scenarios.cpp
    integration/test_port_switching_damage.cpp
    integration/test_text_oberin_scenarios.cpp
    integration/test_multiresource_oberin_scenarios.cpp
    # Regression tests (5 files)
    regression/test_compatibility.cpp
    regression/test_edge_cases.cpp
    regression/test_pixel_perfect_optimization.cpp
    regression/test_pixel_perfect.cpp
    regression/test_resource_pixel_perfect.cpp
    regression/test_client_images_pixel_perfect.cpp
    regression/test_drawing_pixel_perfect.cpp
    # Performance benchmarks (14 files)
    performance/benchmark_startup_oberin.cpp
    performance/benchmark_argbpixmap.cpp
    performance/benchmark_bulk_io.cpp
    performance/benchmark_heavy_readpict_safe.cpp
    performance/benchmark_heavy_readpict.cpp
    performance/benchmark_internal_algorithms.cpp
    performance/benchmark_light_readpict.cpp
    performance/benchmark_long_run.cpp
    performance/benchmark_optimization_targets.cpp
    performance/benchmark_pict_loading.cpp
    performance/benchmark_readpict_optimization_tracker.cpp
    performance/benchmark_real_bottlenecks.cpp
    performance/benchmark_working_heavy.cpp
    performance/regression_performance.cpp
    performance/benchmark_startup_oberin.cpp
)
target_link_libraries(pomme_tests PRIVATE pomme_test_common)

if(MSVC OR CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        target_compile_options(pomme_tests PRIVATE /EHsc /MDd)
        target_compile_options(pomme_test_common PRIVATE /EHsc /MDd)
    else()
        target_compile_options(pomme_tests PRIVATE /EHsc /MD)
        target_compile_options(pomme_test_common PRIVATE /EHsc /MD)
    endif()
endif()

# Performance benchmarks (run separately) - ALL 13 benchmark files
add_executable(pomme_benchmarks
    performance/benchmark_argbpixmap.cpp
    performance/benchmark_bulk_io.cpp
    performance/benchmark_heavy_readpict_safe.cpp
    performance/benchmark_heavy_readpict.cpp
    performance/benchmark_internal_algorithms.cpp
    performance/benchmark_light_readpict.cpp
    performance/benchmark_long_run.cpp
    performance/benchmark_optimization_targets.cpp
    performance/benchmark_pict_loading.cpp
    performance/benchmark_readpict_optimization_tracker.cpp
    performance/benchmark_real_bottlenecks.cpp
    performance/benchmark_working_heavy.cpp
    performance/regression_performance.cpp
    performance/benchmark_comprehensive_loading.cpp
    performance/benchmark_startup_oberin.cpp
)
target_link_libraries(pomme_benchmarks PRIVATE pomme_test_common)

if(MSVC OR CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        target_compile_options(pomme_benchmarks PRIVATE /EHsc /MDd)
    else()
        target_compile_options(pomme_benchmarks PRIVATE /EHsc /MD)
    endif()
endif()

# Tools (not part of ctest)
add_executable(gen_rgba_from_pict tools/gen_rgba_from_pict.cpp)
target_link_libraries(gen_rgba_from_pict PRIVATE Pomme)
add_executable(gen_rgba_from_rsrc_pict_id tools/gen_rgba_from_rsrc_pict_id.cpp)
target_link_libraries(gen_rgba_from_rsrc_pict_id PRIVATE Pomme)

add_executable(dump_resource_raw tools/dump_resource_raw.cpp)
target_link_libraries(dump_resource_raw PRIVATE Pomme)
add_executable(png_to_rgba tools/png_to_rgba.cpp)
add_executable(rgba_to_png tools/rgba_to_png.cpp)
target_link_libraries(rgba_to_png PRIVATE Pomme)
add_executable(gen_tga_from_pict tools/gen_tga_from_pict.cpp)
target_link_libraries(gen_tga_from_pict PRIVATE Pomme)
target_include_directories(gen_tga_from_pict PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
add_executable(gen_tga_from_rsrc_pict_id tools/gen_tga_from_rsrc_pict_id.cpp)
target_link_libraries(gen_tga_from_rsrc_pict_id PRIVATE Pomme)
target_include_directories(gen_tga_from_rsrc_pict_id PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)

if(MSVC OR CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(MSVC_RUNTIME_FLAG /MDd)
    else()
        set(MSVC_RUNTIME_FLAG /MD)
    endif()
    foreach(tool gen_rgba_from_pict gen_rgba_from_rsrc_pict_id dump_resource_raw png_to_rgba rgba_to_png gen_tga_from_pict gen_tga_from_rsrc_pict_id)
        target_compile_options(${tool} PRIVATE /EHsc ${MSVC_RUNTIME_FLAG})
    endforeach()
endif()

# Copy SDL3.dll to test directory on Windows for runtime  
if(WIN32)
    # Copy SDL3.dll after building pomme_tests_debug
    add_custom_command(TARGET pomme_tests_debug POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_BINARY_DIR}/sdl3_debug/bin/SDL3.dll"
            $<TARGET_FILE_DIR:pomme_tests_debug>
        COMMENT "Copying SDL3.dll to test directory"
    )
    
    # Copy SDL3.dll after building pomme_tests_release
    add_custom_command(TARGET pomme_tests_release POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_BINARY_DIR}/sdl3_release/bin/SDL3.dll"
            $<TARGET_FILE_DIR:pomme_tests_release>
        COMMENT "Copying SDL3.dll to test directory"
    )
    
    # Copy SDL3.dll for benchmarks_debug
    add_custom_command(TARGET pomme_benchmarks_debug POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_BINARY_DIR}/sdl3_debug/bin/SDL3.dll"
            $<TARGET_FILE_DIR:pomme_benchmarks_debug>
        COMMENT "Copying SDL3.dll to benchmark directory"
    )
    
    # Copy SDL3.dll for benchmarks_release
    add_custom_command(TARGET pomme_benchmarks_release POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_BINARY_DIR}/sdl3_release/bin/SDL3.dll"
            $<TARGET_FILE_DIR:pomme_benchmarks_release>
        COMMENT "Copying SDL3.dll to benchmark directory"
    )
endif()

# Test discovery and execution
list(APPEND CMAKE_MODULE_PATH ${Catch2_SOURCE_DIR}/contrib)
include(Catch)

# Register tests with CTest
catch_discover_tests(pomme_tests PROPERTIES LABELS "comprehensive")

# Performance tests run manually (not in regular test suite)
option(POMME_ENABLE_PERF_TESTS "Enable registering performance benchmarks in CTest" OFF)
if(POMME_ENABLE_PERF_TESTS)
    add_test(NAME pomme_performance_benchmarks COMMAND pomme_benchmarks)
    set_tests_properties(pomme_performance_benchmarks PROPERTIES LABELS "performance")
endif()
