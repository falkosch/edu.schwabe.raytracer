project("shading.native-test" LANGUAGES CXX VERSION 1.0.0)

set(SOURCES
        src/shading/ApertureShape_test.cpp
        src/shading/BurleyProfile_test.cpp
        src/shading/DwivediGuide_test.cpp
        src/shading/GGXReflectionLobe_test.cpp
        src/shading/GGXRefractionLobe_test.cpp
        src/shading/HenyeyGreensteinLobe_test.cpp
        src/shading/LambertLobe_test.cpp
        src/shading/RandomWalkMedium_test.cpp
        src/shading/VisibleNormalSampler_test.cpp
        src/shading/conductor_reflectance_test.cpp
        src/shading/film_reflectance_test.cpp
        src/shading/ggx_test.cpp
        src/shading/lobe_checks.cpp
        src/shading/power_heuristic_test.cpp
        src/shading/sample_lambert_test.cpp
        src/shading/sampling_test.cpp
        src/shading/scrambled_sobol_point_test.cpp
        src/shading/tangent_frame_test.cpp
        src/test_module.cpp
)

set(HEADERS
        include/shading_tests.h
        src/shading/lobe_checks.h
        src/stdafx.h
)

add_library(${PROJECT_NAME} SHARED ${SOURCES} ${HEADERS})
copy_openmp_runtime(${PROJECT_NAME})

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Files" REGULAR_EXPRESSION ".+\\.(h|cpp)")

add_dependencies(${PROJECT_NAME} shading)

target_link_directories(${PROJECT_NAME} PRIVATE "$ENV{VCInstallDir}/Auxiliary/VS/UnitTest/lib")

target_link_libraries(${PROJECT_NAME} PRIVATE shading)

target_include_directories(${PROJECT_NAME}
        PRIVATE
        "$ENV{VCInstallDir}/Auxiliary/VS/UnitTest/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_precompile_headers(${PROJECT_NAME} PRIVATE src/stdafx.h)

if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(${PROJECT_NAME} PRIVATE -fexceptions)

elseif (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(${PROJECT_NAME} PRIVATE /EHsc)

elseif (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    if (CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        target_compile_options(${PROJECT_NAME} PRIVATE /EHsc)
    else ()
        target_compile_options(${PROJECT_NAME} PRIVATE -fexceptions)
    endif ()

else ()
    message(FATAL_ERROR "no configuration for compiler ${CMAKE_CXX_COMPILER_ID}")

endif ()
