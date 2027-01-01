#include "WindowsRaytracerUI.h"
#include "stdafx.h"

#include <logging.h>
#include <algorithm>
#include <cstdlib>
#include <map>
#include <raytracing/shading/spectral/built_in_sensor.h>
#include <scenemodel/celsius.h>
#include <scenemodel/device_compilation.h>
#include <string>

#include <windowsx.h>

static const auto Log = logging::scope("UI");

namespace raytracerui
{
    const Float WindowsRaytracerUI::MOUSE_SENSITIVITY = static_cast<Float>(0.02);

    namespace
    {
        std::map<HWND, WindowsRaytracerUI*> createUIs{};
    }

    WNDCLASSEX WindowsRaytracerUI::windowClass{
        sizeof(WNDCLASSEX),
        CS_OWNDC | CS_HREDRAW | CS_VREDRAW,
        DelegatingWndProc,
        0,
        0,
        nullptr,
        nullptr,
        nullptr,
        reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1),
        nullptr,
        TEXT("WindowsRaytracerUIWndClass"),
        nullptr
    };

    WindowsRaytracerUI::WindowsRaytracerUI(
        Raytracer& raytracerIn, const RaytraceParameters& parametersIn, const Size2& fastPreviewSizeIn,
        SceneSession& sessionIn, const bool hidden
    )
        : RaytracerUI(raytracerIn, parametersIn, fastPreviewSizeIn), activeDrag(DragTypes::None),
          hWnd(), session(&sessionIn), cameraGeneration(sessionIn.generation())
    {
        windowHidden = hidden;
        applySceneSensor();
        // main.cpp set the camera up as the start scene's
        InitWindow();
    }

    void WindowsRaytracerUI::start()
    {
        if (windowHidden)
        {
            delegateReshape();
            return;
        }
        ShowWindow(this->hWnd, SW_SHOWDEFAULT);
    }

    WindowsRaytracerUI::~WindowsRaytracerUI()
    {
        if (movementTimerActive) KillTimer(hWnd, MOVEMENT_TIMER_ID);
        stopProgressTimer();
        createUIs.erase(this->hWnd);
        DestroyWindow(hWnd);
    }

    void WindowsRaytracerUI::setExitAfterFirstImage(const bool value) noexcept
    {
        exitAfterFirstImage = value;
    }

    void WindowsRaytracerUI::setCameraMoveKey(const int key) noexcept
    {
        cameraMoveKey = key;
    }

    Float3 WindowsRaytracerUI::cameraStepOf(const int key) noexcept
    {
        switch (key)
        {
        case 'W':
            return Float3(0, 0, CAMERA_STEP);
        case 'S':
            return Float3(0, 0, -CAMERA_STEP);
        case 'A':
            return Float3(CAMERA_STEP, 0, 0);
        case 'D':
            return Float3(-CAMERA_STEP, 0, 0);
        case VK_SPACE:
            return Float3(0, -CAMERA_STEP, 0);
        case 'C':
            return Float3(0, CAMERA_STEP, 0);
        default:
            return Zero<Float3>();
        }
    }

    void WindowsRaytracerUI::InitWindowClass()
    {
        windowClass.hInstance = GetModuleHandle(nullptr);
        windowClass.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
        windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
        RegisterClassEx(&windowClass);
    }

    void WindowsRaytracerUI::InitWindow()
    {
        const auto windowSize = Size2(16, 39) + fastPreviewSize;
        InitWindowClass();
        hWnd = CreateWindowEx(
            WS_EX_APPWINDOW, windowClass.lpszClassName, TEXT("WindowsRaytracerUI"), WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
            CW_USEDEFAULT, static_cast<int>(x(windowSize)), static_cast<int>(y(windowSize)), nullptr, nullptr,
            windowClass.hInstance, this);
        createUIs.insert({this->hWnd, this});
    }

    WPARAM WindowsRaytracerUI::run()
    {
        MSG msg{};
        BOOL bRet;
        // the thread's messages, not the window's alone: that is gone before WM_QUIT comes, whose wParam is the exit
        // code
        while (0 != (bRet = GetMessage(&msg, nullptr, 0, 0)))
        {
            // catch GetMessage returns due to an error
            if (bRet == -1)
            {
                // no error handling here
                return WPARAM{1};
            }

            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        return msg.wParam;
    }

    void WindowsRaytracerUI::delegateReshape()
    {
        RECT rect{};
        GetClientRect(hWnd, &rect);
        // a minimized window has no client area: a projection for a view of no size holds no numbers (0 / 0), and
        // the rays of a render with it neither. The view keeps its size until the window is back
        if (rect.right <= rect.left || rect.bottom <= rect.top)
        {
            return;
        }
        reshape(Size2(rect.right, rect.bottom) - Size2(rect.left, rect.top));
    }

    void WindowsRaytracerUI::triggerRaytracing(const bool fastPreview)
    {
        RaytracerUI::triggerRaytracing(fastPreview);
        if (!windowHidden && !progressTimerActive)
        {
            SetTimer(hWnd, PROGRESS_TIMER_ID, PROGRESS_TIMER_INTERVAL, nullptr);
            progressTimerActive = true;
        }
        InvalidateRect(hWnd, nullptr, false);
    }

    void WindowsRaytracerUI::stopProgressTimer()
    {
        if (progressTimerActive)
        {
            KillTimer(hWnd, PROGRESS_TIMER_ID);
            progressTimerActive = false;
        }
    }

    void WindowsRaytracerUI::applySceneCamera() noexcept
    {
        const auto& camera = session->model().camera;
        cameraGeneration = session->generation();
        parameters.perspectiveFOV = camera.fieldOfView;
        parameters.camera->setProjection(
            parameters.perspectiveFOV, convert<Float2>(max(screenSize, One<Size2>())), parameters.perspectiveZPlanes
        );
        parameters.camera->setViewMatrix(scenemodel::compileCamera(camera));
        applySceneLens();
    }

    void WindowsRaytracerUI::applySceneLens() noexcept
    {
        const auto& model = session->model();
        parameters.lens = scenemodel::compileLens(model.camera, model.heat.unitsPerMeter);
    }

    void WindowsRaytracerUI::applySceneSensor() noexcept
    {
        const auto& camera = session->model().camera;
        setSensor(spectral::builtInSensor(camera.sensor));
        auto temperatures = std::optional<color::TemperatureSpan>();
        if (const auto& range = camera.temperatureRange)
        {
            temperatures = {scenemodel::kelvinOf(x(*range)), scenemodel::kelvinOf(y(*range))};
        }
        setSensorDisplay(
            camera.palette.value_or(scenemodel::devicePalette(camera.sensor)), camera.automaticGain, temperatures
        );
        applySceneDevice();
    }

    void WindowsRaytracerUI::applySceneDevice() noexcept
    {
        const auto& model = session->model();
        applySceneLens();
        setDeviceLook(
            scenemodel::compileDevice(
                model.camera, scenemodel::SceneCompiler::whiteIlluminance(model.heat, model.background)
            )
        );
    }

    void WindowsRaytracerUI::focusAt(const Int2& position)
    {
        auto& camera = session->edit().camera;
        if (!camera.lens || !renderedDepthMap)
        {
            return;
        }
        const auto window = convert<Float2>(position) + Half<Float2>();
        const auto projection = screenProjection();
        const auto resolution = renderedDepthMap->getResolution();
        const auto pixel = projection.imagePixel(window, resolution);
        if (!pixel)
        {
            return;
        }
        // the map holds the logarithm of how far the pinhole's ray through the pixel goes from the near plane
        // (RaytraceParameters::rawMaps), for a ray that hits nothing that of the rays' reach: nothing to focus on
        // (with a margin: the logarithm and back don't round to the reach itself)
        const auto logDistance = x(renderedDepthMap->getData()[y(*pixel) * x(resolution) + x(*pixel)]);
        if (!(logDistance < std::log(parameters.maxDistance) - One<Float>()))
        {
            return;
        }
        const auto distance = std::exp(logDistance);
        const auto [eye, toNearPlane] = projection.rayThrough(window);
        camera.lens->focusDistance =
            projection.depth(eye + toNearPlane + normalize3(toNearPlane) * Float4(distance));
        session->markEdited();
        applySceneLens();
        triggerCameraPreview();
        InvalidateRect(hWnd, nullptr, FALSE);
    }

    std::optional<Float> WindowsRaytracerUI::temperatureAtCursor() const noexcept
    {
        if (!cursorOverImage || !renderedImage)
        {
            return std::nullopt;
        }
        // the cursor at the center of its pixel
        const auto window = convert<Float2>(cursorPosition) + Half<Float2>();
        const auto pixel = screenProjection().imagePixel(window, renderedImage->getResolution());
        return pixel ? temperatureAt(*pixel) : std::nullopt;
    }

    ScreenProjection WindowsRaytracerUI::screenProjection() const noexcept
    {
        return {*parameters.camera, screenSize};
    }

    void WindowsRaytracerUI::updateHover(const Int2& position)
    {
        cursorPosition = position;
        cursorOverImage = true;
        // the cursor at the center of its pixel
        const auto window = convert<Float2>(position) + Half<Float2>();
        if (const auto picked = picker.pick(window, interactionMode, *session, screenProjection()); picked != hovered)
        {
            hovered = picked;
            InvalidateRect(hWnd, nullptr, FALSE);
        }
    }

    void WindowsRaytracerUI::refreshHover()
    {
        if (cursorOverImage)
        {
            updateHover(cursorPosition);
        }
        else
        {
            clearHover();
        }
    }

    void WindowsRaytracerUI::clearHover()
    {
        cursorOverImage = false;
        if (hovered != SceneSelection{})
        {
            hovered = {};
            InvalidateRect(hWnd, nullptr, FALSE);
        }
    }

    void WindowsRaytracerUI::display()
    {
        if (const auto* const bitmap = shownBitmap())
        {
            const auto bitmapInfo = bitmap->getBITMAPINFO();
            auto [bmType, bmWidth, bmHeight, bmWidthBytes, bmPlanes, bmBitsPixel, bmBits] = bitmap->getBITMAP();

            PAINTSTRUCT psPaint{};
            const auto hdc = BeginPaint(hWnd, &psPaint);
            StretchDIBits(
                hdc, int{}, int{}, static_cast<int>(x(screenSize)), static_cast<int>(y(screenSize)), int{}, int{},
                bmWidth, bmHeight, bmBits, &bitmapInfo, DIB_RGB_COLORS, SRCCOPY
            );
            EndPaint(hWnd, &psPaint);
        }
    }

    void WindowsRaytracerUI::keyPressed(const WPARAM wParam)
    {
        // what changes the view only (the display, the camera, the tiles): the render keeps the irradiance records
        auto viewOnly = false;
        switch (wParam)
        {
        case 'Q':
            parameters.cullingOrientation = (parameters.cullingOrientation + 2) % 3 - 1;
            Log.info([v = parameters.cullingOrientation] { return "Culling orientation: " + std::to_string(v); });
            break;

        case 'E':
            // the render keeps all its outputs: the next mode's shows without rendering again
            setDisplayMode(static_cast<DisplayMode>((static_cast<ASizeT>(displayMode.load()) + One<ASizeT>()) % DisplayModes));
            return;

        case 'R':
            applySceneCamera();
            viewOnly = true;
            break;

        case 'T':
            disableFastPreview = !disableFastPreview;
            Log.info([v = disableFastPreview] { return "Fast preview disabled: " + std::to_string(v); });
            break;

        case 'G':
            parameters.tileSize = max(parameters.tileSize / ASizeT{2}, MIN_TILE_SIZE);
            Log.info([v = parameters.tileSize] { return "Tile size: " + std::to_string(v); });
            viewOnly = true;
            break;

        case 'H':
            parameters.tileSize = min(max(parameters.tileSize, MIN_TILE_SIZE) * ASizeT{2}, MAX_TILE_SIZE);
            Log.info([v = parameters.tileSize] { return "Tile size: " + std::to_string(v); });
            viewOnly = true;
            break;

        case 'J':
            parameters.superSamplingFactor -= select(parameters.superSamplingFactor > ASizeT{0}, ASizeT{1}, ASizeT{0});
            Log.info([v = parameters.superSamplingFactor] { return "Super-sampling factor: " + std::to_string(v); });
            break;

        case 'K':
            parameters.superSamplingFactor += ASizeT{1};
            Log.info([v = parameters.superSamplingFactor] { return "Super-sampling factor: " + std::to_string(v); });
            break;

        case '1':
            interactionMode = InteractionMode::Camera;
            refreshHover();
            InvalidateRect(hWnd, nullptr, FALSE);
            return;

        case '2':
            interactionMode = InteractionMode::Object;
            refreshHover();
            InvalidateRect(hWnd, nullptr, FALSE);
            return;

        case '3':
            interactionMode = InteractionMode::Light;
            refreshHover();
            InvalidateRect(hWnd, nullptr, FALSE);
            return;

        case VK_RETURN:
            triggerRaytracing(false);
            return;

        default:
            return;
        }

        if (viewOnly)
        {
            triggerCameraPreview();
        }
        else
        {
            triggerRaytracing(true);
        }
    }

    void WindowsRaytracerUI::updateMovement()
    {
        auto move = Zero<Float3>();
        constexpr int MovementKeys[] = {'W', 'S', 'A', 'D', VK_SPACE, 'C'};
        for (const auto key : MovementKeys)
        {
            if (keyDown[key]) move = move + cameraStepOf(key);
        }

        if (!allTrue(move == Zero<Float3>()))
        {
            parameters.camera->translate(move);
            triggerCameraPreview();
        }
        else
        {
            KillTimer(hWnd, MOVEMENT_TIMER_ID);
            movementTimerActive = false;
        }
    }

    void WindowsRaytracerUI::mousePressed(const MouseButtons button, const ButtonStates state, const Int2& position)
    {
        previousMousePosition = position;

        if (state == ButtonStates::Up)
        {
            if (button == MouseButtons::Left && leftClickPending)
            {
                // a click: selects what it picks in Object or Light mode, or nothing; Camera mode leaves the selection
                leftClickPending = false;
                if (focusPickPending)
                {
                    focusPickPending = false;
                    focusAt(position);
                }
                else if (interactionMode != InteractionMode::Camera)
                {
                    const auto window = convert<Float2>(position) + Half<Float2>();
                    session->selection = picker.pick(window, interactionMode, *session, screenProjection());
                    InvalidateRect(hWnd, nullptr, FALSE);
                }
            }
            activeDrag = DragTypes::None;
            updateHover(position);
            return;
        }

        switch (button)
        {
        case MouseButtons::Left:
            pressPosition = position;
            leftClickPending = true;
            if (interactionMode == InteractionMode::Object)
                activeDrag = DragTypes::Scale;
            break;

        case MouseButtons::Right:
            switch (interactionMode)
            {
            case InteractionMode::Camera: activeDrag = DragTypes::Rotate;
                break;
            case InteractionMode::Object: activeDrag = DragTypes::Object;
                break;
            case InteractionMode::Light: activeDrag = DragTypes::Light;
                break;
            }
            break;

        default:
            break;
        }
    }

    void WindowsRaytracerUI::mouseDragged(const Int2& position)
    {
        if (leftClickPending)
        {
            // a click until the cursor moves further away: then a drag from where the button went down
            if (const auto moved = position - pressPosition;
                std::abs(x(moved)) <= CLICK_TOLERANCE && std::abs(y(moved)) <= CLICK_TOLERANCE)
            {
                return;
            }
            leftClickPending = false;
        }
        if (activeDrag == DragTypes::None)
        {
            updateHover(position);
            previousMousePosition = position;
            return;
        }
        // the image moves under the cursor while it drags
        clearHover();

        const auto delta = convert<Float2>(position - previousMousePosition);
        previousMousePosition = position;

        switch (activeDrag)
        {
        case DragTypes::Rotate:
            parameters.camera->rotate(Float3(x(delta), y(delta)));
            triggerCameraPreview();
            break;

        case DragTypes::Scale:
            {
                // the explorer's selected object, else the last one, scaled in the scene model; a selected fog instead
                // never down to nothing: a scale of 0 has no inverse
                const auto factor =
                    std::max((x(delta) + y(delta)) * MOUSE_SENSITIVITY + One<Float>(), static_cast<Float>(0.1));
                if (const auto fogIndex = session->draggedFog())
                {
                    // (one that is everywhere has no size)
                    if (auto& fog = session->edit().fogs[*fogIndex]; fog.shape != raytracer::FogShape::Everywhere)
                    {
                        (fog.shape == raytracer::FogShape::Form ? fog.scale : fog.size) *= Float3(factor);
                        session->commit(true);
                        triggerRaytracing(true);
                    }
                }
                else if (const auto index = session->draggedObject())
                {
                    session->edit().objects[*index].placement.scale *= Float3(factor);
                    session->commit(true);
                    triggerRaytracing(true);
                }
                break;
            }

        case DragTypes::Light:
            {
                // the explorer's selected light, else the last one, moved along z with its glowing object (a
                // directional light's anchor, where it has one: it lights from its direction everywhere); a selected
                // portal instead
                if (const auto portal = session->draggedPortal())
                {
                    session->edit().background.portals[*portal].position[2] +=
                        (x(delta) - y(delta)) * MOUSE_SENSITIVITY;
                    session->commit(true);
                    triggerRaytracing(true);
                }
                else if (const auto index = session->draggedLight())
                {
                    auto& light = session->edit().lights[*index];
                    auto* const moved = light.type != scenemodel::LightType::Directional ? &light.position
                                        : light.anchor                                     ? &*light.anchor
                                                                                           : nullptr;
                    if (moved)
                    {
                        (*moved)[2] += (x(delta) - y(delta)) * MOUSE_SENSITIVITY;
                        session->commit(true);
                        triggerRaytracing(true);
                    }
                }
                break;
            }

        case DragTypes::Object:
            {
                // the explorer's selected object, else the last one, moved along z; a selected fog instead (one that
                // is everywhere has no place)
                if (const auto fogIndex = session->draggedFog())
                {
                    if (auto& fog = session->edit().fogs[*fogIndex]; fog.shape != raytracer::FogShape::Everywhere)
                    {
                        fog.position[2] += (x(delta) - y(delta)) * MOUSE_SENSITIVITY;
                        session->commit(true);
                        triggerRaytracing(true);
                    }
                }
                else if (const auto index = session->draggedObject())
                {
                    session->edit().objects[*index].placement.translation[2] += (x(delta) - y(delta)) * MOUSE_SENSITIVITY;
                    session->commit(true);
                    triggerRaytracing(true);
                }
                break;
            }

        case DragTypes::None:
        default:
            break;
        }
    }

    LRESULT WindowsRaytracerUI::forwardInputMessage(HWND, UINT, WPARAM, LPARAM)
    {
        return 0;
    }

    bool WindowsRaytracerUI::confirmClose()
    {
        return true;
    }

    LRESULT WindowsRaytracerUI::WndProc(const UINT message, const WPARAM wParam, const LPARAM lParam)
    {
        // a key is up whoever takes the message (a panel with the keyboard), and all are once the window has lost it:
        // no message tells of what is released in another one
        if (message == WM_KEYUP || message == WM_SYSKEYUP)
        {
            keyDown[wParam & 0xFF] = false;
        }
        // a drag is over, whoever took it: what it left rough gets its full form
        else if ((message == WM_LBUTTONUP || message == WM_RBUTTONUP) && session->settle())
        {
            triggerRaytracing(true);
        }
        else if (message == WM_KILLFOCUS)
        {
            std::ranges::fill(keyDown, false);
        }

        if (forwardInputMessage(hWnd, message, wParam, lParam))
            return LRESULT{1};

        switch (message)
        {
        case WM_CLOSE:
            // (a render for a script has nobody to ask)
            if (!exitAfterFirstImage && !confirmClose())
            {
                return LRESULT{0};
            }
            PostQuitMessage(0);
            return DefWindowProc(hWnd, message, wParam, lParam);

        case WM_ERASEBKGND:
            break;

        case WM_PAINT:
            display();
            break;

        case WM_SIZE:
            delegateReshape();
            break;

        case WM_LBUTTONDOWN:
            mousePressed(MouseButtons::Left, ButtonStates::Down, getXY(lParam));
            break;

        case WM_LBUTTONUP:
            mousePressed(MouseButtons::Left, ButtonStates::Up, getXY(lParam));
            break;

        case WM_RBUTTONDOWN:
            mousePressed(MouseButtons::Right, ButtonStates::Down, getXY(lParam));
            break;

        case WM_RBUTTONUP:
            mousePressed(MouseButtons::Right, ButtonStates::Up, getXY(lParam));
            break;

        case WM_MOUSEMOVE:
            mouseDragged(getXY(lParam));
            break;

        case WM_MOUSELEAVE:
            clearHover();
            break;

        case WM_KEYDOWN:
            keyDown[wParam & 0xFF] = true;
            if ((wParam == VK_F1 || wParam == VK_F2 || wParam == VK_F3 || wParam == VK_F4 || wParam == VK_F5)
                && !(lParam & 0x40000000))
            {
                onTogglePanel(wParam);
            }
            else if (!movementTimerActive && (wParam == 'W' || wParam == 'A' || wParam == 'S' || wParam == 'D'
                || wParam == VK_SPACE || wParam == 'C'))
            {
                SetTimer(hWnd, MOVEMENT_TIMER_ID, 16, nullptr);
                movementTimerActive = true;
            }
            break;

        case WM_KEYUP:
            keyPressed(wParam);
            break;

        case WM_TIMER:
            if (wParam == MOVEMENT_TIMER_ID) updateMovement();
            if (wParam == PROGRESS_TIMER_ID) onRenderProgress();
            break;

        case WM_RENDER_COMPLETE:
            onRenderComplete();
            if (exitAfterFirstImage && frameCount > cameraMoves)
            {
                PostMessage(hWnd, WM_CLOSE, 0, 0);
            }
            else if (exitAfterFirstImage && frameCount > Zero<ASizeT>())
            {
                // as the key held
                parameters.camera->translate(cameraStepOf(cameraMoveKey));
                triggerCameraPreview();
            }
            break;

        default:
            return DefWindowProc(hWnd, message, wParam, lParam);
        }

        return LRESULT{0};
    }

    void WindowsRaytracerUI::onTogglePanel(WPARAM)
    {
    }

    void WindowsRaytracerUI::repaint()
    {
    }

    void WindowsRaytracerUI::onRenderComplete()
    {
    }

    void WindowsRaytracerUI::outputChanged()
    {
        InvalidateRect(hWnd, nullptr, FALSE);
    }

    void WindowsRaytracerUI::onRenderProgress()
    {
    }

    LRESULT CALLBACK
    WindowsRaytracerUI::DelegatingWndProc(HWND hwnd, const UINT msg, const WPARAM wparam, const LPARAM lparam)
    {
        if (const auto targetedUIIterator = createUIs.find(hwnd); targetedUIIterator != createUIs.end())
        {
            return targetedUIIterator->second->WndProc(msg, wparam, lparam);
        }
        return DefWindowProc(hwnd, msg, wparam, lparam);
    }

    Int2 WindowsRaytracerUI::getXY(const LPARAM lParam) noexcept
    {
        return Int2(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
    }
}
