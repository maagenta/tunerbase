cmake_minimum_required(VERSION 3.16)

# ---- ESP-IDF component ------------------------------------------------------
# When built inside ESP-IDF, register as a component and stop here.
# (Structure only: not built or tested on ESP-IDF yet.)
if(ESP_PLATFORM)
    file(GLOB TB_SRCS src/*.cpp src/core/*.cpp)
    idf_component_register(
        SRCS ${TB_SRCS} src/core/fft/fft_portable.cpp
        INCLUDE_DIRS src)
    target_compile_options(${COMPONENT_LIB} PRIVATE -Wdouble-promotion)
    return()
endif()

# ---- Regular CMake project --------------------------------------------------
# The version is written in VERSION; project() takes only the numbers, without -dev.
file(STRINGS VERSION TB_VERSION_TEXT LIMIT_COUNT 1)
string(REGEX REPLACE "-dev$" "" TB_VERSION_TEXT "${TB_VERSION_TEXT}")
project(tunerbase VERSION ${TB_VERSION_TEXT} LANGUAGES C CXX)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS VERSION)

set(TB_FFT "portable" CACHE STRING "FFT backend: portable")
set_property(CACHE TB_FFT PROPERTY STRINGS portable)
option(TB_WERROR "Treat warnings as errors" ON)
option(TB_BUILD_TESTS "Build the tests" ${PROJECT_IS_TOP_LEVEL})
option(TB_BUILD_EXAMPLES "Build the desktop examples" ${PROJECT_IS_TOP_LEVEL})
option(TB_BUILD_CLI "Build the tuner-cli command-line tuner" ${PROJECT_IS_TOP_LEVEL})

file(GLOB TB_SRCS CONFIGURE_DEPENDS src/*.cpp src/core/*.cpp)
add_library(tunerbase ${TB_SRCS} src/core/fft/fft_${TB_FFT}.cpp)
target_include_directories(tunerbase PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>)
target_compile_features(tunerbase PRIVATE cxx_std_17)
set_target_properties(tunerbase PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR})

# The core is built with the same restrictions it will have on microcontrollers.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(tunerbase PRIVATE
        -fno-exceptions -fno-rtti
        -Wall -Wextra -Wpedantic -Wshadow
        -Wdouble-promotion -Wfloat-conversion)
    if(TB_WERROR)
        target_compile_options(tunerbase PRIVATE -Werror)
    endif()
    target_link_libraries(tunerbase PRIVATE m)
endif()

if(TB_BUILD_EXAMPLES)
    add_executable(wav_tuner examples/desktop/wav_tuner.c)
    target_link_libraries(wav_tuner PRIVATE tunerbase)
    set_target_properties(wav_tuner PROPERTIES C_STANDARD 99)
endif()

if(TB_BUILD_CLI)
    find_package(Threads REQUIRED)
    add_executable(tuner-cli cli/tuner_cli.c)
    target_link_libraries(tuner-cli PRIVATE tunerbase Threads::Threads ${CMAKE_DL_LIBS})
    if(NOT WIN32)
        target_link_libraries(tuner-cli PRIVATE m)
    endif()
    set_target_properties(tuner-cli PROPERTIES C_STANDARD 99)
endif()

if(TB_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
