cmake_minimum_required(VERSION 3.15)
project(LanreLoudLock VERSION 4.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Configure build output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Statically link C++ standard runtimes (/MT or /MTd) so the outputs are completely standalone
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Compiler Optimizations for Windows C++ Performance Engineering
if(MSVC)
    add_compile_options(
        /O2               # Maximize speed
        /Ot               # Favor fast code execution
        /Oi               # Enable intrinsic functions
        /Oy               # Omit frame pointers
        /GL               # Whole program optimization
        /arch:AVX2        # Enable AVX2 SIMD processor instruction set
        /W3               # Warning level 3
        /DUNICODE /D_UNICODE
    )
    add_link_options(
        /LTCG             # Link-time code generation
        /INCREMENTAL:NO   # Turn off incremental linking for release optimization
    )
endif()

# Define include directories
include_directories(
    ${CMAKE_SOURCE_DIR}/core
    ${CMAKE_SOURCE_DIR}/dsp
    ${CMAKE_SOURCE_DIR}/metering
    ${CMAKE_SOURCE_DIR}/ai_detection
    ${CMAKE_SOURCE_DIR}/noise_reduction
    ${CMAKE_SOURCE_DIR}/sidechain
    ${CMAKE_SOURCE_DIR}/logging
    ${CMAKE_SOURCE_DIR}/network_api
    ${CMAKE_SOURCE_DIR}/platform
)

# ----------------------------------------------------
# TARGET 1: Standalone GUI Application (.exe)
# ----------------------------------------------------
add_executable(LoudLockStandalone
    platform/StandaloneHost.cpp
)

set_target_properties(LoudLockStandalone PROPERTIES
    OUTPUT_NAME "Lanre LoudLock v4"
)

# Link Windows Native COM and Audio Libraries
target_link_libraries(LoudLockStandalone
    PRIVATE
    Ws2_32.lib   # Winsock2 Library
    Ole32.lib    # COM Initialization
    Avrt.lib     # Multimedia Real-time Scheduling
)

# ----------------------------------------------------
# TARGET 2: VST2 Plugin Dynamic Library (.dll)
# ----------------------------------------------------
add_library(LoudLockVst2 SHARED
    platform/Vst2Plugin.cpp
)

set_target_properties(LoudLockVst2 PROPERTIES
    OUTPUT_NAME "Lanre LoudLock v4"
    PREFIX ""
    SUFFIX ".dll"
)

target_link_libraries(LoudLockVst2
    PRIVATE
    Ws2_32.lib
    Ole32.lib
)

# ----------------------------------------------------
# TARGET 3: VST3 Plugin Package (.vst3)
# ----------------------------------------------------
add_library(LoudLockVst3 SHARED
    platform/Vst3Plugin.cpp
)

set_target_properties(LoudLockVst3 PROPERTIES
    OUTPUT_NAME "Lanre LoudLock v4"
    PREFIX ""
    SUFFIX ".vst3"
)

target_link_libraries(LoudLockVst3
    PRIVATE
    Ws2_32.lib
    Ole32.lib
)

# ----------------------------------------------------
# TARGET 4: Automated DSP Verification Tests (.exe)
# ----------------------------------------------------
add_executable(LoudLockTests
    tests/DspTests.cpp
)

set_target_properties(LoudLockTests PROPERTIES
    OUTPUT_NAME "Lanre LoudLock v4 Tests"
)

