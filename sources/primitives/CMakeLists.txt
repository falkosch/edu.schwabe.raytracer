project(primitives LANGUAGES CXX VERSION 1.0.0)

set(SOURCES
        src/primitives/AxisAlignedBoundingBox.cpp
        src/primitives/BoundingSphere.cpp
        src/primitives/CappedConeGeometry.cpp
        src/primitives/CappedTorusGeometry.cpp
        src/primitives/DiscGeometry.cpp
        src/primitives/Facet.cpp
        src/primitives/FacetBlockRay.cpp
        src/primitives/FacetBlockTest.cpp
        src/primitives/FacetEdges.cpp
        src/primitives/FacetNormalsBlock.cpp
        src/primitives/GoursatGeometry.cpp
        src/primitives/LatheGeometry.cpp
        src/primitives/LinkGeometry.cpp
        src/primitives/QuarticSphereGeometry.cpp
        src/primitives/Ray.cpp
        src/primitives/RayCast.cpp
        src/primitives/RoundBoxGeometry.cpp
        src/primitives/RoundConeGeometry.cpp
        src/primitives/RoundedCylinderGeometry.cpp
        src/primitives/SlabSolidGeometry.cpp
        src/primitives/SplittingPlane.cpp
        src/primitives/TorusGeometry.cpp
        src/primitives/TruncatedPyramidGeometry.cpp
        src/primitives/closest_approach.cpp
        src/primitives/ConvexCrossing.cpp
        src/primitives/DepressedQuartic.cpp
        src/primitives/torus_crossings.cpp
        src/primitives/tube_crossing.cpp
)

set(HEADERS
        include/primitives.h
        include/primitives/AxisAlignedBoundingBox.h
        include/primitives/BoundingSphere.h
        include/primitives/CappedConeGeometry.h
        include/primitives/CappedTorusGeometry.h
        include/primitives/DiscGeometry.h
        include/primitives/Facet.h
        include/primitives/FacetBlockRay.h
        include/primitives/FacetBlockTest.h
        include/primitives/FacetEdges.h
        include/primitives/FacetLanes.h
        include/primitives/FacetNormalsBlock.h
        include/primitives/GoursatGeometry.h
        include/primitives/LatheGeometry.h
        include/primitives/LinkGeometry.h
        include/primitives/QuarticSphereGeometry.h
        include/primitives/Ray.h
        include/primitives/RayCast.h
        include/primitives/RoundBoxGeometry.h
        include/primitives/RoundConeGeometry.h
        include/primitives/RoundedCylinderGeometry.h
        include/primitives/SlabSolidGeometry.h
        include/primitives/SplittingPlane.h
        include/primitives/TorusGeometry.h
        include/primitives/TruncatedPyramidGeometry.h
        include/primitives/closest_approach.h
        include/primitives/ConvexCrossing.h
        include/primitives/DepressedQuartic.h
        include/primitives/torus_crossings.h
        include/primitives/tube_crossing.h
        src/stdafx.h
)

add_library(${PROJECT_NAME} STATIC ${SOURCES} ${HEADERS})

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Files" REGULAR_EXPRESSION ".+\\.(h|cpp)")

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
