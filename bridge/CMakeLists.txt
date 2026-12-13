cmake_minimum_required(VERSION 3.24)
project(msfs_dcdu VERSION 1.0.0 LANGUAGES C CXX)

if(NOT WIN32)
    message(FATAL_ERROR "The XTE-DCDU bridge is Windows-only (MSFS, WinHTTP, Winsock, SimConnect).")
endif()

option(MSFS_DCDU_BUILD_TESTS "Build the test suite" ON)
# Shown in the window title and the log. The release build passes the git tag.
set(DCDU_VERSION "${PROJECT_VERSION}" CACHE STRING "Version string shown by the bridge")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static CRT everywhere: matches the static libjpeg-turbo build and gives a single exe.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")

include(cmake/deps.cmake)

add_compile_definitions(
    MSFS_DCDU_VERSION="${DCDU_VERSION}"
    MSFS_DCDU_VERSION_W=L"${DCDU_VERSION}"
    NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00 UNICODE _UNICODE)
if(MSVC)
    # Third-party headers (included as SYSTEM) are compiled without warnings.
    add_compile_options(/W4 /WX /permissive- /utf-8 /Zc:__cplusplus /external:W0)
endif()

# --- Pure core: no OS calls, fully unit-tested -----------------------------------------
add_library(dcdu_core STATIC
    src/core/wire.cpp
    src/core/config.cpp
    src/core/glassout_protocol.cpp
    src/core/panel_select.cpp
    src/core/image.cpp
    src/core/jpeg_codec.cpp
    src/core/send_policy.cpp
    src/core/sim_link.cpp
    src/core/discovery_reply.cpp
    src/core/ini_edit.cpp
)
target_include_directories(dcdu_core PUBLIC src)
target_link_libraries(dcdu_core PUBLIC nlohmann_json::nlohmann_json PRIVATE turbojpeg)

# --- I/O shell: Windows networking, logging -----------------------------------------
add_library(dcdu_io STATIC
    src/io/log.cpp
    src/io/winsock.cpp
    src/io/esp_link.cpp
    src/io/glassout_client.cpp
    src/io/discovery.cpp
)
target_link_libraries(dcdu_io PUBLIC dcdu_core ws2_32 winhttp iphlpapi)

# Simulator backend. SimConnect.dll is loaded at run time (LoadLibrary), so neither the
# MSFS SDK nor SimConnect.dll is needed to build - and the DLL is not shipped.
add_library(dcdu_sim STATIC
    src/io/simconnect_dyn.cpp
    src/io/sim_link_simconnect.cpp
)
target_link_libraries(dcdu_sim PUBLIC dcdu_io)

# --- Application -------------------------------------------------------------------------
add_library(dcdu_app STATIC src/app/app.cpp)
target_link_libraries(dcdu_app PUBLIC dcdu_io)

# Console version (for power users and debugging): msfs-dcdu.exe [path\to\msfs-dcdu.ini]
add_executable(msfs-dcdu src/app/main.cpp)
target_link_libraries(msfs-dcdu PRIVATE dcdu_app dcdu_sim)

# GUI version: DCDU-Bridge.exe. The default settings are the example ini, built in.
file(READ "${CMAKE_SOURCE_DIR}/msfs-dcdu.ini.example" DCDU_DEFAULT_INI)
configure_file(src/gui/default_ini.hpp.in "${CMAKE_BINARY_DIR}/generated/gui/default_ini.hpp" @ONLY)
add_executable(DCDU-Bridge WIN32 src/gui/gui_main.cpp src/gui/bridge.rc)
target_include_directories(DCDU-Bridge PRIVATE "${CMAKE_BINARY_DIR}/generated")
target_compile_definitions(DCDU-Bridge PRIVATE DCDU_VERSION_RC="${DCDU_VERSION}")
target_link_libraries(DCDU-Bridge PRIVATE dcdu_app dcdu_sim comctl32 comdlg32 shell32 ole32 advapi32)

install(TARGETS DCDU-Bridge RUNTIME DESTINATION .)
install(FILES msfs-dcdu.ini.example "${CMAKE_SOURCE_DIR}/../LICENSE" DESTINATION .)

# --- Tests --------------------------------------------------------------------------------
if(MSFS_DCDU_BUILD_TESTS)
    enable_testing()
    add_executable(dcdu_tests
        tests/test_main.cpp
        tests/test_wire.cpp
        tests/test_config.cpp
        tests/test_glassout_protocol.cpp
        tests/test_image.cpp
        tests/test_send_policy.cpp
        tests/test_esp_link.cpp
        tests/fake_esp.cpp
        tests/test_glassout_client.cpp
        tests/fake_glassout.cpp
        tests/test_button_dispatch.cpp
        tests/test_app.cpp
        tests/test_regression_review.cpp
        tests/test_regression_live.cpp
        tests/test_discovery.cpp
    )
    target_link_libraries(dcdu_tests PRIVATE dcdu_app dcdu_io dcdu_core doctest bcrypt)
    target_include_directories(dcdu_tests PRIVATE tests)
    target_compile_definitions(dcdu_tests PRIVATE MSFS_DCDU_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME dcdu_tests COMMAND dcdu_tests)
endif()
