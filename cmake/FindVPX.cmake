# BY edunad / failcake https://github.com/edunad/cmake-utils

include(FindPackageHandleStandardArgs)

if (NOT DEFINED VPX_VERSION)
    message(FATAL_ERROR "No VPX version selected, set `VPX_VERSION`")
else ()
    message("Selected VPX Version: ${VPX_VERSION}")
endif ()

if (WIN32 AND NOT DEFINED VPX_WINPTHREAD_VERSION)
    message(FATAL_ERROR "No winpthread version selected, set `VPX_WINPTHREAD_VERSION` (required by the msys2 libvpx build)")
endif ()

# ShiftMediaProject got archived :P
set(VPX_MSYS2_URL "https://repo.msys2.org/mingw/clang64/mingw-w64-clang-x86_64")
# -------------------------------------------

if (NOT VPXSDK_FOUND AND NOT TARGET VPX::VPX)
    # Download and setup ------------------
    if (WIN32)
        message(STATUS "VPX-CMake: Setting vpx to WINDOWS")

        set(VPX_DIR ${CMAKE_CURRENT_SOURCE_DIR}/deps/libvpx_${VPX_VERSION}_msys2)
        set(VPX_ARCHIVE ${VPX_DIR}.tar.zst)
        set(VPX_WINPTHREAD_ARCHIVE ${CMAKE_CURRENT_SOURCE_DIR}/deps/libwinpthread_${VPX_WINPTHREAD_VERSION}_msys2.tar.zst)
        set(VPX_ARCHIVES ${VPX_ARCHIVE} ${VPX_WINPTHREAD_ARCHIVE})

        message(STATUS "VPX-CMake: Downloading VPX '${VPX_VERSION}' + winpthread '${VPX_WINPTHREAD_VERSION}'")

        file(DOWNLOAD "${VPX_MSYS2_URL}-libvpx-${VPX_VERSION}-any.pkg.tar.zst" ${VPX_ARCHIVE} SHOW_PROGRESS EXPECTED_HASH SHA256=${VPX_SHA256})
        file(DOWNLOAD "${VPX_MSYS2_URL}-libwinpthread-${VPX_WINPTHREAD_VERSION}-any.pkg.tar.zst" ${VPX_WINPTHREAD_ARCHIVE} SHOW_PROGRESS EXPECTED_HASH SHA256=${VPX_WINPTHREAD_SHA256})

        if (NOT EXISTS ${VPX_DIR})
            file(MAKE_DIRECTORY ${VPX_DIR})

            foreach (VPX_FILE ${VPX_ARCHIVES})
                message(STATUS "VPX-CMake: Extracting ${VPX_FILE}")
                execute_process(COMMAND ${CMAKE_COMMAND} -E tar xf ${VPX_FILE} WORKING_DIRECTORY ${VPX_DIR})
            endforeach ()
        endif ()
    endif ()

    # ---------------------------------------------------
    # ---------------------------------------------------

    if (APPLE)
        message(FATAL_ERROR "Apple VPX not supported")
    elseif (WIN32)
        set(VPX_LIBRARY "${VPX_DIR}/clang64/lib/libvpx.dll.a")
        set(VPX_BINARY "${VPX_DIR}/clang64/bin/libvpx-1.dll" "${VPX_DIR}/clang64/bin/libwinpthread-1.dll")
        set(VPX_LIBRARY_INCLUDE_DIR "${VPX_DIR}/clang64/include/")
    else ()
        list(APPEND VPX_LIB_PATH "/usr/lib/x86_64-linux-gnu/")
        list(APPEND VPX_LIB_PATH "/usr/local/lib64/")
        list(APPEND VPX_LIB_PATH "/usr/lib64/")
        list(APPEND VPX_LIB_PATH "/usr/local/lib/")
        list(APPEND VPX_LIB_PATH "/usr/lib/")

        FIND_PATH(VPX_LIBRARY_INCLUDE_DIR NAMES vpx/vpx_encoder.h PATHS /usr/local/include/ /usr/include/)
        set(VPX_BINARY "UNKNOWN")
    endif ()

    message(STATUS "VPX-CMake: 64 bit")

    if (VPX_LIB_PATH)
        find_library(VPX_LIBRARY NAMES vpx PATHS ${VPX_LIB_PATH} NO_DEFAULT_PATH)
    endif ()

    add_library(VPX::VPX SHARED IMPORTED)
    set_target_properties(VPX::VPX PROPERTIES IMPORTED_NO_SONAME TRUE IMPORTED_IMPLIB "${VPX_LIBRARY}" IMPORTED_LOCATION "${VPX_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${VPX_LIBRARY_INCLUDE_DIR}")

    if (WIN32)
        add_custom_target(
                copy_dll_vpx ALL COMMAND ${CMAKE_COMMAND} -E copy ${VPX_BINARY}
                ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
                COMMENT "Copying VPX DLL into binary directory")
    elseif (APPLE)
        message(FATAL_ERROR "Apple VPX not supported")
    else ()
        # Distribution version, e.g., ubuntu24.04
        # cmake_host_system_information(RESULT DISTRO_VERSION_ID QUERY DISTRIB_VERSION_ID)
        # cmake_host_system_information(RESULT DISTRO_ID QUERY DISTRIB_ID)
        # set(DEBIAN_VERSION "${DISTRO_ID}${DISTRO_VERSION_ID}")

        add_custom_target(
                copy_dll_vpx ALL COMMAND ${CMAKE_COMMAND} -E copy ${VPX_LIBRARY}
                ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/libvpx.so.7 # libvpx.so.7 is the latest version on ubunutu-22.04
                COMMENT "Copying VPX SO into binary directory")
    endif ()

    add_dependencies(VPX::VPX copy_dll_vpx)

    if (VPX_STATIC_MULTITHREADED)
        if (("${CMAKE_SYSTEM_NAME}" STREQUAL "Windows" OR "${CMAKE_SYSTEM_NAME}" STREQUAL "WindowsStore") AND NOT MINGW)
            set_target_properties(VPX::VPX PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        endif ()
    endif ()

    message(STATUS "VPX library: ${VPX_LIBRARY}")
    message(STATUS "VPX includes: ${VPX_LIBRARY_INCLUDE_DIR}")
    message(STATUS "VPX dlls: ${VPX_BINARY}")

    find_package_handle_standard_args(VPX REQUIRED_VARS VPX_LIBRARY VPX_LIBRARY_INCLUDE_DIR VPX_BINARY)
endif ()

# MIT License Copyright (c) 2023 FailCake

# Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the
# "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish,
# distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to
# the following conditions:
#
# The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
# MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR
# ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
# SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.