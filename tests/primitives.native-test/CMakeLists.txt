project("primitives.native-test" LANGUAGES CXX VERSION 1.0.0)

set(SOURCES
        src/primitives/Ray_test.cpp
        src/primitives/RayCast_test.cpp
        src/primitives/AxisAlignedBoundingBox_test.cpp
        src/primitives/BoundingSphere_test.cpp
        src/primitives/Facet_test.cpp
        src/primitives/FacetBlockRay_test.cpp
        src/primitives/FacetBlockTest_test.cpp
        src/primitives/FacetEdges_test.cpp
        src/primitives/FacetNormalsBlock_test.cpp
        src/primitives/SplittingPlane_test.cpp
        src/primitives/ConvexCrossing_test.cpp
        src/primitives/DepressedQuartic_test.cpp
        src/primitives/CappedConeGeometry_test.cpp
        src/primitives/CappedTorusGeometry_test.cpp
        src/primitives/DiscGeometry_test.cpp
        src/primitives/GoursatGeometry_test.cpp
        src/primitives/LatheGeometry_test.cpp
        src/primitives/LinkGeometry_test.cpp
        src/primitives/QuarticSphereGeometry_test.cpp
        src/primitives/RoundBoxGeometry_test.cpp
        src/primitives/RoundConeGeometry_test.cpp
        src/primitives/RoundedCylinderGeometry_test.cpp
        src/primitives/SlabSolidGeometry_test.cpp
        src/primitives/TorusGeometry_test.cpp
        src/primitives/TruncatedPyramidGeometry_test.cpp
        src/primitives/geometry_ray_checks.cpp
        src/test_module.cpp
)

set(HEADERS
        include/primitives_tests.h
        src/primitives/GeometryProbe.h
        src/primitives/geometry_ray_checks.h
        src/stdafx.h
)

add_library(${PROJECT_NAME} SHARED ${SOURCES} ${HEADERS})
copy_openmp_runtime(${PROJECT_NAME})

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Files" REGULAR_EXPRESSION ".+\\.(h|cpp)")

add_dependencies(${PROJECT_NAME} primitives)

target_link_directories(${PROJECT_NAME} PRIVATE "$ENV{VCInstallDir}/Auxiliary/VS/UnitTest/lib")

target_link_libraries(${PROJECT_NAME} PRIVATE primitives)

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
