project(raytracing LANGUAGES CXX VERSION 1.0.0)

set(SOURCES
        src/raytracing/AdaptiveRounds.cpp
        src/raytracing/ATrousDenoiser.cpp
        src/raytracing/BRDFParameters.cpp
        src/raytracing/IlluminatedIntersection.cpp
        src/raytracing/ImageTiles.cpp
        src/raytracing/IrradianceCache.cpp
        src/raytracing/IrradianceRecord.cpp
        src/raytracing/PassLoad.cpp
        src/raytracing/PixelFeatures.cpp
        src/raytracing/PixelRays.cpp
        src/raytracing/RaytraceConfiguration.cpp
        src/raytracing/RaytraceObserver.cpp
        src/raytracing/RaytraceOutput.cpp
        src/raytracing/RaytraceParameters.cpp
        src/raytracing/Raytracer.cpp
        src/raytracing/RaytracerCache.cpp
        src/raytracing/RenderProgress.cpp
        src/raytracing/SubSampleSpread.cpp
        src/raytracing/common/Bitmap.cpp
        src/raytracing/common/HDRImage.cpp
        src/raytracing/common/PassIndexMap.cpp
        src/raytracing/common/RGBS.cpp
        src/raytracing/common/RefractionIndices.cpp
        src/raytracing/common/StatisticsCookie.cpp
        src/raytracing/common/Tools.cpp
        src/raytracing/common/load_png.cpp
        src/raytracing/common/noise/PerlinNoiseGenerator.cpp
        src/raytracing/common/noise/SimplexNoiseGenerator.cpp
        src/raytracing/common/save_png.cpp
        src/raytracing/geometry/FacetIntersection.cpp
        src/raytracing/geometry/ObjectGeometry.cpp
        src/raytracing/geometry/SceneGeometry.cpp
        src/raytracing/geometry/SceneIntersection.cpp
        src/raytracing/geometry/TransformInfo.cpp
        src/raytracing/geometry/forms/Box.cpp
        src/raytracing/geometry/forms/CappedCone.cpp
        src/raytracing/geometry/forms/Disc.cpp
        src/raytracing/geometry/forms/Form.cpp
        src/raytracing/geometry/forms/Plane.cpp
        src/raytracing/geometry/forms/Sphere.cpp
        src/raytracing/geometry/forms/TruncatedPyramid.cpp
        src/raytracing/geometry/forms/meshes/Mesh.cpp
        src/raytracing/geometry/forms/meshes/MeshGeometryNode.cpp
        src/raytracing/geometry/forms/meshes/facets.cpp
        src/raytracing/geometry/forms/meshes/textureCoordinates.cpp
        src/raytracing/geometry/forms/meshes/vertices.cpp
        src/raytracing/geometry/partitioning/DynamicKDTree.cpp
        src/raytracing/geometry/partitioning/GeometryNode.cpp
        src/raytracing/geometry/partitioning/KDTreeBalancer.cpp
        src/raytracing/geometry/partitioning/KDTreeBounding.cpp
        src/raytracing/geometry/partitioning/KDTreeBuildParameters.cpp
        src/raytracing/geometry/partitioning/KDTreeNode.cpp
        src/raytracing/geometry/partitioning/KDTreeNodeChildren.cpp
        src/raytracing/geometry/partitioning/KDTreePlane.cpp
        src/raytracing/geometry/partitioning/KDTreeRoot.cpp
        src/raytracing/geometry/partitioning/KDTreeWideNode.cpp
        src/raytracing/geometry/partitioning/KDTreeWideRay.cpp
        src/raytracing/geometry/partitioning/PlaneKDTreeBalancer.cpp
        src/raytracing/geometry/partitioning/treebalancer/ArithmeticMeanKDTreeBalancer.cpp
        src/raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.cpp
        src/raytracing/geometry/partitioning/treebalancer/FixedIterationsSAHKDTreeBalancer.cpp
        src/raytracing/geometry/partitioning/treebalancer/IndexedValue.cpp
        src/raytracing/geometry/partitioning/treebalancer/MaxAxisKDTreeBalancer.cpp
        src/raytracing/geometry/partitioning/treebalancer/MedianKDTreeBalancer.cpp
        src/raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.cpp
        src/raytracing/geometry/partitioning/treebalancer/RotatingAxisKDTreeBalancer.cpp
        src/raytracing/geometry/partitioning/treebalancer/SAHKDTreeBalancer.cpp
        src/raytracing/geometry/partitioning/treebalancer/SamplingKDTreeBalancer.cpp
        src/raytracing/geometry/partitioning/treebalancer/sort_by_value.cpp
        src/raytracing/scene/Camera.cpp
        src/raytracing/scene/Resources.cpp
        src/raytracing/scene/Scene.cpp
        src/raytracing/scene/SceneObject.cpp
        src/raytracing/shading/BoxLightFaces.cpp
        src/raytracing/shading/EmitterSPD.cpp
        src/raytracing/shading/LightInfo.cpp
        src/raytracing/shading/LightShading.cpp
        src/raytracing/shading/ObjectShader.cpp
        src/raytracing/shading/PerLightShadowCache.cpp
        src/raytracing/shading/Raytrace.cpp
        src/raytracing/shading/RaytraceBaseParameters.cpp
        src/raytracing/shading/SceneShader.cpp
        src/raytracing/shading/SceneShaderContainment.cpp
        src/raytracing/shading/PointLightLanes.cpp
        src/raytracing/shading/SpectralContext.cpp
        src/raytracing/shading/SphereLightCap.cpp
        src/raytracing/shading/EnvironmentSampler.cpp
        src/raytracing/shading/PhotometricLightGeometry.cpp
        src/raytracing/shading/PhotometricProfile.cpp
        src/raytracing/shading/ShapeLightGeometry.cpp
        src/raytracing/shading/SpotGobo.cpp
        src/raytracing/shading/SpotHull.cpp
        src/raytracing/shading/SpotHullWays.cpp
        src/raytracing/shading/SpotLightGeometry.cpp
        src/raytracing/shading/SpotLightPatch.cpp
        src/raytracing/shading/SurfaceShading.cpp
        src/raytracing/shading/TextureTransformInfo.cpp
        src/raytracing/shading/beer_lambert_transmittance.cpp
        src/raytracing/shading/brdf/apply_brdf.cpp
        src/raytracing/shading/brdf/fresnel_reflectance.cpp
        src/raytracing/shading/brdf/ggx.cpp
        src/raytracing/shading/brdf/sample_lambert.cpp
        src/raytracing/shading/brdf/SpecularAlbedo.cpp
        src/raytracing/shading/brdf/SpecularFresnel.cpp
        src/raytracing/shading/brdf/VisibleNormalSampler.cpp
        src/raytracing/shading/color/primaries.cpp
        src/raytracing/shading/color/view_transform.cpp
        src/raytracing/shading/power_heuristic.cpp
        src/raytracing/shading/sampling.cpp
        src/raytracing/shading/tangent_frame.cpp
        src/raytracing/shading/shaders/EnvironmentShader.cpp
        src/raytracing/shading/shaders/environment_coordinates.cpp
        src/raytracing/shading/shaders/HDRImageShader.cpp
        src/raytracing/shading/shaders/IntersectionNormalShader.cpp
        src/raytracing/shading/shaders/RGBBackgroundShader.cpp
        src/raytracing/shading/spectral/blackbody.cpp
        src/raytracing/shading/spectral/cmf.cpp
        src/raytracing/shading/spectral/conversion.cpp
        src/raytracing/shading/spectral/illuminants.cpp
        src/raytracing/shading/spectral/metal_ior.cpp
        src/raytracing/shading/spectral/smits.cpp
        src/raytracing/shading/spectral/spectrum.cpp
        src/raytracing/shading/spectral/table_lookup.cpp
        src/raytracing/shading/spectral/wavelengths.cpp
)

