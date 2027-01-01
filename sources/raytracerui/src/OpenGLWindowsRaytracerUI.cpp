#include "OpenGLWindowsRaytracerUI.h"
#include "stdafx.h"

#include <commdlg.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <logging.h>
#include <raytracing/RenderProgress.h>
#include <raytracing/shading/color/automatic_gain.h>
#include <raytracing/shading/color/automatic_span.h>
#include <raytracing/shading/color/palette_color.h>
#include <raytracing/shading/heat/TemperatureScale.h>
#include <raytracing/shading/spectral/SensorResponse.h>
#include <scenemodel/celsius.h>
#include <string>
#include <vector>

#include "create_balancer.h"
#include "float_pixels.h"
#include "form_name.h"
#include "render_pass_name.h"
#include "scene_combo.h"
#include "selection_box.h"
#include "selection_overlay.h"
#include "slider_up_to_all.h"
#include "tests/SceneCatalog.h"

#include <imgui.h>
#include <imgui_impl_opengl2.h>
#include <imgui_impl_win32.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static const auto Log = logging::scope("UI");

namespace raytracerui
{
    const Float4_32 QUAD_VERTICES[] = {
        Float4_32(0.f, 0.f, 0.f, 1.f),
        Float4_32(0.f, 1.f, 0.f, 1.f),
        Float4_32(1.f, 1.f, 0.f, 1.f),
        Float4_32(1.f, 0.f, 0.f, 1.f)
    };

    const Float4_32 QUAD_TEX_COORDS[] = {Float4_32(1.f, 1.f, 1.f, 0.f), Float4_32(0.f, 0.f, 0.f, 1.f)};

    OpenGLWindowsRaytracerUI::OpenGLWindowsRaytracerUI(
        Raytracer& raytracer, const RaytraceParameters& parameters, const Size2& fastPreviewSize, SceneSession& session,
        const bool hidden)
        : WindowsRaytracerUI(raytracer, parameters, fastPreviewSize, session, hidden), hDC(), hGLRC(), outputSurface(),
          explorer(hWnd)
    {
        // set the pixel format for the device context
        hDC = GetDC(hWnd);
        constexpr PIXELFORMATDESCRIPTOR pfd{
            sizeof(PIXELFORMATDESCRIPTOR),
            1,
            PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
            PFD_TYPE_RGBA,
            32,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            PFD_MAIN_PLANE,
            0,
            0,
            0,
            0
        };
        SetPixelFormat(hDC, ChoosePixelFormat(hDC, &pfd), &pfd);

        // create and enable the render context (RC)
        hGLRC = wglCreateContext(hDC);
        wglMakeCurrent(hDC, hGLRC);

        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);

        const auto projection = ortho(1.0f, 0.0f, 0.0f, 1.0f);
        glMatrixMode(GL_PROJECTION);
        glLoadMatrixf(reinterpret_cast<const GLfloat*const>(&projection));

        glEnable(GL_TEXTURE_2D);
        glGenTextures(1, &outputSurface);
        glBindTexture(GL_TEXTURE_2D, outputSurface);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        // Initialize Dear ImGui
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui_ImplWin32_Init(hWnd);
        ImGui_ImplOpenGL2_Init();
        ImGui::StyleColorsDark();
        ImGui::GetStyle().Alpha = 0.9f;

