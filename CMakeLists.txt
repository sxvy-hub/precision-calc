cmake_minimum_required(VERSION 3.16)
project(PrecisionCalc VERSION 1.1.0 LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# ---------------------------------------------------------------------------------------
# Boost headers (header-only usage: boost::multiprecision::cpp_int / cpp_dec_float)
# Override with:  cmake -S . -B build -DBOOST_ROOT=C:/path/to/boost_1_xx_0
# ---------------------------------------------------------------------------------------
set(BOOST_ROOT "" CACHE PATH "Boost root directory (folder that contains boost/version.hpp)")
if(NOT BOOST_ROOT AND DEFINED ENV{BOOST_ROOT})
    set(BOOST_ROOT "$ENV{BOOST_ROOT}")
endif()
set(_boost_hints
    "${BOOST_ROOT}"
    "$ENV{BOOST_ROOT}"
    "$ENV{BOOST_INCLUDEDIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/boost"
    "E:/boost_1_93_0"
    "D:/boost_1_93_0"
    "C:/boost_1_93_0"
    "C:/local/boost_1_93_0"
    "C:/boost"
    "C:/Boost"
)
find_path(BOOST_INCLUDE_DIR
    NAMES boost/multiprecision/cpp_int.hpp
    HINTS ${_boost_hints}
    PATH_SUFFIXES include
)
if(NOT BOOST_INCLUDE_DIR)
    message(FATAL_ERROR
        "Boost headers were not found.\n"
        "Please configure with -DBOOST_ROOT=<path containing boost/multiprecision/cpp_int.hpp's parent>, "
        "for example: cmake -S . -B build -G Ninja -DBOOST_ROOT=E:/boost_1_93_0")
endif()
message(STATUS "Boost headers: ${BOOST_INCLUDE_DIR}")

# ---------------------------------------------------------------------------------------
# Main GUI executable
# ---------------------------------------------------------------------------------------
add_executable(PrecisionCalc WIN32
    src/main.cpp
    src/app.cpp
    src/app_paint.cpp
    src/theme.cpp
    src/engine.cpp
    assets/app.rc
)
target_include_directories(PrecisionCalc PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${BOOST_INCLUDE_DIR}"
)
target_compile_definitions(PrecisionCalc PRIVATE UNICODE _UNICODE NOMINMAX)
target_link_libraries(PrecisionCalc PRIVATE gdiplus ole32 uuid gdi32 user32)
if(MINGW)
    # -mwindows (from WIN32) hides the console, -municode selects wWinMain, -static makes the exe standalone.
    #
    # Some recent WinLibs / binutils builds ship a default-manifest.o in the toolchain and then fail with
    # ".rsrc merge failure: multiple non-default manifests" when an application embeds its own manifest.
    # An empty default-manifest.o earlier in the search path (via -B) lets our own manifest win.
    set(_stub_dir "${CMAKE_BINARY_DIR}/gcc-stub")
    file(WRITE "${CMAKE_BINARY_DIR}/empty_manifest.cpp" "int precisioncalc_empty_manifest_stub = 0;\n")
    add_custom_command(
        OUTPUT "${_stub_dir}/default-manifest.o"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${_stub_dir}"
        COMMAND "${CMAKE_CXX_COMPILER}" -c "${CMAKE_BINARY_DIR}/empty_manifest.cpp" -o "${_stub_dir}/default-manifest.o"
        DEPENDS "${CMAKE_BINARY_DIR}/empty_manifest.cpp"
        VERBATIM
    )
    add_custom_target(precisioncalc_manifest_stub DEPENDS "${_stub_dir}/default-manifest.o")
    add_dependencies(PrecisionCalc precisioncalc_manifest_stub)
    target_link_options(PrecisionCalc PRIVATE "-B${_stub_dir}/" -municode -static -static-libgcc -static-libstdc++)
endif()
set_target_properties(PrecisionCalc PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    OUTPUT_NAME "PrecisionCalc"
)

# ---------------------------------------------------------------------------------------
# Engine regression tests (console program, run with ctest)
# ---------------------------------------------------------------------------------------
enable_testing()
add_executable(engine_tests tests/test_engine.cpp src/engine.cpp)
target_include_directories(engine_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${BOOST_INCLUDE_DIR}")
target_compile_definitions(engine_tests PRIVATE UNICODE _UNICODE NOMINMAX)
if(MINGW)
    target_link_options(engine_tests PRIVATE -static -static-libgcc -static-libstdc++)
endif()
add_test(NAME engine_tests COMMAND engine_tests)
