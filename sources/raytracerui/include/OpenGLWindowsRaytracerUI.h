#pragma once

#include "LogPanel.h"
#include "PaintGate.h"
#include "SceneExplorer.h"
#include "WindowsRaytracerUI.h"

#include <GL/glew.h>

#include <GL/gl.h>

#include <chrono>
#include <mutex>

namespace raytracerui
{
    using namespace vectorization;
    using namespace raytracer;

    class OpenGLWindowsRaytracerUI : public WindowsRaytracerUI
    {
        HDC hDC;

        HGLRC hGLRC;

        GLuint outputSurface;

        std::mutex pendingMutex;

        RaytraceConfiguration pendingConfig{};

        // The pending image as the window showed it when the worker handed it over (RaytracerUI::prepareOutput)
        std::optional<ShownOutput> pendingOutput;

        // The layout of the scene model the pending image shows (SceneSession::compiledLayout), for picking in it
        ASizeT pendingLayout{};

        bool hasPendingResult{false};

        // One frame at a time: a file dialog that one of a frame's panels opens runs the window's messages, and what
        // they ask to be painted waits for the frame's end
        PaintGate paintGate;

        // When the last finished render was on the window's texture: with the pass load logged, each render logs
        // the time since (the frame's period, with what lies between the renders) and what this thread took for it
        std::chrono::steady_clock::time_point lastFrameShown{};

        // The image a running render's finished tiles are shown in (as displayed: exposed and view-transformed), over
        // the image shown before, dimmed; the run it belongs to (0: none) and how often it took each tile so far
        // (RenderProgress::tileRenders)
        std::unique_ptr<HDRImage> progressImage;

        // What the window shows of the renders so far, not dimmed: the image shown before with the tiles that a
        // running or cancelled render finished over it. The next render that shows its tiles starts over this one
        // (dimmed), so that a cancelled render's tiles stay instead of the last finished image coming back. A
        // finished image replaces it (nullptr then).
        std::unique_ptr<HDRImage> mergedImage;

        ASizeT progressImageRunId{};

        std::vector<UInt_32> progressTileRenders;

        bool showControls{false};

        bool showMetrics{false};

        bool showConfig{false};

        bool showLog{false};

        bool showExplorer{false};

        SceneExplorer explorer;

        // Asks before the Config panel's scene list or closing the window drops the scene's edits
        DiscardPrompt discard;
        // The window closes without a question: it was answered
        bool closeConfirmed{false};

        // The Log panel's lines, kept between frames
        LogPanel logPanel;

    protected:
        void reshape(const Size2& newSize) override;

        [[nodiscard]] bool confirmClose() override;

        void display() override;

        void repaint() override;

        void onRenderComplete() override;

        // Uploads the display mode's output (the image with what cancelled renders left over it) and repaints
        void outputChanged() override;

        void onRenderProgress() override;

        void onTogglePanel(WPARAM key) override;

        LRESULT forwardInputMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) override;

    private:
        // What the unfinished tiles of a running render keep of the image shown before
        static constexpr auto UNFINISHED_DIM = static_cast<Float>(0.8);

        // Uploads the image as the texture the window shows
        void uploadTexture(const HDRImage& image) const;

        // Uploads the tiles the render finished or refined since the last look; whether any did
        [[nodiscard]] bool showRenderedTiles(const RenderProgress& progress);

        // The pixels of the tiles that the render has finished so far: what its automatic gain or its temperatures go
        // by while it runs
        [[nodiscard]] static std::vector<Float4> finishedPixels(const RenderProgress& progress);

        // The palette of a thermal camera's image between its lowest and its highest temperature (the Metrics panel's)
        void drawTemperatureScale() const;

        // The apparent temperature of what the cursor points at, beside it, in a thermal camera's image
        void drawTemperatureAtCursor() const;

        void renderUI();

        // The Metrics panel's Selection: what the compiled scene knows of the selected light or object
        void drawSelectionMetrics() const;

    public:
        // A hidden window shows nothing (--exit-after-render)
        OpenGLWindowsRaytracerUI(
            Raytracer& raytracer, const RaytraceParameters& parameters, const Size2& fastPreviewSize,
            SceneSession& session, bool hidden
        );

        ~OpenGLWindowsRaytracerUI() override;

        void notifyUpdate(const RaytraceConfiguration& configuration) override;
    };
}
