project(scenemodel LANGUAGES CXX VERSION 1.0.0)

set(SOURCES
        src/scenemodel/BackgroundModel.cpp
        src/scenemodel/CameraModel.cpp
        src/scenemodel/ChannelModel.cpp
        src/scenemodel/ClearingModel.cpp
        src/scenemodel/Color.cpp
        src/scenemodel/FogModel.cpp
        src/scenemodel/FormModel.cpp
        src/scenemodel/FormOperandModel.cpp
        src/scenemodel/LandscapeCutModel.cpp
        src/scenemodel/LandscapeModel.cpp
        src/scenemodel/LayerPlaceModel.cpp
        src/scenemodel/LightModel.cpp
        src/scenemodel/BeyondVisibleModel.cpp
        src/scenemodel/celsius.cpp
        src/scenemodel/MaterialModel.cpp
        src/scenemodel/PlacementModel.cpp
        src/scenemodel/PortalModel.cpp
        src/scenemodel/SolidNoiseModel.cpp
        src/scenemodel/SceneCompiler.cpp
        src/scenemodel/SpotBarnDoorsModel.cpp
        src/scenemodel/SpotModel.cpp
        src/scenemodel/SpectrumShape.cpp
        src/scenemodel/SpectrumTable.cpp
        src/scenemodel/PhotometricOpeningModel.cpp
        src/scenemodel/SpotOutlineModel.cpp
        src/scenemodel/TextureTransformModel.cpp
        src/scenemodel/camera_compilation.cpp
        src/scenemodel/color_conversion.cpp
        src/scenemodel/device_palette.cpp
        src/scenemodel/droplet_heat_share.cpp
        src/scenemodel/form_compilation.cpp
        src/scenemodel/device_compilation.cpp
        src/scenemodel/lens_compilation.cpp
        src/scenemodel/lamp_heat.cpp
        src/scenemodel/landscape_compilation.cpp
        src/scenemodel/LandscapeTrees.cpp
        src/scenemodel/falling_trees.cpp
        src/scenemodel/moss.cpp
        src/scenemodel/TreeChances.cpp
        src/scenemodel/WoodShelter.cpp
        src/scenemodel/plant_damage.cpp
        src/scenemodel/plants_compilation.cpp
        src/scenemodel/random_share.cpp
        src/scenemodel/TreeModel.cpp
        src/scenemodel/tree_compilation.cpp
        src/scenemodel/tree_damage.cpp
        src/scenemodel/tree_presets.cpp
        src/scenemodel/two_sided_colors.cpp
        src/scenemodel/light_compilation.cpp
        src/scenemodel/orientation_of.cpp
        src/scenemodel/pass_index.cpp
        src/scenemodel/scene_file.cpp
        src/scenemodel/scene_json.cpp
        src/scenemodel/sensor_names.cpp
        src/scenemodel/mesh_materials.cpp
        src/scenemodel/metal_spectra.cpp
        src/scenemodel/spectrum_compilation.cpp
        src/scenemodel/substance_properties.cpp
        src/scenemodel/spectrum_file.cpp
        src/scenemodel/spot_angles.cpp
        src/scenemodel/celestial_places.cpp
        src/scenemodel/sky_compilation.cpp
        src/scenemodel/clouds_compilation.cpp
        src/scenemodel/CloudsModel.cpp
        src/scenemodel/true_anomaly.cpp
        src/scenemodel/star_orientation.cpp
        src/scenemodel/sun_position.cpp
)

