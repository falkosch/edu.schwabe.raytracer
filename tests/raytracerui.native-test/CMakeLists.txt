project("raytracerui.native-test" LANGUAGES CXX VERSION 1.0.0)

set(SOURCES
        src/CityPlan_test.cpp
        src/LogPanel_test.cpp
        src/OptionReader_test.cpp
        src/RaytracerUI_test.cpp
        src/RenderDurations_test.cpp
        src/SceneCatalog_test.cpp
        src/SceneExplorer_test.cpp
        src/ScenePicker_test.cpp
        src/SceneSession_test.cpp
        src/ScreenProjection_test.cpp
        src/SpectrumBars_test.cpp
        src/WindowsRaytracerUI_test.cpp
        src/float_pixels_test.cpp
        src/image_file_format_test.cpp
        src/preview_resolution_test.cpp
        src/procedural_scene_test.cpp
        src/render_pass_name_test.cpp
        src/save_image_file_test.cpp
        src/scene_combo_test.cpp
        src/DiscardPrompt_test.cpp
        src/PaintGate_test.cpp
        src/selection_overlay_test.cpp
        src/slider_up_to_all_test.cpp
        src/test_module.cpp
)

set(HEADERS
        include/raytracerui_tests.h
        src/stdafx.h
)

add_library(${PROJECT_NAME} SHARED ${SOURCES} ${HEADERS})
copy_openmp_runtime(${PROJECT_NAME})

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Files" REGULAR_EXPRESSION ".+\.(h|cpp)")

add_dependencies(${PROJECT_NAME} raytracerui-core)

target_link_directories(${PROJECT_NAME} PRIVATE "$ENV{VCInstallDir}/Auxiliary/VS/UnitTest/lib")

target_link_libraries(${PROJECT_NAME} PRIVATE raytracerui-core)

target_include_directories(${PROJECT_NAME}
        PRIVATE
        "$ENV{VCInstallDir}/Auxiliary/VS/UnitTest/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

# the tests run in data/, where the scenes, meshes and textures load from
target_compile_definitions(${PROJECT_NAME} PRIVATE DATA_DIRECTORY="${CMAKE_SOURCE_DIR}/data")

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
