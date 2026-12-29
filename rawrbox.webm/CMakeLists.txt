# Project setup
project("RAWRBOX.WEBM" VERSION ${RAWRBOX_VERSION} DESCRIPTION "RawrBox - WEBM lib" LANGUAGES CXX)
set(output_target RAWRBOX.WEBM)
# --------------

# LIBS ---

# libwebm appends (/W4, -Wall) ...
set(RAWRBOX_WEBM_CXX_FLAGS "$CACHE{CMAKE_CXX_FLAGS}")

CPMAddPackage(
        NAME
        libwebm
        GIT_TAG
        libwebm-1.0.0.32
        GITHUB_REPOSITORY
        webmproject/libwebm
        OPTIONS
        "BUILD_SHARED_LIBS OFF"
        "ENABLE_WEBMTS OFF"
        "ENABLE_WEBMINFO OFF"
        "ENABLE_WEBM_PARSER OFF"
        "ENABLE_TESTS OFF"
        "ENABLE_SAMPLE_PROGRAMS OFF"
)

set(CMAKE_CXX_FLAGS "${RAWRBOX_WEBM_CXX_FLAGS}" CACHE STRING "Flags used by the CXX compiler during all build types." FORCE)

if (libwebm_ADDED)
    target_include_directories(webm PUBLIC ${libwebm_SOURCE_DIR})
    set_lib_runtime_mt(webm)
    set_lib_runtime_mt(mkvparser)

    # Add codec
    set(VPX_VERSION 1.17.0-1)
    set(VPX_SHA256 c03c249976710057699dd124fa27f4668df87029b06f73487555f47a4353486a)
    set(VPX_WINPTHREAD_VERSION 14.0.0.r861.g1ab7bf398-1)
    set(VPX_WINPTHREAD_SHA256 0f0b50c0155001892da874cb8680669d45a15c882346224ae7ee6160bf011fbf)
    if (RAWRBOX_BUILD_MSVC_MULTITHREADED_RUNTIME)
        set(VPX_STATIC_MULTITHREADED ON)
    endif ()

    find_package(VPX REQUIRED)
    # ----
endif ()

# Grab source files
file(GLOB_RECURSE RAWRBOX_WEBM_IMPORTS "src/*.cpp" "include/*.hpp")

if (RAWRBOX_BUILD_RAWRBOX_RESOURCES)
    set(RAWRBOX_EXTRA_LIBS RAWRBOX.RESOURCES)
else ()
    remove_folder("${RAWRBOX_WEBM_IMPORTS}" "/resources/")
    set(RAWRBOX_WEBM_IMPORTS "${CLEAN_SOURCES}")
endif ()
# ----

add_library(${output_target} ${RAWRBOX_LIBRARY_TYPE} ${RAWRBOX_WEBM_IMPORTS})
target_compile_definitions(${output_target} PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)

target_compile_definitions(${output_target} PUBLIC RAWRBOX_WEBM)
target_include_directories(${output_target} PUBLIC "include")
target_compile_features(${output_target} PUBLIC cxx_std_${CMAKE_CXX_STANDARD})
target_link_libraries(${output_target} PUBLIC RAWRBOX.RENDER ${RAWRBOX_EXTRA_LIBS} VPX::VPX webm)

set_lib_runtime_mt(${output_target})
# --------------

# TEST ----
#include(../cmake/catch2.cmake)
# --------------