        start();
    }

    OpenGLWindowsRaytracerUI::~OpenGLWindowsRaytracerUI()
    {
        ImGui_ImplOpenGL2_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        raytracer->stop();
        wglMakeCurrent(hDC, nullptr);
        wglDeleteContext(hGLRC);
        ReleaseDC(hWnd, hDC);
    }

    bool OpenGLWindowsRaytracerUI::confirmClose()
    {
        if (closeConfirmed || !session->isDirty())
        {
            return true;
        }
        discard.request(true, [this]
        {
            closeConfirmed = true;
            PostMessage(hWnd, WM_CLOSE, 0, 0);
            return false;
        });
        InvalidateRect(hWnd, nullptr, FALSE);
        return false;
    }

    void OpenGLWindowsRaytracerUI::reshape(const Size2& newSize)
    {
        WindowsRaytracerUI::reshape(newSize);
        glViewport(0, 0, static_cast<GLsizei>(x(newSize)), static_cast<GLsizei>(y(newSize)));
    }

    void OpenGLWindowsRaytracerUI::display()
    {
        PAINTSTRUCT psPaint{};
        BeginPaint(hWnd, &psPaint);
        EndPaint(hWnd, &psPaint);
        repaint();
    }

    void OpenGLWindowsRaytracerUI::repaint()
    {
        if (!paintGate.enter())
        {
            return;
        }
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Render the raytraced image quad
        glEnableClientState(GL_VERTEX_ARRAY);
        glVertexPointer(4, GL_FLOAT, 0, QUAD_VERTICES);

        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glTexCoordPointer(2, GL_FLOAT, 0, QUAD_TEX_COORDS);

        glDrawArrays(GL_TRIANGLE_FAN, 0, 4);

        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glDisableClientState(GL_VERTEX_ARRAY);

        // Render ImGui overlay on top
        ImGui_ImplOpenGL2_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        renderUI();

        ImGui::Render();
        ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());

        wglSwapLayerBuffers(hDC, WGL_SWAP_MAIN_PLANE);

        if (paintGate.leave())
        {
            InvalidateRect(hWnd, nullptr, FALSE);
        }
    }

    void OpenGLWindowsRaytracerUI::onTogglePanel(const WPARAM key)
    {
        switch (key)
        {
        case VK_F1: showControls = !showControls;
            break;
        case VK_F2: showMetrics = !showMetrics;
            break;
        case VK_F3: showConfig = !showConfig;
            break;
        case VK_F4: showLog = !showLog;
            break;
        case VK_F5: showExplorer = !showExplorer;
            break;
        default: return;
        }
        repaint();
    }

    LRESULT OpenGLWindowsRaytracerUI::forwardInputMessage(
        HWND hwnd, const UINT msg, const WPARAM wParam, const LPARAM lParam)
    {
        ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam);

        // Repaint after input when ImGui panels are visible so hover/focus state stays fresh.
        const auto& io = ImGui::GetIO();
        const auto hasVisiblePanels = showControls || showMetrics || showConfig || showLog || showExplorer;
        switch (msg)
        {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_MOUSEMOVE:
        case WM_MOUSEWHEEL:
            if (hasVisiblePanels || shownTemperatures) InvalidateRect(hwnd, nullptr, FALSE);
            if (io.WantCaptureMouse)
            {
                // a panel over the image takes precedence: nothing behind it is hovered
                if (msg == WM_MOUSEMOVE) clearHover();
                return 1;
            }
            break;
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_CHAR:
            if (hasVisiblePanels) InvalidateRect(hwnd, nullptr, FALSE);
            if (io.WantCaptureKeyboard) return 1;
            break;
        default:
            break;
        }
        return 0;
    }

    void OpenGLWindowsRaytracerUI::renderUI()
    {
        // the boxes of the selected and the hovered light or object behind the panels; none hovered where the cursor
        // is over a panel
        drawSelectionOverlay(
            *ImGui::GetBackgroundDrawList(), *session, ImGui::GetIO().WantCaptureMouse ? SceneSelection{} : hovered,
            interactionMode, screenProjection()
        );
        drawTemperatureAtCursor();

        if (showControls)
        {
            ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(280, 0), ImGuiCond_FirstUseEver);
            if (ImGui::Begin("Controls (F1)", &showControls))
            {
                ImGui::SeparatorText("Movement");
                ImGui::BulletText("W/A/S/D: Move forward/left/back/right");
                ImGui::BulletText("Space/C: Move up/down");
                ImGui::BulletText("Right Mouse Drag: Rotate camera");
                ImGui::BulletText("R: Reset camera");

                ImGui::SeparatorText("Interaction Mode (1/2/3)");
                ImGui::BulletText("1: Camera (right-drag rotates)");
                ImGui::BulletText("2: Object (right-drag moves,");
                ImGui::BulletText("   left-drag scales)");
                ImGui::BulletText("3: Light (right-drag moves)");
                ImGui::BulletText("2/3 show the objects' or lights' boxes;");
                ImGui::BulletText("   left click selects the one under");
                ImGui::BulletText("   the cursor, or nothing");
                ImGui::BulletText("Object and Light mode drag the");
                ImGui::BulletText("   selection, else the last one");

                ImGui::SeparatorText("Rendering");
                ImGui::BulletText("Enter: Full quality render (super-sampled)");
                ImGui::BulletText("Save As: PNG/BMP (in Config)");
                ImGui::BulletText("E: Cycle display mode");
                ImGui::BulletText("T: Toggle fast preview");
                ImGui::BulletText("Q: Cycle culling orientation");

                ImGui::SeparatorText("Panels");
                ImGui::BulletText("F1: Controls");
                ImGui::BulletText("F2: Metrics");
                ImGui::BulletText("F3: Configuration");
                ImGui::BulletText("F4: Log");
                ImGui::BulletText("F5: Scene (lights, objects, files)");
            }
            ImGui::End();
        }

        if (showExplorer)
        {
            auto view = SceneExplorer::View{parameters.camera->getViewMatrix(), parameters.perspectiveFOV};
            if (shownTemperatures)
            {
                view.temperatures = Float2(
                    scenemodel::celsiusOf(shownTemperatures->low), scenemodel::celsiusOf(shownTemperatures->high)
                );
            }
            view.aspect = static_cast<Float>(x(screenSize)) / static_cast<Float>(max(y(screenSize), One<ASizeT>()));
            view.pickingFocus = focusPickPending;
            const auto [sceneChanged, cameraChanged, sensorChanged, displayChanged, lensChanged, pickFocus] =
                explorer.draw(*session, showExplorer, view);
            focusPickPending = focusPickPending || pickFocus;
            if (session->generation() != cameraGeneration)
            {
                // another scene: rendered below, once its camera and sensor are set
            }
            else if (sensorChanged || displayChanged)
            {
                applySceneSensor();
            }
            else if (sceneChanged)
            {
                // (an intensifier's noise goes by the light that the scene has)
                applySceneDevice();
            }
            if (cameraChanged)
            {
                applySceneCamera();
            }
            if (session->generation() != cameraGeneration)
            {
                // (below)
            }
            else if (lensChanged && !sceneChanged && !sensorChanged)
            {
                // the same scene through another lens
                applySceneLens();
                triggerCameraPreview();
            }
            else if (sceneChanged || sensorChanged)
            {
                triggerRaytracing(true);
            }
            else if (cameraChanged)
            {
                triggerCameraPreview();
            }
            else if (displayChanged)
            {
                showDisplaySettings();
            }
        }

        if (showMetrics)
        {
            ImGui::SetNextWindowPos(ImVec2(10, 400), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(320, 0), ImGuiCond_FirstUseEver);
            if (ImGui::Begin("Metrics (F2)", &showMetrics))
            {
                const auto& s = lastStatistics;

                // Performance
                ImGui::SeparatorText("Performance");

                const auto totalRays = static_cast<double>(s.primaryRays + s.secondaryRays + s.shadowRays + s.
                    objectShadowRays);
                if (lastRenderDuration > 0.0)
                {
                    ImGui::Text("Duration: %.4f s  (%.2f MRays/s)", lastRenderDuration,
                                totalRays / lastRenderDuration / 1e6);
                }
                else
                {
                    ImGui::Text("Duration: %.4f s", lastRenderDuration);
                }

                // the render that runs: its pass and the share of it done
                if (const auto progress = raytracer->getProgress())
                {
                    if (const auto pass = progress->pass(); pass == RenderProgress::Pass::Done)
                    {
                        ImGui::TextUnformatted("Rendering: done");
                    }
                    else
                    {
                        ImGui::Text(
                            "Rendering: %s %.0f %%", renderPassName(pass),
                            static_cast<double>(progress->fraction()) * 100.0
                        );
                    }
                }

                ImGui::Text("Resolution: %zu x %zu",
                            static_cast<size_t>(x(parameters.resolution)),
                            static_cast<size_t>(y(parameters.resolution)));

                if (const auto totalTicks = static_cast<double>(s.intersectionTicks + s.shadingTicks); totalTicks > 0.0)
                {
                    ImGui::Text("Intersection: %.1f%%  Shading: %.1f%%",
                                100.0 * static_cast<double>(s.intersectionTicks) / totalTicks,
                                100.0 * static_cast<double>(s.shadingTicks) / totalTicks);
                }

                // Ray Statistics
                ImGui::SeparatorText("Ray Statistics");

                const auto rayLine = [](const char* label, const ASizeT total, const ASizeT missed)
                {
                    if (total > Zero<ASizeT>())
                    {
                        ImGui::Text("%-16s %zu  (%.1f%% miss)", label, static_cast<size_t>(total),
                                    100.0 * static_cast<double>(missed) / static_cast<double>(total));
                    }
                    else
                    {
                        ImGui::Text("%-16s %zu", label, static_cast<size_t>(total));
                    }
                };

                rayLine("Primary:", s.primaryRays, s.missedPrimaryRays);
                rayLine("Secondary:", s.secondaryRays, s.missedSecondaryRays);
                rayLine("Shadow:", s.shadowRays, s.missedShadowRays);
                rayLine("Obj Shadow:", s.objectShadowRays, s.objectMissedShadowRays);

                if (const auto primaryHits = s.primaryRays - s.missedPrimaryRays; primaryHits > Zero<ASizeT>())
                {
                    ImGui::Text("Avg bounces/hit: %.2f",
                                static_cast<double>(s.secondaryRays) / static_cast<double>(primaryHits));
                    ImGui::Text("Avg shadows/hit: %.2f",
                                static_cast<double>(s.shadowRays) / static_cast<double>(primaryHits));
                }

                if (s.kdTreeNodesVisited > Zero<ASizeT>() && totalRays > 0.0)
                {
                    ImGui::Text("Avg KD nodes/ray: %.1f",
                                static_cast<double>(s.kdTreeNodesVisited) / totalRays);
                }

                // Camera
                if (const auto* cam = parameters.camera)
                {
                    if (ImGui::TreeNode("Camera"))
                    {
                        const auto pos = cam->getWorldPosition();
                        const auto& vm = cam->getViewMatrix();
                        ImGui::Text("Pos:  %.3f  %.3f  %.3f", x(pos), y(pos), z(pos));
                        ImGui::Text("View: %.3f  %.3f  %.3f", x(vm.row2), y(vm.row2), z(vm.row2));
                        ImGui::TreePop();
                    }
                }

                drawTemperatureScale();
                drawSelectionMetrics();

                // Scene Info (collapsible): the raytracer's scene as compiled last
                if (ImGui::TreeNode("Scene Info"))
                {
                    const auto [objects, lights, faces, treeNodes, treeDepth] = session->statistics();
                    ImGui::Text("Objects: %zu", static_cast<size_t>(objects));
                    ImGui::Text("Lights:  %zu", static_cast<size_t>(lights));
                    ImGui::Text("Faces:   %zu", static_cast<size_t>(faces));
                    ImGui::Text("KD-Tree: %zu nodes, depth %zu", static_cast<size_t>(treeNodes),
                                static_cast<size_t>(treeDepth));
                    ImGui::TreePop();
                }

                ImGui::Separator();
                ImGui::Text("Frame: %zu", static_cast<size_t>(frameCount));
            }
            ImGui::End();
        }

        if (showConfig)
        {
            ImGui::SetNextWindowPos(ImVec2(static_cast<float>(x(screenSize)) - 310.f, 10.f), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(300, 0), ImGuiCond_FirstUseEver);
            if (ImGui::Begin("Configuration (F3)", &showConfig))
            {
                bool changed = false;
                // what changes the view only (the camera, the display, the exposure, the tiles): the render keeps
                // the irradiance records (triggerCameraPreview)
                bool viewChanged = false;

                auto samplingFactor = static_cast<float>(parameters.samplingFactor);
                if (ImGui::SliderFloat("Sampling Factor", &samplingFactor, 0.125f, 4.0f, "%.3f"))
                {
                    parameters.samplingFactor = static_cast<Float>(samplingFactor);
                    changed = true;
                }

                auto maxTraceDepth = static_cast<int>(parameters.maxTraceDepth);
                if (ImGui::SliderInt("Max Trace Depth", &maxTraceDepth, 0, 31))
                {
                    parameters.maxTraceDepth = static_cast<ASizeT>(maxTraceDepth);
                    changed = true;
                }

                // Every slider of a number of rays or samples has its fastest render at the left end and its best at the
                // right one, 0 included.
                // distribution ray tracing, 0 for Whitted ray tracing
                auto glossySamples = static_cast<int>(parameters.glossySamples);
                if (ImGui::SliderInt("Glossy Rays", &glossySamples, 0, 64))
                {
                    parameters.glossySamples = static_cast<ASizeT>(glossySamples);
                    changed = true;
                }

                auto areaLightRays = static_cast<int>(parameters.areaLightRays);
                if (ImGui::SliderInt("Area Light Rays", &areaLightRays, 0, 64))
                {
                    parameters.areaLightRays = static_cast<ASizeT>(areaLightRays);
                    changed = true;
                }

                // previews: no more rays to an area light whose first ones agree (full renders take all)
                if (parameters.areaLightRays > Zero<ASizeT>())
                {
                    changed |= sliderUpToAll("Area Light First Rays", parameters.areaLightFirstRays);
                }

                // diffuse interreflection (one bounce) in place of the ambient light, 0 for none
                auto diffuseSamples = static_cast<int>(parameters.diffuseSamples);
                if (ImGui::SliderInt("Diffuse Rays", &diffuseSamples, 0, 64))
                {
                    parameters.diffuseSamples = static_cast<ASizeT>(diffuseSamples);
                    changed = true;
                }

                // subsurface scattering: the most points around a hit at which it gathers the light, 0 for none
                auto subsurfaceSamples = static_cast<int>(parameters.subsurfaceSamples);
                if (ImGui::SliderInt("Subsurface Points", &subsurfaceSamples, 0, 64))
                {
                    parameters.subsurfaceSamples = static_cast<ASizeT>(subsurfaceSamples);
                    changed = true;
                }

                // dispersion: the most rays a refraction splits into by wavelength, up to one per wavelength (1: one
                // ray by their mean index)
                auto dispersionRays = static_cast<int>(std::clamp<ASizeT>(parameters.dispersionRays, 1, 8));
                if (ImGui::SliderInt("Dispersion Rays", &dispersionRays, 1, 8,
                                     dispersionRays == 1 ? "%d (no split)" : "%d", ImGuiSliderFlags_AlwaysClamp))
                {
                    parameters.dispersionRays = static_cast<ASizeT>(dispersionRays);
                    changed = true;
                }

                // many-light sampling: the most point lights a diffuse ray's hit traces shadow rays to
                changed |= sliderUpToAll("Many-Light Picks", parameters.manyLightSamples);

                // a thermal camera's further bounces of heat: the most rays in a row that the hits of a diffuse ray's
                // path send on, 0 for one bounce
                if (parameters.sensor && parameters.sensor->getRange().isThermal()
                    && parameters.diffuseSamples > Zero<ASizeT>())
                {
                    auto heatBounces = static_cast<int>(parameters.heatBounces);
                    if (ImGui::SliderInt("Heat Bounces", &heatBounces, 0, 64))
                    {
                        parameters.heatBounces = static_cast<ASizeT>(heatBounces);
                        changed = true;
                    }
                }

                // fog: the most points of a ray at which it scatters the lights' light, 0 for fixed ones without
                // shadows
                if (!session->model().fogs.empty())
                {
                    auto fogSamples = static_cast<int>(parameters.fogSamples);
                    if (ImGui::SliderInt("Fog Points", &fogSamples, 0, 64))
                    {
                        parameters.fogSamples = static_cast<ASizeT>(fogSamples);
                        changed = true;
                    }
                }

                // a lens: the most primary rays of a pixel that it blurs (previews and full renders; a full render's
                // pixel takes its sub-samples at least), 0 for the pinhole's image
                if (session->model().camera.lens)
                {
                    auto dofPrimaryRays = static_cast<int>(parameters.dofPrimaryRays);
                    if (ImGui::SliderInt(
                            "DoF Primary Rays", &dofPrimaryRays, 0, 64, dofPrimaryRays == 0 ? "%d (no blur)" : "%d"
                        ))
                    {
                        parameters.dofPrimaryRays = static_cast<ASizeT>(std::max(dofPrimaryRays, 0));
                        changed = true;
                    }
                }

                // caustics: the photons the lights send at glass and mirrors, 0 for none (none are sent where no ray
                // goes on from a surface). In thousands: a logarithmic slider has a thousand right beside 0 then, and
                // not in its middle, below which no number of photons shows a caustic
                if (parameters.maxTraceDepth > Zero<ASizeT>())
                {
                    constexpr auto Thousand = 1000.0f;
                    constexpr auto MostThousands = 4194.0f;
                    auto causticPhotons = static_cast<float>(parameters.causticPhotons) / Thousand;
                    if (ImGui::SliderFloat(
                            "Caustic Photons", &causticPhotons, 0.0f, MostThousands, "%.0f thousand",
                            ImGuiSliderFlags_Logarithmic
                        ))
                    {
                        parameters.causticPhotons = static_cast<ASizeT>(max(causticPhotons, 0.0f) * Thousand + 0.5f);
                        changed = true;
                    }
                }

                // against fireflies: the most radiance of one glossy reflection ray or diffuse ray, 0 for no limit
                auto glossyClamp = static_cast<float>(parameters.glossyClamp);
                if (ImGui::SliderFloat("Glossy Clamp", &glossyClamp, 0.0f, 16.0f, "%.1f"))
                {
                    parameters.glossyClamp = static_cast<Float>(glossyClamp);
                    changed = true;
                }

                if (ImGui::Checkbox("Regularize Paths", &parameters.regularizePaths))
                {
                    changed = true;
                }

                // the threads' load per pass of the following renders, in the log
                ImGui::Checkbox("Log Pass Load", &parameters.logPassLoad);

                auto superSampling = static_cast<int>(parameters.superSamplingFactor);
                if (ImGui::SliderInt("Super Sampling", &superSampling, 0, 4))
                {
                    parameters.superSamplingFactor = static_cast<ASizeT>(superSampling);
                    changed = true;
                }

                // adaptive sampling: further rounds of sub-samples where the neighbours' sub-samples spread, 0 for
                // off (needs 2x2 sub-samples); the threshold in 8-bit display steps
                auto adaptiveRounds = static_cast<int>(parameters.adaptiveRounds);
                if (ImGui::SliderInt("Adaptive Rounds", &adaptiveRounds, 0, 8))
                {
                    parameters.adaptiveRounds = static_cast<ASizeT>(adaptiveRounds);
                    changed = true;
                }

                auto adaptiveThreshold = static_cast<float>(parameters.adaptiveThreshold * static_cast<Float>(255));
                // (the smaller, the more pixels take the rounds: to the right)
                if (ImGui::SliderFloat("Adaptive Threshold", &adaptiveThreshold, 16.0f, 0.25f, "%.2f / 255"))
                {
                    parameters.adaptiveThreshold = static_cast<Float>(adaptiveThreshold) / static_cast<Float>(255);
                    changed = true;
                }

                // denoising guided by the normals, depths and albedos of the pixels' surfaces, of fast previews and of
                // full renders (Enter)
                if (ImGui::Checkbox("Denoise Previews", &parameters.denoise))
                {
                    changed = true;
                }
                ImGui::Checkbox("Denoise Full Renders", &fullRenderDenoise);

                // irradiance caching: diffuse hits interpolate records of the irradiance instead of diffuse rays
                if (ImGui::Checkbox("Irradiance Caching", &parameters.irradianceCaching))
                {
                    changed = true;
                }

                // textures and the environment filtered over what each ray stands for, instead of at its point
                if (ImGui::Checkbox("Texture Filtering", &parameters.textureFiltering))
                {
                    changed = true;
                }

                // the pixels per side of the image tiles the threads take
                auto tileSize = static_cast<int>(parameters.tileSize);
                if (ImGui::SliderInt(
                    "Tile Size", &tileSize, static_cast<int>(MIN_TILE_SIZE), static_cast<int>(MAX_TILE_SIZE)
                ))
                {
                    parameters.tileSize = static_cast<ASizeT>(tileSize);
                    viewChanged = true;
                }

                auto exposureStops = static_cast<float>(exposure.load());
                // (a thermal camera's colours are temperatures: nothing to expose)
                if (!(parameters.sensor && parameters.sensor->getTemperatures())
                    && ImGui::SliderFloat("Exposure (stops)", &exposureStops, -6.0f, 6.0f, "%.1f"))
                {
                    exposure = static_cast<Float>(exposureStops);
                    viewChanged = true;
                }

                ImGui::Separator();

                // scene files opened in the Scene panel show no entry
                auto sceneIndex = session->catalogIndex();
                if (sceneCombo("Scene", sceneIndex))
                {
                    changed |= discard.request(session->isDirty(), [this, sceneIndex]
                    {
                        return session->open(sceneCatalog()[static_cast<ASizeT>(sceneIndex)], sceneIndex);
                    });
                }

                ImGui::Separator();

                const char* cullingItems[] = {"Back-face", "None", "Front-face"};
                auto cullingIndex = static_cast<int>(parameters.cullingOrientation) + 1;
                if (ImGui::Combo("Culling", &cullingIndex, cullingItems, 3))
                {
                    parameters.cullingOrientation = cullingIndex - 1;
                    changed = true;
                }

                // the balancers apply with the scene model, through the session
                const auto balancerNames = treeBalancerNames();
                const auto balancerCount = static_cast<int>(balancerNames.size());
                auto sceneBalancer = session->sceneBalancer();
                auto balancersChanged = ImGui::Combo(
                    "Scene KD-tree balancer", &sceneBalancer.kind, balancerNames.data(), balancerCount
                );
                if (sceneBalancer.kind == 0)
                    balancersChanged |= ImGui::SliderInt("Scene SAH threshold", &sceneBalancer.threshold, 1, 100);
                auto meshBalancer = session->meshBalancer();
                balancersChanged |= ImGui::Combo(
                    "Mesh KD-tree balancer", &meshBalancer.kind, balancerNames.data(), balancerCount
                );
                if (meshBalancer.kind == 0)
                    balancersChanged |= ImGui::SliderInt("Mesh SAH threshold", &meshBalancer.threshold, 1, 100);
                if (balancersChanged)
                {
                    session->setTreeBalancers(sceneBalancer, meshBalancer);
                    changed = true;
                }

                if (ImGui::Checkbox("Disable Fast Preview", &disableFastPreview))
                {
                    changed = true;
                }

                // the render keeps all its outputs: another mode shows its own without rendering again
                const char* displayItems[] = {"Image", "Timing Map", "Depth Map", "Spectral Image"};
                auto displayIndex = static_cast<int>(displayMode.load());
                if (ImGui::Combo("Display Mode", &displayIndex, displayItems, static_cast<int>(DisplayModes)))
                {
                    setDisplayMode(static_cast<DisplayMode>(displayIndex));
                }

                auto fov = static_cast<float>(parameters.perspectiveFOV);
                if (ImGui::SliderFloat("Field of View", &fov, 10.0f, 120.0f, "%.0f deg"))
                {
                    parameters.perspectiveFOV = static_cast<Float>(fov);
                    parameters.camera->setProjection(
                        parameters.perspectiveFOV, convert<Float2>(screenSize), parameters.perspectiveZPlanes
                    );
                    viewChanged = true;
                }

                const char* modeItems[] = {"Camera", "Object", "Light"};
                auto modeIndex = static_cast<int>(interactionMode);
                if (ImGui::Combo("Interaction Mode", &modeIndex, modeItems, 3))
                {
                    interactionMode = static_cast<InteractionMode>(modeIndex);
                }

                ImGui::Separator();
                if (ImGui::Button("Reset Camera"))
                {
                    applySceneCamera();
                    viewChanged = true;
                }
                ImGui::SameLine();
                if (ImGui::Button("Full Render"))
                {
                    triggerRaytracing(false);
                }

                if (outputHDR && outputSceneLinear && ImGui::Button("Save As..."))
                {
                    // what the display mode shows (saveShownOutput): the image or a map, PNG and BMP as shown, the HDR
                    // formats before the exposure and the view transform (the image scene-referred, sRGB-linear), by
                    // the extension, OpenEXR in the channel type of the filter picked (the last one 32-bit floats,
                    // else half floats); the spectral image as a spectral OpenEXR file only
                    const auto spectral = displayMode == DisplayMode::SpectralImage;
                    constexpr DWORD EXRFloatFilter = 6;
                    char filename[MAX_PATH]{};
                    std::string{spectral ? "ray-traced.exr" : "ray-traced.png"}.copy(filename, MAX_PATH - 1);
                    OPENFILENAMEA ofn{};
                    ofn.lStructSize = sizeof(ofn);
                    ofn.hwndOwner = hWnd;
                    ofn.lpstrFilter = spectral
                        ? "Spectral OpenEXR, 32-bit floats (*.exr)\0*.exr\0"
                        : "PNG Files (*.png)\0*.png\0BMP Files (*.bmp)\0*.bmp\0"
                          "Portable Float Map (*.pfm)\0*.pfm\0Radiance HDR (*.hdr)\0*.hdr\0"
                          "OpenEXR, half floats (*.exr)\0*.exr\0OpenEXR, 32-bit floats (*.exr)\0*.exr\0";
                    ofn.lpstrFile = filename;
                    ofn.nMaxFile = MAX_PATH;
                    ofn.lpstrInitialDir = "data";
                    // the working directory (data/) stays: scenes, meshes and textures load from it
                    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
                    ofn.lpstrDefExt = spectral ? "exr" : "png";

                    if (GetSaveFileNameA(&ofn))
                    {
                        const std::string path(filename);
                        const auto pixelType =
                            ofn.nFilterIndex == EXRFloatFilter ? EXRPixelType::Float : EXRPixelType::Half;
                        const auto res = saveShownOutput(path, pixelType);
                        Log.info([path, res] { return "Saved image to " + path + "; result: " + std::to_string(res); });
                    }
                }

                if (session->generation() != cameraGeneration)
                {
                    // another scene: rendered below, once its camera and sensor are set
                }
                else if (changed)
                {
                    triggerRaytracing(true);
                }
                else if (viewChanged)
                {
                    triggerCameraPreview();
                }
            }
            ImGui::End();
        }

        // (the scene it opens is taken below; closing the window changes none)
        discard.draw();

        // a scene opened or reloaded (the Config panel's dropdown, the explorer's Open and Reload) moves the view to
        // its camera
        if (session->generation() != cameraGeneration)
        {
            applySceneCamera();
            applySceneSensor();
            triggerRaytracing(true);
        }

        if (showLog)
        {
            ImGui::SetNextWindowPos(ImVec2(10, 500), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(600, 300), ImGuiCond_FirstUseEver);
            if (ImGui::Begin("Log (F4)", &showLog))
            {
                logPanel.draw(logging::Logger::instance().displayBuffer());
            }
            ImGui::End();
        }
    }

    void OpenGLWindowsRaytracerUI::drawTemperatureScale() const
    {
        if (!shownTemperatures)
        {
            return;
        }
        ImGui::SeparatorText("Temperatures");
        const auto celsius = [](const Float kelvin) { return static_cast<double>(scenemodel::celsiusOf(kelvin)); };
        const auto shownPalette = palette.load();
        const auto origin = ImGui::GetCursorScreenPos();
        const auto width = ImGui::GetContentRegionAvail().x;
        const auto height = ImGui::GetTextLineHeight();
        constexpr auto Steps = 64;
        for (auto step = 0; step < Steps; ++step)
        {
            const auto color = color::paletteColor(
                shownPalette, (static_cast<Float>(step) + Half<Float>()) / static_cast<Float>(Steps)
            );
            ImGui::GetWindowDrawList()->AddRectFilled(
                {origin.x + width * static_cast<float>(step) / Steps, origin.y},
                {origin.x + width * static_cast<float>(step + 1) / Steps, origin.y + height},
                ImGui::ColorConvertFloat4ToU32(
                    {static_cast<float>(x(color)), static_cast<float>(y(color)), static_cast<float>(z(color)), 1.f}
                )
            );
        }
        ImGui::Dummy({width, height});
        ImGui::Text("%.1f to %.1f deg C", celsius(shownTemperatures->low), celsius(shownTemperatures->high));
    }

    void OpenGLWindowsRaytracerUI::drawTemperatureAtCursor() const
    {
        const auto kelvin = ImGui::GetIO().WantCaptureMouse ? std::nullopt : temperatureAtCursor();
        if (!kelvin)
        {
            return;
        }
        const auto text = std::format("{:.1f} deg C", scenemodel::celsiusOf(*kelvin));
        constexpr auto Offset = 16.f;
        constexpr auto Margin = 3.f;
        const auto cursor = ImGui::GetIO().MousePos;
        const auto corner = ImVec2(cursor.x + Offset, cursor.y + Offset);
        const auto size = ImGui::CalcTextSize(text.c_str());
        auto& list = *ImGui::GetBackgroundDrawList();
        list.AddRectFilled(
            {corner.x - Margin, corner.y - Margin}, {corner.x + size.x + Margin, corner.y + size.y + Margin},
            IM_COL32(0, 0, 0, 170)
        );
        list.AddText(corner, IM_COL32_WHITE, text.c_str());
    }

    void OpenGLWindowsRaytracerUI::drawSelectionMetrics() const
    {
        ImGui::SeparatorText("Selection");
        const auto& model = session->model();
        const auto& [kind, index] = session->selection;
        const auto nameOf = [](const std::string& name) { return name.empty() ? "(unnamed)" : name.c_str(); };
        // the size and center of the bounds in the world
        const auto boundsRows = [](const scenemodel::CompiledObjectInfo& info)
        {
            if (info.infinite)
            {
                ImGui::Text("Size:   infinite");
                return;
            }
            const auto& low = info.boundsMin;
            const auto& high = info.boundsMax;
            ImGui::Text("Size:   %.3f x %.3f x %.3f", high[0] - low[0], high[1] - low[1], high[2] - low[2]);
            ImGui::Text(
                "Center: %.3f  %.3f  %.3f", Half<Float>() * (low[0] + high[0]), Half<Float>() * (low[1] + high[1]),
                Half<Float>() * (low[2] + high[2])
            );
        };

        if (kind == SelectionKind::Object && index < model.objects.size())
        {
            const auto& object = model.objects[index];
            const auto info = session->objectInfo(index);
            ImGui::Text("Object: %s", nameOf(object.name));
            ImGui::Text("Form:   %s", formName(object.form).c_str());
            if (!info.compiled)
            {
                ImGui::TextDisabled("Not in the scene (its mesh file is missing)");
                return;
            }
            ImGui::Text("Faces:  %zu", static_cast<size_t>(info.faces));
            boundsRows(info);
            if (info.treeNodes > Zero<ASizeT>())
            {
                ImGui::Text("KD-Tree: %zu nodes, depth %zu", static_cast<size_t>(info.treeNodes),
                            static_cast<size_t>(info.treeDepth));
            }
            return;
        }

        if (kind == SelectionKind::Portal && index < model.background.portals.size())
        {
            const auto& portal = model.background.portals[index];
            ImGui::Text("Portal: %s", nameOf(portal.name));
            ImGui::Text("Size:   %.3f x %.3f", x(portal.size), y(portal.size));
            ImGui::Text("Center: %.3f  %.3f  %.3f", portal.position[0], portal.position[1], portal.position[2]);
            const auto facing = portalNormal(portal);
            ImGui::Text("Facing: %.3f  %.3f  %.3f", x(facing), y(facing), z(facing));
            return;
        }

        if (kind == SelectionKind::Fog && index < model.fogs.size())
        {
            const auto& fog = model.fogs[index];
            ImGui::Text("Fog:    %s", nameOf(fog.name));
            ImGui::Text("1/e:    over %.3f", fog.distance);
            if (const auto info = session->fogInfo(index); info.compiled)
            {
                boundsRows(info);
            }
            else
            {
                ImGui::TextDisabled("Not in the scene (its form is no solid)");
            }
            return;
        }

        if (kind == SelectionKind::Light && index < model.lights.size())
        {
            // in the order of scenemodel::LightType (a type without a name would end the app: at() throws, and
            // exceptions are off)
            constexpr std::array TypeNames{"point", "sphere", "box", "directional", "spot",
                                           "disc",  "tube",   "form", "photometric"};
            static_assert(TypeNames.size() == static_cast<size_t>(scenemodel::LightType::Photometric) + 1);
            const auto& light = model.lights[index];
            const auto type = static_cast<size_t>(light.type);
            ImGui::Text("Light:  %s", nameOf(light.name));
            ImGui::Text("Type:   %s", type < TypeNames.size() ? TypeNames[type] : "unknown");
            if (light.type == scenemodel::LightType::Directional)
            {
                ImGui::Text("Toward: %.3f  %.3f  %.3f", light.direction[0], light.direction[1], light.direction[2]);
                if (light.anchor)
                {
                    const auto& anchor = *light.anchor;
                    ImGui::Text("Anchor: %.3f  %.3f  %.3f", anchor[0], anchor[1], anchor[2]);
                }
            }
            else
            {
                ImGui::Text("Pos:    %.3f  %.3f  %.3f", light.position[0], light.position[1], light.position[2]);
            }
            if (light.type == scenemodel::LightType::Spot)
            {
                ImGui::Text("Target: %.3f  %.3f  %.3f", light.target[0], light.target[1], light.target[2]);
            }
            if (const auto info = session->lightInfo(index); info.compiled)
            {
                ImGui::Text("Glowing object: %zu faces", static_cast<size_t>(info.faces));
                boundsRows(info);
            }
            return;
        }

        ImGui::TextDisabled("Nothing: click into the image (2/3)");
    }

    void OpenGLWindowsRaytracerUI::notifyUpdate(const RaytraceConfiguration& configuration)
    {
        // Called from the worker thread — do not call OpenGL here.
        // Store the completed configuration and marshal to the UI thread. The model compiled last is the image's: the
        // worker compiles the next one only after this.
        const auto layout = session->compiledLayout();
        // the view transform here, on the render's threads (RaytracerUI::prepareOutput)
        const auto started = std::chrono::steady_clock::now();
        auto prepared = prepareOutput(configuration);
        if (configuration.logPassLoad)
        {
            const auto milliseconds =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
            Log.info([milliseconds] { return "Frame output: " + std::to_string(milliseconds) + " ms"; });
        }
        {
            std::lock_guard lock(pendingMutex);
            pendingOutput = std::move(prepared);
            pendingConfig = configuration;
            pendingLayout = layout;
            hasPendingResult = true;
        }
        PostMessage(hWnd, WM_RENDER_COMPLETE, 0, 0);
    }

    void OpenGLWindowsRaytracerUI::onRenderComplete()
    {
        RaytraceConfiguration config;
        ASizeT layout{};
        {
            std::lock_guard lock(pendingMutex);
            if (!hasPendingResult) return;
            config = pendingConfig;
            preparedOutput = std::move(pendingOutput);
            pendingOutput.reset();
            layout = pendingLayout;
            hasPendingResult = false;
        }

        // Process on UI thread: stats, image selection
        const auto taken = std::chrono::steady_clock::now();
        RaytracerUI::notifyUpdate(config);

        // the whole image replaces the texture and what cancelled renders left: a render that still runs shows its
        // tiles over this one from anew
        progressImageRunId = Zero<ASizeT>();
        mergedImage.reset();

        // the cursor picks in the new image
        picker.setImage(config.passIndexMap, layout);
        refreshHover();

        // Upload texture to OpenGL (must happen on the UI thread that owns the GL context)
        if (this->outputHDR)
        {
            uploadTexture(*outputHDR);
        }
        if (parameters.logPassLoad)
        {
            const auto shown = std::chrono::steady_clock::now();
            const auto milliseconds = [](const std::chrono::steady_clock::duration duration)
            {
                return std::chrono::duration<double, std::milli>(duration).count();
            };
            if (lastFrameShown != std::chrono::steady_clock::time_point{})
            {
                Log.info([period = milliseconds(shown - lastFrameShown), own = milliseconds(shown - taken)]
                {
                    return "Frame period: " + std::to_string(period) + " ms, shown in " + std::to_string(own) + " ms";
                });
            }
            lastFrameShown = shown;
        }

        InvalidateRect(hWnd, nullptr, FALSE);
    }

    void OpenGLWindowsRaytracerUI::outputChanged()
    {
        // a running render's tiles show over the image from anew, in the image view only (onRenderProgress)
        progressImageRunId = Zero<ASizeT>();
        // in the image view what the window showed of it, cancelled renders' tiles included
        if (const auto* const shown =
                displayMode == DisplayMode::Image && mergedImage ? mergedImage.get() : outputHDR.get())
        {
            uploadTexture(*shown);
        }
        InvalidateRect(hWnd, nullptr, FALSE);
    }

    void OpenGLWindowsRaytracerUI::uploadTexture(const HDRImage& image) const
    {
        const auto resolution = image.getResolution();
        // floats also where the image's channels are doubles (high precision), which OpenGL read as floats: garbage
        std::vector<Float4_32> narrowed;
        glBindTexture(GL_TEXTURE_2D, outputSurface);
        glTexImage2D(
            GL_TEXTURE_2D, 0, GL_RGBA32F, static_cast<GLsizei>(x(resolution)), static_cast<GLsizei>(y(resolution)), 0,
            GL_RGBA, GL_FLOAT, floatPixels(image, Zero<ASizeT>(), x(resolution) * y(resolution), narrowed)
        );
    }

    void OpenGLWindowsRaytracerUI::onRenderProgress()
    {
        const auto progress = raytracer->getProgress();
        if (!progress)
        {
            return;
        }
        const auto pass = progress->pass();
        // the render requested last is done: nothing to watch until the next request
        if (progress->runId() == lastRunId && pass == RenderProgress::Pass::Done)
        {
            stopProgressTimer();
        }
        // the Metrics panel shows the pass and its share done
        auto changed = showMetrics;
        // The tiles of slow renders (the cancellable ones), in the image view (not the maps), also of a render that
        // a newer request waits behind (after a cancelled one it renders the middle of its image first); only while
        // it writes them: the denoiser rewrites the image, and the finished image comes whole (onRenderComplete)
        if (progress->cancellable() && displayMode == DisplayMode::Image
            && pass >= RenderProgress::Pass::CausticPhotons && pass <= RenderProgress::Pass::FurtherRounds)
        {
            changed = showRenderedTiles(*progress) || changed;
        }
        if (changed)
        {
            InvalidateRect(hWnd, nullptr, FALSE);
        }
    }

    std::vector<Float4> OpenGLWindowsRaytracerUI::finishedPixels(const RenderProgress& progress)
    {
        const auto& rendered = *progress.image();
        const auto& tiles = progress.tiles();
        const auto width = x(rendered.getResolution());
        std::vector<Float4> pixels;
        for (auto tile = 0; tile < tiles.count(); ++tile)
        {
            if (progress.tileRenders(tile) == Zero<UInt_32>())
            {
                continue;
            }
            const auto start = tiles.startOf(tile);
            const auto extent = tiles.extentOf(start);
            for (auto row = y(start); row < y(start) + y(extent); ++row)
            {
                const auto* const first = rendered.getData() + row * width + x(start);
                pixels.insert(pixels.end(), first, first + x(extent));
            }
        }
        return pixels;
    }

    bool OpenGLWindowsRaytracerUI::showRenderedTiles(const RenderProgress& progress)
    {
        const auto& rendered = *progress.image();
        const auto& tiles = progress.tiles();
        const auto resolution = rendered.getResolution();
        const auto width = x(resolution);
        const auto height = y(resolution);
        auto changed = false;

        glBindTexture(GL_TEXTURE_2D, outputSurface);
        if (progressImageRunId != progress.runId())
        {
            // What the window shows so far, stretched to the render's resolution (black without an image): the last
            // finished image, or what a cancelled render left over it. The render's tiles go over it, the rest of it
            // dimmed.
            auto merged = std::make_unique<HDRImage>(resolution);
            progressImage = std::make_unique<HDRImage>(resolution);
            if (const auto* const shown = mergedImage ? mergedImage.get() : outputHDR.get())
            {
                const auto inverseResolution = reciprocal(convert<Float4>(resolution));
                const auto rows = static_cast<int>(height);
#pragma omp parallel for
                for (int row = 0; row < rows; ++row)
                {
                    for (auto column = Zero<ASizeT>(); column < width; ++column)
                    {
                        const auto pixel = convert<Float4>(Size2(column, static_cast<ASizeT>(row)));
                        const auto texCoords = (pixel + Half<Float4>()) * inverseResolution;
                        const auto index = static_cast<ASizeT>(row) * width + column;
                        const auto color = shown->sampleBilinear(texCoords, TextureWrap::Clamp);
                        merged->getData()[index] = color;
                        progressImage->getData()[index] = color * Float4(UNFINISHED_DIM);
                    }
                }
            }
            mergedImage = std::move(merged);
            progressTileRenders.assign(static_cast<size_t>(tiles.count()), Zero<UInt_32>());
            progressImageRunId = progress.runId();
            std::vector<Float4_32> narrowed;
            glTexImage2D(
                GL_TEXTURE_2D, 0, GL_RGBA32F, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, GL_RGBA,
                GL_FLOAT, floatPixels(*progressImage, Zero<ASizeT>(), width * height, narrowed)
            );
            changed = true;
        }

        // the tiles rendered or refined since the last look, as the finished image will show them; one upload of
        // the rows and columns they span
        const auto settings = displaySettings();
        const auto* const sensor = parameters.sensor.get();
        if (const auto* const temperatures = sensor ? sensor->getTemperatures() : nullptr)
        {
            if (settings.temperatures)
            {
                shownTemperatures = settings.temperatures;
            }
            else if (!shownTemperatures)
            {
                const auto pixels = finishedPixels(progress);
                if (pixels.empty())
                {
                    // no tile yet to take them from (nor to show): they stay for the run once they are taken
                    return changed;
                }
                shownTemperatures = color::automaticSpan(pixels.data(), pixels.size(), *temperatures);
            }
        }
        else if (settings.automaticGain && !shownGain)
        {
            const auto pixels = finishedPixels(progress);
            if (pixels.empty())
            {
                return changed;
            }
            shownGain = color::automaticGain(pixels.data(), pixels.size());
        }
        const auto gain = settings.automaticGain ? shownGain.value_or(One<Float>()) : One<Float>();
        auto lower = resolution;
        auto upper = Zero<Size2>();
        for (auto tile = 0; tile < tiles.count(); ++tile)
        {
            const auto renders = progress.tileRenders(tile);
            if (renders == progressTileRenders[static_cast<size_t>(tile)])
            {
                continue;
            }
            progressTileRenders[static_cast<size_t>(tile)] = renders;
            const auto start = tiles.startOf(tile);
            const auto extent = tiles.extentOf(start);
            for (auto row = y(start); row < y(start) + y(extent); ++row)
            {
                const auto first = row * width + x(start);
                auto* const shown = progressImage->getData() + first;
                showPixels(
                    rendered.getData() + first, shown, x(extent), settings, sensor, gain, shownTemperatures
                );
                std::copy_n(shown, x(extent), mergedImage->getData() + first);
            }
            lower = min(lower, start);
            upper = max(upper, start + extent);
        }
        if (x(upper) > x(lower) && y(upper) > y(lower))
        {
            // the pixels from the first of the first row to the last of the last row, whole rows between them
            const auto first = y(lower) * width + x(lower);
            const auto count = (y(upper) - y(lower) - 1) * width + (x(upper) - x(lower));
            std::vector<Float4_32> narrowed;
            glPixelStorei(GL_UNPACK_ROW_LENGTH, static_cast<GLint>(width));
            glTexSubImage2D(
                GL_TEXTURE_2D, 0, static_cast<GLint>(x(lower)), static_cast<GLint>(y(lower)),
                static_cast<GLsizei>(x(upper) - x(lower)), static_cast<GLsizei>(y(upper) - y(lower)), GL_RGBA,
                GL_FLOAT, floatPixels(*progressImage, first, count, narrowed)
            );
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
            changed = true;
        }
        return changed;
    }
}
