cmake_minimum_required(VERSION 3.13)
project(imgui CXX)

# Export compile commands for language server support
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Source files for both versions
set(IMGUI_SOURCES
    imgui.cpp
    imgui_demo.cpp
    imgui_draw.cpp
    imgui_tables.cpp
    imgui_widgets.cpp
    backends/imgui_impl_sdl3.cpp
    backends/imgui_impl_sdlrenderer3.cpp
)

# Keep release optimization flag toolchain-correct:
# - MSVC-style compilers need /O2
# - GNU/Clang-style compilers need -O3
# If parent project didn't provide OBERIN_RELEASE_OPT_LEVEL_FLAG, derive it.
if(NOT DEFINED OBERIN_RELEASE_OPT_LEVEL_FLAG)
  if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    set(OBERIN_RELEASE_OPT_LEVEL_FLAG "/O2")
  else()
    set(OBERIN_RELEASE_OPT_LEVEL_FLAG "-O3")
  endif()
endif()

# Create Dear ImGui Debug library
add_library(imgui_debug STATIC ${IMGUI_SOURCES})
target_include_directories(imgui_debug PUBLIC . backends/)
target_link_libraries(imgui_debug PUBLIC SDL3::SDL3_Debug)
target_compile_features(imgui_debug PUBLIC cxx_std_11)
target_compile_definitions(imgui_debug PUBLIC DEBUG=1)
if(MSVC)
    target_compile_options(imgui_debug PUBLIC /Z7 /Od)
else()
    target_compile_options(imgui_debug PUBLIC -g -Og)
endif()

# Create Dear ImGui Release library
add_library(imgui_release STATIC ${IMGUI_SOURCES})
target_include_directories(imgui_release PUBLIC . backends/)
target_link_libraries(imgui_release PUBLIC SDL3::SDL3_Release)
target_compile_features(imgui_release PUBLIC cxx_std_11)
target_compile_definitions(imgui_release PUBLIC NDEBUG=1)
# Do not hardcode /O2 or -O3 here; use shared toolchain-aware flag.
target_compile_options(imgui_release PUBLIC ${OBERIN_RELEASE_OPT_LEVEL_FLAG})

# Create Dear ImGui ASan library (instrumented with AddressSanitizer)
add_library(imgui_asan STATIC ${IMGUI_SOURCES})
target_include_directories(imgui_asan PUBLIC . backends/)
target_link_libraries(imgui_asan PUBLIC SDL3::SDL3_ASan)
target_compile_features(imgui_asan PUBLIC cxx_std_11)
target_compile_definitions(imgui_asan PUBLIC DEBUG=1)
target_compile_options(imgui_asan PUBLIC -g -O0 -fsanitize=address -fno-omit-frame-pointer)
target_link_options(imgui_asan PUBLIC -fsanitize=address)

# Create alias for backward compatibility (defaults to release)
add_library(imgui ALIAS imgui_release)
