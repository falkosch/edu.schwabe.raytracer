project(shading LANGUAGES CXX VERSION 1.0.0)

set(SOURCES
        src/shading/ApertureShape.cpp
        src/shading/BurleyProfile.cpp
        src/shading/DwivediGuide.cpp
        src/shading/GGXReflectionLobe.cpp
        src/shading/GGXRefractionLobe.cpp
        src/shading/HenyeyGreensteinLobe.cpp
        src/shading/henyey_greenstein.cpp
        src/shading/LambertLobe.cpp
        src/shading/RandomWalk.cpp
        src/shading/RandomWalkMedium.cpp
        src/shading/SpecularAlbedo.cpp
        src/shading/VisibleNormalSampler.cpp
        src/shading/conductor_reflectance.cpp
        src/shading/film_reflectance.cpp
        src/shading/fresnel_reflectance.cpp
        src/shading/ggx.cpp
        src/shading/power_heuristic.cpp
        src/shading/sample_lambert.cpp
        src/shading/sampling.cpp
        src/shading/scrambled_sobol_point.cpp
        src/shading/tangent_frame.cpp
)

set(HEADERS
        include/shading.h
        include/shading/ApertureShape.h
        include/shading/BurleyProfile.h
        include/shading/DwivediGuide.h
        include/shading/GGXReflectionLobe.h
        include/shading/GGXRefractionLobe.h
        include/shading/HenyeyGreensteinLobe.h
        include/shading/henyey_greenstein.h
        include/shading/LambertLobe.h
        include/shading/Lobe.h
        include/shading/LobeSamples.h
        include/shading/RandomWalk.h
        include/shading/RandomWalkMedium.h
        include/shading/SpecularAlbedo.h
        include/shading/VisibleNormalSampler.h
        include/shading/conductor_reflectance.h
        include/shading/film_reflectance.h
        include/shading/fresnel_reflectance.h
        include/shading/ggx.h
        include/shading/power_heuristic.h
        include/shading/sample_lambert.h
        include/shading/sampling.h
        include/shading/scrambled_sobol_point.h
        include/shading/tangent_frame.h
        src/stdafx.h
)

add_library(${PROJECT_NAME} STATIC ${SOURCES} ${HEADERS})

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Files" REGULAR_EXPRESSION ".+\.(h|cpp)")

add_dependencies(${PROJECT_NAME} vectorization)

target_link_libraries(${PROJECT_NAME} PUBLIC vectorization)

target_include_directories(${PROJECT_NAME} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_precompile_headers(${PROJECT_NAME} PRIVATE src/stdafx.h)

target_compile_definitions(${PROJECT_NAME} PRIVATE _LIB)

if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")

elseif (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")

elseif (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")

else ()
    message(FATAL_ERROR "no configuration for compiler ${CMAKE_CXX_COMPILER_ID}")

endif ()