set(HEADERS
        include/scenemodel.h
        include/scenemodel/AmbientLightModel.h
        include/scenemodel/Anchor.h
        include/scenemodel/BackgroundKind.h
        include/scenemodel/BackgroundModel.h
        include/scenemodel/CameraModel.h
        include/scenemodel/ChannelKind.h
        include/scenemodel/ChannelModel.h
        include/scenemodel/Color.h
        include/scenemodel/ColorSpace.h
        include/scenemodel/CompiledFogForm.h
        include/scenemodel/CompiledObjectInfo.h
        include/scenemodel/CompiledSea.h
        include/scenemodel/CompiledWater.h
        include/scenemodel/FogModel.h
        include/scenemodel/FormKind.h
        include/scenemodel/FormModel.h
        include/scenemodel/FormOperandModel.h
        include/scenemodel/GlowingForm.h
        include/scenemodel/LayerPlaceModel.h
        include/scenemodel/LightModel.h
        include/scenemodel/OpeningSolid.h
        include/scenemodel/PhotometricOpeningKind.h
        include/scenemodel/PhotometricOpeningModel.h
        include/scenemodel/LightType.h
        include/scenemodel/LightTextureMode.h
        include/scenemodel/LightTextureModel.h
        include/scenemodel/MaterialChannel.h
        include/scenemodel/BeyondVisibleModel.h
        include/scenemodel/DeviceModel.h
        include/scenemodel/LensModel.h
        include/scenemodel/HeatModel.h
        include/scenemodel/LampHeat.h
        include/scenemodel/MaterialHeatModel.h
        include/scenemodel/TemperatureModel.h
        include/scenemodel/celsius.h
        include/scenemodel/droplet_heat_share.h
        include/scenemodel/device_compilation.h
        include/scenemodel/lens_compilation.h
        include/scenemodel/lamp_heat.h
        include/scenemodel/MaterialModel.h
        include/scenemodel/MaterialType.h
        include/scenemodel/MeshMapsInfo.h
        include/scenemodel/MeshMaterialModel.h
        include/scenemodel/mesh_materials.h
        include/scenemodel/Named.h
        include/scenemodel/NoiseKind.h
        include/scenemodel/ObjectModel.h
        include/scenemodel/PlacementModel.h
        include/scenemodel/PortalModel.h
        include/scenemodel/SolidNoiseModel.h
        include/scenemodel/WavesModel.h
        include/scenemodel/WoodShelter.h
        include/scenemodel/ScatteringMethod.h
        include/scenemodel/SceneCompiler.h
        include/scenemodel/SceneModel.h
        include/scenemodel/SpectralBand.h
        include/scenemodel/SpectralEdge.h
        include/scenemodel/SpectrumQuantity.h
        include/scenemodel/SpectrumShape.h
        include/scenemodel/SpectrumTable.h
        include/scenemodel/SpotAngles.h
        include/scenemodel/Substance.h
        include/scenemodel/SubstanceProperties.h
        include/scenemodel/SunPosition.h
        include/scenemodel/TextureTransformModel.h
        include/scenemodel/camera_compilation.h
        include/scenemodel/color_conversion.h
        include/scenemodel/device_palette.h
        include/scenemodel/form_compilation.h
        include/scenemodel/light_compilation.h
        include/scenemodel/orientation_of.h
        include/scenemodel/pass_index.h
        include/scenemodel/scene_file.h
        include/scenemodel/scene_json.h
        include/scenemodel/sensor_names.h
        include/scenemodel/metal_spectra.h
        include/scenemodel/spectrum_compilation.h
        include/scenemodel/substance_properties.h
        include/scenemodel/spectrum_file.h
        include/scenemodel/spot_angles.h
        include/scenemodel/CelestialBodyModel.h
        include/scenemodel/CelestialBodyPlace.h
        include/scenemodel/CelestialPlace.h
        include/scenemodel/CelestialPlaces.h
        include/scenemodel/CompiledSky.h
        include/scenemodel/OrbitCenter.h
        include/scenemodel/OrbitModel.h
        include/scenemodel/RingsModel.h
        include/scenemodel/StarsModel.h
        include/scenemodel/CloudsModel.h
        include/scenemodel/SunModel.h
        include/scenemodel/celestial_places.h
        include/scenemodel/sky_compilation.h
        include/scenemodel/clouds_compilation.h
        include/scenemodel/true_anomaly.h
        include/scenemodel/star_orientation.h
        include/scenemodel/sun_position.h
        src/stdafx.h
)

add_library(${PROJECT_NAME} STATIC ${SOURCES} ${HEADERS})

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Files" REGULAR_EXPRESSION ".+\\.(h|cpp)")

find_package(boost_json CONFIG REQUIRED)

target_link_libraries(${PROJECT_NAME} PUBLIC raytracing logging PRIVATE Boost::json)

target_include_directories(${PROJECT_NAME} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_precompile_headers(${PROJECT_NAME} PRIVATE src/stdafx.h)

target_compile_definitions(${PROJECT_NAME} PRIVATE _LIB)

# Boost.JSON throws where its non-throwing overloads aren't used (and on bad_alloc): the scene files' reader opts in to
# exceptions, as the test DLLs do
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
