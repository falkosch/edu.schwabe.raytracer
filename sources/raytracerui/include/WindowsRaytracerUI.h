#pragma once

#include "ButtonStates.h"
#include "DragTypes.h"
#include "InteractionMode.h"
#include "MessageLoopBasedUI.h"
#include "MouseButtons.h"
#include "RaytracerUI.h"
#include "ScenePicker.h"
#include "SceneSession.h"
#include "ScreenProjection.h"

namespace raytracerui
{
    using namespace vectorization;
    using namespace raytracer;

    class WindowsRaytracerUI : public RaytracerUI, public MessageLoopBasedUI
    {
        static const Float MOUSE_SENSITIVITY;

        static constexpr auto CAMERA_STEP = static_cast<Float>(0.05);

        static constexpr UINT_PTR MOVEMENT_TIMER_ID = 1;

        // While a render runs, the window looks at its progress this often (milliseconds: 30 times a second)
        static constexpr UINT_PTR PROGRESS_TIMER_ID = 2;
        static constexpr UINT PROGRESS_TIMER_INTERVAL = 33;

        // a hidden window shows no progress
        bool windowHidden{false};

        bool progressTimerActive{false};

        // How far the cursor may move between a left button's press and release for a click (pixels per axis)
        static constexpr Int_32 CLICK_TOLERANCE = 3;

        static WNDCLASSEX windowClass;

        Int2 previousMousePosition;

        DragTypes activeDrag;

        // Where the left button went down, and whether its release is still a click (the cursor stayed there): a
        // click selects what it picks, a drag from the press on scales in Object mode
        Int2 pressPosition{};
        bool leftClickPending{false};

        // Where the cursor was last over the window's image (not over a panel), for the hover after a new image or mode
        Int2 cursorPosition{};
        bool cursorOverImage{false};

        bool movementTimerActive{false};

        bool keyDown[256]{};

        bool exitAfterFirstImage{false};

        // the key that --camera-moves holds for each move
        int cameraMoveKey{'A'};

        LRESULT WndProc(UINT message, WPARAM wParam, LPARAM lParam);

        void delegateReshape();

        void keyPressed(WPARAM wParam);

        void mousePressed(MouseButtons button, ButtonStates state, const Int2& position);

        void mouseDragged(const Int2& position);

        void updateMovement();

        // The camera's step for a held key (W, S, A, D, Space, C), none for another key
        [[nodiscard]] static Float3 cameraStepOf(int key) noexcept;

        // Sets the hovered light or object to what the cursor at the position picks, and repaints where that changes
        void updateHover(const Int2& position);

        // Creates the window, not shown yet
        void InitWindow();

        static void InitWindowClass();

        static LRESULT CALLBACK DelegatingWndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

        static Int2 getXY(LPARAM lParam) noexcept;

    protected:
        // the next click in the view sets the focus of the scene camera's lens (the explorer's Focus on a click)
        bool focusPickPending{false};

        // the range of the tile size (RaytraceParameters::tileSize): G halves it, H doubles it, the Config panel's
        // slider spans it
        static constexpr ASizeT MIN_TILE_SIZE = 1;
        static constexpr ASizeT MAX_TILE_SIZE = 128;

        static constexpr UINT WM_RENDER_COMPLETE = WM_APP + 1;

        HWND hWnd;

        // The scene model the drags and the panels edit
        SceneSession* session;

        // The session's generation whose camera the view took last (SceneSession::generation)
        ASizeT cameraGeneration{};

        InteractionMode interactionMode{InteractionMode::Camera};

        // Picks lights and objects in the image shown, by the mode (Object: objects, Light: lights, Camera: none)
        ScenePicker picker;

        // The light or object under the cursor, which the overlay outlines in the hover colour
        SceneSelection hovered{};

        // Moves the view to the scene model's camera (position, look-at point, field of view)
        void applySceneCamera() noexcept;

        // Sees the next renders with the scene model's sensor and shows them in its palette, with its gain
        void applySceneSensor() noexcept;

        // Shows the images as the device around that sensor has them, by the scene's light
        void applySceneDevice() noexcept;

        // Sees the next renders through the scene model's lens, by the scene's size
        void applySceneLens() noexcept;

        // Focuses the scene camera's lens on what the last render shows at the window position, by its depth map,
        // and renders the view again; nothing where the image shows the background
        void focusAt(const Int2& position);

        // The apparent temperature (kelvins) of what the cursor points at in the last render, a thermal camera's; none
        // where the cursor isn't over the image
        [[nodiscard]] std::optional<Float> temperatureAtCursor() const noexcept;

        // The window's view of the world, as the camera shows it now
        [[nodiscard]] ScreenProjection screenProjection() const noexcept;

        // Picks again at the cursor's last position (a new image, another mode), or nothing where the cursor isn't over
        // the image
        void refreshHover();

        // Hovers nothing: the cursor left the image (the window, or onto a panel, which takes precedence)
        void clearHover();

        virtual void onTogglePanel(WPARAM key);

        virtual void display();

        virtual void repaint();

        virtual void onRenderComplete();

        // The display mode showed another output: the window repaints
        void outputChanged() override;

        // A tick of the progress timer, which runs from a render's request until stopProgressTimer()
        virtual void onRenderProgress();

        void stopProgressTimer();

        virtual LRESULT forwardInputMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

        // Whether the window may close now (WM_CLOSE): a UI that first asks about unsaved edits says no and closes it
        // itself once that is answered
        [[nodiscard]] virtual bool confirmClose();

    public:
        // A hidden window shows nothing (--exit-after-render: a render for a script)
        WindowsRaytracerUI(
            Raytracer& raytracer, const RaytraceParameters& parameters, const Size2& fastPreviewSize,
            SceneSession& session, bool hidden
        );

        ~WindowsRaytracerUI() override;

        // Shows the window, whose WM_SIZE starts the first render, or starts it for a hidden one. Once, by whoever
        // constructs the window: the render's observer and the messages' handlers are the derived class's
        void start();

        void triggerRaytracing(bool fastPreview) override;

        // Closes the (hidden) window once the first image is rendered and saved (--exit-after-render).
        void setExitAfterFirstImage(bool value) noexcept;

        // The key the camera moves of --camera-moves hold, as the window's (W, S, A, D, Space, C; A by default)
        void setCameraMoveKey(int key) noexcept;

        [[nodiscard]] WPARAM run() override;
    };
}
