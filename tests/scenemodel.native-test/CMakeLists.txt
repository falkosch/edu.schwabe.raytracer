project("scenemodel.native-test" LANGUAGES CXX VERSION 1.0.0)

set(SOURCES
        src/changed_forms.cpp
        src/scenemodel/BackgroundModel_test.cpp
        src/scenemodel/CameraModel_test.cpp
        src/scenemodel/device_compilation_test.cpp
        src/scenemodel/lens_compilation_test.cpp
        src/scenemodel/ChannelModel_test.cpp
        src/scenemodel/Color_test.cpp
        src/scenemodel/FogModel_test.cpp
        src/scenemodel/FormModel_test.cpp
        src/scenemodel/FormOperandModel_test.cpp
        src/scenemodel/LandscapeModel_test.cpp
        src/scenemodel/LayerPlaceModel_test.cpp
        src/scenemodel/LightModel_test.cpp
        src/scenemodel/MaterialModel_test.cpp
        src/scenemodel/ObjectModel_test.cpp
        src/scenemodel/PhotometricOpeningModel_test.cpp
        src/scenemodel/PortalModel_test.cpp
        src/scenemodel/PlacementModel_test.cpp
        src/scenemodel/PlantsModel_test.cpp
        src/scenemodel/SolidNoiseModel_test.cpp
        src/scenemodel/SceneCompiler_test.cpp
        src/scenemodel/SpectrumShape_test.cpp
        src/scenemodel/SpectrumTable_test.cpp
        src/scenemodel/SpotBarnDoorsModel_test.cpp
        src/scenemodel/SpotModel_test.cpp
        src/scenemodel/SpotOutlineModel_test.cpp
        src/scenemodel/TextureTransformModel_test.cpp
        src/scenemodel/TreeModel_test.cpp
        src/scenemodel/camera_compilation_test.cpp
        src/scenemodel/celsius_test.cpp
        src/scenemodel/color_conversion_test.cpp
        src/scenemodel/droplet_heat_share_test.cpp
        src/scenemodel/form_compilation_test.cpp
        src/scenemodel/lamp_heat_test.cpp
        src/scenemodel/falling_trees_test.cpp
        src/scenemodel/landscape_compilation_test.cpp
        src/scenemodel/moss_test.cpp
        src/scenemodel/light_compilation_test.cpp
        src/scenemodel/mesh_materials_test.cpp
        src/scenemodel/WoodShelter_test.cpp
        src/scenemodel/plant_damage_test.cpp
        src/scenemodel/plants_compilation_test.cpp
        src/scenemodel/scene_file_test.cpp
        src/scenemodel/scene_json_test.cpp
        src/scenemodel/scene_schema_test.cpp
        src/scenemodel/spectrum_compilation_test.cpp
        src/scenemodel/spectrum_file_test.cpp
        src/scenemodel/spot_angles_test.cpp
        src/scenemodel/celestial_places_test.cpp
        src/scenemodel/sky_compilation_test.cpp
        src/scenemodel/star_orientation_test.cpp
        src/scenemodel/substance_properties_test.cpp
        src/scenemodel/sun_position_test.cpp
        src/scenemodel/tree_compilation_test.cpp
        src/scenemodel/tree_damage_test.cpp
        src/scenemodel/tree_presets_test.cpp
        src/scenemodel/true_anomaly_test.cpp
        src/scenemodel/two_sided_colors_test.cpp
        src/test_module.cpp
)

set(HEADERS
        include/changed_forms.h
        include/scenemodel_tests.h
        src/stdafx.h
)

add_library(${PROJECT_NAME} SHARED ${SOURCES} ${HEADERS})
copy_openmp_runtime(${PROJECT_NAME})

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Files" REGULAR_EXPRESSION ".+\\.(h|cpp)")

add_dependencies(${PROJECT_NAME} scenemodel)

target_link_directories(${PROJECT_NAME} PRIVATE "$ENV{VCInstallDir}/Auxiliary/VS/UnitTest/lib")

find_package(jsoncons CONFIG REQUIRED)

# jsoncons validates the scene files against data/scenes/scene.schema.json
target_link_libraries(${PROJECT_NAME} PRIVATE scenemodel jsoncons::jsoncons)

target_include_directories(${PROJECT_NAME}
        PRIVATE
        "$ENV{VCInstallDir}/Auxiliary/VS/UnitTest/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

# the scene files of data/scenes, read by the tests from the sources
target_compile_definitions(${PROJECT_NAME} PRIVATE SCENES_DIRECTORY="${CMAKE_SOURCE_DIR}/data/scenes")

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
