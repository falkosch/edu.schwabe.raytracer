project("raytracing.native-test" LANGUAGES CXX VERSION 1.0.0)

set(SOURCES
        src/raytracing/common/Bitmap_test.cpp
        src/raytracing/common/HDRImage_test.cpp
        src/raytracing/common/clamp_texels_test.cpp
        src/raytracing/common/load_exr_test.cpp
        src/raytracing/common/load_radiance_hdr_test.cpp
        src/raytracing/common/save_exr_test.cpp
        src/raytracing/common/save_radiance_hdr_test.cpp
        src/raytracing/common/RGBS_test.cpp
        src/raytracing/common/SeededRandom_test.cpp
        src/raytracing/common/SpectralImage_test.cpp
        src/raytracing/common/LaneBlocks_test.cpp
        src/raytracing/FogImage_test.cpp
        src/raytracing/common/float_array_test.cpp
        src/raytracing/common/noise/PerlinNoiseGenerator_test.cpp
        src/raytracing/common/noise/SimplexNoiseGenerator_test.cpp
        src/raytracing/common/noise/OctaveNoise_test.cpp
        src/raytracing/common/noise/gradient_noise_test.cpp
        src/raytracing/geometry/SceneIntersection_test.cpp
        src/raytracing/geometry/forms/Box_test.cpp
        src/raytracing/geometry/forms/CappedCone_test.cpp
        src/raytracing/geometry/forms/CappedTorus_test.cpp
        src/raytracing/geometry/forms/Disc_test.cpp
        src/raytracing/geometry/forms/Goursat_test.cpp
        src/raytracing/geometry/forms/HexagonalPrism_test.cpp
        src/raytracing/geometry/forms/Lathe_test.cpp
        src/raytracing/geometry/forms/Link_test.cpp
        src/raytracing/geometry/forms/Octahedron_test.cpp
        src/raytracing/geometry/forms/Plane_test.cpp
        src/raytracing/geometry/forms/QuarticSphere_test.cpp
        src/raytracing/geometry/forms/RoundBox_test.cpp
        src/raytracing/geometry/forms/RoundCone_test.cpp
        src/raytracing/geometry/forms/RoundedCylinder_test.cpp
        src/raytracing/geometry/forms/SlabSolid_test.cpp
        src/raytracing/geometry/forms/SpanList_test.cpp
        src/raytracing/geometry/forms/tube_spans_test.cpp
        src/raytracing/geometry/forms/Sphere_test.cpp
        src/raytracing/geometry/forms/Torus_test.cpp
        src/raytracing/geometry/forms/TriangularPrism_test.cpp
        src/raytracing/geometry/forms/TruncatedPyramid_test.cpp
        src/raytracing/geometry/forms/WavyForm_test.cpp
        src/raytracing/geometry/forms/Wedge_test.cpp
        src/raytracing/geometry/forms/form_ray_checks.cpp
        src/raytracing/geometry/forms/csg/CSGLayer_test.cpp
        src/raytracing/geometry/forms/csg/CSGNode_test.cpp
        src/raytracing/geometry/forms/csg/CutMesh_test.cpp
        src/raytracing/geometry/forms/csg/csg_facets_test.cpp
        src/raytracing/geometry/forms/csg/merge_spans_test.cpp
        src/raytracing/geometry/forms/landscape/HeightGrid_test.cpp
        src/raytracing/geometry/forms/landscape/LandscapeParameters_test.cpp
        src/raytracing/geometry/forms/landscape/dig_pits_test.cpp
        src/raytracing/geometry/forms/landscape/find_fall_test.cpp
        src/raytracing/geometry/forms/landscape/generate_landscape_test.cpp
        src/raytracing/geometry/forms/landscape/landscape_mesh_test.cpp
        src/raytracing/geometry/forms/landscape/level_clearings_test.cpp
        src/raytracing/geometry/forms/landscape/place_plants_test.cpp
        src/raytracing/geometry/forms/tree/crown_length_test.cpp
        src/raytracing/geometry/forms/tree/damage_tree_test.cpp
        src/raytracing/geometry/forms/tree/grow_tree_test.cpp
        src/raytracing/geometry/forms/tree/tree_kinds.cpp
        src/raytracing/geometry/forms/tree/tree_mesh_test.cpp
        src/raytracing/geometry/forms/meshes/add_covered_parts_test.cpp
        src/raytracing/geometry/forms/meshes/cut_cube.cpp
        src/raytracing/geometry/forms/meshes/BilinearTexels_test.cpp
        src/raytracing/geometry/forms/meshes/CutoutMask_test.cpp
        src/raytracing/geometry/forms/meshes/Mesh_test.cpp
        src/raytracing/geometry/forms/meshes/NormalMap_test.cpp
        src/raytracing/geometry/forms/meshes/compute_tangents_test.cpp
        src/raytracing/geometry/forms/meshes/gltf/GltfData.cpp
        src/raytracing/geometry/forms/meshes/gltf/GltfImageName_test.cpp
        src/raytracing/geometry/forms/meshes/gltf/load_gltf_test.cpp
        src/raytracing/common/rgba_png.cpp
        src/raytracing/geometry/forms/meshes/parse_mtl_test.cpp
        src/raytracing/geometry/forms/meshes/parse_obj_test.cpp
        src/raytracing/geometry/forms/meshes/parse_off_test.cpp
        src/raytracing/geometry/forms/meshes/textureCoordinates_test.cpp
        src/raytracing/geometry/forms/form_facets_test.cpp
        src/raytracing/geometry/forms/goursat_facets_test.cpp
        src/raytracing/geometry/partitioning/Balancer_test.cpp
        src/raytracing/geometry/partitioning/DynamicKDTree_test.cpp
        src/raytracing/geometry/partitioning/Traverser_test.cpp
        src/raytracing/geometry/partitioning/sort_by_value_test.cpp
        src/raytracing/geometry/SurfaceDifferentials_test.cpp
        src/raytracing/scene/Camera_test.cpp
        src/raytracing/scene/Resources_test.cpp
        src/raytracing/scene/SceneObject_test.cpp
        src/raytracing/scene/object_glows_test.cpp
        src/raytracing/AdaptiveRounds_test.cpp
        src/raytracing/ImageTiles_test.cpp
        src/raytracing/RenderProgress_test.cpp
        src/raytracing/ATrousDenoiser_test.cpp
        src/raytracing/IrradianceCache_test.cpp
        src/raytracing/Raytracer_test.cpp
        src/raytracing/SubSampleSpread_test.cpp
        src/raytracing/even_pixel_contexts_test.cpp
        src/raytracing/pixel_context_test.cpp
        src/raytracing/shading/BoxLightFaces_test.cpp
        src/raytracing/shading/LightSurface_test.cpp
        src/raytracing/shading/beer_lambert_transmittance_test.cpp
        src/raytracing/shading/half_angle_sum_test.cpp
        src/raytracing/shading/ConcatenatingShader_test.cpp
        src/raytracing/shading/EnvironmentShader_test.cpp
        src/raytracing/shading/HDRImageShader_test.cpp
        src/raytracing/shading/IntersectionNormalShader_test.cpp
        src/raytracing/shading/LightInfo_test.cpp
        src/raytracing/shading/ObjectShader_test.cpp
        src/raytracing/shading/PointLightLanes_test.cpp
        src/raytracing/shading/PointLightTree_test.cpp
        src/raytracing/shading/SceneShader_test.cpp
        src/raytracing/shading/SpectralContext_test.cpp
        src/raytracing/shading/LightParts_test.cpp
        src/raytracing/shading/PortalView_test.cpp
        src/raytracing/shading/RayCone_test.cpp
        src/raytracing/shading/SphereLightCap_test.cpp
        src/raytracing/shading/EnvironmentSampler_test.cpp
        src/raytracing/shading/PhotometricProfile_test.cpp
        src/raytracing/shading/PhotometricSolid_test.cpp
        src/raytracing/shading/FacetTreeEmitter_test.cpp
        src/raytracing/shading/FormLightGeometry_test.cpp
        src/raytracing/shading/RayMedia_test.cpp
        src/raytracing/shading/ViewMedium_test.cpp
        src/raytracing/shading/ShapeLightGeometry_test.cpp
        src/raytracing/shading/SpotGobo_test.cpp
        src/raytracing/shading/SpotHull_test.cpp
        src/raytracing/shading/SpotLightGeometry_test.cpp
        src/raytracing/shading/SpotLightPatch_test.cpp
        src/raytracing/shading/fog/Fog_test.cpp
        src/raytracing/shading/fog/FogLightLanes_test.cpp
        src/raytracing/shading/fog/FogRow_test.cpp
        src/raytracing/shading/fog/FogWay_test.cpp
        src/raytracing/shading/fog/FormDepth_test.cpp
        src/raytracing/shading/fog/LightFluence_test.cpp
        src/raytracing/shading/fog/PortalShafts_test.cpp
        src/raytracing/shading/fog/WispNoise_test.cpp
        src/raytracing/shading/fog/scatter_in_fog_test.cpp
        src/raytracing/shading/caustics/CausticCaster_test.cpp
        src/raytracing/shading/caustics/CausticMap_test.cpp
        src/raytracing/shading/caustics/CausticPhotonTree_test.cpp
        src/raytracing/shading/caustics/bends_light_test.cpp
        src/raytracing/shading/caustics/trace_caustics_test.cpp
        src/raytracing/shading/brdf/apply_brdf_test.cpp
        src/raytracing/shading/brdf/fresnel_reflectance_test.cpp
        src/raytracing/shading/brdf/SpecularAlbedo_test.cpp
        src/raytracing/shading/brdf/SpecularFresnel_test.cpp
        src/raytracing/shading/shaders/BoxFacesShader_test.cpp
        src/raytracing/shading/shaders/CloudedSkyShader_test.cpp
        src/raytracing/shading/shaders/ColorEnvironmentShader_test.cpp
        src/raytracing/shading/shaders/ColorSpectrumBackgroundShader_test.cpp
        src/raytracing/shading/shaders/HDRImageChannelShader_test.cpp
        src/raytracing/shading/shaders/LayerPlace_test.cpp
        src/raytracing/shading/shaders/LayeredShader_test.cpp
        src/raytracing/shading/shaders/BumpShader_test.cpp
        src/raytracing/shading/shaders/SolidNoiseShader_test.cpp
        src/raytracing/shading/shaders/TubeNoiseShader_test.cpp
        src/raytracing/shading/shaders/WaterWavesShader_test.cpp
        src/raytracing/shading/water/CausticNet_test.cpp
        src/raytracing/shading/water/WaterFoam_test.cpp
        src/raytracing/shading/water/WaterWaves_test.cpp
        src/raytracing/shading/water/WaveSpectrum_test.cpp
        src/raytracing/shading/shaders/SkyShader_test.cpp
        src/raytracing/shading/shaders/SpaceShader_test.cpp
        src/raytracing/shading/sky/HosekWilkieSky_test.cpp
        src/raytracing/shading/sky/Twilight_test.cpp
        src/raytracing/shading/sky/airglow_test.cpp
        src/raytracing/shading/sky/BodyShadow_test.cpp
        src/raytracing/shading/sky/CelestialBody_test.cpp
        src/raytracing/shading/sky/Heavens_test.cpp
        src/raytracing/shading/sky/StarField_test.cpp
        src/raytracing/shading/sky/AirPath_test.cpp
        src/raytracing/shading/sky/air_transmittance_test.cpp
        src/raytracing/shading/sky/clouds/CloudLayer_test.cpp
        src/raytracing/shading/sky/clouds/Clouds_test.cpp
        src/raytracing/shading/sky/clouds/Precipitation_test.cpp
        src/raytracing/shading/LightShade_test.cpp
        src/raytracing/shading/sky/sunlight_test.cpp
        src/raytracing/shading/sky/uncovered_share_test.cpp
        src/raytracing/shading/sky/daylight_beyond_test.cpp
        src/raytracing/shading/shaders/TopCapShader_test.cpp
        src/raytracing/shading/shaders/environment_coordinates_test.cpp
        src/raytracing/shading/shaders/NoiseGeneratorMap_test.cpp
        src/raytracing/shading/color/automatic_gain_test.cpp
        src/raytracing/shading/color/automatic_span_test.cpp
        src/raytracing/shading/color/color_matrix_test.cpp
        src/raytracing/shading/color/palette_color_test.cpp
        src/raytracing/shading/color/primaries_test.cpp
        src/raytracing/shading/color/show_signal_test.cpp
        src/raytracing/shading/color/show_temperatures_test.cpp
        src/raytracing/shading/device/HaloKernel_test.cpp
        src/raytracing/shading/device/RowFilter_test.cpp
        src/raytracing/shading/device/SignalPlane_test.cpp
        src/raytracing/shading/device/device_image_test.cpp
        src/raytracing/shading/device/device_noise_test.cpp
        src/raytracing/shading/lens/DiffractionKernel_test.cpp
        src/raytracing/shading/lens/diffract_image_test.cpp
        src/raytracing/shading/lens/smooth_blurred_guides_test.cpp
        src/raytracing/shading/heat/HeatConduction_test.cpp
        src/raytracing/shading/heat/HeatContext_test.cpp
        src/raytracing/shading/heat/HeatReflection_test.cpp
        src/raytracing/shading/heat/HeatPlumes_test.cpp
        src/raytracing/shading/heat/SkyCourse_test.cpp
        src/raytracing/shading/heat/SurfaceBalance_test.cpp
        src/raytracing/shading/heat/SurfaceHeat_test.cpp
        src/raytracing/shading/heat/TemperatureScale_test.cpp
        src/raytracing/shading/heat/heat_roughness_test.cpp
        src/raytracing/shading/heat/radiometer_test.cpp
        src/raytracing/shading/heat/water_vapour_test.cpp
        src/raytracing/shading/color/view_transform_test.cpp
        src/raytracing/shading/spectral/blackbody_share_test.cpp
        src/raytracing/shading/spectral/blackbody_test.cpp
        src/raytracing/shading/spectral/built_in_sensor_test.cpp
        src/raytracing/shading/spectral/cmf_test.cpp
        src/raytracing/shading/spectral/conversion_test.cpp
        src/raytracing/shading/spectral/CumulativeSpectrum_test.cpp
        src/raytracing/shading/spectral/Dispersion_test.cpp
        src/raytracing/shading/spectral/illuminants_test.cpp
        src/raytracing/shading/spectral/invisible_share_test.cpp
        src/raytracing/shading/spectral/lamp_spectrum_test.cpp
        src/raytracing/shading/spectral/metal_ior_test.cpp
        src/raytracing/shading/spectral/RGBUpsampling_test.cpp
        src/raytracing/shading/spectral/SensorResponse_test.cpp
        src/raytracing/shading/spectral/SigmoidTable_test.cpp
        src/raytracing/shading/spectral/spectrum_test.cpp
        src/raytracing/shading/spectral/table_lookup_test.cpp
        src/raytracing/shading/spectral/TabulatedSpectrum_test.cpp
        src/raytracing/shading/spectral/WavelengthRange_test.cpp
        src/raytracing/shading/spectral/wavelengths_test.cpp
        src/test_module.cpp
)

set(HEADERS
        include/raytracing_tests.h
        src/raytracing/common/TempFile.h
        src/raytracing/common/write_flat_jpeg.h
        src/raytracing/geometry/partitioning/BoxNodesTraverser.h
        src/raytracing/geometry/partitioning/CountingBoxNodesTraverser.h
        src/raytracing/shading/StubSceneShader.h
        src/raytracing/shading/fog/fog_test_scenes.h
        src/stdafx.h
)

add_library(${PROJECT_NAME} SHARED ${SOURCES} ${HEADERS})
copy_openmp_runtime(${PROJECT_NAME})

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Files" REGULAR_EXPRESSION ".+\\.(h|cpp)")

add_dependencies(${PROJECT_NAME} raytracing)

target_link_directories(${PROJECT_NAME} PRIVATE "$ENV{VCInstallDir}/Auxiliary/VS/UnitTest/lib")

# the EXR tests write and parse files with tinyexr itself
find_package(tinyexr CONFIG REQUIRED)

target_link_libraries(${PROJECT_NAME} PRIVATE raytracing unofficial::tinyexr::tinyexr)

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
