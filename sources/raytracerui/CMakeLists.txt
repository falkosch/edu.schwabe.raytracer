project(raytracerui LANGUAGES CXX VERSION 1.0.0)

set(SOURCES
        src/LogPanel.cpp
        src/MessageLoopBasedUI.cpp
        src/OpenGLWindowsRaytracerUI.cpp
        src/OptionReader.cpp
        src/RaytracerUI.cpp
        src/RenderDurations.cpp
        src/SceneExplorer.cpp
        src/ScenePicker.cpp
        src/SceneSession.cpp
        src/ScreenProjection.cpp
        src/SpectrumBars.cpp
        src/WindowsRaytracerUI.cpp
        src/DiscardPrompt.cpp
        src/PaintGate.cpp
        src/color_picker.cpp
        src/float_pixels.cpp
        src/form_name.cpp
        src/create_balancer.cpp
        src/image_file_format.cpp
        src/preview_resolution.cpp
        src/property_row.cpp
        src/render_pass_name.cpp
        src/save_image_file.cpp
        src/scene_combo.cpp
        src/selection_box.cpp
        src/selection_overlay.cpp
        src/slider_up_to_all.cpp
        src/tests/CityBuilder.cpp
        src/tests/CityPlan.cpp
        src/tests/SceneCatalog.cpp
        src/tests/meshes_scene.cpp
        src/tests/procedural_scene.cpp
)

set(HEADERS
        include/ButtonStates.h
        include/DisplayMode.h
        include/DragTypes.h
        include/ImageFileFormat.h
        include/InteractionMode.h
        include/LogPanel.h
        include/MessageLoopBasedUI.h
        include/MouseButtons.h
        include/OpenGLWindowsRaytracerUI.h
        include/OptionReader.h
        include/RaytracerUI.h
        include/RenderDurations.h
        include/SceneExplorer.h
        include/ScenePicker.h
        include/SceneSelection.h
        include/SceneSession.h
        include/SceneStatistics.h
        include/ScreenProjection.h
        include/SelectionKind.h
        include/SpectrumBars.h
        include/TreeBalancerChoice.h
        include/WindowsRaytracerUI.h
        include/DiscardPrompt.h
        include/PaintGate.h
        include/color_picker.h
        include/float_pixels.h
        include/form_name.h
        include/create_balancer.h
        include/image_file_format.h
        include/preview_resolution.h
        include/property_row.h
        include/render_pass_name.h
        include/save_image_file.h
        include/scene_combo.h
        include/selection_box.h
        include/selection_overlay.h
        include/slider_up_to_all.h
        include/tests/CityBuilder.h
        include/tests/CityPlan.h
        include/tests/SceneCatalog.h
        include/tests/SceneEntry.h
        include/tests/meshes_scene.h
        include/tests/procedural_scene.h
        src/stdafx.h
)

# Everything but the entry point: the executable links it, and the tests drive its scene session and explorer
set(CORE ${PROJECT_NAME}-core)

add_library(${CORE} STATIC ${SOURCES} ${HEADERS})

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Files" REGULAR_EXPRESSION ".+\\.(h|cpp)")

add_dependencies(${CORE} raytracing scenemodel)

find_package(GLEW REQUIRED)
find_package(imgui CONFIG REQUIRED)

target_link_libraries(${CORE}
        PUBLIC
        raytracing
        scenemodel
        gdi32
        opengl32
        glu32
        comdlg32
        GLEW::GLEW
        imgui::imgui
)

target_include_directories(${CORE} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_precompile_headers(${CORE} PRIVATE src/stdafx.h)

# (the linker embeds the manifest: UTF-8 as the process's code page)
add_executable(${PROJECT_NAME} src/main.cpp src/stdafx.h src/raytracerui.manifest)
copy_openmp_runtime(${PROJECT_NAME})

target_link_libraries(${PROJECT_NAME} PRIVATE ${CORE})

target_precompile_headers(${PROJECT_NAME} PRIVATE src/stdafx.h)

if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")

elseif (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_link_options(${PROJECT_NAME} PRIVATE /SUBSYSTEM:WINDOWS)

elseif (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    if (CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        target_link_options(${PROJECT_NAME} PRIVATE /SUBSYSTEM:WINDOWS)
    endif ()

else ()
    message(FATAL_ERROR "no configuration for compiler ${CMAKE_CXX_COMPILER_ID}")

endif ()
