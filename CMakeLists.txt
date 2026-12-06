cmake_minimum_required(VERSION 3.31)

project(CopyCoach VERSION 0.1.0 LANGUAGES CXX)

# Toolchain contract (docs/dev/coding-standards.md §4, §13): C++23, warnings are errors, UTF-8 sources.
set(CMAKE_CXX_STANDARD 23)          # CMake 3.31 + MSVC 14.51 emits -std:c++latest (PLAN 3-1: /std:c++23 once 14.52 ships)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF) # no C++ modules; scanning only adds a dyndep step and breaks localized MSVC header tracking
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT MSVC)
    message(FATAL_ERROR "CopyCoach v1 targets MSVC (VS 2026 Build Tools); other compilers come with the portability stage.")
endif()

# Ninja matches cl's /showIncludes lines against this prefix byte for byte. The Korean Build Tools ship no English
# resources (VSLANG=1033 changes nothing), cl prints the Korean prefix in the console code page, and CMake's
# detection stored it as U+FFFD garbage, so every object carried 0 header deps and header edits left stale
# objects (2026-11-27 ~ 12-05, docs/dev/coding-standards.md section 13). Builds run under code page 65001
# (tools/dev-build.bat), so the UTF-8 Korean prefix is the one to match.
string(ASCII 239 191 189 CC_REPLACEMENT_CHAR)
# A configure run from a CP949 console (CLion) stores the prefix in CP949 bytes instead, which the 65001 build
# never matches either (2026-12-07: 110 objects with 0 deps, a header edit left stale objects and a heap crash) —
# so anything but the UTF-8 prefix is replaced.
if(NOT CMAKE_CL_SHOWINCLUDES_PREFIX STREQUAL "참고: 포함 파일: ")
    set(CMAKE_CL_SHOWINCLUDES_PREFIX "참고: 포함 파일: ")
endif()

# One interface target carries the compile contract so every cc_* target gets the same flags.
add_library(cc_options INTERFACE)
target_compile_options(cc_options INTERFACE
    /W4 /WX /permissive- /utf-8 /EHsc /Zc:__cplusplus /bigobj
)
target_compile_definitions(cc_options INTERFACE
    _CRT_SECURE_NO_WARNINGS
    NOMINMAX
)

option(CC_BUILD_TESTS "Build cc_tests (Catch2)" ON)
option(CC_BUILD_APP "Build cc_ui and the copycoach executable (needs Qt)" ON)

include(cmake/Generated.cmake)
include(cmake/Sounds.cmake)
include(cmake/Verovio.cmake)
include(cmake/OnnxRuntime.cmake)
include(cmake/FFmpeg.cmake)
include(cmake/Licenses.cmake) # after the modules above: it collects their licence texts
include(cmake/Lint.cmake)

enable_testing()
add_subdirectory(core)
if(CC_BUILD_APP)
    # Qt is found once here: Qt's per-directory helper variables must be visible in ui/, app/ and tests/.
    find_package(Qt6 6.12 REQUIRED COMPONENTS Widgets Svg Network PrintSupport Test)
    qt_standard_project_setup()
    add_subdirectory(ui)
    add_subdirectory(app)
endif()

if(CC_BUILD_TESTS)
    add_subdirectory(tests)
endif()

cc_add_lint_targets()
