# Project setup
project("RAWRBOX.GLTF" VERSION ${RAWRBOX_VERSION} DESCRIPTION "RawrBox - GLTF lib" LANGUAGES CXX)
set(output_target RAWRBOX.GLTF)

# LIBS ---
CPMAddPackage(
        NAME
        fastgltf
        GIT_TAG
        v1.0.2
        GITHUB_REPOSITORY
        spnda/fastgltf
)

if (fastgltf_ADDED)
    set_lib_runtime_mt(fastgltf)

    foreach (fastgltf_dep fastgltf_simdjson fastgltf_simdutf)
        if (TARGET ${fastgltf_dep})
            set_lib_runtime_mt(${fastgltf_dep})
        endif ()
    endforeach ()
endif ()
# ----

# Grab source files
file(GLOB_RECURSE RAWRBOX_GLTF_IMPORTS "src/*.cpp" "include/*.hpp")

if (RAWRBOX_BUILD_RAWRBOX_RESOURCES)
    set(RAWRBOX_EXTRA_LIBS RAWRBOX.RESOURCES)
else ()
    remove_folder("${RAWRBOX_GLTF_IMPORTS}" "/resources/")
    set(RAWRBOX_GLTF_IMPORTS "${CLEAN_SOURCES}")
endif ()
# ----

add_library(${output_target} ${RAWRBOX_LIBRARY_TYPE} ${RAWRBOX_GLTF_IMPORTS})
target_compile_definitions(${output_target} PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
target_compile_definitions(${output_target} PUBLIC RAWRBOX_GLTF)
target_include_directories(${output_target} PUBLIC "include")
target_compile_features(${output_target} PUBLIC cxx_std_${CMAKE_CXX_STANDARD})

target_link_libraries(${output_target}
        PUBLIC
        RAWRBOX.RENDER
        ${RAWRBOX_EXTRA_LIBS}

        fastgltf
)

# fastgltf 1.0+ links simdjson privately, but the importer uses it for extras parsing
if (TARGET fastgltf::simdjson)
    target_link_libraries(${output_target} PRIVATE fastgltf::simdjson)
elseif (TARGET simdjson::simdjson)
    target_link_libraries(${output_target} PRIVATE simdjson::simdjson)
endif ()

# fastgltf 1.0+ uses _Float16 for half floats, clang-cl needs compiler-rt builtins for the conversions (__extendhfsf2)
if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    execute_process(
            COMMAND ${CMAKE_CXX_COMPILER} /clang:-print-libgcc-file-name /clang:--rtlib=compiler-rt
            OUTPUT_VARIABLE CLANG_RT_BUILTINS
            OUTPUT_STRIP_TRAILING_WHITESPACE)

    file(TO_CMAKE_PATH "${CLANG_RT_BUILTINS}" CLANG_RT_BUILTINS)
    if (EXISTS "${CLANG_RT_BUILTINS}")
        target_link_libraries(${output_target} PUBLIC "${CLANG_RT_BUILTINS}")
    endif ()
endif ()

set_lib_runtime_mt(${output_target})
# --------------

# TEST ----
# include(../cmake/catch2.cmake)
# --------------