set(HEADERS
        include/raytracing.h
        include/raytracing/AdaptiveRounds.h
        include/raytracing/ATrousDenoiser.h
        include/raytracing/BRDFParameters.h
        include/raytracing/IlluminatedIntersection.h
        include/raytracing/ImageTiles.h
        include/raytracing/IrradianceCache.h
        include/raytracing/IrradianceRecord.h
        include/raytracing/PassLoad.h
        include/raytracing/PixelFeatures.h
        include/raytracing/PixelRays.h
        include/raytracing/RaytraceConfiguration.h
        include/raytracing/RaytraceObserver.h
        include/raytracing/RaytraceOutput.h
        include/raytracing/RaytraceParameters.h
        include/raytracing/Raytracer.h
        include/raytracing/RaytracerCache.h
        include/raytracing/RenderProgress.h
        include/raytracing/SubSampleSpread.h
        include/raytracing/common/Bitmap.h
        include/raytracing/common/HDRImage.h
        include/raytracing/common/Image.h
        include/raytracing/common/PassIndexMap.h
        include/raytracing/common/RGBS.h
        include/raytracing/common/RefractionIndices.h
        include/raytracing/common/TextureWrap.h
        include/raytracing/common/StatisticsCookie.h
        include/raytracing/common/Tools.h
        include/raytracing/common/noise/NoiseGenerator.h
        include/raytracing/common/noise/PerlinNoiseGenerator.h
        include/raytracing/common/noise/SimplexNoiseGenerator.h
        include/raytracing/geometry/FacetIntersection.h
        include/raytracing/geometry/Intersectable.h
        include/raytracing/geometry/ObjectGeometry.h
        include/raytracing/geometry/SceneGeometry.h
        include/raytracing/geometry/SceneIntersection.h
        include/raytracing/geometry/TransformInfo.h
        include/raytracing/geometry/forms/Box.h
        include/raytracing/geometry/forms/BoxTextureMapping.h
        include/raytracing/geometry/forms/CappedCone.h
        include/raytracing/geometry/forms/Disc.h
        include/raytracing/geometry/forms/Form.h
        include/raytracing/geometry/forms/Plane.h
        include/raytracing/geometry/forms/Sphere.h
        include/raytracing/geometry/forms/TruncatedPyramid.h
        include/raytracing/geometry/forms/meshes/Mesh.h
        include/raytracing/geometry/forms/meshes/MeshGeometryNode.h
        include/raytracing/geometry/forms/meshes/facets.h
        include/raytracing/geometry/forms/meshes/textureCoordinates.h
        include/raytracing/geometry/forms/meshes/vertices.h
        include/raytracing/geometry/partitioning/DynamicKDTree.h
        include/raytracing/geometry/partitioning/GeometryNode.h
        include/raytracing/geometry/partitioning/GeometryNodesTraverser.h
        include/raytracing/geometry/partitioning/KDTreeBalancer.h
        include/raytracing/geometry/partitioning/KDTreeBounding.h
        include/raytracing/geometry/partitioning/KDTreeBuildParameters.h
        include/raytracing/geometry/partitioning/KDTreeChildBoundings.h
        include/raytracing/geometry/partitioning/KDTreeChildLinks.h
        include/raytracing/geometry/partitioning/KDTreeLeaf.h
        include/raytracing/geometry/partitioning/KDTreeLink.h
        include/raytracing/geometry/partitioning/KDTreeNode.h
        include/raytracing/geometry/partitioning/KDTreeNodeChildren.h
        include/raytracing/geometry/partitioning/KDTreePlane.h
        include/raytracing/geometry/partitioning/KDTreeRoot.h
        include/raytracing/geometry/partitioning/KDTreeWideLanes.h
        include/raytracing/geometry/partitioning/KDTreeWideNode.h
        include/raytracing/geometry/partitioning/KDTreeWideRay.h
        include/raytracing/geometry/partitioning/KDTreeTraverser.h
        include/raytracing/geometry/partitioning/PlaneKDTreeBalancer.h
        include/raytracing/geometry/partitioning/treebalancer/ArithmeticMeanKDTreeBalancer.h
        include/raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.h
        include/raytracing/geometry/partitioning/treebalancer/FixedIterationsSAHKDTreeBalancer.h
        include/raytracing/geometry/partitioning/treebalancer/IndexedValue.h
        include/raytracing/geometry/partitioning/treebalancer/MaxAxisKDTreeBalancer.h
        include/raytracing/geometry/partitioning/treebalancer/MedianKDTreeBalancer.h
        include/raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h
        include/raytracing/geometry/partitioning/treebalancer/RotatingAxisKDTreeBalancer.h
        include/raytracing/geometry/partitioning/treebalancer/SAHKDTreeBalancer.h
        include/raytracing/geometry/partitioning/treebalancer/SamplingKDTreeBalancer.h
        include/raytracing/geometry/partitioning/treebalancer/sort_by_value.h
        include/raytracing/geometry/partitioning/treetraverser/NaiveKDTreeTraverser.h
        include/raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h
        include/raytracing/geometry/partitioning/treetraverser/VoxelizationKDTreeTraverser.h
        include/raytracing/scene/Camera.h
        include/raytracing/scene/Resources.h
        include/raytracing/scene/Scene.h
        include/raytracing/scene/SceneObject.h
        include/raytracing/shading/BoxLightFaces.h
        include/raytracing/shading/EmitterKind.h
        include/raytracing/shading/EmitterSPD.h
        include/raytracing/shading/LightInfo.h
        include/raytracing/shading/LightShading.h
        include/raytracing/shading/ObjectShader.h
        include/raytracing/shading/PerLightShadowCache.h
        include/raytracing/shading/BackgroundQuery.h
        include/raytracing/shading/Raytrace.h
        include/raytracing/shading/RaytraceBaseParameters.h
        include/raytracing/shading/SceneShader.h
        include/raytracing/shading/SceneShaderContainment.h
        include/raytracing/shading/SpectralContext.h
        include/raytracing/shading/Shader.h
        include/raytracing/shading/PointLightLanes.h
        include/raytracing/shading/SphereLightCap.h
        include/raytracing/shading/SurfaceShading.h
        include/raytracing/shading/TextureTransformInfo.h
        include/raytracing/shading/beer_lambert_transmittance.h
        include/raytracing/shading/brdf/apply_brdf.h
        include/raytracing/shading/brdf/fresnel_reflectance.h
        include/raytracing/shading/brdf/ggx.h
        include/raytracing/shading/brdf/sample_lambert.h
        include/raytracing/shading/brdf/SpecularAlbedo.h
        include/raytracing/shading/brdf/SpecularFresnel.h
        include/raytracing/shading/brdf/VisibleNormalSampler.h
        include/raytracing/shading/color/primaries.h
        include/raytracing/shading/color/view_transform.h
        include/raytracing/shading/spectral/blackbody.h
        include/raytracing/shading/spectral/cmf.h
        include/raytracing/shading/spectral/complex_ior.h
        include/raytracing/shading/spectral/conversion.h
        include/raytracing/shading/spectral/illuminants.h
        include/raytracing/shading/spectral/smits.h
        include/raytracing/shading/spectral/metal.h
        include/raytracing/shading/spectral/metal_ior.h
        include/raytracing/shading/spectral/spectrum.h
        include/raytracing/shading/spectral/table_lookup.h
        include/raytracing/shading/spectral/wavelengths.h
        include/raytracing/shading/shaders/BoxFacesShader.h
        include/raytracing/shading/shaders/ConcatenatingShader.h
        include/raytracing/shading/shaders/ConstShader.h
        include/raytracing/shading/power_heuristic.h
        include/raytracing/shading/sampling.h
        include/raytracing/shading/tangent_frame.h
        include/raytracing/shading/shaders/EnvironmentProjection.h
        include/raytracing/shading/shaders/EnvironmentShader.h
        include/raytracing/shading/shaders/environment_coordinates.h
        include/raytracing/shading/shaders/HDRImageShader.h
        include/raytracing/shading/shaders/IntersectionNormalShader.h
        include/raytracing/shading/shaders/MultiplyByConstShader.h
        include/raytracing/shading/shaders/RGBBackgroundShader.h
        include/raytracing/shading/shaders/TopCapShader.h
        include/raytracing/shading/shaders/NoiseGeneratorMap.h
        src/stdafx.h
)

add_library(${PROJECT_NAME} STATIC ${SOURCES} ${HEADERS})

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Files" REGULAR_EXPRESSION ".+\\.(h|cpp)")

add_dependencies(${PROJECT_NAME} vectorization primitives)

target_link_libraries(${PROJECT_NAME} PUBLIC vectorization primitives ole32 windowscodecs)

target_include_directories(${PROJECT_NAME} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

set_source_files_properties(
        src/raytracing/common/load_png.cpp src/raytracing/common/save_png.cpp src/raytracing/PassLoad.cpp
        PROPERTIES SKIP_PRECOMPILE_HEADERS ON
)

target_precompile_headers(${PROJECT_NAME} PRIVATE src/stdafx.h)

target_compile_definitions(${PROJECT_NAME} PRIVATE _LIB)

if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")

elseif (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")

elseif (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")

else ()
    message(FATAL_ERROR "no configuration for compiler ${CMAKE_CXX_COMPILER_ID}")

endif ()
